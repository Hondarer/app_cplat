#include <cplat/account/account.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_protocol.h>
#include <cplat_ipc/ipc_transport.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>
#include <mock_cplat.h>

#include "../cplat_ipc_test_peer_inject.h"

#include "ipc_client.inject.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(PLATFORM_LINUX)
    #include <poll.h>
    #include <sys/socket.h>
    #include <sys/un.h>
    #include <unistd.h>
#endif

using testing::_;
using testing::AtLeast;
using testing::DoDefault;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

namespace
{

std::atomic<uint32_t> g_seq{1U};

// 処理側の関数の呼び出し回数。
std::atomic<int> g_handler_calls{0};

// blocking_handler の待機を解く指示。
std::atomic<bool> g_release_blocked{false};

cplat_timespan span_ms(int64_t milliseconds)
{
    cplat_timespan value{};
    EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(milliseconds, &value));
    return value;
}

constexpr uint32_t kMethodEcho = 0x1001U;

// 処理側の結果コードをそのまま返すメソッド。
constexpr uint32_t kMethodStatus = 0x1002U;

// 待機を解く指示があるまで応答しないメソッド。
constexpr uint32_t kMethodBlock = 0x1003U;

// サーバーに登録しないメソッド。
constexpr uint32_t kMethodUnknown = 0x1FFFU;

// status_handler が返す、処理側の結果コード。
constexpr int kHandlerStatus = 7;

// 呼び出し回数を数え、要求をそのまま返す処理側の関数。
int counting_handler(uint32_t method_id, const void *request_data, size_t request_size, void *response_buffer,
                     size_t response_size, size_t *response_size_out, void *user_context)
{
    (void)method_id;
    (void)user_context;
    g_handler_calls.fetch_add(1);

    if (request_size > response_size)
    {
        *response_size_out = 0U;
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    if ((request_size > 0U) && (request_data != nullptr))
    {
        std::memcpy(response_buffer, request_data, request_size);
    }

    *response_size_out = request_size;

    return CPLAT_OK;
}

// 呼び出し回数を数え、ペイロードなしで kHandlerStatus を返す処理側の関数。
int status_handler(uint32_t method_id, const void *request_data, size_t request_size, void *response_buffer,
                   size_t response_size, size_t *response_size_out, void *user_context)
{
    (void)method_id;
    (void)request_data;
    (void)request_size;
    (void)response_buffer;
    (void)response_size;
    (void)user_context;
    g_handler_calls.fetch_add(1);
    *response_size_out = 0U;

    return kHandlerStatus;
}

// 呼び出し回数を数え、g_release_blocked が true になるまで (最長 5 秒) 応答しない処理側の関数。
int blocking_handler(uint32_t method_id, const void *request_data, size_t request_size, void *response_buffer,
                     size_t response_size, size_t *response_size_out, void *user_context)
{
    (void)method_id;
    (void)request_data;
    (void)request_size;
    (void)response_buffer;
    (void)response_size;
    (void)user_context;
    g_handler_calls.fetch_add(1);

    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!g_release_blocked.load() && (std::chrono::steady_clock::now() < limit))
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    *response_size_out = 0U;

    return CPLAT_OK;
}

#if defined(PLATFORM_LINUX)

// 期限 timeout_ms [ms] まで待って、fd から size バイトを受け取る。受け取れた場合は true を返す。
bool raw_recv_exact(int fd, void *buf, size_t size, int timeout_ms)
{
    uint8_t *ptr = static_cast<uint8_t *>(buf);
    size_t received = 0U;

    while (received < size)
    {
        struct pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLIN;

        if (poll(&pfd, 1, timeout_ms) <= 0)
        {
            return false;
        }

        const ssize_t n = recv(fd, ptr + received, size - received, 0);
        if (n <= 0)
        {
            return false;
        }

        received += static_cast<size_t>(n);
    }

    return true;
}

// 抽象名前空間で待ち受け、IPC のフレームの形式で応答を組み立てる、テスト用の偽のサーバー。
// トランスポートとサーバーの実装を通さずに、生のソケットで応答の形を制御する。
class FakeServer
{
  public:
    FakeServer() = default;
    FakeServer(const FakeServer &) = delete;
    FakeServer &operator=(const FakeServer &) = delete;

    ~FakeServer()
    {
        if (thread_.joinable())
        {
            thread_.join();
        }

        if (listen_fd_ >= 0)
        {
            close(listen_fd_);
        }
    }

    // 抽象名前空間の name で待ち受ける。待ち受けを始めた場合は true を返す。
    bool listen_abstract(const char *name)
    {
        listen_fd_ = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (listen_fd_ < 0)
        {
            return false;
        }

        struct sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        const size_t name_len = std::strlen(name);
        std::memcpy(&addr.sun_path[1], name, name_len);
        const socklen_t len = static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path) + 1U + name_len);
        if (bind(listen_fd_, reinterpret_cast<struct sockaddr *>(&addr), len) != 0)
        {
            return false;
        }

        return listen(listen_fd_, 4) == 0;
    }

    // 別のスレッドで、接続を 1 つ受け付け、要求のフレームを 1 つ読み、flags と status_code を指定した応答ヘッダーを返して閉じる。
    void reply_once(uint16_t flags, int32_t status_code)
    {
        // ラムダの捕捉の詰め物を避けるため、flags は 32 ビットで捕捉する。
        const uint32_t flags32 = flags;
        thread_ = std::thread([this, flags32, status_code]() { serve(static_cast<uint16_t>(flags32), status_code); });
    }

    // 応答の処理のスレッドの終了を待ち、応答ヘッダーを送り終えたかを返す。
    // クライアントが応答を受け取った時点では、送信側のスレッドが送信の結果をまだ記録していない場合があるため、終了を待つ。
    bool replied()
    {
        if (thread_.joinable())
        {
            thread_.join();
        }

        return replied_.load() != 0;
    }

  private:
    void serve(uint16_t flags, int32_t status_code)
    {
        struct pollfd pfd{};
        pfd.fd = listen_fd_;
        pfd.events = POLLIN;

        if (poll(&pfd, 1, 5000) <= 0)
        {
            return;
        }

        const int fd = accept(listen_fd_, nullptr, nullptr);
        if (fd < 0)
        {
            return;
        }

        uint8_t raw[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE] = {};
        cplat_ipc_internal_frame_header request{};
        bool ok = raw_recv_exact(fd, raw, sizeof(raw), 5000);
        if (ok)
        {
            cplat_ipc_internal_frame_decode_header(raw, &request);
            // 要求の本体は使わないため、固定長の領域へ読み捨てる。
            // std::vector で受けると、GCC 14 が誤って -Wfree-nonheap-object を出す。
            uint8_t discard[256];
            size_t remaining = request.payload_size;
            while (ok && (remaining > 0U))
            {
                const size_t chunk = (remaining < sizeof(discard)) ? remaining : sizeof(discard);
                ok = raw_recv_exact(fd, discard, chunk, 5000);
                remaining -= chunk;
            }
        }

        if (ok)
        {
            cplat_ipc_internal_frame_header response{};
            response.magic = CPLAT_IPC_INTERNAL_FRAME_MAGIC;
            response.version = CPLAT_IPC_INTERNAL_FRAME_VERSION;
            response.flags = flags;
            response.request_id = request.request_id;
            response.method_id = request.method_id;
            response.status_code = status_code;
            cplat_ipc_internal_frame_encode_header(&response, raw);
            replied_.store((send(fd, raw, sizeof(raw), MSG_NOSIGNAL) == static_cast<ssize_t>(sizeof(raw))) ? 1 : 0);
        }

        close(fd);
    }

    std::thread thread_;
    int listen_fd_ = -1;
    std::atomic<int> replied_{0};
};

