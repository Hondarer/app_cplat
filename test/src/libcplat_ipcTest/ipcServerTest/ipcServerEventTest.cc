#include <cplat/account/account.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_protocol.h>
#include <cplat_ipc/ipc_transport.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <mock_cplat.h>
#include <testfw.h>

#include "ipc_server.inject.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace
{

constexpr uint32_t kMethodEcho = 0x1001U;

constexpr uint32_t kMethodBlocking = 0x1002U;

// 偽の接続の数。
constexpr size_t kFakeConnCount = 4U;

// サーバーの I/O スレッドとワーカーの動作を待つ上限 [ms]。
constexpr int64_t kWaitLimitMs = 10000;

std::atomic<uint32_t> g_seq{1U};

// 偽のトランスポートが 1 回の受信で返す内容。rc が CPLAT_OK 以外の場合は、その結果コードを返す。
struct FakeChunk
{
    int rc;
    int pad; // 明示的なアラインメント。
    std::vector<uint8_t> data;
};

// 偽のトランスポートが、接続相手の問い合わせに返す結果。
enum class PeerReply
{
    kSameUser,  // 自身と同じユーザーの識別子を返す。
    kOtherUser, // 識別子の最後のバイトだけが異なるユーザーの識別子を返す。
    kFailure,   // 自身と同じ識別子を書き込んだうえで、CPLAT_ERR_NOT_FOUND を返す。
    kWouldBlock // CPLAT_ERR_WOULD_BLOCK を返す。
};

// 偽のトランスポートの状態。サーバーの I/O スレッド、ワーカー、テストの間で mutex で保護する。
struct FakeTransport
{
    std::mutex mutex;
    std::condition_variable cv;

    // reactor_wait が返すイベント。
    std::deque<cplat_ipc_internal_reactor_event> events;

    // reactor_wakeup が呼ばれたときに、events へ加えるイベント。
    std::vector<cplat_ipc_internal_reactor_event> wakeup_events;

    // 接続ごとの受信の内容。空の場合、conn_recv_some は 0 バイトを返す。
    std::map<cplat_ipc_internal_transport_conn *, std::deque<FakeChunk>> rx;

    // 接続ごとの、接続相手の問い合わせに順に返す結果。空の場合は PeerReply::kSameUser を返す。
    std::map<cplat_ipc_internal_transport_conn *, std::deque<PeerReply>> peers;

    // 接続ごとの、接続相手の問い合わせの回数。
    std::map<cplat_ipc_internal_transport_conn *, int> peer_calls;

    // 接続ごとの、conn_recv_some の呼び出し回数。
    std::map<cplat_ipc_internal_transport_conn *, int> recv_calls;

    // 接続ごとに reactor_add_conn へ渡された user_data (サーバーの接続のスロット)。
    std::map<cplat_ipc_internal_transport_conn *, void *> user_data;

    // 接続ごとに conn_send_all へ渡されたバイト列。
    std::map<cplat_ipc_internal_transport_conn *, std::vector<uint8_t>> sent;

    // conn_close へ渡された接続の順序。
    std::vector<cplat_ipc_internal_transport_conn *> closed;

    // 失敗させる reactor_add_conn の呼び出しの番号 (1 始まり)。
    std::set<int> add_fail_calls;

    int null_handles = 0; // 1 の場合、listener_open と reactor_create が NULL のハンドルを返す。
    int hold = 0;         // 1 の場合、reactor_wait がイベントか reactor_wakeup まで待つ。
    int stuck = 0;        // 1 の場合、reactor_wait が stuck の解除まで戻らない。
    int woken = 0;
    int listener_open_rc = CPLAT_OK;
    int reactor_create_rc = CPLAT_OK;
    int wait_rc_once = CPLAT_OK;
    int send_rc = CPLAT_OK;
    int drain_rc_once = CPLAT_OK;
    int wait_calls = 0;
    int delivered_call = 0;
    int add_calls = 0;
    int remove_calls = 0;
    int wakeup_calls = 0;
    int drain_calls = 0;
    int destroy_calls = 0;
    int end_waits_calls = 0;
    int reactor_create_calls = 0;
    int listener_close_calls = 0;
    int pad = 0; // 明示的アラインメント
};

std::unique_ptr<FakeTransport> g_fake;

// 偽のハンドルの実体。アドレスだけを使う。
int g_fake_listener_token = 0;
int g_fake_reactor_token = 0;
int g_fake_conn_tokens[kFakeConnCount] = {};

// 処理側の関数を止めておく門。
struct HandlerGate
{
    std::mutex mutex;
    std::condition_variable cv;
    int entered = 0;
    int released = 0;
};

std::unique_ptr<HandlerGate> g_gate;

// echo_handler と blocking_echo_handler の呼び出し回数。
std::atomic<int> g_handler_calls{0};

// echo_handler へ渡された、要求を送ったユーザーの記録。
struct PeerRecord
{
    std::mutex mutex;
    std::vector<cplat_account_id> users;
};

PeerRecord g_peer_record;

cplat_ipc_internal_transport_conn *fake_conn(size_t index)
{
    return reinterpret_cast<cplat_ipc_internal_transport_conn *>(&g_fake_conn_tokens[index]);
}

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
    (void)user_context;

    {
        std::lock_guard<std::mutex> lock(g_peer_record.mutex);
        g_peer_record.users.push_back(*peer_user);
    }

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

// 門が開くまで (最長 10 秒) 止まってから、echo_handler へ委ねる。
int blocking_echo_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                          size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out,
                          void *user_context)
{
    {
        std::unique_lock<std::mutex> lock(g_gate->mutex);
        g_gate->entered = 1;
        g_gate->cv.notify_all();
        (void)g_gate->cv.wait_for(lock, std::chrono::seconds(10), [] { return g_gate->released != 0; });
    }

    return echo_handler(method_id, peer_user, request_data, request_size, response_buffer, response_size,
                        response_size_out, user_context);
}

int fake_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                        cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out)
{
    (void)resolved;
    (void)deadline;
    (void)conn_out;
    (void)detail_out;

    return CPLAT_ERR_UNSUPPORTED;
}

int fake_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size, cplat_deadline deadline,
                       cplat_error *detail_out)
{
    (void)deadline;
    (void)detail_out;
    std::lock_guard<std::mutex> lock(g_fake->mutex);

    if (g_fake->send_rc != CPLAT_OK)
    {
        return g_fake->send_rc;
    }

    const uint8_t *bytes = static_cast<const uint8_t *>(buf);
    std::vector<uint8_t> &sent = g_fake->sent[conn];
    sent.insert(sent.end(), bytes, bytes + size);
    g_fake->cv.notify_all();

    return CPLAT_OK;
}

int fake_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size, cplat_deadline deadline,
                       cplat_error *detail_out)
{
    (void)conn;
    (void)buf;
    (void)size;
    (void)deadline;
    (void)detail_out;

    return CPLAT_ERR_UNSUPPORTED;
}

int fake_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity, size_t *received_out,
                        cplat_error *detail_out)
{
    (void)detail_out;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    std::deque<FakeChunk> &queue = g_fake->rx[conn];

    g_fake->recv_calls[conn]++;
    *received_out = 0U;

    if (queue.empty())
    {
        return CPLAT_OK;
    }

    FakeChunk &chunk = queue.front();
    if (chunk.rc != CPLAT_OK)
    {
        const int rc = chunk.rc;
        queue.pop_front();
        return rc;
    }

    const size_t size = (chunk.data.size() < capacity) ? chunk.data.size() : capacity;
    std::memcpy(buf, chunk.data.data(), size);
    chunk.data.erase(chunk.data.begin(), chunk.data.begin() + static_cast<std::ptrdiff_t>(size));

    if (chunk.data.empty())
    {
        queue.pop_front();
    }

    *received_out = size;

    return CPLAT_OK;
}

int fake_conn_peer_alive(cplat_ipc_internal_transport_conn *conn)
{
    (void)conn;

    return 1;
}

int fake_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out, cplat_error *detail_out)
{
    PeerReply reply = PeerReply::kSameUser;

    {
        std::lock_guard<std::mutex> lock(g_fake->mutex);
        std::deque<PeerReply> &queue = g_fake->peers[conn];

        g_fake->peer_calls[conn]++;
        if (!queue.empty())
        {
            reply = queue.front();
            queue.pop_front();
        }
    }

    const int rc =
        cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, id_out, detail_out);
    EXPECT_EQ(CPLAT_OK, rc);

    switch (reply)
    {
    case PeerReply::kOtherUser:
        id_out->value[id_out->size - 1U] = static_cast<uint8_t>(id_out->value[id_out->size - 1U] ^ 1U);
        return CPLAT_OK;
    case PeerReply::kFailure:
        return CPLAT_ERR_NOT_FOUND;
    case PeerReply::kWouldBlock:
        return CPLAT_ERR_WOULD_BLOCK;
    case PeerReply::kSameUser:
    default:
        return rc;
    }
}

void fake_conn_end_waits(cplat_ipc_internal_transport_conn *conn)
{
    (void)conn;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->end_waits_calls++;
}

int fake_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out)
{
    (void)conn;
    (void)detail_out;

    return CPLAT_OK;
}

void fake_conn_close(cplat_ipc_internal_transport_conn *conn)
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->closed.push_back(conn);
    g_fake->cv.notify_all();
}

