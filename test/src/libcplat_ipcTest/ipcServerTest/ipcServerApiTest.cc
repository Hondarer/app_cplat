#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/ipc/ipc.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>

#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace
{

constexpr uint32_t kMethodEcho = 0x1001U;

constexpr uint32_t kMethodConstant = 0x1002U;

constexpr uint32_t kMethodOversized = 0x1003U;

constexpr uint32_t kMethodUnregistered = 0x2001U;

std::atomic<uint32_t> g_seq{1U};

cplat_timespan span_ms(int64_t milliseconds)
{
    cplat_timespan value{};
    EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(milliseconds, &value));

    return value;
}

int echo_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data, size_t request_size,
                 void *response_buffer, size_t response_size, size_t *response_size_out, void *user_context)
{
    (void)method_id;
    (void)peer_user;
    (void)user_context;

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

// 要求によらず、1 バイトの "C" を返す。
int constant_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                     size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out,
                     void *user_context)
{
    (void)method_id;
    (void)peer_user;
    (void)request_data;
    (void)request_size;
    (void)response_size;
    (void)user_context;

    static_cast<char *>(response_buffer)[0] = 'C';
    *response_size_out = 1U;

    return CPLAT_OK;
}

// 応答の領域の容量より 1 バイト大きい応答長を返す。
int oversized_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                      size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out,
                      void *user_context)
{
    (void)method_id;
    (void)peer_user;
    (void)request_data;
    (void)request_size;
    (void)response_buffer;
    (void)user_context;

    *response_size_out = response_size + 1U;

    return CPLAT_OK;
}

class ipcServerApiTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        const uint32_t pid = cplat_process_get_pid();
        std::filesystem::path base =
            std::filesystem::temp_directory_path() / ("cplat_ipc_a_" + std::to_string(pid) + "_" + std::to_string(id));
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        base_dir_ = base.string();
        instance_ = "a" + std::to_string(id);
    }

    void TearDown() override
    {
        cplat_ipc_server_dispose(server_);
        server_ = nullptr;
        std::error_code ec;
        std::filesystem::remove_all(base_dir_, ec);
    }

    cplat_ipc_endpoint make_endpoint(const char *target) const
    {
        cplat_ipc_endpoint ep{};
        ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = target;
        ep.custom_dir = base_dir_.c_str();

        return ep;
    }

    std::string base_dir_;
    std::string instance_;
    cplat_ipc_server *server_ = nullptr;
};

} // namespace

// サーバーの格納先とエンドポイントに NULL を渡した場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcServerApiTest, CreateRejectsNullServerOutAndEndpoint)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("args");

    // Act
    const int null_out_rc = cplat_ipc_server_create(&ep, nullptr, nullptr, nullptr);
    const int null_endpoint_rc = cplat_ipc_server_create(nullptr, nullptr, &server_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_out_rc); // [確認_異常系] - 格納先が NULL の場合に引数不正を返すこと。
    // [確認_異常系] - エンドポイントが NULL の場合に引数不正を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_endpoint_rc);
    EXPECT_EQ(nullptr, server_); // [確認_異常系] - サーバーを返さないこと。
}

// 共通サービス空間ではないエンドポイントでサーバーのユーザーを指定した場合に、引数不正を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcServerApiTest, CreateRejectsServerUserOutsideSystemScope)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint("server_user");
    // [状態確認] - サーバーのユーザーに、自身のユーザーを設定できること。
    ASSERT_EQ(CPLAT_OK, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE,
                                                  &ep.server_user, nullptr));

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 引数不正を返すこと。
    EXPECT_EQ(nullptr, server_);               // [確認_異常系] - サーバーを返さないこと。
}