#endif // PLATFORM_LINUX

// クライアントが確かめる相手の取得の結果と、その場合にクライアントが返す結果コード。
struct PeerAnswer
{
    cplat_account_id id;
    int rc;
    int expected_rc;
};

// 相手を同じユーザーと確かめられない、取得の結果の一覧を返す。
std::vector<PeerAnswer> unverified_answers()
{
    return {
        {other_user_id(), CPLAT_OK, CPLAT_ERR_PERMISSION_DENIED},             // 異なるユーザー
        {self_user_id(), CPLAT_ERR_NOT_FOUND, CPLAT_ERR_PERMISSION_DENIED},   // 取得の失敗
        {self_user_id(), CPLAT_ERR_WOULD_BLOCK, CPLAT_ERR_PERMISSION_DENIED}, // 接続の時点では識別できない
        {self_user_id(), CPLAT_ERR_OUT_OF_MEMORY, CPLAT_ERR_OUT_OF_MEMORY},   // メモリの不足
    };
}

// 作成したスレッド (クライアントを呼び出すスレッド) の取得だけに、set() で渡した結果を順に返す。
// サーバーは同じプロセスの別のスレッドで動くため、サーバーの取得と、結果を返し終えた後の取得は、実体へ委ねる。
class PeerScript
{
  public:
    PeerScript() : owner_(std::this_thread::get_id()) {}

    void set(const std::vector<PeerAnswer> &answers)
    {
        answers_ = answers;
        next_ = 0U;
    }

    PeerOverride as_override()
    {
        return [this](cplat_account_id *id_out, int *rc_out)
        {
            if ((std::this_thread::get_id() != owner_) || (next_ >= answers_.size()))
            {
                return false;
            }

            *id_out = answers_[next_].id;
            *rc_out = answers_[next_].rc;
            next_++;

            return true;
        };
    }

  private:
    std::vector<PeerAnswer> answers_;
    std::thread::id owner_;
    size_t next_ = 0U;
};

class ipcClientTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        const uint32_t pid = cplat_process_get_pid();
        std::filesystem::path base =
            std::filesystem::temp_directory_path() / ("cplat_ipc_c_" + std::to_string(pid) + "_" + std::to_string(id));
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        base_dir_ = base.string();
        instance_ = "c" + std::to_string(id);
        g_handler_calls.store(0);
        g_release_blocked.store(false);
        endpoint_ = make_endpoint("svc");
        start_server();
    }

    void TearDown() override
    {
        g_release_blocked.store(true);
        cplat_ipc_server_dispose(server_);
        std::error_code ec;
        std::filesystem::remove_all(base_dir_, ec);
    }

    cplat_ipc_endpoint make_endpoint(const char *target) const
    {
        cplat_ipc_endpoint ep{};
        ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
        ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = target;
        ep.custom_dir = base_dir_.c_str();

        return ep;
    }

    // endpoint_ でサーバーを生成し、処理側の関数を登録して起動する。
    void start_server(const cplat_ipc_server_options *options = nullptr)
    {
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&endpoint_, options, &server_, nullptr));
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodEcho, counting_handler, nullptr));
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodStatus, status_handler, nullptr));
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodBlock, blocking_handler, nullptr));
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr));
    }

    // サーバーを停止して破棄する。
    void stop_server()
    {
        cplat_ipc_server_dispose(server_);
        server_ = nullptr;
    }

    std::string base_dir_;
    std::string instance_;
    cplat_ipc_endpoint endpoint_{};
    cplat_ipc_server *server_ = nullptr;
};

// 秒部が負の、待機規約で許されない待機時間を返す。
cplat_timespan negative_timeout()
{
    cplat_timespan value{};
    value.tv_sec = -1;

    return value;
}

// 現在の単調時計の時刻に加えると桁あふれする待機時間を返す。
cplat_timespan overflowing_timeout()
{
    cplat_timespan value{};
    value.tv_sec = INT64_MAX;

    return value;
}

} // namespace

// クライアントの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、サーバーへ接続しないことを確認する。
TEST_F(ipcClientTest, ClientOpenClientAllocationFailure)
{
    // Arrange
    cplat_ipc_client *client = nullptr;
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - NULL を返す。
    EXPECT_CALL(mock_cplat, cplat_calloc_caller(_, _, StrEq("cplat_ipc_client_open"), _, _))
        .WillOnce(Invoke([](const char *, const int, const char *, size_t, size_t) -> void * { return nullptr; }));

    // Act
    const int rc = cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, client);             // [確認_異常系] - クライアントを返さないこと。
    EXPECT_EQ(0, g_handler_calls.load());   // [確認_異常系] - サーバーの処理側の関数が呼ばれないこと。
}