int fake_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved, const cplat_ipc_access_policy *policy,
                       cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out)
{
    (void)resolved;
    (void)policy;
    (void)detail_out;
    std::lock_guard<std::mutex> lock(g_fake->mutex);

    if (g_fake->listener_open_rc != CPLAT_OK)
    {
        return g_fake->listener_open_rc;
    }

    *listener_out = (g_fake->null_handles != 0)
                        ? nullptr
                        : reinterpret_cast<cplat_ipc_internal_transport_listener *>(&g_fake_listener_token);

    return CPLAT_OK;
}

void fake_listener_close(cplat_ipc_internal_transport_listener *listener)
{
    (void)listener;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->listener_close_calls++;
}

int fake_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                        cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out)
{
    (void)listener;
    (void)max_connections;
    (void)detail_out;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->reactor_create_calls++;

    if (g_fake->reactor_create_rc != CPLAT_OK)
    {
        return g_fake->reactor_create_rc;
    }

    *reactor_out = (g_fake->null_handles != 0)
                       ? nullptr
                       : reinterpret_cast<cplat_ipc_internal_transport_reactor *>(&g_fake_reactor_token);

    return CPLAT_OK;
}

int fake_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor, cplat_ipc_internal_transport_conn *conn,
                          void *user_data, cplat_error *detail_out)
{
    (void)reactor;
    (void)detail_out;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->add_calls++;
    g_fake->cv.notify_all();

    if (g_fake->add_fail_calls.count(g_fake->add_calls) != 0U)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    g_fake->user_data[conn] = user_data;

    return CPLAT_OK;
}

void fake_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor, cplat_ipc_internal_transport_conn *conn)
{
    (void)reactor;
    (void)conn;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->remove_calls++;
}

int fake_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                      cplat_ipc_internal_reactor_event *events_out, size_t max_events, size_t *event_count_out,
                      cplat_error *detail_out)
{
    (void)reactor;
    (void)timeout;
    (void)detail_out;
    std::unique_lock<std::mutex> lock(g_fake->mutex);
    FakeTransport &fake = *g_fake;

    *event_count_out = 0U;
    fake.wait_calls++;
    fake.cv.notify_all();

    if (fake.wait_rc_once != CPLAT_OK)
    {
        const int rc = fake.wait_rc_once;
        fake.wait_rc_once = CPLAT_OK;
        return rc;
    }

    if (fake.stuck != 0)
    {
        fake.cv.wait(lock, [&fake] { return fake.stuck == 0; });
    }
    else if (fake.hold != 0)
    {
        fake.cv.wait(lock, [&fake] { return (fake.woken != 0) || !fake.events.empty(); });
    }
    else
    {
        /* サーバーは 100 ミリ秒ごとに reactor_wait を呼ぶ。待つ時間は同じにする。 */
        (void)fake.cv.wait_for(lock, std::chrono::milliseconds(100),
                               [&fake] { return (fake.woken != 0) || !fake.events.empty(); });
    }

    fake.woken = 0;

    while ((*event_count_out < max_events) && !fake.events.empty())
    {
        events_out[*event_count_out] = fake.events.front();
        fake.events.pop_front();
        (*event_count_out)++;
    }

    if (*event_count_out > 0U)
    {
        fake.delivered_call = fake.wait_calls;
    }

    return CPLAT_OK;
}

void fake_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor)
{
    (void)reactor;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->wakeup_calls++;
    g_fake->woken = 1;
    g_fake->events.insert(g_fake->events.end(), g_fake->wakeup_events.begin(), g_fake->wakeup_events.end());
    g_fake->wakeup_events.clear();
    g_fake->cv.notify_all();
}

int fake_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline, cplat_error *detail_out)
{
    (void)reactor;
    (void)deadline;
    (void)detail_out;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->drain_calls++;

    if (g_fake->drain_rc_once != CPLAT_OK)
    {
        const int rc = g_fake->drain_rc_once;
        g_fake->drain_rc_once = CPLAT_OK;
        return rc;
    }

    return CPLAT_OK;
}

void fake_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor)
{
    (void)reactor;
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->destroy_calls++;
}

// 偽のトランスポートの操作テーブルを返す。
const cplat_ipc_internal_transport_ops *fake_ops()
{
    static const cplat_ipc_internal_transport_ops ops = []
    {
        cplat_ipc_internal_transport_ops value{};
        value.client_connect = fake_client_connect;
        value.conn_send_all = fake_conn_send_all;
        value.conn_recv_all = fake_conn_recv_all;
        value.conn_recv_some = fake_conn_recv_some;
        value.conn_peer_alive = fake_conn_peer_alive;
        value.conn_get_peer_user = fake_conn_get_peer_user;
        value.conn_shutdown_send = fake_conn_shutdown_send;
        value.conn_end_waits = fake_conn_end_waits;
        value.conn_close = fake_conn_close;
        value.listener_open = fake_listener_open;
        value.listener_close = fake_listener_close;
        value.reactor_create = fake_reactor_create;
        value.reactor_add_conn = fake_reactor_add_conn;
        value.reactor_remove_conn = fake_reactor_remove_conn;
        value.reactor_wait = fake_reactor_wait;
        value.reactor_wakeup = fake_reactor_wakeup;
        value.reactor_drain = fake_reactor_drain;
        value.reactor_destroy = fake_reactor_destroy;

        return value;
    }();

    return &ops;
}

// 要求のフレーム (ヘッダーとペイロード) のバイト列を作る。
std::vector<uint8_t> make_frame(uint32_t magic, uint16_t flags, uint32_t method_id, const std::string &payload)
{
    cplat_ipc_internal_frame_header header{};
    header.magic = magic;
    header.version = CPLAT_IPC_INTERNAL_FRAME_VERSION;
    header.flags = flags;
    header.request_id = 9U;
    header.method_id = method_id;
    header.payload_size = static_cast<uint32_t>(payload.size());

    std::vector<uint8_t> frame(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE);
    cplat_ipc_internal_frame_encode_header(&header, frame.data());
    frame.insert(frame.end(), payload.begin(), payload.end());

    return frame;
}

// 版だけが異なる要求 (版 1) のフレームのバイト列を作る。
std::vector<uint8_t> make_old_version_request()
{
    std::vector<uint8_t> frame(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE);
    cplat_ipc_internal_frame_header header{};
    header.magic = CPLAT_IPC_INTERNAL_FRAME_MAGIC;
    header.version = 1U;
    header.flags = CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST;
    cplat_ipc_internal_frame_encode_header(&header, frame.data());

    return frame;
}

std::vector<uint8_t> make_request(uint32_t method_id, const std::string &payload)
{
    return make_frame(CPLAT_IPC_INTERNAL_FRAME_MAGIC, CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST, method_id, payload);
}

cplat_ipc_internal_reactor_event make_event(cplat_ipc_internal_reactor_event_kind kind, void *user_data,
                                            cplat_ipc_internal_transport_conn *conn)
{
    cplat_ipc_internal_reactor_event event{};
    event.kind = kind;
    event.user_data = user_data;
    event.accepted_conn = conn;

    return event;
}

// 経過時間 [ms] を返す。
int64_t elapsed_ms_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

// 偽のトランスポートの状態が条件を満たすまで、kWaitLimitMs [ms] を上限に 2 [ms] ごとに確かめる。満たした場合は true を返す。
template <typename Predicate> bool wait_fake(Predicate predicate)
{
    const auto start = std::chrono::steady_clock::now();

    for (;;)
    {
        {
            std::lock_guard<std::mutex> lock(g_fake->mutex);

            if (predicate(*g_fake))
            {
                return true;
            }
        }

        if (elapsed_ms_since(start) >= kWaitLimitMs)
        {
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

// イベントを reactor_wait へ渡す。
void push_events(const std::vector<cplat_ipc_internal_reactor_event> &events)
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->events.insert(g_fake->events.end(), events.begin(), events.end());
    g_fake->cv.notify_all();
}

// 渡したイベントを I/O スレッドが処理し終え、次の reactor_wait に入るまで待つ。処理し終えた場合は true を返す。
bool wait_events_processed()
{
    return wait_fake([](FakeTransport &fake)
                     { return fake.events.empty() && (fake.wait_calls > fake.delivered_call); });
}

// 接続を受け付けさせ、サーバーの接続のスロットを返す。受け付けられなかった場合は nullptr を返す。
void *accept_conn(size_t index)
{
    void *slot = nullptr;

    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT, nullptr, fake_conn(index))});

    if (!wait_events_processed())
    {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(g_fake->mutex);
    const auto it = g_fake->user_data.find(fake_conn(index));
    if (it != g_fake->user_data.end())
    {
        slot = it->second;
    }

    return slot;
}

// 接続の受信の内容を加える。
void add_rx(size_t index, const FakeChunk &chunk)
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->rx[fake_conn(index)].push_back(chunk);
}

// 接続の、接続相手の問い合わせに順に返す結果を決める。
void set_peer(size_t index, const std::deque<PeerReply> &replies)
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);
    g_fake->peers[fake_conn(index)] = replies;
}

// 接続の、接続相手の問い合わせの回数を返す。
int peer_calls(size_t index)
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);

    return g_fake->peer_calls[fake_conn(index)];
}

// 接続の、conn_recv_some の呼び出し回数を返す。
int recv_calls(size_t index)
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);

    return g_fake->recv_calls[fake_conn(index)];
}

