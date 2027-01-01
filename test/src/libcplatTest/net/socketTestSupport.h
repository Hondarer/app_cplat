#ifndef SOCKET_TEST_SUPPORT_H
#define SOCKET_TEST_SUPPORT_H

#include <testfw.h>
#include "../../cplat_test_timespan.h"

#include <mock_cplat.h>

#include <cplat/base/platform.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/net/socket.h>

#if defined(PLATFORM_LINUX)
    #include <mock_fcntl.h>
    #include <mock_poll.h>
    #include <mock_unistd.h>
    #include <sys/mock_socket.h>
    #include <sys/mock_eventfd.h>

    #include <errno.h>
    #include <fcntl.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <poll.h>
    #include <sys/socket.h>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/net/socket_internal.h>
    #include <mock_winsock.h>
    #include "../../cplat_test_wait_timer.h"

    #include <errno.h>
#endif /* PLATFORM_ */

#include <cstring>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits.h>
#include <map>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

using testing::_;
using testing::Assign;
using testing::DoAll;
using testing::Mock;
using testing::NiceMock;
using testing::Return;

namespace
{

const cplat_socket kSocket = (cplat_socket)7;

const cplat_ipv4_endpoint kEndpoint = {cplat_ipv4_addr_loopback(), cplat_hton16((uint16_t)12345U), 0U};

/* TCP_NODELAY の値は int で、長さは sizeof(int) です。
 * Linux の setsockopt() は const void * と socklen_t、Windows は const char * と int です。
 */
MATCHER_P(TcpNodelayValue, expected, "")
{
    int actual = 0;

    if (arg == nullptr)
    {
        *result_listener << "nullptr";
        return false;
    }

    std::memcpy(&actual, arg, sizeof(actual));

    if (actual != expected)
    {
        *result_listener << actual;
        return false;
    }

    return true;
}

// [サブ手順 名前=socketTest.expect_detail]
void expect_detail(const cplat_error &detail, const cplat_error_domain domain, const int result,
                   const unsigned long code)
{
    EXPECT_EQ(domain, detail.domain); // [確認_正常系] - detail.domain が domain と一致すること。
    EXPECT_EQ(result, detail.result); // [確認_正常系] - detail.result が result と一致すること。
    EXPECT_EQ(code, detail.code);     // [確認_正常系] - detail.code が code と一致すること。
}
// [サブ手順終了]

} // namespace

// IP_MULTICAST_TTL の読み戻しには実ソケットを使用します。
#if defined(PLATFORM_WINDOWS)
namespace
{

class RealWinsockSession
{
  public:
    RealWinsockSession()
    {
        WSADATA data = {};
        started_ = delegate_real_WSAStartup(__FILE__, __LINE__, __func__, MAKEWORD(2, 2), &data) == 0;
    }

    ~RealWinsockSession()
    {
        if (started_)
        {
            /* このスコープで開始した Winsock の参照を解放します。 */
            (void)delegate_real_WSACleanup(__FILE__, __LINE__, __func__);
        }
    }

    bool started() const
    {
        return started_;
    }

  private:
    bool started_ = false;
};

} // namespace
#endif /* PLATFORM_WINDOWS */

class SocketTestBase : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;

#if defined(PLATFORM_LINUX)
    NiceMock<Mock_sys_socket> mock_sys_socket_;
    NiceMock<Mock_fcntl> mock_fcntl_;
    NiceMock<Mock_poll> mock_poll_;
    NiceMock<Mock_unistd> mock_unistd_;
    NiceMock<Mock_eventfd> mock_eventfd_;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_winsock> mock_winsock_;
    uintptr_t next_event_id_ = 0x2000U;