// クライアントの排他の作成に失敗した場合に、その結果コードを返し、確保したクライアントの領域を解放することを確認する。
TEST_F(ipcClientTest, ClientOpenLockCreateFailure)
{
    // Arrange
    cplat_ipc_client *client = nullptr;
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(DoDefault());

    // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_client_open"), _)).Times(1);

    // Act
    const int rc = cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 排他の作成の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, client);             // [確認_異常系] - クライアントを返さないこと。
    EXPECT_EQ(0, g_handler_calls.load());   // [確認_異常系] - サーバーの処理側の関数が呼ばれないこと。
}

// 単発の呼び出しが、要求を送って応答のペイロード、応答長、処理側の結果コードを返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-001; uuid=ad88a02c-9fa0-4369-81a5-121f1331661b
TEST_F(ipcClientTest, CallReturnsEchoedResponse)
{
    // Arrange
    const char request[] = "hello";
    char response[16] = {};
    size_t response_len = 0U;
    int status = -1; // [状態] - 処理側の結果コードの格納先に -1 を入れておく。

    // Act
    // [手順] - 応答長と処理側の結果コードの格納先を指定して、cplat_ipc_call() を呼び出す。
    const int rc = cplat_ipc_call(&endpoint_, kMethodEcho, request, sizeof(request), response, sizeof(response),
                                  &response_len, &status, span_ms(2000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                  // [確認_正常系] - cplat_ipc_call() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(sizeof(request), response_len); // [確認_正常系] - response_len が sizeof(request) と一致すること。
    EXPECT_STREQ(request, response);          // [確認_正常系] - response が request と一致すること。
    EXPECT_EQ(CPLAT_OK, status);              // [確認_正常系] - status が CPLAT_OK であること。
    EXPECT_EQ(1, g_handler_calls.load());     // [確認_正常系] - g_handler_calls.load() の戻り値が 1 であること。
}

// 要求と応答のペイロードが空で、応答長と結果コードの格納先を省いた単発の呼び出しが成功することを確認する。
TEST_F(ipcClientTest, CallWithEmptyPayloadsAndWithoutOutputsSucceeds)
{
    // Arrange

    // Act
    // [手順] - 要求、応答、応答長、結果コードのすべてに nullptr と 0 を指定して、cplat_ipc_call() を呼び出す。
    const int rc =
        cplat_ipc_call(&endpoint_, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(2000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);              // [確認_正常系] - cplat_ipc_call() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_正常系] - g_handler_calls.load() の戻り値が 1 であること。
}

// 処理側の関数が返した結果コードを、IPC 層の結果とは別に status_out へ返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-010; uuid=2984f15f-4166-43be-9057-a93b568487a7
TEST_F(ipcClientTest, CallReturnsHandlerStatusSeparately)
{
    // Arrange
    size_t response_len = 99U; // [状態] - 応答長の格納先に 99 を入れておく。
    int status = -1;           // [状態] - 処理側の結果コードの格納先に -1 を入れておく。

    // Act
    // [手順] - kHandlerStatus を返すメソッドを指定して、cplat_ipc_call() を呼び出す。
    const int rc = cplat_ipc_call(&endpoint_, kMethodStatus, nullptr, 0U, nullptr, 0U, &response_len, &status,
                                  span_ms(2000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);           // [確認_正常系] - cplat_ipc_call() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(kHandlerStatus, status); // [確認_正常系] - status が kHandlerStatus であること。
    EXPECT_EQ(0U, response_len);       // [確認_正常系] - response_len が 0 であること。
}

// 応答のペイロードが受け取りバッファーより長い場合に、CPLAT_ERR_BUFFER_TOO_SMALL を返し、必要な長さを通知することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-007; uuid=4dc250bd-9b30-4e1e-b089-a43d802ac688
TEST_F(ipcClientTest, CallReportsResponseLargerThanBuffer)
{
    // Arrange
    const char request[] = "0123456789";
    char response[4] = {};
    size_t response_len = 0U;

    // Act
    // [手順] - 応答長の格納先を指定し、4 バイトの受け取りバッファーで cplat_ipc_call() を呼び出す。
    const int rc = cplat_ipc_call(&endpoint_, kMethodEcho, request, sizeof(request), response, sizeof(response),
                                  &response_len, nullptr, span_ms(2000), nullptr);

    // [手順] - 応答長の格納先に nullptr を指定し、4 バイトの受け取りバッファーで cplat_ipc_call() を呼び出す。
    const int rc_without_len = cplat_ipc_call(&endpoint_, kMethodEcho, request, sizeof(request), response,
                                              sizeof(response), nullptr, nullptr, span_ms(2000), nullptr);

    // Assert
    // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc);
    // [確認_異常系] - response_len が sizeof(request) と一致すること。(必要な長さを通知したことの確認)
    EXPECT_EQ(sizeof(request), response_len);

    // [確認_異常系] - 応答長の格納先を省いた cplat_ipc_call() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc_without_len);
}

// 未登録のメソッドを指定した場合に、サーバーの IPC 層の判定 CPLAT_ERR_NOT_FOUND を戻り値で返し、status_out を変えないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-003; uuid=5d341b2a-5fbd-486e-8230-23bb30cf5da7
TEST_F(ipcClientTest, CallReturnsIpcResultForUnknownMethod)
{
    // Arrange
    int status = -1; // [状態] - 処理側の結果コードの格納先に -1 を入れておく。

    // Act
    // [手順] - 未登録のメソッドを指定して、cplat_ipc_call() を呼び出す。
    const int rc =
        cplat_ipc_call(&endpoint_, kMethodUnknown, nullptr, 0U, nullptr, 0U, nullptr, &status, span_ms(2000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, rc); // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(-1, status);              // [確認_異常系] - status が -1 であること。(処理側の結果を格納しないことの確認)
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - g_handler_calls.load() の戻り値が 0 であること。
}

// 単発の呼び出しが、不正な引数を CPLAT_ERR_INVALID_ARGUMENT で拒否し、応答長を 0 にしてサーバーへ要求を送らないことを確認する。
TEST_F(ipcClientTest, CallRejectsInvalidArguments)
{
    // Arrange
    const char request[] = "abc";
    char response[16] = {};
    size_t null_endpoint_len = 99U; // [状態] - 応答長の格納先に 99 を入れておく。
    size_t bad_timeout_len = 99U;   // [状態] - 応答長の格納先に 99 を入れておく。
    size_t null_request_len = 99U;  // [状態] - 応答長の格納先に 99 を入れておく。

    // Act
    // [手順] - エンドポイントに nullptr を指定して、cplat_ipc_call() を呼び出す。
    const int null_endpoint_rc = cplat_ipc_call(nullptr, kMethodEcho, request, sizeof(request), response,
                                                sizeof(response), &null_endpoint_len, nullptr, span_ms(2000), nullptr);

    // [手順] - 秒部が負の待機時間を指定して、cplat_ipc_call() を呼び出す。
    const int bad_timeout_rc = cplat_ipc_call(&endpoint_, kMethodEcho, request, sizeof(request), response,
                                              sizeof(response), &bad_timeout_len, nullptr, negative_timeout(), nullptr);

    // [手順] - 長さが 1 以上の要求に nullptr を指定して、cplat_ipc_call() を呼び出す。
    const int null_request_rc = cplat_ipc_call(&endpoint_, kMethodEcho, nullptr, sizeof(request), response,
                                               sizeof(response), &null_request_len, nullptr, span_ms(2000), nullptr);

    // [手順] - 容量が 1 以上の受け取りバッファーに nullptr を指定し、応答長の格納先を省いて cplat_ipc_call() を呼び出す。
    const int null_response_rc = cplat_ipc_call(&endpoint_, kMethodEcho, request, sizeof(request), nullptr,
                                                sizeof(response), nullptr, nullptr, span_ms(2000), nullptr);

    // Assert
    // [確認_異常系] - エンドポイントが nullptr の cplat_ipc_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_endpoint_rc);
    EXPECT_EQ(0U, null_endpoint_len); // [確認_異常系] - null_endpoint_len が 0 であること。

    // [確認_異常系] - 秒部が負の待機時間の cplat_ipc_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_timeout_rc);
    EXPECT_EQ(0U, bad_timeout_len); // [確認_異常系] - bad_timeout_len が 0 であること。

    // [確認_異常系] - 要求が nullptr の cplat_ipc_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_request_rc);
    EXPECT_EQ(0U, null_request_len); // [確認_異常系] - null_request_len が 0 であること。

    // [確認_異常系] - 受け取りバッファーが nullptr の cplat_ipc_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_response_rc);
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - g_handler_calls.load() の戻り値が 0 であること。
}

// 要求のペイロードが上限 (1 MiB) を超える場合に、送らずに CPLAT_ERR_LIMIT_EXCEEDED を返すことを確認する。
// cplat-req: id=CPLAT-IPC-CONS-001; uuid=655b545e-e07c-44e0-836f-e3e08a47cded
TEST_F(ipcClientTest, CallRejectsRequestOverPayloadLimit)
{
    // Arrange
    // [状態] - 上限より 1 バイト長い要求を用意する。
    const std::vector<uint8_t> request(CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE + 1U, 0x5AU);

    // Act
    // [手順] - 上限より 1 バイト長い要求を指定して、cplat_ipc_call() を呼び出す。
    const int rc = cplat_ipc_call(&endpoint_, kMethodEcho, request.data(), request.size(), nullptr, 0U, nullptr,
                                  nullptr, span_ms(2000), nullptr);

    // Assert
    // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, rc);
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - g_handler_calls.load() の戻り値が 0 であること。
}

// 期限の計算が桁あふれする待機時間を指定した場合に、接続せずに期限の計算の失敗を返すことを確認する。
TEST_F(ipcClientTest, CallReportsDeadlineOverflow)
{
    // Arrange

    // Act
    // [手順] - 秒部が INT64_MAX の待機時間を指定して、cplat_ipc_call() を呼び出す。
    const int rc = cplat_ipc_call(&endpoint_, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr,
                                  overflowing_timeout(), nullptr);

    // Assert
    // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, rc);
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - g_handler_calls.load() の戻り値が 0 であること。
}

// 共通サービス空間のエンドポイントを指定した場合に、CPLAT_ERR_UNSUPPORTED を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-005; uuid=4f07dbd8-c67d-4468-9dde-802d4bfb9e1f
TEST_F(ipcClientTest, CallRejectsSystemScope)
{
    // Arrange
    cplat_ipc_endpoint ep = endpoint_;
    ep.scope = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - エンドポイントの空間を共通サービス空間にする。

    // Act
    const int rc = cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(2000),
                                  nullptr); // [手順] - 共通サービス空間のエンドポイントで cplat_ipc_call() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, rc);
}

// 待ち受けるサーバーがないエンドポイントを指定した場合に、接続の失敗を返すことを確認する。
TEST_F(ipcClientTest, CallReportsConnectFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("missing"); // [状態] - サーバーが待ち受けないエンドポイントを用意する。

    // Act
    const int rc =
        cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(2000),
                       nullptr); // [手順] - サーバーが待ち受けないエンドポイントで cplat_ipc_call() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, rc); // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_NOT_FOUND であること。
}

// 応答が期限までに届かない場合に、CPLAT_ERR_TIMEOUT を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcClientTest, CallReturnsTimeoutWhenResponseIsLate)
{
    // Arrange

    // Act
    // [手順] - 応答しないメソッドを指定し、待機時間 300 ミリ秒で cplat_ipc_call() を呼び出す。
    const int rc =
        cplat_ipc_call(&endpoint_, kMethodBlock, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(300), nullptr);
    g_release_blocked.store(true); // [手順] - 処理側の関数の待機を解く。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_TIMEOUT であること。
}

#if defined(PLATFORM_LINUX)

// サーバーの IPC 層の判定を表す応答が成功の結果コードを持つ場合に、CPLAT_ERR_CORRUPT_DATA を返すことを確認する。
TEST_F(ipcClientTest, CallRejectsIpcResultWithOkStatus)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("fake");
    cplat_ipc_internal_resolved_endpoint resolved{};

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
    FakeServer fake;

    // [状態] - 偽のサーバーで、解決した抽象名を待ち受ける。
    // [状態確認] - fake.listen_abstract() の戻り値が true であること。
    ASSERT_TRUE(fake.listen_abstract(resolved.address));

    // [状態] - 偽のサーバーが、IPC 層の判定の印と CPLAT_OK を持つ応答ヘッダーを 1 回返すようにする。
    fake.reply_once(CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE | CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT, CPLAT_OK);
    int status = -1; // [状態] - 処理側の結果コードの格納先に -1 を入れておく。

    // Act
    const int rc = cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, &status, span_ms(2000),
                                  nullptr); // [手順] - 偽のサーバーへ cplat_ipc_call() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_CORRUPT_DATA であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DATA, rc);
    EXPECT_EQ(-1, status);       // [確認_異常系] - status が -1 であること。(処理側の結果を格納しないことの確認)
    EXPECT_TRUE(fake.replied()); // [確認_異常系] - fake.replied() の戻り値が true であること。
}

// 受信しないサーバーへの要求の送信が期限までに終わらない場合に、CPLAT_ERR_TIMEOUT を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcClientTest, CallReturnsTimeoutWhenSendIsBlocked)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("fake");
    cplat_ipc_internal_resolved_endpoint resolved{};

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
    FakeServer fake;

    // [状態] - 偽のサーバーで、解決した抽象名を待ち受け、接続を受け付けず受信もしないままにする。
    // [状態確認] - fake.listen_abstract() の戻り値が true であること。
    ASSERT_TRUE(fake.listen_abstract(resolved.address));

    // [状態] - ソケットの送信バッファーに収まらない、上限 (1 MiB) の長さの要求を用意する。
    const std::vector<uint8_t> request(CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE, 0x5AU);

    // Act
    // [手順] - 上限の長さの要求を指定し、待機時間 300 ミリ秒で cplat_ipc_call() を呼び出す。
    const int rc = cplat_ipc_call(&ep, kMethodEcho, request.data(), request.size(), nullptr, 0U, nullptr, nullptr,
                                  span_ms(300), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - cplat_ipc_call() の戻り値が CPLAT_ERR_TIMEOUT であること。
}

#endif // PLATFORM_LINUX

// 持続接続を開く関数が、不正な引数を CPLAT_ERR_INVALID_ARGUMENT で拒否し、クライアントを返さないことを確認する。
TEST_F(ipcClientTest, ClientOpenRejectsInvalidArguments)
{
    // Arrange
    cplat_ipc_client *null_endpoint_client = nullptr;
    cplat_ipc_client *bad_timeout_client = nullptr;

    // Act
    // [手順] - クライアントの格納先に nullptr を指定して、cplat_ipc_client_open() を呼び出す。
    const int null_out_rc = cplat_ipc_client_open(&endpoint_, span_ms(2000), nullptr, nullptr);

    // [手順] - エンドポイントに nullptr を指定して、cplat_ipc_client_open() を呼び出す。
    const int null_endpoint_rc = cplat_ipc_client_open(nullptr, span_ms(2000), &null_endpoint_client, nullptr);

    // [手順] - 秒部が負の待機時間を指定して、cplat_ipc_client_open() を呼び出す。
    const int bad_timeout_rc = cplat_ipc_client_open(&endpoint_, negative_timeout(), &bad_timeout_client, nullptr);

    // Assert
    // [確認_異常系] - 格納先が nullptr の cplat_ipc_client_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_out_rc);

    // [確認_異常系] - エンドポイントが nullptr の cplat_ipc_client_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_endpoint_rc);
    EXPECT_EQ(nullptr, null_endpoint_client); // [確認_異常系] - null_endpoint_client が nullptr であること。

    // [確認_異常系] - 秒部が負の待機時間の cplat_ipc_client_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_timeout_rc);
    EXPECT_EQ(nullptr, bad_timeout_client); // [確認_異常系] - bad_timeout_client が nullptr であること。
}

// 期限の計算が桁あふれする待機時間を指定した場合に、持続接続を開かずに期限の計算の失敗を返すことを確認する。
TEST_F(ipcClientTest, ClientOpenReportsDeadlineOverflow)
{
    // Arrange
    cplat_ipc_client *client = nullptr;
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc_caller(_, _, StrEq("cplat_ipc_client_open"), _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_calloc() が呼び出されないこと。

    // Act
    // [手順] - 秒部が INT64_MAX の待機時間を指定して、cplat_ipc_client_open() を呼び出す。
    const int rc = cplat_ipc_client_open(&endpoint_, overflowing_timeout(), &client, nullptr);

    // Assert
    // [確認_異常系] - cplat_ipc_client_open() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, rc);
    EXPECT_EQ(nullptr, client); // [確認_異常系] - client が nullptr であること。
}

// エンドポイントの解決に失敗した場合に、確保したクライアントの領域を解放して失敗を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-005; uuid=4f07dbd8-c67d-4468-9dde-802d4bfb9e1f
TEST_F(ipcClientTest, ClientOpenReleasesClientWhenResolveFails)
{
    // Arrange
    cplat_ipc_endpoint ep = endpoint_;
    ep.scope = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - エンドポイントの空間を共通サービス空間にする。
    cplat_ipc_client *client = nullptr;
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_client_open"), _))
        .Times(1); // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_free() が 1 回呼び出されること。

    // Act
    const int rc =
        cplat_ipc_client_open(&ep, span_ms(2000), &client, nullptr); // [手順] - cplat_ipc_client_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_ipc_client_open() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, rc);
    EXPECT_EQ(nullptr, client); // [確認_異常系] - client が nullptr であること。
}

#if defined(PLATFORM_LINUX)
// 抽象名の解決で実効 uid の取得に失敗した場合に、確保したクライアントの領域を解放して、その結果コードを返すことを確認する。
TEST_F(ipcClientTest, ClientOpenReturnsCurrentUserFailureOfResolve)
{
    // Arrange
    cplat_ipc_endpoint ep = endpoint_;
    ep.scope = CPLAT_IPC_SCOPE_USER; // [状態] - エンドポイントの空間をユーザーの空間にする。
    cplat_ipc_client *client = nullptr;
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 実効 uid の cplat_account_get_current() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));

    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_client_open"), _))
        .Times(1); // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_free() が 1 回呼び出されること。

    // Act
    const int rc =
        cplat_ipc_client_open(&ep, span_ms(2000), &client, nullptr); // [手順] - cplat_ipc_client_open() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 実効 uid の取得の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, client);       // [確認_異常系] - client が nullptr であること。
}
#endif