// 処理側の関数が門に入るまで待つ。入った場合は true を返す。
bool wait_handler_entered()
{
    std::unique_lock<std::mutex> lock(g_gate->mutex);

    return g_gate->cv.wait_for(lock, std::chrono::milliseconds(kWaitLimitMs), [] { return g_gate->entered != 0; });
}

// 門を開き、止めていた処理側の関数を進める。
void release_handler()
{
    std::lock_guard<std::mutex> lock(g_gate->mutex);
    g_gate->released = 1;
    g_gate->cv.notify_all();
}

// 偽のトランスポートの値を、ロックを取って読む。
template <typename Reader> auto read_fake(Reader reader) -> decltype(reader(*g_fake))
{
    std::lock_guard<std::mutex> lock(g_fake->mutex);

    return reader(*g_fake);
}

size_t closed_count()
{
    return read_fake([](FakeTransport &fake) { return fake.closed.size(); });
}

int add_calls()
{
    return read_fake([](FakeTransport &fake) { return fake.add_calls; });
}

size_t sent_size(size_t index)
{
    return read_fake([index](FakeTransport &fake) { return fake.sent[fake_conn(index)].size(); });
}

// 自身のユーザーの識別子を返す。
cplat_account_id self_user()
{
    cplat_account_id id{};
    EXPECT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id, nullptr));

    return id;
}

// PeerReply::kOtherUser で返すユーザーの識別子を返す。
cplat_account_id other_user()
{
    cplat_account_id id = self_user();
    id.value[id.size - 1U] = static_cast<uint8_t>(id.value[id.size - 1U] ^ 1U);

    return id;
}

// 接続に要求を受信させ、応答の後に監視対象へ戻るまで待つ。戻った場合は true を返す。
bool exchange_request(size_t index, void *slot)
{
    const int calls = add_calls();

    add_rx(index, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")});
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});

    return wait_fake([calls](FakeTransport &fake) { return fake.add_calls > calls; });
}

// 接続を切断させ、サーバーが処理し終えるまで待つ。処理し終えた場合は true を返す。
bool disconnect(void *slot)
{
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED, slot, nullptr)});

    return wait_events_processed();
}

class ipcServerEventTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        instance_ = "e" + std::to_string(cplat_process_get_pid()) + "_" + std::to_string(id);
        g_fake = std::make_unique<FakeTransport>();
        g_gate = std::make_unique<HandlerGate>();
        g_handler_calls.store(0);

        std::lock_guard<std::mutex> lock(g_peer_record.mutex);
        g_peer_record.users.clear();
    }

    void TearDown() override
    {
        release_handler();

        {
            std::lock_guard<std::mutex> lock(g_fake->mutex);
            g_fake->stuck = 0;
            g_fake->hold = 0;
            g_fake->cv.notify_all();
        }

        cplat_ipc_server_dispose(server_);
        server_ = nullptr;
    }

    // サーバーを生成して処理側の関数を登録し、偽のトランスポートへ差し替える。最初の失敗の結果コードを返す。
    int create_fake_server(const cplat_ipc_server_options *options)
    {
        cplat_ipc_endpoint ep{};
        ep.scope = scope_;
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = "fake";

        int rc = CPLAT_OK;
        if (scope_ == CPLAT_IPC_SCOPE_SYSTEM)
        {
            /* テストを実行するユーザーでも起動できるよう、サーバーのユーザーに自身を指定する。 */
            ep.server_user = self_user();
        }

        rc = cplat_ipc_server_create(&ep, options, &server_, nullptr);
        if (rc == CPLAT_OK)
        {
            rc = cplat_ipc_server_register_handler(server_, kMethodEcho, echo_handler, nullptr);
        }

        if (rc == CPLAT_OK)
        {
            rc = cplat_ipc_server_register_handler(server_, kMethodBlocking, blocking_echo_handler, nullptr);
        }

        if (rc == CPLAT_OK)
        {
            (void)ipc_server_inject_swap_ops(server_, fake_ops());
        }

        return rc;
    }

    // create_fake_server の後に、サーバーを起動する。最初の失敗の結果コードを返す。
    int start_fake_server(const cplat_ipc_server_options *options)
    {
        int rc = create_fake_server(options);
        if (rc == CPLAT_OK)
        {
            rc = cplat_ipc_server_start(server_, nullptr);
        }

        return rc;
    }

    std::string instance_;
    cplat_ipc_server *server_ = nullptr;
    cplat_ipc_scope scope_ = CPLAT_IPC_SCOPE_USER;
    int pad_ = 0; // 明示的なアラインメント。
};

} // namespace

// リスナーを開けない場合に、その結果コードを返し、リアクターを作らないことを確認する。
TEST_F(ipcServerEventTest, StartReturnsListenerOpenFailure)
{
    // Arrange
    g_fake->listener_open_rc = CPLAT_ERR_PERMISSION_DENIED; // [状態] - listener_open が失敗するようにする。

    // [状態] - サーバーを生成し、偽のトランスポートへ差し替える。
    // [状態確認] - create_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, create_fake_server(nullptr));

    // Act
    const int rc = cplat_ipc_server_start(server_, nullptr);
    g_fake->listener_open_rc = CPLAT_OK; // [手順] - listener_open が成功するように戻す。
    const int retry_rc = cplat_ipc_server_start(server_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - listener_open の結果コードを返すこと。

    // [確認_異常系] - リアクターの作成が、再度の起動の 1 回だけであること。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.reactor_create_calls; }));
    EXPECT_EQ(CPLAT_OK, retry_rc); // [確認_正常系] - 失敗の後に、再び起動できること。
}

// リアクターを作れない場合に、その結果コードを返し、開いたリスナーを閉じることを確認する。
TEST_F(ipcServerEventTest, StartReturnsReactorCreateFailureAndClosesListener)
{
    // Arrange
    g_fake->reactor_create_rc = CPLAT_ERR_LIMIT_EXCEEDED; // [状態] - reactor_create が失敗するようにする。

    // [状態] - サーバーを生成し、偽のトランスポートへ差し替える。
    // [状態確認] - create_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, create_fake_server(nullptr));

    // Act
    const int rc = cplat_ipc_server_start(server_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, rc); // [確認_異常系] - reactor_create の結果コードを返すこと。

    // [確認_異常系] - 開いたリスナーを 1 回閉じること。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.listener_close_calls; }));
}

// リアクターの待機が失敗しても、I/O スレッドが待機を続け、次のイベントを処理することを確認する。
TEST_F(ipcServerEventTest, IoLoopContinuesAfterReactorWaitFailure)
{
    // Arrange
    g_fake->wait_rc_once = CPLAT_ERR_UNKNOWN; // [状態] - 1 回目の reactor_wait が失敗するようにする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    // Act
    void *slot = accept_conn(0U); // [手順] - 待機の失敗の後に、接続を受け付けさせる。

    // Assert
    EXPECT_NE(nullptr, slot); // [確認_異常系] - 待機の失敗の後も、接続を受け付けること。

    // [確認_異常系] - 失敗の後に、reactor_wait を呼び直すこと。
    EXPECT_LE(2, read_fake([](FakeTransport &fake) { return fake.wait_calls; }));
}

// 接続のないイベント、未知の種別、スロットのないイベントを、何もせずに読み飛ばすことを確認する。
TEST_F(ipcServerEventTest, IoLoopIgnoresEventsWithoutConnectionOrSlot)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    // Act
    // [手順] - 接続のない受け付け、未知の種別、スロットのない読み取り可能と切断のイベントを渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT, nullptr, nullptr),
                 make_event(static_cast<cplat_ipc_internal_reactor_event_kind>(0), nullptr, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, nullptr, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED, nullptr, nullptr)});
    const bool processed = wait_events_processed();
    const int add_calls_after_invalid = add_calls();
    const size_t closed_after_invalid = closed_count();
    void *slot = accept_conn(0U); // [手順] - その後に、接続を受け付けさせる。

    // Assert
    EXPECT_TRUE(processed);                // [確認_異常系] - I/O スレッドがイベントを処理し終えること。
    EXPECT_EQ(0, add_calls_after_invalid); // [確認_異常系] - 監視対象への登録をしないこと。
    EXPECT_EQ(0U, closed_after_invalid);   // [確認_異常系] - 接続を閉じないこと。
    EXPECT_NE(nullptr, slot);              // [確認_正常系] - その後の接続を受け付けること。
}

// 監視対象への登録に失敗した接続を閉じ、スロットを空きに戻すことを確認する。
TEST_F(ipcServerEventTest, AcceptClosesConnectionWhenReactorAddFails)
{
    // Arrange
    cplat_ipc_server_options options{};
    options.max_connections = 1U;     // [状態] - 最大接続数を 1 にする。
    g_fake->add_fail_calls.insert(1); // [状態] - 1 回目の reactor_add_conn が失敗するようにする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    // Act
    void *first_slot = accept_conn(0U);  // [手順] - 1 つ目の接続を受け付けさせる。
    void *second_slot = accept_conn(1U); // [手順] - 2 つ目の接続を受け付けさせる。

    // Assert
    EXPECT_EQ(nullptr, first_slot); // [確認_異常系] - 登録に失敗した接続のスロットが記録されないこと。

    // [確認_異常系] - 登録に失敗した接続を閉じること。
    EXPECT_EQ(std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(0U)},
              read_fake([](FakeTransport &fake) { return fake.closed; }));
    EXPECT_NE(nullptr, second_slot); // [確認_異常系] - スロットが空きに戻り、次の接続を受け付けること。
}