// 接続を許す範囲の指定を、空間スコープとグループの指定との組み合わせで検査することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcServerApiTest, CreateChecksAccessPolicyAgainstScope)
{
    // Arrange
    cplat_account_id group{};
    // [状態確認] - グループの識別子を取得できること。
    ASSERT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_GROUP, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &group, nullptr));
    cplat_account_id user{};
    // [状態確認] - ユーザーの識別子を取得できること。
    ASSERT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &user, nullptr));
    const cplat_account_id none{};
    const struct
    {
        cplat_ipc_scope scope;
        cplat_ipc_access_mode mode;
        cplat_account_id group;
        int expected;
        const char *description;
    } cases[] = {
        {CPLAT_IPC_SCOPE_CUSTOM, CPLAT_IPC_ACCESS_CURRENT_USER, none, CPLAT_OK, "custom current_user"},
        {CPLAT_IPC_SCOPE_CUSTOM, CPLAT_IPC_ACCESS_CURRENT_USER, group, CPLAT_ERR_INVALID_ARGUMENT,
         "custom current_user with group"},
        {CPLAT_IPC_SCOPE_CUSTOM, CPLAT_IPC_ACCESS_GROUP, group, CPLAT_ERR_INVALID_ARGUMENT, "custom group"},
        {CPLAT_IPC_SCOPE_CUSTOM, CPLAT_IPC_ACCESS_AUTHENTICATED_USERS, none, CPLAT_ERR_INVALID_ARGUMENT,
         "custom authenticated_users"},
        {CPLAT_IPC_SCOPE_USER, CPLAT_IPC_ACCESS_GROUP, group, CPLAT_ERR_INVALID_ARGUMENT, "user group"},
        {CPLAT_IPC_SCOPE_USER, CPLAT_IPC_ACCESS_AUTHENTICATED_USERS, none, CPLAT_ERR_INVALID_ARGUMENT,
         "user authenticated_users"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_CURRENT_USER, none, CPLAT_OK, "system current_user"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_CURRENT_USER, group, CPLAT_ERR_INVALID_ARGUMENT,
         "system current_user with group"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_GROUP, group, CPLAT_OK, "system group"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_GROUP, user, CPLAT_ERR_INVALID_ARGUMENT, "system group with user"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_GROUP, none, CPLAT_ERR_INVALID_ARGUMENT,
         "system group without group"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_AUTHENTICATED_USERS, none, CPLAT_OK, "system authenticated_users"},
        {CPLAT_IPC_SCOPE_SYSTEM, CPLAT_IPC_ACCESS_AUTHENTICATED_USERS, group, CPLAT_ERR_INVALID_ARGUMENT,
         "system authenticated_users with group"},
        {CPLAT_IPC_SCOPE_SYSTEM, static_cast<cplat_ipc_access_mode>(3), none, CPLAT_ERR_INVALID_ARGUMENT,
         "system unknown mode"},
    };

    for (const auto &test_case : cases)
    {
        SCOPED_TRACE(test_case.description);
        cplat_ipc_endpoint ep = make_endpoint("policy");
        ep.scope = test_case.scope;
        cplat_ipc_server_options options{};
        options.access_policy.mode = test_case.mode;
        options.access_policy.group = test_case.group;
        cplat_ipc_server *server = nullptr;
        cplat_error detail{};

        // Act
        const int rc = cplat_ipc_server_create(&ep, &options, &server, &detail);
        const bool has_server = (server != nullptr);
        cplat_ipc_server_dispose(server); // [手順] - 生成したサーバーを破棄する。

        // Assert
        EXPECT_EQ(test_case.expected, rc);                     // [確認_正常系] - 組み合わせごとの結果コードになること。
        EXPECT_EQ(test_case.expected == CPLAT_OK, has_server); // [確認_正常系] - 成功した場合だけサーバーを返すこと。

        if (test_case.expected != CPLAT_OK)
        {
            // [確認_異常系] - 詳細エラーに EINVAL を記録すること。
            EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);
            EXPECT_EQ(static_cast<unsigned long>(EINVAL),
                      detail.code); // [確認_異常系] - 詳細の値が EINVAL であること。
        }
    }
}