// 接続に失敗した場合に、確保したクライアントの領域を解放して失敗を返すことを確認する。
TEST_F(ipcClientTest, ClientOpenReleasesClientWhenConnectFails)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("missing"); // [状態] - サーバーが待ち受けないエンドポイントを用意する。
    cplat_ipc_client *client = nullptr;
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_client_open"), _))
        .Times(1); // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_free() が 1 回呼び出されること。

    // Act
    const int rc =
        cplat_ipc_client_open(&ep, span_ms(2000), &client, nullptr); // [手順] - cplat_ipc_client_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_ipc_client_open() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, rc);
    EXPECT_EQ(nullptr, client); // [確認_異常系] - client が nullptr であること。
}

// 持続接続の呼び出しが、不正な引数と期限の計算の失敗を、サーバーへ要求を送らずに返すことを確認する。
TEST_F(ipcClientTest, ClientCallRejectsInvalidArguments)
{
    // Arrange
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));
    const char request[] = "abc";
    char response[16] = {};
    size_t null_client_len = 99U;  // [状態] - 応答長の格納先に 99 を入れておく。
    size_t bad_timeout_len = 99U;  // [状態] - 応答長の格納先に 99 を入れておく。
    size_t null_request_len = 99U; // [状態] - 応答長の格納先に 99 を入れておく。

    // Act
    // [手順] - クライアントに nullptr を指定して、cplat_ipc_client_call() を呼び出す。
    const int null_client_rc =
        cplat_ipc_client_call(nullptr, kMethodEcho, request, sizeof(request), response, sizeof(response),
                              &null_client_len, nullptr, span_ms(2000), nullptr);

    // [手順] - 秒部が負の待機時間を指定して、cplat_ipc_client_call() を呼び出す。
    const int bad_timeout_rc =
        cplat_ipc_client_call(client, kMethodEcho, request, sizeof(request), response, sizeof(response),
                              &bad_timeout_len, nullptr, negative_timeout(), nullptr);

    // [手順] - 長さが 1 以上の要求に nullptr を指定して、cplat_ipc_client_call() を呼び出す。
    const int null_request_rc =
        cplat_ipc_client_call(client, kMethodEcho, nullptr, sizeof(request), response, sizeof(response),
                              &null_request_len, nullptr, span_ms(2000), nullptr);

    // [手順] - 秒部が INT64_MAX の待機時間を指定し、応答長の格納先を省いて cplat_ipc_client_call() を呼び出す。
    const int overflow_rc = cplat_ipc_client_call(client, kMethodEcho, request, sizeof(request), response,
                                                  sizeof(response), nullptr, nullptr, overflowing_timeout(), nullptr);
    cplat_ipc_client_close(client); // [手順] - 持続接続を閉じる。

    // Assert
    // [確認_異常系] - クライアントが nullptr の cplat_ipc_client_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_client_rc);
    EXPECT_EQ(0U, null_client_len); // [確認_異常系] - null_client_len が 0 であること。

    // [確認_異常系] - 秒部が負の待機時間の cplat_ipc_client_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_timeout_rc);
    EXPECT_EQ(0U, bad_timeout_len); // [確認_異常系] - bad_timeout_len が 0 であること。

    // [確認_異常系] - 要求が nullptr の cplat_ipc_client_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_request_rc);
    EXPECT_EQ(0U, null_request_len); // [確認_異常系] - null_request_len が 0 であること。

    // [確認_異常系] - 秒部が INT64_MAX の待機時間の cplat_ipc_client_call() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, overflow_rc);
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - g_handler_calls.load() の戻り値が 0 であること。
}