// 切断のイベントで待機中の接続を閉じ、閉じた後のスロットのイベントを読み飛ばすことを確認する。
TEST_F(ipcServerEventTest, ClosedEventReleasesIdleSlotAndIgnoresReleasedSlot)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    // Act
    push_events(
        {make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED, slot, nullptr)}); // [手順] - 切断のイベントを渡す。
    const bool closed_processed = wait_events_processed();
    const size_t closed_after_event = closed_count();

    // [手順] - 閉じた後のスロットへ、切断と読み取り可能のイベントを渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED, slot, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});
    const bool stale_processed = wait_events_processed();

    // Assert
    EXPECT_TRUE(closed_processed);     // [確認_異常系] - I/O スレッドが切断のイベントを処理し終えること。
    EXPECT_EQ(1U, closed_after_event); // [確認_異常系] - 待機中の接続を閉じること。
    EXPECT_TRUE(stale_processed);      // [確認_異常系] - I/O スレッドが閉じた後のイベントを処理し終えること。
    EXPECT_EQ(1U, closed_count());     // [確認_異常系] - 閉じた後のスロットのイベントでは、接続を閉じ直さないこと。
    EXPECT_EQ(1, add_calls());         // [確認_異常系] - 閉じた後のスロットを、監視対象へ登録し直さないこと。
}

// 受け付けの時点で、異なるユーザーか確かめられない相手の接続を、接続の枠を使わず、何も送らずに閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcServerEventTest, AcceptClosesConnectionOfUnverifiedPeer)
{
    // Arrange
    cplat_ipc_server_options options{};
    options.max_connections = 1U; // [状態] - 最大接続数を 1 にする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    set_peer(0U, {PeerReply::kOtherUser}); // [状態] - 1 つ目の接続の相手を、異なるユーザーにする。
    set_peer(1U, {PeerReply::kFailure});   // [状態] - 2 つ目の接続の相手を、取得できないようにする。

    // Act
    const void *other_slot = accept_conn(0U);   // [手順] - 1 つ目の接続を受け付けさせる。
    const void *failure_slot = accept_conn(1U); // [手順] - 2 つ目の接続を受け付けさせる。
    const std::vector<cplat_ipc_internal_transport_conn *> closed =
        read_fake([](FakeTransport &fake) { return fake.closed; });
    const void *same_slot = accept_conn(2U); // [手順] - 同じユーザーの、3 つ目の接続を受け付けさせる。

    // Assert
    EXPECT_EQ(nullptr, other_slot);   // [確認_異常系] - 異なるユーザーの接続を、監視対象へ登録しないこと。
    EXPECT_EQ(nullptr, failure_slot); // [確認_異常系] - 相手を取得できない接続を、監視対象へ登録しないこと。

    // [確認_異常系] - 2 つの接続を、受け付けた順に閉じること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(0U), fake_conn(1U)}), closed);
    EXPECT_EQ(0U, sent_size(0U));  // [確認_異常系] - 異なるユーザーへ、何も送らないこと。
    EXPECT_EQ(0U, sent_size(1U));  // [確認_異常系] - 取得できない相手へ、何も送らないこと。
    EXPECT_NE(nullptr, same_slot); // [確認_正常系] - 拒否した接続が枠を使わず、次の接続を受け付けること。
}

// データを受け取るまで相手を識別できない接続を、受信したデータを解釈する前に確かめ、
// 確かめられない相手には、版の不一致の応答も返さずに閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcServerEventTest, ReadableClosesUnverifiedPeerBeforeReadingRequest)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    // [状態] - どの接続も、受け付けの時点では相手を識別できないようにする。
    set_peer(0U, {PeerReply::kWouldBlock, PeerReply::kOtherUser});  // [状態] - 1 つ目は、後で異なるユーザーと分かる。
    set_peer(1U, {PeerReply::kWouldBlock, PeerReply::kFailure});    // [状態] - 2 つ目は、後で取得に失敗する。
    set_peer(2U, {PeerReply::kWouldBlock, PeerReply::kWouldBlock}); // [状態] - 3 つ目は、後でも識別できない。
    void *other_slot = accept_conn(0U);
    void *failure_slot = accept_conn(1U);
    void *block_slot = accept_conn(2U);
    ASSERT_NE(nullptr, other_slot);                        // [状態確認] - 1 つ目の接続のスロットが記録されること。
    ASSERT_NE(nullptr, failure_slot);                      // [状態確認] - 2 つ目の接続のスロットが記録されること。
    ASSERT_NE(nullptr, block_slot);                        // [状態確認] - 3 つ目の接続のスロットが記録されること。
    ASSERT_EQ(0U, closed_count());                         // [状態確認] - 受け付けの時点では閉じないこと。
    add_rx(0U, {CPLAT_OK, 0, make_old_version_request()}); // [状態] - 1 つ目に、版 1 の要求を受信させる。
    add_rx(1U, {CPLAT_OK, 0, make_old_version_request()}); // [状態] - 2 つ目に、版 1 の要求を受信させる。
    add_rx(2U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")}); // [状態] - 3 つ目に、正しい要求を受信させる。

    // Act
    // [手順] - 3 つの接続の、読み取り可能のイベントを渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, other_slot, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, failure_slot, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, block_slot, nullptr)});
    const bool processed = wait_events_processed();

    // Assert
    EXPECT_TRUE(processed); // [確認_異常系] - I/O スレッドがイベントを処理し終えること。

    // [確認_異常系] - 3 つの接続を、イベントの順に閉じること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(0U), fake_conn(1U), fake_conn(2U)}),
              read_fake([](FakeTransport &fake) { return fake.closed; }));

    for (size_t index = 0U; index < 3U; ++index)
    {
        EXPECT_EQ(0U, sent_size(index)); // [確認_異常系] - 版の不一致の応答を含めて、何も送らないこと。
        EXPECT_EQ(0, recv_calls(index)); // [確認_異常系] - 要求を読み取らないこと。
        EXPECT_EQ(2, peer_calls(index)); // [確認_異常系] - 受け付けと受信の時点で、相手を 1 回ずつ問い合わせること。
    }

    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - 処理側の関数を呼ばないこと。
}

// 受信の時点で同じユーザーと確かめた接続の要求を処理し、以後の要求では確かめ直さないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcServerEventTest, ReadableVerifiesPeerOnceThenHandlesRequests)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    // [状態] - 受け付けの時点では相手を識別できず、受信の時点で同じユーザーと分かるようにする。
    set_peer(0U, {PeerReply::kWouldBlock, PeerReply::kSameUser});
    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    // Act
    add_rx(0U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")});
    push_events(
        {make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)}); // [手順] - 1 回目の要求を渡す。
    const bool first_readded = wait_fake([](FakeTransport &fake) { return fake.add_calls >= 2; });
    add_rx(0U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")});
    push_events(
        {make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)}); // [手順] - 2 回目の要求を渡す。
    const bool second_readded = wait_fake([](FakeTransport &fake) { return fake.add_calls >= 3; });

    // Assert
    EXPECT_TRUE(first_readded);           // [確認_正常系] - 1 回目の応答の後に、接続を監視対象へ戻すこと。
    EXPECT_TRUE(second_readded);          // [確認_正常系] - 2 回目の応答の後に、接続を監視対象へ戻すこと。
    EXPECT_EQ(2, g_handler_calls.load()); // [確認_正常系] - 処理側の関数を、要求ごとに 1 回呼ぶこと。

    // [確認_正常系] - 2 つの応答を送ること。
    EXPECT_EQ(2U * (CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 3U), sent_size(0U));
    EXPECT_EQ(2, peer_calls(0U)); // [確認_正常系] - 受け付けと最初の受信の時点の 2 回だけ、相手を問い合わせること。
}