// 共通サービス空間で、サーバーのユーザーが server_user の指定と異なる場合に、起動が CPLAT_ERR_PERMISSION_DENIED を
// 返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcServerApiTest, StartRejectsUserDifferentFromServerUser)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint("server-user");
    ep.scope = CPLAT_IPC_SCOPE_SYSTEM;
    // [状態確認] - 自身のユーザーを取得できること。
    ASSERT_EQ(CPLAT_OK, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE,
                                                  &ep.server_user, nullptr));
    // [状態] - サーバーのユーザーに、識別子の最後のバイトだけが自身と異なるユーザーを指定する。
    ep.server_user.value[ep.server_user.size - 1U] ^= 1U;
    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));
    cplat_error detail{};

    // Act
    const int rc = cplat_ipc_server_start(server_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc);                 // [確認_異常系] - 権限のエラーを返すこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);         // [確認_異常系] - 詳細エラーに errno を記録すること。
    EXPECT_EQ(static_cast<unsigned long>(EACCES), detail.code); // [確認_異常系] - 詳細の値が EACCES であること。
}

// 受理できない時間の設定項目を指定した場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcServerApiTest, CreateRejectsInvalidTimeoutSettings)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("timeout");
    cplat_timespan negative{};
    negative.tv_sec = -1;
    std::vector<cplat_ipc_server_options> idle_options(5U);
    idle_options[0].idle_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED; // [状態] - 1 つ目は、無効を指定する。
    idle_options[1].idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;    // [状態] - 2 つ目は、時間幅 0 を指定する。
    idle_options[1].idle_timeout.value = cplat_timespan_zero();
    idle_options[2].idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - 3 つ目は、無期限を指定する。
    idle_options[2].idle_timeout.value = cplat_timespan_infinity();
    idle_options[3].idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - 4 つ目は、負の時間幅を指定する。
    idle_options[3].idle_timeout.value = negative;

    // [状態] - 5 つ目は、未知の制御種別を指定する。
    idle_options[4].idle_timeout.control = static_cast<cplat_timespan_control>(3);
    cplat_ipc_server_options io_options{};
    io_options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - io_timeout に時間幅 0 を指定する。
    io_options.io_timeout.value = cplat_timespan_zero();

    // Act
    std::vector<int> idle_rcs;

    for (const cplat_ipc_server_options &options : idle_options)
    {
        idle_rcs.push_back(cplat_ipc_server_create(&ep, &options, &server_, nullptr));
    }

    const int io_rc = cplat_ipc_server_create(&ep, &io_options, &server_, nullptr);

    // Assert
    // [確認_異常系] - idle_timeout の 5 つの指定が、それぞれ引数不正を返すこと。
    EXPECT_EQ((std::vector<int>(5U, CPLAT_ERR_INVALID_ARGUMENT)), idle_rcs);
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, io_rc); // [確認_異常系] - io_timeout の時間幅 0 が引数不正を返すこと。
    EXPECT_EQ(nullptr, server_);                  // [確認_異常系] - サーバーを返さないこと。
}

// 最大ペイロード長を指定した場合に、上限を超える要求の接続を切断し、上限内の要求を処理することを確認する。
// cplat-req: id=CPLAT-IPC-CONS-001; uuid=655b545e-e07c-44e0-836f-e3e08a47cded
TEST_F(ipcServerApiTest, CreateAppliesSpecifiedMaxPayloadSize)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("maxpayload");
    cplat_ipc_server_options options{};
    options.max_payload_size = 8U; // [状態] - 最大ペイロード長を 8 バイトにする。

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server_, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    char response[16] = {};
    size_t response_len = 0U;
    const int over_rc = cplat_ipc_call(&ep, kMethodEcho, "123456789", 9U, response, sizeof(response), &response_len,
                                       nullptr, span_ms(10000), nullptr);
    const int within_rc = cplat_ipc_call(&ep, kMethodEcho, "12345678", 8U, response, sizeof(response), &response_len,
                                         nullptr, span_ms(10000), nullptr);

    // Assert
    EXPECT_NE(CPLAT_OK, over_rc);   // [確認_異常系] - 上限を超える要求が失敗すること。
    EXPECT_EQ(CPLAT_OK, within_rc); // [確認_正常系] - 上限内の要求が成功すること。
    EXPECT_EQ(8U, response_len);    // [確認_正常系] - 上限内の要求の応答長が一致すること。
}