// 持続接続の 1 本の接続で、複数の要求と応答を続けて行えることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-002; uuid=9ecd473c-7d5b-48c4-a91e-592f0e6ffd2a
TEST_F(ipcClientTest, ClientCallRepeatsOnSameConnection)
{
    // Arrange
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));
    const char first_request[] = "first";
    const char second_request[] = "second";
    char first_response[16] = {};
    char second_response[16] = {};
    size_t first_len = 0U;
    size_t second_len = 0U;
    int status = -1; // [状態] - 処理側の結果コードの格納先に -1 を入れておく。

    // Act
    // [手順] - 1 回目の cplat_ipc_client_call() を呼び出す。
    const int first_rc =
        cplat_ipc_client_call(client, kMethodEcho, first_request, sizeof(first_request), first_response,
                              sizeof(first_response), &first_len, &status, span_ms(2000), nullptr);

    // [手順] - 同じクライアントで 2 回目の cplat_ipc_client_call() を呼び出す。
    const int second_rc =
        cplat_ipc_client_call(client, kMethodEcho, second_request, sizeof(second_request), second_response,
                              sizeof(second_response), &second_len, nullptr, span_ms(2000), nullptr);
    cplat_ipc_client_close(client); // [手順] - 持続接続を閉じる。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_rc); // [確認_正常系] - 1 回目の cplat_ipc_client_call() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(first_request, first_response); // [確認_正常系] - first_response が first_request と一致すること。
    EXPECT_EQ(sizeof(first_request), first_len); // [確認_正常系] - first_len が sizeof(first_request) と一致すること。
    EXPECT_EQ(CPLAT_OK, status);                 // [確認_正常系] - status が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_rc); // [確認_正常系] - 2 回目の cplat_ipc_client_call() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - second_response が second_request と一致すること。
    EXPECT_STREQ(second_request, second_response);

    // [確認_正常系] - second_len が sizeof(second_request) と一致すること。
    EXPECT_EQ(sizeof(second_request), second_len);
}