// 確かめ終えた接続が使っていたスロットを、次の接続が使う場合に、次の接続の相手を確かめ直すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcServerEventTest, ReusedSlotDoesNotInheritVerifiedPeer)
{
    // Arrange
    cplat_ipc_server_options options{};
    options.max_connections = 1U; // [状態] - 最大接続数を 1 にする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    void *first_slot = accept_conn(0U); // [状態] - 同じユーザーの、1 つ目の接続を受け付けさせる。
    ASSERT_NE(nullptr, first_slot);     // [状態確認] - 1 つ目の接続のスロットが記録されること。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED, first_slot, nullptr)});
    ASSERT_TRUE(wait_events_processed()); // [状態確認] - 1 つ目の接続の切断のイベントを処理し終えること。

    // [状態] - 2 つ目の接続の相手を、受信の時点で異なるユーザーと分かるようにする。
    set_peer(1U, {PeerReply::kWouldBlock, PeerReply::kOtherUser});
    void *second_slot = accept_conn(1U); // [状態] - 2 つ目の接続を受け付けさせる。
    ASSERT_EQ(first_slot, second_slot);  // [状態確認] - 2 つ目の接続が、1 つ目と同じスロットを使うこと。

    // Act
    add_rx(1U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")});
    // [手順] - 2 つ目の接続の要求を渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, second_slot, nullptr)});
    const bool processed = wait_events_processed();

    // Assert
    EXPECT_TRUE(processed);               // [確認_異常系] - I/O スレッドがイベントを処理し終えること。
    EXPECT_EQ(2U, closed_count());        // [確認_異常系] - 2 つ目の接続を閉じること。
    EXPECT_EQ(0U, sent_size(1U));         // [確認_異常系] - 2 つ目の接続へ、何も送らないこと。
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - 処理側の関数を呼ばないこと。
}

// 何も送らず相手を確かめられない接続を、待機の期限の経過と、停止で、何も送らずに閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcServerEventTest, SilentUnverifiedConnectionIsClosedByIdleTimeoutAndStop)
{
    // Arrange
    cplat_ipc_server_options options{};
    options.max_connections = 1U;                                // [状態] - 最大接続数を 1 にする。
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - idle_timeout を「値」にする。
    options.idle_timeout.value = span_ms(300);                   // [状態] - idle_timeout を 300 ミリ秒にする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    set_peer(0U, {PeerReply::kWouldBlock}); // [状態] - 1 つ目の接続の相手を、識別できないようにする。
    set_peer(1U, {PeerReply::kWouldBlock}); // [状態] - 2 つ目の接続の相手を、識別できないようにする。

    // Act
    const void *first_slot = accept_conn(0U); // [手順] - 1 つ目の接続を受け付けさせ、何も送らせない。
    const bool first_closed = wait_fake([](FakeTransport &fake) { return fake.closed.size() == 1U; });
    const void *second_slot = accept_conn(1U); // [手順] - 2 つ目の接続を受け付けさせ、何も送らせない。
    const int stop_rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr); // [手順] - サーバーを停止する。

    // Assert
    EXPECT_NE(nullptr, first_slot);  // [確認_異常系] - 1 つ目の接続を受け付けること。
    EXPECT_TRUE(first_closed);       // [確認_異常系] - 待機の期限の経過で、1 つ目の接続を閉じること。
    EXPECT_NE(nullptr, second_slot); // [確認_異常系] - 閉じた接続の枠で、2 つ目の接続を受け付けること。
    EXPECT_EQ(CPLAT_OK, stop_rc);    // [確認_正常系] - 停止が成功すること。
    EXPECT_EQ(2U, closed_count());   // [確認_正常系] - 停止で、2 つ目の接続を閉じること。
    EXPECT_EQ(0U, sent_size(0U));    // [確認_異常系] - 1 つ目の接続へ、何も送らないこと。
    EXPECT_EQ(0U, sent_size(1U));    // [確認_異常系] - 2 つ目の接続へ、何も送らないこと。
}

// 処理側の関数が、受け付けの時点と受信の時点のどちらで確かめた相手も、要求を送ったユーザーとして受け取り、
// 接続のスロットを使い回しても前の相手を受け取らないことを、2 つの空間スコープで確認する。
// cplat-req: id=CPLAT-IPC-FUNC-013; uuid=5b0b03c6-b0c5-480b-81cf-2847ce232849
TEST_F(ipcServerEventTest, HandlerReceivesVerifiedPeerUserOfEachConnection)
{
    // Arrange
    scope_ = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - 空間スコープを、共通サービス空間にする。
    cplat_ipc_server_options options{};
    options.max_connections = 1U; // [状態] - 最大接続数を 1 にし、すべての接続に同じスロットを使わせる。
    options.access_policy.mode = CPLAT_IPC_ACCESS_AUTHENTICATED_USERS;

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    set_peer(0U, {PeerReply::kSameUser});  // [状態] - 1 つ目の接続の相手を、自身にする。
    set_peer(1U, {PeerReply::kOtherUser}); // [状態] - 2 つ目の接続の相手を、異なるユーザーにする。
    set_peer(2U, {PeerReply::kWouldBlock, PeerReply::kSameUser}); // [状態] - 3 つ目は、受信の時点で自身と分かる。

    // Act
    void *first_slot = accept_conn(0U);
    const bool first_done = exchange_request(0U, first_slot) && disconnect(first_slot);
    void *second_slot = accept_conn(1U);
    const bool second_done = exchange_request(1U, second_slot) && disconnect(second_slot);
    void *third_slot = accept_conn(2U);
    const bool third_done = exchange_request(2U, third_slot);

    // Assert
    ASSERT_TRUE(first_done);            // [確認_正常系] - 1 つ目の接続の要求を処理すること。
    ASSERT_TRUE(second_done);           // [確認_正常系] - 2 つ目の接続の要求を処理すること。
    ASSERT_TRUE(third_done);            // [確認_正常系] - 3 つ目の接続の要求を処理すること。
    EXPECT_EQ(first_slot, second_slot); // [確認_正常系] - 2 つ目の接続が、同じスロットを使うこと。
    EXPECT_EQ(first_slot, third_slot);  // [確認_正常系] - 3 つ目の接続が、同じスロットを使うこと。

    const cplat_account_id self = self_user();
    const cplat_account_id other = other_user();
    std::lock_guard<std::mutex> lock(g_peer_record.mutex);
    ASSERT_EQ(3U, g_peer_record.users.size()); // [確認_正常系] - 処理側の関数を、3 回呼ぶこと。
    // [確認_正常系] - 1 回目に、受け付けの時点で確かめた自身を渡すこと。
    EXPECT_NE(0, cplat_account_id_equals(&self, &g_peer_record.users[0]));
    // [確認_正常系] - 2 回目に、前の相手ではなく、2 つ目の接続の相手を渡すこと。
    EXPECT_NE(0, cplat_account_id_equals(&other, &g_peer_record.users[1]));
    // [確認_正常系] - 3 回目に、受信の時点で確かめた自身を渡すこと。
    EXPECT_NE(0, cplat_account_id_equals(&self, &g_peer_record.users[2]));
}

// 同一ユーザー空間でも、処理側の関数へ、要求を送ったユーザーを渡すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-013; uuid=5b0b03c6-b0c5-480b-81cf-2847ce232849
TEST_F(ipcServerEventTest, HandlerReceivesPeerUserInUserScope)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。

    // Act
    const bool done = exchange_request(0U, slot);

    // Assert
    ASSERT_TRUE(done); // [確認_正常系] - 要求を処理すること。
    const cplat_account_id self = self_user();
    std::lock_guard<std::mutex> lock(g_peer_record.mutex);
    ASSERT_EQ(1U, g_peer_record.users.size()); // [確認_正常系] - 処理側の関数を、1 回呼ぶこと。
    // [確認_正常系] - 自身を、要求を送ったユーザーとして渡すこと。
    EXPECT_NE(0, cplat_account_id_equals(&self, &g_peer_record.users[0]));
}

// 共通サービス空間で、ユーザーごとの上限を超えた接続だけを何も送らずに閉じ、切断した後は再び受け付けることを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-005; uuid=4f3ea710-0be9-4e3e-987c-500614ba5983
TEST_F(ipcServerEventTest, UserLimitClosesOnlyExcessConnectionOfSameUser)
{
    // Arrange
    scope_ = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - 空間スコープを、共通サービス空間にする。
    cplat_ipc_server_options options{};
    options.max_connections = 8U;
    options.max_connections_per_user = 1U; // [状態] - ユーザーごとの最大接続数を 1 にする。
    options.access_policy.mode = CPLAT_IPC_ACCESS_AUTHENTICATED_USERS;

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    set_peer(2U, {PeerReply::kOtherUser}); // [状態] - 3 つ目の接続の相手だけを、異なるユーザーにする。

    // Act
    void *first_slot = accept_conn(0U);        // [手順] - 上限ちょうどの接続を受け付けさせる。
    const void *excess_slot = accept_conn(1U); // [手順] - 同じユーザーの、上限を超える接続を受け付けさせる。
    const std::vector<cplat_ipc_internal_transport_conn *> closed =
        read_fake([](FakeTransport &fake) { return fake.closed; });
    const void *other_slot = accept_conn(2U); // [手順] - 異なるユーザーの接続を受け付けさせる。
    const bool disconnected = disconnect(first_slot);
    const void *next_slot = accept_conn(3U); // [手順] - 切断の後に、同じユーザーの接続を受け付けさせる。

    // Assert
    EXPECT_NE(nullptr, first_slot);  // [確認_正常系] - 上限ちょうどの接続を受け付けること。
    EXPECT_EQ(nullptr, excess_slot); // [確認_異常系] - 上限を超える接続を、監視対象へ登録しないこと。
    // [確認_異常系] - 上限を超える接続だけを閉じること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(1U)}), closed);
    EXPECT_EQ(0U, sent_size(1U));   // [確認_異常系] - 上限を超える接続へ、何も送らないこと。
    EXPECT_NE(nullptr, other_slot); // [確認_正常系] - 上限に達していないほかのユーザーの接続を受け付けること。
    EXPECT_TRUE(disconnected);      // [確認_正常系] - 切断のイベントを処理し終えること。
    EXPECT_NE(nullptr, next_slot);  // [確認_正常系] - 切断した後の空きで、同じユーザーの接続を受け付けること。
}