// ハンドラーの登録で、サーバーと処理側の関数の NULL を拒否することを確認する。
TEST_F(ipcServerApiTest, RegisterHandlerRejectsNullServerOrHandler)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("reg");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // Act
    const int null_server_rc = cplat_ipc_server_register_handler(nullptr, kMethodEcho, echo_handler, nullptr);
    const int null_handler_rc = cplat_ipc_server_register_handler(server_, kMethodEcho, nullptr, nullptr);

    // Assert
    // [確認_異常系] - サーバーが NULL の場合に引数不正を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_server_rc);
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_handler_rc); // [確認_異常系] - 関数が NULL の場合に引数不正を返すこと。
}

// 登録済みのメソッド ID を再び登録した場合に、CPLAT_ERR_DUPLICATE_DEFINITION を返すことを確認する。
TEST_F(ipcServerApiTest, RegisterHandlerRejectsDuplicateMethodId)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("dup");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr));

    // Act
    const int rc = cplat_ipc_server_register_handler(server_, kMethodEcho, constant_handler, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, rc); // [確認_異常系] - 重複の定義のエラーを返すこと。
}

// 登録の上限 (CPLAT_IPC_MAX_HANDLERS) を超えて登録した場合に、CPLAT_ERR_LIMIT_EXCEEDED を返すことを確認する。
TEST_F(ipcServerApiTest, RegisterHandlerRejectsBeyondMaxHandlers)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("max");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // Act
    std::vector<int> rcs;

    for (uint32_t i = 0U; i < CPLAT_IPC_MAX_HANDLERS; ++i)
    {
        rcs.push_back(cplat_ipc_server_register_handler(server_, kMethodEcho + i, echo_handler, nullptr));
    }

    const int over_rc =
        cplat_ipc_server_register_handler(server_, kMethodEcho + CPLAT_IPC_MAX_HANDLERS, echo_handler, nullptr);

    // Assert
    // [確認_正常系] - 上限までの登録が、すべて成功すること。
    EXPECT_EQ((std::vector<int>(CPLAT_IPC_MAX_HANDLERS, CPLAT_OK)), rcs);
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, over_rc); // [確認_異常系] - 上限を超える登録が上限超過を返すこと。
}

// 起動中のサーバーへの登録と起動で、CPLAT_ERR_BUSY を返し、NULL のサーバーの起動を拒否することを確認する。
TEST_F(ipcServerApiTest, RegisterAndStartRejectWhileStarted)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("busy");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    const int register_rc = cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr);
    const int start_rc = cplat_ipc_server_start(server_, nullptr);
    const int null_start_rc = cplat_ipc_server_start(nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, register_rc);               // [確認_異常系] - 起動中の登録がビジーを返すこと。
    EXPECT_EQ(CPLAT_ERR_BUSY, start_rc);                  // [確認_異常系] - 起動中の起動がビジーを返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_start_rc); // [確認_異常系] - NULL の起動が引数不正を返すこと。
}

// 停止が不正な引数を拒否し、起動していないサーバーの停止は成功すること、NULL の破棄が何もしないことを確認する。
TEST_F(ipcServerApiTest, StopRejectsInvalidArgumentsAndSucceedsWhenNotStarted)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("stop");
    cplat_timespan negative{};
    negative.tv_sec = -1; // [状態] - 負の時間幅を用意する。

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // Act
    const int null_rc = cplat_ipc_server_stop(nullptr, span_ms(10000), nullptr);
    const int negative_rc = cplat_ipc_server_stop(server_, negative, nullptr);
    const int not_started_rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr);
    cplat_ipc_server_dispose(nullptr); // [手順] - NULL を破棄する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_rc);     // [確認_異常系] - NULL の停止が引数不正を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, negative_rc); // [確認_異常系] - 負の期限の停止が引数不正を返すこと。
    EXPECT_EQ(CPLAT_OK, not_started_rc);                // [確認_正常系] - 起動していないサーバーの停止が成功すること。
}