// サーバーが接続を閉じた後の持続接続の呼び出しが、送信の前に切断を検出し、接続し直して成功することを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-004; uuid=759c4df6-1c38-4241-a3f1-ea5f2a1ebf21
TEST_F(ipcClientTest, ClientCallReconnectsAfterServerRestart)
{
    // Arrange
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));
    stop_server();  // [状態] - サーバーを停止して破棄し、持続接続の相手を閉じる。
    start_server(); // [状態] - 同じエンドポイントでサーバーを起動し直す。
    const char request[] = "again";
    char response[16] = {};
    size_t response_len = 0U;

    // Act
    // [手順] - 起動し直したサーバーへ、cplat_ipc_client_call() を呼び出す。
    const int rc = cplat_ipc_client_call(client, kMethodEcho, request, sizeof(request), response, sizeof(response),
                                         &response_len, nullptr, span_ms(2000), nullptr);
    cplat_ipc_client_close(client); // [手順] - 持続接続を閉じる。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);              // [確認_正常系] - cplat_ipc_client_call() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(request, response);      // [確認_正常系] - response が request と一致すること。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_正常系] - g_handler_calls.load() の戻り値が 1 であること。
}

// 接続し直しに失敗した持続接続の呼び出しが失敗を返し、次の呼び出しで接続し直して成功することを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-004; uuid=759c4df6-1c38-4241-a3f1-ea5f2a1ebf21
TEST_F(ipcClientTest, ClientCallRetriesConnectAfterConnectFailure)
{
    // Arrange
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));
    stop_server(); // [状態] - サーバーを停止して破棄し、持続接続の相手を閉じる。
    const char request[] = "retry";
    char response[16] = {};
    size_t response_len = 0U;

    // Act
    // [手順] - サーバーがない間に、cplat_ipc_client_call() を呼び出す。
    const int failed_rc = cplat_ipc_client_call(client, kMethodEcho, request, sizeof(request), response,
                                                sizeof(response), &response_len, nullptr, span_ms(2000), nullptr);

    // Assert
    // [確認_異常系] - サーバーがない間の cplat_ipc_client_call() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, failed_rc);

    // Act_2
    start_server(); // [手順] - 同じエンドポイントでサーバーを起動し直す。

    // [手順] - 起動し直したサーバーへ、cplat_ipc_client_call() を呼び出す。
    const int retried_rc = cplat_ipc_client_call(client, kMethodEcho, request, sizeof(request), response,
                                                 sizeof(response), &response_len, nullptr, span_ms(2000), nullptr);
    cplat_ipc_client_close(client); // [手順] - 持続接続を閉じる。

    // Assert_2
    // [確認_正常系] - 起動し直した後の cplat_ipc_client_call() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, retried_rc);
    EXPECT_STREQ(request, response);      // [確認_正常系] - response が request と一致すること。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_正常系] - g_handler_calls.load() の戻り値が 1 であること。
}