// 受信の時点で相手が分かった接続も、ユーザーごとの上限を超えていれば、要求を読み取らずに閉じることを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-005; uuid=4f3ea710-0be9-4e3e-987c-500614ba5983
TEST_F(ipcServerEventTest, UserLimitAppliesToPeerVerifiedOnReceive)
{
    // Arrange
    scope_ = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - 空間スコープを、共通サービス空間にする。
    cplat_ipc_server_options options{};
    options.max_connections = 8U;
    options.max_connections_per_user = 1U; // [状態] - ユーザーごとの最大接続数を 1 にする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    // [状態] - 2 つの接続の相手を、受信の時点で自身と分かるようにする。
    set_peer(0U, {PeerReply::kWouldBlock, PeerReply::kSameUser});
    set_peer(1U, {PeerReply::kWouldBlock, PeerReply::kSameUser});
    void *first_slot = accept_conn(0U);
    void *second_slot = accept_conn(1U);
    ASSERT_NE(nullptr, first_slot);  // [状態確認] - 1 つ目の接続のスロットが記録されること。
    ASSERT_NE(nullptr, second_slot); // [状態確認] - 2 つ目の接続のスロットが記録されること。

    // Act
    const bool first_done = exchange_request(0U, first_slot); // [手順] - 1 つ目の接続の要求を渡す。
    add_rx(1U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")});
    // [手順] - 2 つ目の接続の要求を渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, second_slot, nullptr)});
    const bool processed = wait_events_processed();

    // Assert
    EXPECT_TRUE(first_done); // [確認_正常系] - 上限ちょうどの接続の要求を処理すること。
    EXPECT_TRUE(processed);  // [確認_異常系] - I/O スレッドがイベントを処理し終えること。
    // [確認_異常系] - 上限を超えた 2 つ目の接続だけを閉じること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(1U)}),
              read_fake([](FakeTransport &fake) { return fake.closed; }));
    EXPECT_EQ(0, recv_calls(1U));         // [確認_異常系] - 2 つ目の接続の要求を読み取らないこと。
    EXPECT_EQ(0U, sent_size(1U));         // [確認_異常系] - 2 つ目の接続へ、何も送らないこと。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_異常系] - 処理側の関数を、1 つ目の接続だけで呼ぶこと。
}

// ユーザーごとの上限を指定しない場合は、最大接続数の 1/4 (0 になる場合は 1) を使うことを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-005; uuid=4f3ea710-0be9-4e3e-987c-500614ba5983
TEST_F(ipcServerEventTest, UserLimitDefaultsToQuarterOfMaxConnections)
{
    // Arrange
    scope_ = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - 空間スコープを、共通サービス空間にする。
    const uint32_t max_connections[2] = {8U, 3U};
    int accepted[2] = {0, 0};

    // Act
    for (size_t i = 0U; i < 2U; ++i)
    {
        g_fake = std::make_unique<FakeTransport>();
        cplat_ipc_server_options options{};
        options.max_connections = max_connections[i];
        // [状態確認] - 偽のトランスポートでサーバーを起動できること。
        ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

        for (size_t index = 0U; index < 3U; ++index)
        {
            accepted[i] += (accept_conn(index) != nullptr) ? 1 : 0; // [手順] - 同じユーザーの接続を受け付けさせる。
        }

        cplat_ipc_server_dispose(server_);
        server_ = nullptr; // [手順] - サーバーを破棄する。
    }

    // Assert
    EXPECT_EQ(2, accepted[0]); // [確認_正常系] - 最大接続数が 8 の場合は、2 つまで受け付けること。
    EXPECT_EQ(1, accepted[1]); // [確認_正常系] - 最大接続数が 3 の場合は、1 つまで受け付けること。
}

// 共通サービス空間以外では、ユーザーごとの上限の指定が働かないことを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-005; uuid=4f3ea710-0be9-4e3e-987c-500614ba5983
TEST_F(ipcServerEventTest, UserLimitIsIgnoredOutsideSystemScope)
{
    // Arrange
    cplat_ipc_server_options options{};
    options.max_connections = 8U;
    options.max_connections_per_user = 1U; // [状態] - ユーザーごとの最大接続数を 1 にする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    // Act
    const void *first_slot = accept_conn(0U);
    const void *second_slot = accept_conn(1U);

    // Assert
    EXPECT_NE(nullptr, first_slot);  // [確認_正常系] - 1 つ目の接続を受け付けること。
    EXPECT_NE(nullptr, second_slot); // [確認_正常系] - 指定した数を超える接続も受け付けること。
}

// 共通サービス空間では、何も受け取っていない接続を io_timeout で閉じ、最初の要求の後は idle_timeout まで
// 閉じないことを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-002; uuid=9d696de9-3968-43ce-b0ed-472c47515827
TEST_F(ipcServerEventTest, FirstDataDeadlineIsIoTimeoutInSystemScope)
{
    // Arrange
    scope_ = CPLAT_IPC_SCOPE_SYSTEM; // [状態] - 空間スコープを、共通サービス空間にする。
    cplat_ipc_server_options options{};
    options.max_connections = 8U;
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    options.io_timeout.value = span_ms(20000); // [状態] - io_timeout を 20 秒にする。
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    options.idle_timeout.value = span_ms(60000); // [状態] - idle_timeout を 60 秒にする。
    std::atomic<int64_t> advanced_ms{0};
    testing::NiceMock<Mock_cplat> mock_cplat;

    // [状態] - cplat_monotonic_time_now() は、実際の時刻に advanced_ms を加えた時刻を返す。(実行が遅れても、要求を送る前に期限へ達しないようにするため)
    ON_CALL(mock_cplat, cplat_monotonic_time_now(testing::_))
        .WillByDefault(testing::Invoke(
            [&advanced_ms](cplat_monotonic_time *time_out) -> int
            {
                const cplat_timespan advanced = {advanced_ms.load() / 1000, 0};
                const int rc = delegate_real_cplat_monotonic_time_now(time_out);

                return (rc != CPLAT_OK)
                           ? rc
                           : delegate_real_cplat_monotonic_time_add_timespan(time_out, &advanced, time_out);
            }));

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    // Act
    void *active_slot = accept_conn(0U);
    const bool exchanged = exchange_request(0U, active_slot); // [手順] - 1 つ目の接続で、要求を 1 回送らせる。
    const void *silent_slot = accept_conn(1U);                // [手順] - 2 つ目の接続には、何も送らせない。
    const size_t closed_before_timeout = closed_count();
    // [手順] - 時刻を 30 秒進め、2 つの接続の待機を、io_timeout より長く idle_timeout より短くする。
    advanced_ms.store(30000);
    const bool silent_closed = wait_fake([](FakeTransport &fake) { return !fake.closed.empty(); });
    // [手順] - 続けて見回りを行わせ、1 つ目の接続を閉じる動作がないかを見る。
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const std::vector<cplat_ipc_internal_transport_conn *> closed =
        read_fake([](FakeTransport &fake) { return fake.closed; });
    cplat_ipc_server_dispose(server_); // [手順] - mock を破棄する前に、サーバーを停止して破棄する。
    server_ = nullptr;

    // Assert
    EXPECT_TRUE(exchanged);               // [確認_正常系] - 1 つ目の接続の要求を処理すること。
    EXPECT_NE(nullptr, silent_slot);      // [確認_異常系] - 2 つ目の接続を受け付けること。
    EXPECT_EQ(0U, closed_before_timeout); // [確認_正常系] - io_timeout が過ぎるまでは、どちらの接続も閉じないこと。
    EXPECT_TRUE(silent_closed);           // [確認_異常系] - 何も送らない接続を、io_timeout の経過で閉じること。
    // [確認_正常系] - 要求を送った接続は、io_timeout の経過では閉じないこと。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(1U)}), closed);
}

// 共通サービス空間以外では、何も受け取っていない接続を io_timeout では閉じないことを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-002; uuid=9d696de9-3968-43ce-b0ed-472c47515827
TEST_F(ipcServerEventTest, FirstDataDeadlineIsIdleTimeoutOutsideSystemScope)
{
    // Arrange
    cplat_ipc_server_options options{};
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    options.io_timeout.value = span_ms(200); // [状態] - io_timeout を 200 ミリ秒、idle_timeout を既定の 30 秒にする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(&options));

    // Act
    const void *slot = accept_conn(0U); // [手順] - 接続を受け付けさせ、io_timeout を超えて何も送らせない。
    std::this_thread::sleep_for(std::chrono::milliseconds(600));

    // Assert
    EXPECT_NE(nullptr, slot);      // [確認_正常系] - 接続を受け付けること。
    EXPECT_EQ(0U, closed_count()); // [確認_正常系] - io_timeout の経過では閉じないこと。
}

// ワーカーが処理中の接続への切断と読み取り可能のイベントを読み飛ばし、応答の後に監視対象へ戻すことを確認する。
TEST_F(ipcServerEventTest, EventsForSlotInWorkerAreIgnoredUntilResponseSent)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    add_rx(0U,
           {CPLAT_OK, 0, make_request(kMethodBlocking, "abc")}); // [状態] - 止まる処理側の関数への要求を受信させる。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});
    ASSERT_TRUE(wait_handler_entered()); // [状態確認] - 処理側の関数が呼ばれること。

    // Act
    // [手順] - 処理中の接続へ、切断と読み取り可能のイベントを渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED, slot, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});
    const bool processed = wait_events_processed();
    const size_t closed_while_working = closed_count();
    release_handler(); // [手順] - 処理側の関数を進める。
    const bool readded = wait_fake([](FakeTransport &fake) { return fake.add_calls >= 2; });

    // Assert
    EXPECT_TRUE(processed);              // [確認_異常系] - I/O スレッドがイベントを処理し終えること。
    EXPECT_EQ(0U, closed_while_working); // [確認_異常系] - 処理中の接続を閉じないこと。
    EXPECT_TRUE(readded);                // [確認_正常系] - 応答の後に、接続を監視対象へ戻すこと。

    // [確認_正常系] - ヘッダーと 3 バイトのペイロードの応答を送ること。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 3U, sent_size(0U));
    EXPECT_EQ(0U, closed_count()); // [確認_正常系] - 応答の後も、接続を閉じないこと。
    // [確認_正常系] - 応答の送信の後に、待機の資源の解放を 1 回呼び出すこと。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.end_waits_calls; }));
}

