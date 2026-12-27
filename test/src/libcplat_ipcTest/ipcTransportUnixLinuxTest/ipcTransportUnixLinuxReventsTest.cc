#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include "ipcTransportUnixLinuxTestSupport.h"

namespace
{

// poll が返したイベントの種類と、リアクターが返すイベントの種類の組。
struct ReventsParam
{
    const char *name;
    int revents;
    cplat_ipc_internal_reactor_event_kind expected;
};

void PrintTo(const ReventsParam &, std::ostream *);
void PrintTo(const ReventsParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", revents: " << p.revents << ", expected: " << static_cast<int>(p.expected);
}

class ipcTransportUnixLinuxReventsTest : public ipcTransportUnixLinuxTest,
                                         public ::testing::WithParamInterface<ReventsParam>
{
};

// 監視中の接続の poll の結果から、読み取り可能と切断のイベントを区別することを確認する。
TEST_P(ipcTransportUnixLinuxReventsTest, ReactorWaitClassifiesConnEvents)
{
    // Arrange
    const ReventsParam &param = GetParam();
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    int server_tag = 1;

    // [状態確認] - サーバー側の接続を登録できること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, server_conn_, &server_tag, nullptr));
    const char byte = 'x';

    // [状態確認] - クライアントから 1 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, &byte, 1U, deadline_after_10s(), nullptr));
    NiceMock<Mock_poll> mock_poll;
    const short revents = static_cast<short>(param.revents);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - unix_linux_reactor_wait() の中の poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - 実際の poll() を呼んだ後、監視中の接続の結果をパラメーターの値に書き換える。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, _))
        .WillOnce(Invoke(
            [revents](const char *file, const int line, const char *func, struct pollfd *fds, nfds_t nfds, int timeout)
            {
                const int rc = delegate_real_poll(file, line, func, fds, nfds, timeout);
                if ((rc > 0) && (nfds > 2U))
                {
                    fds[2].revents = revents;
                }

                return rc;
            }));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(10000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                     // [確認_正常系] - リアクターの待機が成功すること。
    ASSERT_EQ(1U, count);                        // [確認_正常系] - イベントが 1 件届くこと。
    EXPECT_EQ(param.expected, events[0].kind);   // [確認_正常系] - poll() の結果に対応するイベントの種類であること。
    EXPECT_EQ(&server_tag, events[0].user_data); // [確認_正常系] - 登録した接続のイベントであること。
}

INSTANTIATE_TEST_SUITE_P(, ipcTransportUnixLinuxReventsTest,
                         Values(ReventsParam{"PollIn", POLLIN, CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE},
                                ReventsParam{"PollInAndHup", POLLIN | POLLHUP,
                                             CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE},
                                ReventsParam{"PollHup", POLLHUP, CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED},
                                ReventsParam{"PollErr", POLLERR, CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED},
                                ReventsParam{"PollNval", POLLNVAL, CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED}),
                         [](const TestParamInfo<ReventsParam> &param_info)
                         { return std::string(param_info.param.name); });
} // namespace

#endif // PLATFORM_LINUX