// 単発の呼び出しが、異なるユーザーのサーバーと、確かめられないサーバーへ、要求を送らないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcClientTest, CallDoesNotSendToUnverifiedServer)
{
    // Arrange
    stop_server(); // [状態] - サーバーを停止して破棄し、mock を用意した後に起動し直せるようにする。
#if defined(PLATFORM_WINDOWS)
    endpoint_.backend = CPLAT_IPC_BACKEND_NAMED_PIPE; // [状態] - Windows では、名前付きパイプを使う。
#endif                                                /* PLATFORM_WINDOWS */
    const std::vector<PeerAnswer> answers = unverified_answers();
    PeerScript script;
    NiceMock<Mock_cplat> mock_cplat;
    override_peer_account(mock_cplat, script.as_override());
    cplat_ipc_server_options options{};
    options.max_connections =
        static_cast<uint32_t>(answers.size()); // [状態] - 最大接続数を、拒否する回数と同じにする。
    start_server(&options);                    // [状態] - mock を用意した後に、サーバーを起動し直す。
    script.set(answers);                       // [状態] - クライアントのスレッドの取得だけに、answers を順に返す。
    std::vector<int> rcs;
    size_t response_len = 0U;
    char response[8] = {};

    // Act
    for (size_t i = 0U; i < answers.size(); ++i)
    {
        // [手順] - 相手を確かめられない状態で、cplat_ipc_call() を呼び出す。
        rcs.push_back(cplat_ipc_call(&endpoint_, kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                     nullptr, span_ms(2000), nullptr));
    }

    // [手順] - 相手を確かめられる状態で、cplat_ipc_call() を、成功するまで最長 3 秒呼び出す。
    // 拒否した接続を閉じていれば、サーバーが切断を検出した後に、接続の枠が空く。
    int verified_rc = CPLAT_ERR_UNKNOWN;
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while ((verified_rc != CPLAT_OK) && (std::chrono::steady_clock::now() < limit))
    {
        verified_rc = cplat_ipc_call(&endpoint_, kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                     nullptr, span_ms(500), nullptr);
    }

    stop_server(); // [手順] - mock を破棄する前に、サーバーを停止して破棄する。

    // Assert
    for (size_t i = 0U; i < answers.size(); ++i)
    {
        // [確認_異常系] - 確かめられない相手への呼び出しを、answers の結果コードで拒否すること。
        EXPECT_EQ(answers[i].expected_rc, rcs[i]) << "answers[" << i << "]";
    }

    EXPECT_EQ(CPLAT_OK,
              verified_rc); // [確認_正常系] - 拒否した接続を閉じ、確かめられる相手への呼び出しが成功すること。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_異常系] - 処理側へ届く要求が、確かめられた後の 1 つだけであること。
}

// 持続接続を開く関数が、異なるユーザーのサーバーと、確かめられないサーバーへの接続を返さないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcClientTest, ClientOpenRejectsUnverifiedServer)
{
    // Arrange
    stop_server(); // [状態] - サーバーを停止して破棄し、mock を用意した後に起動し直せるようにする。
#if defined(PLATFORM_WINDOWS)
    endpoint_.backend = CPLAT_IPC_BACKEND_NAMED_PIPE; // [状態] - Windows では、名前付きパイプを使う。
#endif                                                /* PLATFORM_WINDOWS */
    const std::vector<PeerAnswer> answers = unverified_answers();
    PeerScript script;
    NiceMock<Mock_cplat> mock_cplat;
    override_peer_account(mock_cplat, script.as_override());
    script.set(answers); // [状態] - クライアントのスレッドの取得だけに、answers を順に返す。
    std::vector<int> rcs;
    std::vector<cplat_ipc_client *> clients;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_ipc_client_open() の中の cplat_free() が、失敗の回数だけ呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_client_open"), _))
        .Times(static_cast<int>(answers.size()));

    // Act
    start_server(); // [手順] - mock を用意した後に、サーバーを起動し直す。

    for (size_t i = 0U; i < answers.size(); ++i)
    {
        cplat_ipc_client *client = nullptr;

        // [手順] - 相手を確かめられない状態で、cplat_ipc_client_open() を呼び出す。
        rcs.push_back(cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));
        clients.push_back(client);
    }

    stop_server(); // [手順] - mock を破棄する前に、サーバーを停止して破棄する。

    // Assert
    for (size_t i = 0U; i < answers.size(); ++i)
    {
        // [確認_異常系] - 確かめられない相手への接続を、answers の結果コードで拒否すること。
        EXPECT_EQ(answers[i].expected_rc, rcs[i]) << "answers[" << i << "]";
        EXPECT_EQ(nullptr, clients[i]); // [確認_異常系] - 持続接続を返さないこと。
    }

    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - 処理側の関数を呼ばないこと。
}