// ヘッダーとペイロードが複数回の受信に分かれて届いても、フレームを組み立てて処理することを確認する。
// cplat-req: id=CPLAT-IPC-COMP-001; uuid=bf3d0274-4933-437c-a5d4-945182129db4
TEST_F(ipcServerEventTest, FrameSplitAcrossReceivesIsAssembled)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    const std::vector<uint8_t> frame = make_request(kMethodEcho, "abcd");
    const auto at = [&frame](size_t offset) { return frame.begin() + static_cast<std::ptrdiff_t>(offset); };

    // [状態] - ヘッダーを 3、5、24 バイトに分け、ペイロードの先頭 2 バイトまでを受信させる。
    add_rx(0U, {CPLAT_OK, 0, std::vector<uint8_t>(at(0U), at(3U))});
    add_rx(0U, {CPLAT_OK, 0, std::vector<uint8_t>(at(3U), at(8U))});
    add_rx(0U, {CPLAT_OK, 0, std::vector<uint8_t>(at(8U), at(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE))});
    add_rx(0U, {CPLAT_OK, 0,
                std::vector<uint8_t>(at(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE),
                                     at(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 2U))});

    // Act
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot,
                            nullptr)}); // [手順] - 読み取り可能のイベントを渡す。
    const bool partial_processed = wait_events_processed();
    const int handler_calls_partial = g_handler_calls.load();
    const int add_calls_partial = add_calls();

    // [手順] - ペイロードの残り 2 バイトを受信させ、読み取り可能のイベントを渡す。
    add_rx(0U, {CPLAT_OK, 0, std::vector<uint8_t>(at(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 2U), frame.end())});
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});
    const bool responded =
        wait_fake([](FakeTransport &fake)
                  { return fake.sent[fake_conn(0U)].size() >= CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 4U; });
    const std::vector<uint8_t> sent = read_fake([](FakeTransport &fake) { return fake.sent[fake_conn(0U)]; });

    // Assert
    EXPECT_TRUE(partial_processed);      // [確認_正常系] - I/O スレッドが途中までのフレームを処理し終えること。
    EXPECT_EQ(0, handler_calls_partial); // [確認_正常系] - フレームがそろうまで、処理側の関数を呼ばないこと。
    EXPECT_EQ(2, add_calls_partial);     // [確認_正常系] - そろわない接続を、監視対象へ戻すこと。
    EXPECT_TRUE(responded);              // [確認_正常系] - そろったフレームへ応答を送ること。

    // [確認_正常系] - 応答のペイロードが、分けて届いた要求のペイロードと一致すること。
    EXPECT_EQ(std::string("abcd"), std::string(sent.begin() + CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE, sent.end()));
}

// ヘッダーを受信できなかった接続を監視対象へ戻し、戻せない場合は閉じることを確認する。
TEST_F(ipcServerEventTest, ReadableWithoutDataReaddsConnectionAndClosesWhenReaddFails)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    // Act
    // [手順] - 受信するデータのない接続の、読み取り可能のイベントを渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});
    const bool first_processed = wait_events_processed();
    const int add_calls_first = add_calls();
    const size_t closed_first = closed_count();

    {
        std::lock_guard<std::mutex> lock(g_fake->mutex);
        g_fake->add_fail_calls.insert(3); // [手順] - 3 回目の reactor_add_conn が失敗するようにする。
    }

    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot,
                            nullptr)}); // [手順] - 再び読み取り可能のイベントを渡す。
    const bool second_processed = wait_events_processed();

    // Assert
    EXPECT_TRUE(first_processed);  // [確認_正常系] - I/O スレッドが 1 回目のイベントを処理し終えること。
    EXPECT_EQ(2, add_calls_first); // [確認_正常系] - データのない接続を、監視対象へ戻すこと。
    EXPECT_EQ(0U, closed_first);   // [確認_正常系] - データのない接続を閉じないこと。
    EXPECT_TRUE(second_processed); // [確認_異常系] - I/O スレッドが 2 回目のイベントを処理し終えること。
    EXPECT_EQ(1U, closed_count()); // [確認_異常系] - 監視対象へ戻せない接続を閉じること。
}

// 署名の不正な要求、検証に失敗するヘッダー、ペイロードの受信の失敗で、処理側の関数を呼ばずに接続を閉じることを確認する。
// cplat-req: id=CPLAT-IPC-CONS-001; uuid=655b545e-e07c-44e0-836f-e3e08a47cded
TEST_F(ipcServerEventTest, MalformedRequestClosesConnectionWithoutHandler)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *bad_magic_slot = accept_conn(0U); // [状態] - 1 つ目の接続を受け付けさせる。
    void *bad_flags_slot = accept_conn(1U); // [状態] - 2 つ目の接続を受け付けさせる。
    void *recv_fail_slot = accept_conn(2U); // [状態] - 3 つ目の接続を受け付けさせる。
    ASSERT_NE(nullptr, bad_magic_slot);     // [状態確認] - 1 つ目の接続のスロットが記録されること。
    ASSERT_NE(nullptr, bad_flags_slot);     // [状態確認] - 2 つ目の接続のスロットが記録されること。
    ASSERT_NE(nullptr, recv_fail_slot);     // [状態確認] - 3 つ目の接続のスロットが記録されること。

    // [状態] - 1 つ目の接続に、署名の不正な要求を受信させる。
    add_rx(0U, {CPLAT_OK, 0, make_frame(0U, CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST, kMethodEcho, "abcd")});

    // [状態] - 2 つ目の接続に、種別が応答の要求を受信させる。
    add_rx(1U,
           {CPLAT_OK, 0,
            make_frame(CPLAT_IPC_INTERNAL_FRAME_MAGIC, CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE, kMethodEcho, "abcd")});

    // [状態] - 3 つ目の接続に、ヘッダーを受信させた後、ペイロードの受信を失敗させる。
    const std::vector<uint8_t> frame = make_request(kMethodEcho, "abcd");
    add_rx(2U,
           {CPLAT_OK, 0, std::vector<uint8_t>(frame.begin(), frame.begin() + CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE)});
    add_rx(2U, {CPLAT_ERR_EOF, 0, {}});

    // Act
    // [手順] - 3 つの接続の、読み取り可能のイベントを渡す。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, bad_magic_slot, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, bad_flags_slot, nullptr),
                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, recv_fail_slot, nullptr)});
    const bool processed = wait_events_processed();

    // Assert
    EXPECT_TRUE(processed); // [確認_異常系] - I/O スレッドがイベントを処理し終えること。

    // [確認_異常系] - 3 つの接続を、イベントの順に閉じること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(0U), fake_conn(1U), fake_conn(2U)}),
              read_fake([](FakeTransport &fake) { return fake.closed; }));
    EXPECT_EQ(0, g_handler_calls.load()); // [確認_異常系] - 処理側の関数を呼ばないこと。
    EXPECT_EQ(3, add_calls());            // [確認_異常系] - 閉じた接続を、監視対象へ戻さないこと。
}

// 応答を送れない接続と、応答の後に監視対象へ戻せない接続を閉じることを確認する。
TEST_F(ipcServerEventTest, ConnectionIsClosedWhenResponseSendOrReaddFails)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *send_fail_slot = accept_conn(0U);  // [状態] - 1 つ目の接続を受け付けさせる。
    void *readd_fail_slot = accept_conn(1U); // [状態] - 2 つ目の接続を受け付けさせる。
    ASSERT_NE(nullptr, send_fail_slot);      // [状態確認] - 1 つ目の接続のスロットが記録されること。
    ASSERT_NE(nullptr, readd_fail_slot);     // [状態確認] - 2 つ目の接続のスロットが記録されること。

    // Act
    {
        std::lock_guard<std::mutex> lock(g_fake->mutex);
        g_fake->send_rc = CPLAT_ERR_UNKNOWN; // [手順] - 応答の送信が失敗するようにする。
    }

    add_rx(0U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")}); // [手順] - 1 つ目の接続に、要求を受信させる。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, send_fail_slot, nullptr)});
    const bool send_fail_closed = wait_fake([](FakeTransport &fake) { return fake.closed.size() >= 1U; });

    {
        std::lock_guard<std::mutex> lock(g_fake->mutex);
        g_fake->send_rc = CPLAT_OK;       // [手順] - 応答の送信が成功するように戻す。
        g_fake->add_fail_calls.insert(3); // [手順] - 3 回目の reactor_add_conn (応答の後) が失敗するようにする。
    }

    add_rx(1U, {CPLAT_OK, 0, make_request(kMethodEcho, "abc")}); // [手順] - 2 つ目の接続に、要求を受信させる。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, readd_fail_slot, nullptr)});
    const bool readd_fail_closed = wait_fake([](FakeTransport &fake) { return fake.closed.size() >= 2U; });

    // Assert
    EXPECT_TRUE(send_fail_closed);  // [確認_異常系] - 応答を送れない接続を閉じること。
    EXPECT_TRUE(readd_fail_closed); // [確認_異常系] - 応答の後に監視対象へ戻せない接続を閉じること。

    // [確認_異常系] - 閉じる順が、応答を送れない接続、監視対象へ戻せない接続であること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(0U), fake_conn(1U)}),
              read_fake([](FakeTransport &fake) { return fake.closed; }));
    EXPECT_EQ(0U, sent_size(0U)); // [確認_異常系] - 送信に失敗した接続へ、応答が記録されないこと。

    // [確認_異常系] - 監視対象へ戻せない接続へは、応答を送り終えていること。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 3U, sent_size(1U));
    EXPECT_EQ(2, g_handler_calls.load()); // [確認_異常系] - 処理側の関数を、要求ごとに 1 回呼ぶこと。
}