#endif /* PLATFORM_ */

    /* プラットフォームごとにモック対象が異なるため、呼び出し期待の検証はヘルパーへ限定する。 */
    bool verifyExpectations()
    {
#if defined(PLATFORM_LINUX)
        return Mock::VerifyAndClearExpectations(&mock_cplat_) && Mock::VerifyAndClearExpectations(&mock_sys_socket_) &&
               Mock::VerifyAndClearExpectations(&mock_unistd_) && Mock::VerifyAndClearExpectations(&mock_eventfd_);
#elif defined(PLATFORM_WINDOWS)
        return Mock::VerifyAndClearExpectations(&mock_cplat_) && Mock::VerifyAndClearExpectations(&mock_winsock_);
#endif /* PLATFORM_ */
    }

    /* 下位のクローズ API が呼び出されないことを期待する。 */
    // [サブ手順 名前=socketTest.expectNoCloseCall]
    void expectNoCloseCall()
    {
#if defined(PLATFORM_LINUX)
        // [Pre-Assert確認_正常系] - cplat_close() が呼び出されないこと。
        EXPECT_CALL(mock_cplat_, cplat_close(_, _)).Times(0);
#elif defined(PLATFORM_WINDOWS)
        // [Pre-Assert確認_正常系] - closesocket() が呼び出されないこと。
        EXPECT_CALL(mock_winsock_, closesocket(_, _, _, _)).Times(0);
#endif /* PLATFORM_ */
    }
    // [サブ手順終了]

    /* 下位のシャットダウン API が呼び出されないことを期待する。 */
    // [サブ手順 名前=socketTest.expectNoShutdownCall]
    void expectNoShutdownCall()
    {
#if defined(PLATFORM_LINUX)
        // [Pre-Assert確認_正常系] - shutdown() が呼び出されないこと。
        EXPECT_CALL(mock_sys_socket_, shutdown(_, _, _, _, _)).Times(0);
#elif defined(PLATFORM_WINDOWS)
        // [Pre-Assert確認_正常系] - shutdown() が呼び出されないこと。
        EXPECT_CALL(mock_winsock_, shutdown(_, _, _, _, _)).Times(0);
#endif /* PLATFORM_ */
    }
    // [サブ手順終了]

    /* kSocket を登録する cplat_socket_watch_attach() の下位の呼び出しを期待する。 */
    // [サブ手順 名前=socketTest.expectMockWatchAttach]
    void expectMockWatchAttach()
    {
#if defined(PLATFORM_LINUX)
        // [Pre-Assert確認_正常系] - fcntl() が kSocket、F_GETFL、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - fcntl() から 0 を返す。
        EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_GETFL, (intptr_t)0)).WillOnce(Return(0));

        // [Pre-Assert確認_正常系] - fcntl() が kSocket、F_SETFL、O_NONBLOCK を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - fcntl() から 0 を返す。
        EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, (intptr_t)O_NONBLOCK)).WillOnce(Return(0));
#elif defined(PLATFORM_WINDOWS)
        // [Pre-Assert確認_正常系] - WSACreateEvent() が 3 回呼び出されること。
        // [Pre-Assert手順] - WSACreateEvent() から、呼び出しごとに異なるイベントの値を返す。
        EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _))
            .Times(3)
            .WillRepeatedly([this](const char *, const int, const char *)
                            { return reinterpret_cast<WSAEVENT>(next_event_id_++); });

        // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
        EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));
#endif /* PLATFORM_ */
    }
    // [サブ手順終了]

    /* kSocket の登録を解く cplat_socket_watch_detach() の下位の呼び出しを期待する。 */
    // [サブ手順 名前=socketTest.expectMockWatchDetach]
    void expectMockWatchDetach()
    {
#if defined(PLATFORM_WINDOWS)
        // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、nullptr、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
        EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));

        // [Pre-Assert確認_正常系] - WSACloseEvent() が 3 回呼び出されること。
        // [Pre-Assert手順] - WSACloseEvent() から TRUE を返す。
        EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, _)).Times(3).WillRepeatedly(Return(TRUE));
#endif /* PLATFORM_WINDOWS */
    }
    // [サブ手順終了]

    void SetUp() override
    {
#if defined(PLATFORM_WINDOWS)
        ON_CALL(mock_cplat_, cplat_call_once)
            .WillByDefault([](cplat_once_flag *, cplat_once_fn function) { function(); });
        ON_CALL(mock_winsock_, WSAStartup).WillByDefault(Return(0));
        ON_CALL(mock_winsock_, WSACleanup).WillByDefault(Return(0));
#endif /* PLATFORM_WINDOWS */
    }

#if defined(PLATFORM_WINDOWS)
    virtual void resetStartup() = 0;

    // [サブ手順 名前=socketTest.TearDown]
    void TearDown() override
    {
        resetStartup();
    }
        // [サブ手順終了]
#endif /* PLATFORM_WINDOWS */
};

#endif /* SOCKET_TEST_SUPPORT_H */