// 接続し直した相手が、異なるユーザーのサーバーか、確かめられないサーバーの場合に、要求を送らず、
// 確かめられた後の呼び出しで接続し直して成功することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcClientTest, ClientCallDoesNotSendAfterReconnectToUnverifiedServer)
{
    // Arrange
    stop_server(); // [状態] - サーバーを停止して破棄し、mock を用意した後に起動し直せるようにする。
#if defined(PLATFORM_WINDOWS)
    endpoint_.backend = CPLAT_IPC_BACKEND_NAMED_PIPE; // [状態] - Windows では、名前付きパイプを使う。
#endif                                                /* PLATFORM_WINDOWS */
    PeerScript script;
    NiceMock<Mock_cplat> mock_cplat;
    override_peer_account(mock_cplat, script.as_override());
    start_server(); // [状態] - mock を用意した後に、サーバーを起動し直す。
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));
    stop_server();  // [状態] - サーバーを停止して破棄し、持続接続の相手を閉じる。
    start_server(); // [状態] - 同じエンドポイントでサーバーを起動し直す。
    const std::vector<PeerAnswer> answers = unverified_answers();
    script.set(answers); // [状態] - クライアントのスレッドの取得だけに、answers を順に返す。
    std::vector<int> rcs;
    size_t response_len = 0U;
    char response[8] = {};

    // Act
    for (size_t i = 0U; i < answers.size(); ++i)
    {
        // [手順] - 接続し直した相手を確かめられない状態で、cplat_ipc_client_call() を呼び出す。
        rcs.push_back(cplat_ipc_client_call(client, kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                            nullptr, span_ms(2000), nullptr));
    }

    // [手順] - 相手を確かめられる状態で、cplat_ipc_client_call() を呼び出す。
    const int verified_rc = cplat_ipc_client_call(client, kMethodEcho, "x", 1U, response, sizeof(response),
                                                  &response_len, nullptr, span_ms(2000), nullptr);
    cplat_ipc_client_close(client); // [手順] - 持続接続を閉じる。
    stop_server();                  // [手順] - mock を破棄する前に、サーバーを停止して破棄する。

    // Assert
    for (size_t i = 0U; i < answers.size(); ++i)
    {
        // [確認_異常系] - 確かめられない相手への呼び出しを、answers の結果コードで拒否すること。
        EXPECT_EQ(answers[i].expected_rc, rcs[i]) << "answers[" << i << "]";
    }

    EXPECT_EQ(CPLAT_OK, verified_rc);     // [確認_正常系] - 確かめられる相手への呼び出しが成功すること。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_異常系] - 処理側へ届く要求が、確かめられた後の 1 つだけであること。
}

// 持続接続の呼び出しが期限切れで終わった場合に、接続を閉じ、その状態のクライアントを閉じられることを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-004; uuid=759c4df6-1c38-4241-a3f1-ea5f2a1ebf21
TEST_F(ipcClientTest, ClientCallClosesConnectionAfterTimeout)
{
    // Arrange
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&endpoint_, span_ms(2000), &client, nullptr));

    // Act
    // [手順] - 応答しないメソッドを指定し、待機時間 300 ミリ秒で cplat_ipc_client_call() を呼び出す。
    const int rc =
        cplat_ipc_client_call(client, kMethodBlock, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(300), nullptr);
    g_release_blocked.store(true);  // [手順] - 処理側の関数の待機を解く。
    cplat_ipc_client_close(client); // [手順] - 接続を閉じた状態のクライアントを閉じる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              rc); // [確認_異常系] - cplat_ipc_client_call() の戻り値が CPLAT_ERR_TIMEOUT であること。
}

// 持続接続を閉じる関数が、nullptr と、操作テーブルと排他を持たないクライアントを受け付けることを確認する。
TEST_F(ipcClientTest, ClientCloseAcceptsNullAndUnopenedClient)
{
    // Arrange
    stop_server(); // [状態] - サーバーを停止して破棄し、クライアントだけが mock を使うようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // [状態] - inject で、ゼロ初期化したクライアントの領域を確保する。
    cplat_ipc_client *unopened = ipc_client_inject_create_unopened();
    ASSERT_NE(nullptr, unopened); // [状態確認] - unopened が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_client_close"), _))
        .Times(1); // [Pre-Assert確認_正常系] - cplat_ipc_client_close() の中の cplat_free() が 1 回呼び出されること。

    // Act
    cplat_ipc_client_close(nullptr);  // [手順] - nullptr を指定して、cplat_ipc_client_close() を呼び出す。
    cplat_ipc_client_close(unopened); // [手順] - ゼロ初期化したクライアントで、cplat_ipc_client_close() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(どちらの指定でも異常終了しないことの確認)
}

/*
 * 次の防御的な分岐は、公開 API 経由では到達できない
 * (how-to-test.md「到達できない条件への対処」手順 3)。
 * - cplat_ipc_call の cplat_ipc_internal_transport_get_ops の失敗の分岐 (rc != CPLAT_OK):
 *   直前の cplat_ipc_internal_endpoint_resolve が、成功した場合に resolved.backend を
 *   その環境で対応するバックエンド (Linux は AF_UNIX、Windows は AF_UNIX か名前付きパイプ) だけに
 *   定めるため、cplat_ipc_internal_transport_get_ops は必ず成功する。
 *   どちらの関数も別の翻訳単位にあり、inject では失敗させられない。
 */