// 停止の開始後に届いた受け付けと読み取り可能のイベントで、接続を受け付けずに閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-009; uuid=b629cd8a-e2af-4026-9fb2-805051a2e294
TEST_F(ipcServerEventTest, StopClosesConnectionsOfEventsDeliveredWhileStopping)
{
    // Arrange
    g_fake->hold = 1; // [状態] - reactor_wait が、イベントか reactor_wakeup まで待つようにする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 1 つ目の接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    {
        std::lock_guard<std::mutex> lock(g_fake->mutex);

        // [状態] - 停止の起こしで、2 つ目の接続の受け付けと、1 つ目の接続の読み取り可能のイベントを渡す。
        g_fake->wakeup_events = {make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT, nullptr, fake_conn(1U)),
                                 make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)};
    }

    // Act
    const int rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 停止が成功すること。

    // [確認_正常系] - 停止中に受け付けた接続と、停止中に読み取り可能になった接続を、イベントの順に閉じること。
    EXPECT_EQ((std::vector<cplat_ipc_internal_transport_conn *>{fake_conn(1U), fake_conn(0U)}),
              read_fake([](FakeTransport &fake) { return fake.closed; }));
    EXPECT_EQ(1, add_calls()); // [確認_正常系] - 停止中の接続を、監視対象へ登録しないこと。

    // [確認_正常系] - イベントで閉じた接続を、残った接続として監視対象から外さないこと。
    EXPECT_EQ(0, read_fake([](FakeTransport &fake) { return fake.remove_calls; }));
}

// 停止で、残った接続を監視対象から外して閉じ、リアクターとリスナーを後始末することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-009; uuid=b629cd8a-e2af-4026-9fb2-805051a2e294
TEST_F(ipcServerEventTest, StopRemovesAndClosesRemainingConnections)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    // Act
    const int rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);       // [確認_正常系] - 停止が成功すること。
    EXPECT_EQ(1U, closed_count()); // [確認_正常系] - 残った接続を閉じること。

    // [確認_正常系] - 残った接続を、監視対象から外すこと。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.remove_calls; }));

    // [確認_正常系] - 取り消した入出力の完了を 1 回待つこと。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.drain_calls; }));

    // [確認_正常系] - リアクターを 1 回破棄すること。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.destroy_calls; }));

    // [確認_正常系] - リスナーを 1 回閉じること。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.listener_close_calls; }));
}

// トランスポートがリスナーとリアクターのハンドルを返さない場合に、停止がハンドルの操作を省いて接続を閉じることを確認する。
TEST_F(ipcServerEventTest, StopSkipsTransportHandlesThatAreNotCreated)
{
    // Arrange
    g_fake->null_handles = 1; // [状態] - listener_open と reactor_create が NULL のハンドルを返すようにする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    // Act
    const int rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);       // [確認_正常系] - 停止が成功すること。
    EXPECT_EQ(1U, closed_count()); // [確認_正常系] - 残った接続を閉じること。

    // [確認_正常系] - リアクターがないため、起こし、監視対象からの除外、完了の待機、破棄を呼ばないこと。
    EXPECT_EQ(0, read_fake([](FakeTransport &fake)
                           { return fake.wakeup_calls + fake.remove_calls + fake.drain_calls + fake.destroy_calls; }));

    // [確認_正常系] - リスナーがないため、リスナーを閉じないこと。
    EXPECT_EQ(0, read_fake([](FakeTransport &fake) { return fake.listener_close_calls; }));
}

// I/O スレッドが期限までに終わらない場合に、停止が CPLAT_ERR_TIMEOUT を返し、再度の停止で完了することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcServerEventTest, StopReturnsTimeoutWhileIoThreadIsBusyThenCompletes)
{
    // Arrange
    g_fake->stuck = 1; // [状態] - reactor_wait が、解除まで戻らないようにする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    // [状態確認] - I/O スレッドが reactor_wait に入ること。
    ASSERT_TRUE(wait_fake([](FakeTransport &fake) { return fake.wait_calls >= 1; }));

    // Act
    const int first_rc = cplat_ipc_server_stop(server_, span_ms(100), nullptr);
    const int drain_calls_first = read_fake([](FakeTransport &fake) { return fake.drain_calls; });

    {
        std::lock_guard<std::mutex> lock(g_fake->mutex);
        g_fake->stuck = 0; // [手順] - reactor_wait を戻す。
        g_fake->cv.notify_all();
    }

    const int second_rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr);

    // Assert
    // [確認_異常系] - I/O スレッドが終わらない間は、CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, first_rc);
    EXPECT_EQ(0, drain_calls_first); // [確認_異常系] - スレッドが終わる前に、リアクターの後始末へ進まないこと。
    EXPECT_EQ(CPLAT_OK, second_rc);  // [確認_正常系] - 再度の停止が成功すること。
}

// 処理中の要求が期限までに終わらない場合に、停止が CPLAT_ERR_TIMEOUT を返し、その要求の後に接続を閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-009; uuid=b629cd8a-e2af-4026-9fb2-805051a2e294
TEST_F(ipcServerEventTest, StopReturnsTimeoutWhileRequestIsInProgressThenClosesConnection)
{
    // Arrange
    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    void *slot = accept_conn(0U); // [状態] - 接続を受け付けさせる。
    ASSERT_NE(nullptr, slot);     // [状態確認] - 接続のスロットが記録されること。

    add_rx(0U,
           {CPLAT_OK, 0, make_request(kMethodBlocking, "abc")}); // [状態] - 止まる処理側の関数への要求を受信させる。
    push_events({make_event(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, slot, nullptr)});
    ASSERT_TRUE(wait_handler_entered()); // [状態確認] - 処理側の関数が呼ばれること。

    // Act
    const int first_rc = cplat_ipc_server_stop(server_, span_ms(200), nullptr);
    release_handler(); // [手順] - 処理側の関数を進める。
    const bool closed = wait_fake([](FakeTransport &fake) { return fake.closed.size() >= 1U; });
    const int second_rc = cplat_ipc_server_stop(server_, span_ms(10000), nullptr);

    // Assert
    // [確認_異常系] - 処理中の要求が終わらない間は、CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, first_rc);

    // [確認_正常系] - 処理中の要求の応答を送ること。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + 3U, sent_size(0U));
    EXPECT_TRUE(closed);            // [確認_正常系] - 停止中のため、応答の後に接続を閉じること。
    EXPECT_EQ(1, add_calls());      // [確認_正常系] - 停止中のため、応答の後に監視対象へ戻さないこと。
    EXPECT_EQ(CPLAT_OK, second_rc); // [確認_正常系] - 再度の停止が成功すること。
}

// 破棄の中の停止が完了しない場合に、何も解放せずに戻り、再度の破棄で後始末を終えることを確認する。
TEST_F(ipcServerEventTest, DisposeKeepsServerWhenStopFailsThenCompletes)
{
    // Arrange
    g_fake->drain_rc_once = CPLAT_ERR_TIMEOUT; // [状態] - 1 回目の reactor_drain が期限切れを返すようにする。

    // [状態] - 偽のトランスポートでサーバーを起動する。
    // [状態確認] - start_fake_server() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, start_fake_server(nullptr));

    // Act
    cplat_ipc_server_dispose(server_); // [手順] - 1 回目の破棄を呼ぶ。
    const int drain_calls_first = read_fake([](FakeTransport &fake) { return fake.drain_calls; });
    const int destroy_calls_first = read_fake([](FakeTransport &fake) { return fake.destroy_calls; });
    cplat_ipc_server_dispose(server_); // [手順] - 2 回目の破棄を呼ぶ。
    server_ = nullptr;

    // Assert
    EXPECT_EQ(1, drain_calls_first);   // [確認_異常系] - 1 回目の破棄が、完了の待機を 1 回呼ぶこと。
    EXPECT_EQ(0, destroy_calls_first); // [確認_異常系] - 完了を待てない間は、リアクターを破棄しないこと。

    // [確認_正常系] - 2 回目の破棄が、完了の待機を呼び直すこと。
    EXPECT_EQ(2, read_fake([](FakeTransport &fake) { return fake.drain_calls; }));

    // [確認_正常系] - 2 回目の破棄が、リアクターを破棄すること。
    EXPECT_EQ(1, read_fake([](FakeTransport &fake) { return fake.destroy_calls; }));
}

/*
 * 次の条件は、公開 API とトランスポートの操作テーブルの差し替えでは到達できない
 * (how-to-test.md「到達できない条件への対処」手順 3)。
 * - handle_accept_event の空きスロットを探す for の終了と `free_slot == NULL`:
 *   直前で active_connections が max_connections 未満であることを確かめており、
 *   active_connections は使用中のスロットの数と一致するため、空きスロットが必ず 1 つ以上ある。
 * - release_slot_locked の `slot->conn != NULL` の偽と `server->active_connections > 0U` の偽:
 *   release_slot_locked は使用中のスロットだけに呼ばれ、使用中のスロットは必ず接続を持ち、
 *   active_connections に数えられている。
 */