// 未登録のメソッド ID の要求に、処理側を呼ばずに CPLAT_ERR_NOT_FOUND を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-003; uuid=5d341b2a-5fbd-486e-8230-23bb30cf5da7
TEST_F(ipcServerApiTest, CallOfUnregisteredMethodReturnsNotFound)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("notfound");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    char response[16] = {};
    size_t response_len = 0U;
    const int rc = cplat_ipc_call(&ep, kMethodUnregistered, "x", 1U, response, sizeof(response), &response_len, nullptr,
                                  span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, rc); // [確認_異常系] - 対象不在エラーを返すこと。
}

// 複数のハンドラーを登録した場合に、要求のメソッド ID に対応するハンドラーを呼ぶことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-003; uuid=5d341b2a-5fbd-486e-8230-23bb30cf5da7
TEST_F(ipcServerApiTest, CallSelectsHandlerByMethodId)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("select");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodConstant, constant_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    char response[16] = {};
    size_t response_len = 0U;
    int status = CPLAT_ERR_UNKNOWN;
    const int rc = cplat_ipc_call(&ep, kMethodConstant, "xyz", 3U, response, sizeof(response), &response_len, &status,
                                  span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);     // [確認_正常系] - 要求が成功すること。
    EXPECT_EQ(CPLAT_OK, status); // [確認_正常系] - 処理側の結果が CPLAT_OK であること。
    EXPECT_EQ(1U, response_len); // [確認_正常系] - 2 つ目のハンドラーの応答長であること。
    EXPECT_EQ('C', response[0]); // [確認_正常系] - 2 つ目のハンドラーの応答であること。
}

// ペイロードが 0 バイトの要求を処理し、0 バイトの応答を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-001; uuid=ad88a02c-9fa0-4369-81a5-121f1331661b
TEST_F(ipcServerApiTest, CallWithEmptyPayloadReturnsEmptyResponse)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("empty");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    char response[16] = {};
    size_t response_len = 99U;
    int status = CPLAT_ERR_UNKNOWN;
    const int rc = cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, response, sizeof(response), &response_len, &status,
                                  span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);     // [確認_正常系] - 要求が成功すること。
    EXPECT_EQ(CPLAT_OK, status); // [確認_正常系] - 処理側の結果が CPLAT_OK であること。
    EXPECT_EQ(0U, response_len); // [確認_正常系] - 応答長が 0 であること。
}

// 処理側の関数が応答の領域を超える応答長を返した場合に、CPLAT_ERR_LIMIT_EXCEEDED を返すことを確認する。
TEST_F(ipcServerApiTest, HandlerResponseLargerThanBufferReturnsLimitExceeded)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oversized");

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server_, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server_, kMethodOversized, oversized_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server_, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    char response[16] = {};
    size_t response_len = 0U;
    const int rc = cplat_ipc_call(&ep, kMethodOversized, "x", 1U, response, sizeof(response), &response_len, nullptr,
                                  span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, rc); // [確認_異常系] - IPC 層の判定として上限超過を返すこと。
}

/*
 * 次の条件は、公開 API では到達できない
 * (how-to-test.md「到達できない条件への対処」手順 3)。
 * - cplat_ipc_server_create の cplat_ipc_internal_transport_get_ops() の `rc != CPLAT_OK`:
 *   直前の cplat_ipc_internal_endpoint_resolve() が、その環境で使えるバックエンドだけを解決結果に設定するため、
 *   解決済みのバックエンドで操作テーブルの取得は失敗しない。
 * - cplat_ipc_server_dispose の `server->queue_cv != NULL` と `server->lock != NULL` の偽:
 *   cplat_ipc_server_create は、同期オブジェクトの生成に失敗した場合は自ら解放して戻り、
 *   同期オブジェクトがそろった後だけ cplat_ipc_server_dispose を呼ぶため、生成済みのサーバーでは
 *   2 つとも必ず NULL 以外である。
 */
