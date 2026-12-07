#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>
#include "../../../cplat_test_timespan.h"

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>
    #include <mock_wtsapi32.h>

    #include <cstdint>
    #include <cstdlib>
    #include <cstdio>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/runtime/shutdown_relay.h>
    #include <cplat/service/service.h>
    #include <cplat/service/service_internal.h>
    #include <cplat/service/service_session_users.h>
    #include "service_windows.inject.h"
    #include "serviceWindowsTestSupport.h"

using testing::_;
using testing::AnyNumber;
using testing::DoAll;
using testing::HasSubstr;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

/* ============================================================
 *  セッションの OS イベントのテスト
 * ============================================================ */

namespace
{

/** S-1-5-21-1-2-3-1001 の SID。 */
const BYTE kAliceSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                          0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 233U, 3U, 0U, 0U};

/** S-1-5-21-1-2-3-1002 の SID。 */
const BYTE kBobSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                        0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 234U, 3U, 0U, 0U};

/** 偽の WTS のセッションの情報。WTS の mock が参照する。 */
struct FakeWtsSession
{
    DWORD id;                     // セッション番号。
    WTS_CONNECTSTATE_CLASS state; // セッションの状態。
    std::wstring user;            // WTSUserName の値。
    std::wstring domain;          // WTSDomainName の値。
};

/** WTS の mock が参照する偽のセッションの一覧。各テストが設定する。 */
std::vector<FakeWtsSession> g_wts_sessions;

/** セッションのイベントのテストで、on_event に配送されたイベントの付加情報。 */
std::vector<cplat_service_event_info> g_session_events;

/** 偽の WTS のセッションの情報を作る。 */
FakeWtsSession make_wts_session(const DWORD id, const WTS_CONNECTSTATE_CLASS state, const wchar_t *user,
                                const wchar_t *domain)
{
    FakeWtsSession session;

    session.id = id;
    session.state = state;
    session.user = user;
    session.domain = domain;

    return session;
}

/** 偽のセッションの情報を探す。なければ nullptr。 */
const FakeWtsSession *find_wts_session(const DWORD id)
{
    for (const FakeWtsSession &session : g_wts_sessions)
    {
        if (session.id == id)
        {
            return &session;
        }
    }

    return nullptr;
}

/** 文字列を malloc した領域へ複製する。解放は fake_wts_free_memory() が行う。 */
LPWSTR duplicate_wide(const std::wstring &text)
{
    const size_t bytes = (text.size() + 1U) * sizeof(wchar_t);
    wchar_t *copy = static_cast<wchar_t *>(std::malloc(bytes));

    std::memcpy(copy, text.c_str(), bytes);

    return copy;
}

/** WTSEnumerateSessionsW() の mock の動作。偽のセッションの配列を、malloc した領域で返す。 */
BOOL fake_wts_enumerate(const char *, int, const char *, HANDLE, DWORD, DWORD, PWTS_SESSION_INFOW *infos, DWORD *count)
{
    WTS_SESSION_INFOW *array =
        static_cast<WTS_SESSION_INFOW *>(std::calloc(g_wts_sessions.size() + 1U, sizeof(WTS_SESSION_INFOW)));
    size_t index = 0U;

    for (const FakeWtsSession &session : g_wts_sessions)
    {
        array[index].SessionId = session.id;
        array[index].State = session.state;
        index++;
    }

    *infos = array;
    *count = static_cast<DWORD>(g_wts_sessions.size());

    return TRUE;
}

/** WTSQuerySessionInformationW() の mock の動作。WTSUserName と WTSDomainName を返す。 */
BOOL fake_wts_query(const char *, int, const char *, HANDLE, DWORD session_id, WTS_INFO_CLASS info_class,
                    LPWSTR *buffer, DWORD *bytes)
{
    const FakeWtsSession *found = find_wts_session(session_id);

    if (found == nullptr)
    {
        return FALSE;
    }

    if (info_class == WTSUserName)
    {
        *buffer = duplicate_wide(found->user);
        *bytes = static_cast<DWORD>((found->user.size() + 1U) * sizeof(wchar_t));

        return TRUE;
    }

    if (info_class == WTSDomainName)
    {
        *buffer = duplicate_wide(found->domain);
        *bytes = static_cast<DWORD>((found->domain.size() + 1U) * sizeof(wchar_t));

        return TRUE;
    }

    return FALSE;
}

/** WTSQuerySessionInformationW() の mock の動作。常に失敗する。 */
BOOL fake_wts_query_fails(const char *, int, const char *, HANDLE, DWORD, WTS_INFO_CLASS, LPWSTR *, DWORD *)
{
    return FALSE;
}

/** WTSEnumerateSessionsW() の mock の動作。失敗する。 */
BOOL fake_wts_enumerate_fails(const char *, int, const char *, HANDLE, DWORD, DWORD, PWTS_SESSION_INFOW *, DWORD *)
{
    return FALSE;
}

/** WTSFreeMemory() の mock の動作。malloc した領域を解放する。 */
void fake_wts_free_memory(const char *, int, const char *, PVOID memory)
{
    std::free(memory);
}

extern "C"
{
    static void session_test_on_event(const cplat_service_event_info *info, void *user_data)
    {
        (void)user_data;
        g_session_events.push_back(*info);
    }
}

/** SID のバイト列から、USER の識別子を作る。 */
cplat_account_id make_sid_id(const BYTE *sid, const size_t size)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_sid_bytes(sid, size, CPLAT_ACCOUNT_KIND_USER, &id);

    return id;
}

/** 文字列からセッション識別子を作る。 */
cplat_session_id make_session_id(const char *text)
{
    cplat_session_id id = {};

    (void)std::snprintf(id.text, sizeof(id.text), "%s", text);

    return id;
}

class serviceWindowsSessionTest : public ::testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    NiceMock<Mock_wtsapi32> mock_wtsapi32_;
    cplat_service_definition def_ = {};
    cplat_account_id alice_id_ = {};
    cplat_account_id bob_id_ = {};

    // [サブ手順 名前=serviceWindowsSessionTest.SetUp]
    void SetUp() override
    {
        g_wts_sessions.clear();
        g_session_events.clear();
        def_ = make_def();
        def_.on_event = session_test_on_event;
        alice_id_ = make_sid_id(kAliceSid, sizeof(kAliceSid));
        bob_id_ = make_sid_id(kBobSid, sizeof(kBobSid));
        cplat_internal_service_session_users_clear();
        test_service_windows_set_definition(&def_);
        ON_CALL(mock_cplat_, cplat_tracer_write_with_source(_, _, _, _, _, _))
            .WillByDefault(Return(
                CPLAT_OK)); // [状態] - cplat_tracer_write_with_source() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_tracer_writef_at(_, _, _, _))
            .WillByDefault(
                Return(CPLAT_OK)); // [状態] - cplat_tracer_writef_at() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_account_lookup_name(_, _, _, _))
            .WillByDefault(DoAll(
                SetArgPointee<2>(alice_id_),
                Return(
                    CPLAT_OK))); // [状態] - cplat_account_lookup_name() から alice の識別子と CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_wtsapi32_, WTSEnumerateSessionsW(_, _, _, _, _, _, _, _))
            .WillByDefault(Invoke(
                fake_wts_enumerate)); // [状態] - WTSEnumerateSessionsW() を偽のセッションの一覧を返す動作にする。
        ON_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _))
            .WillByDefault(Invoke(
                fake_wts_query)); // [状態] - WTSQuerySessionInformationW() を偽のセッションの名前を返す動作にする。
        ON_CALL(mock_wtsapi32_, WTSFreeMemory(_, _, _, _))
            .WillByDefault(
                Invoke(fake_wts_free_memory)); // [状態] - WTSFreeMemory() を、確保した領域を解放する動作にする。
    }
    // [サブ手順終了]

    void TearDown() override
    {
        test_service_windows_set_definition(nullptr);
        cplat_internal_service_session_users_clear();
    }

    /** セッションの変化の通知を、セッション番号を指定して処理する。 */
    void notify_session_change(const DWORD ev_type, const DWORD session_number)
    {
        WTSSESSION_NOTIFICATION notification = {};

        notification.cbSize = static_cast<DWORD>(sizeof(notification));
        notification.dwSessionId = session_number;
        test_service_windows_handle_session_change(ev_type, &notification);
    }
};

} // namespace

// 8 種類の通知が、種別、フラグ、セッション識別子 (10 進) つきのイベントになることの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, session_change_dispatches_eight_notification_types)
{
    // Arrange
    struct Case
    {
        DWORD ev_type;
        cplat_service_event_type expected_type;
        unsigned int expected_flags;
    };
    const Case cases[] = {
        {WTS_SESSION_LOGON, CPLAT_SERVICE_EVENT_SESSION_LOGON, 0U},
        {WTS_SESSION_LOGOFF, CPLAT_SERVICE_EVENT_SESSION_LOGOFF, 0U},
        {WTS_CONSOLE_CONNECT, CPLAT_SERVICE_EVENT_SESSION_CONNECT, 0U},
        {WTS_REMOTE_CONNECT, CPLAT_SERVICE_EVENT_SESSION_CONNECT, CPLAT_SERVICE_EVENT_FLAG_REMOTE},
        {WTS_CONSOLE_DISCONNECT, CPLAT_SERVICE_EVENT_SESSION_DISCONNECT, 0U},
        {WTS_REMOTE_DISCONNECT, CPLAT_SERVICE_EVENT_SESSION_DISCONNECT, CPLAT_SERVICE_EVENT_FLAG_REMOTE},
        {WTS_SESSION_LOCK, CPLAT_SERVICE_EVENT_SESSION_LOCK, 0U},
        {WTS_SESSION_UNLOCK, CPLAT_SERVICE_EVENT_SESSION_UNLOCK, 0U}};
    g_wts_sessions.push_back(
        make_wts_session(123, WTSActive, L"alice", L"HOST")); // [状態] - ユーザーのいるセッション 123 を用意する。

    // Pre-Assert

    for (const Case &test_case : cases)
    {
        // Arrange_2
        g_session_events.clear();
        cplat_internal_service_session_users_clear();

        // Act_2
        notify_session_change(test_case.ev_type, 123); // [手順] - セッション 123 の通知を処理する。

        // Assert_2
        ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系 回数=8] - 配送されたイベントが 1 件であること。
        EXPECT_EQ(test_case.expected_type,
                  g_session_events[0].type); // [確認_正常系 回数=8] - イベント種別が期待の種別であること。
        EXPECT_EQ(test_case.expected_flags,
                  g_session_events[0].flags); // [確認_正常系 回数=8] - フラグが期待の値であること。
        EXPECT_STREQ(
            "123", g_session_events[0].session_id.text); // [確認_正常系 回数=8] - セッション識別子が "123" であること。
        EXPECT_EQ(0, std::memcmp(&alice_id_, &g_session_events[0].user,
                                 sizeof(alice_id_))); // [確認_正常系 回数=8] - ユーザーが alice の識別子であること。
    }
}

// 対象外の通知と、ev_data が nullptr の通知を配送しないことの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, session_change_ignores_unsupported_notification_and_null_data)
{
    // Arrange
    g_wts_sessions.push_back(
        make_wts_session(5, WTSActive, L"alice", L"HOST")); // [状態] - ユーザーのいるセッション 5 を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - WTSQuerySessionInformationW() が呼び出されないこと。

    // Act
    notify_session_change(WTS_SESSION_REMOTE_CONTROL,
                          5); // [手順] - 対象外の通知 (WTS_SESSION_REMOTE_CONTROL) を処理する。
    test_service_windows_handle_session_change(
        WTS_SESSION_LOGON, nullptr); // [手順] - ev_data に nullptr を指定して WTS_SESSION_LOGON を処理する。

    // Assert
    EXPECT_TRUE(g_session_events.empty()); // [確認_異常系] - イベントが配送されないこと。
}

// ログオンでユーザーを OS へ問い合わせて記録することの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, logon_queries_user_and_records_it)
{
    // Arrange
    cplat_session_id session_id = make_session_id("5");
    cplat_account_id recorded_user = {};
    g_wts_sessions.push_back(
        make_wts_session(5, WTSActive, L"alice", L"HOST")); // [状態] - ユーザーのいるセッション 5 を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, 5U, WTSUserName, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - WTSUserName の問い合わせが 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, 5U, WTSDomainName, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - WTSDomainName の問い合わせが 1 回呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_account_lookup_name(StrEq("HOST\\alice"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(alice_id_),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_account_lookup_name() が "HOST\alice" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から alice の識別子と CPLAT_OK を返す。

    // Act
    notify_session_change(WTS_SESSION_LOGON, 5); // [手順] - WTS_SESSION_LOGON を処理する。
    int get_ret =
        cplat_internal_service_session_users_get(&session_id, &recorded_user, nullptr); // [手順] - 記録を取得する。

    // Assert
    ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(0, std::memcmp(&alice_id_, &g_session_events[0].user,
                             sizeof(alice_id_))); // [確認_正常系] - イベントのユーザーが alice の識別子であること。
    EXPECT_EQ(CPLAT_OK, get_ret);                 // [確認_正常系] - 記録の get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&alice_id_, &recorded_user,
                             sizeof(alice_id_))); // [確認_正常系] - 記録したユーザーが alice の識別子であること。
}

// ログオフで、OS の問い合わせが失敗しても記録したユーザーを伴い、配送の後に記録が除かれることの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, logoff_uses_recorded_user_and_removes_record)
{
    // Arrange
    cplat_session_id session_id = make_session_id("5");
    cplat_account_id actual_user = {};
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(
                            &session_id, &bob_id_,
                            CPLAT_SERVICE_EVENT_FLAG_REMOTE)); // [状態確認] - bob の記録が成功すること。
    ON_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(fake_wts_query_fails)); // [状態] - OS の問い合わせが失敗する状態にする。

    // Pre-Assert
    EXPECT_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - WTSQuerySessionInformationW() が呼び出されないこと。(記録の値を先に使うことの確認)

    // Act
    notify_session_change(WTS_SESSION_LOGOFF, 5); // [手順] - WTS_SESSION_LOGOFF を処理する。
    int get_ret =
        cplat_internal_service_session_users_get(&session_id, &actual_user, nullptr); // [手順] - 記録を取得する。

    // Assert
    ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(
        CPLAT_SERVICE_EVENT_SESSION_LOGOFF,
        g_session_events[0].type); // [確認_正常系] - イベント種別が CPLAT_SERVICE_EVENT_SESSION_LOGOFF であること。
    EXPECT_EQ(0, std::memcmp(&bob_id_, &g_session_events[0].user,
                             sizeof(bob_id_))); // [確認_正常系] - イベントのユーザーが記録した bob の識別子であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              g_session_events[0].flags);    // [確認_正常系] - イベントのフラグが記録した値であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, get_ret); // [確認_正常系] - 配送の後に記録が除かれていること。
}

// ログオフで記録がない場合に、OS へ問い合わせたユーザーを伴うことの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, logoff_without_record_queries_user)
{
    // Arrange
    g_wts_sessions.push_back(
        make_wts_session(5, WTSActive, L"alice", L"HOST")); // [状態] - ユーザーのいるセッション 5 を用意する。

    // Pre-Assert

    // Act
    notify_session_change(WTS_SESSION_LOGOFF, 5); // [手順] - 記録のない状態で WTS_SESSION_LOGOFF を処理する。

    // Assert
    ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(
        0, std::memcmp(
               &alice_id_, &g_session_events[0].user,
               sizeof(alice_id_))); // [確認_正常系] - イベントのユーザーが OS へ問い合わせた alice の識別子であること。
}

// ロックで問い合わせが成功した場合に記録を更新し、失敗した場合に記録の値を使うことの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, lock_updates_record_or_uses_recorded_value)
{
    // Arrange
    cplat_session_id session_id = make_session_id("5");
    cplat_account_id actual_user = {};
    unsigned int actual_flags = 0U;
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(
                            &session_id, &bob_id_,
                            CPLAT_SERVICE_EVENT_FLAG_REMOTE)); // [状態確認] - bob の記録が成功すること。
    g_wts_sessions.push_back(
        make_wts_session(5, WTSActive, L"alice", L"HOST")); // [状態] - ユーザーのいるセッション 5 を用意する。

    // Pre-Assert

    // Act
    notify_session_change(WTS_SESSION_LOCK, 5); // [手順] - 問い合わせが成功する状態で WTS_SESSION_LOCK を処理する。
    int get_ret =
        cplat_internal_service_session_users_get(&session_id, &actual_user, &actual_flags); // [手順] - 記録を取得する。

    // Assert
    ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(0, std::memcmp(
                     &alice_id_, &g_session_events[0].user,
                     sizeof(alice_id_))); // [確認_正常系] - イベントのユーザーが問い合わせた alice の識別子であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              g_session_events[0].flags); // [確認_正常系] - イベントのフラグが記録のフラグを引き継ぐこと。
    EXPECT_EQ(CPLAT_OK, get_ret);         // [確認_正常系] - 記録の get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&alice_id_, &actual_user,
                             sizeof(alice_id_)));             // [確認_正常系] - 記録が alice の識別子へ更新されること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE, actual_flags); // [確認_正常系] - 記録のフラグが保たれること。

    // Arrange_2
    g_session_events.clear();
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(&session_id, &bob_id_,
                                                                 0U)); // [状態確認] - bob の記録へ戻せること。
    ON_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(fake_wts_query_fails)); // [状態] - OS の問い合わせが失敗する状態にする。

    // Act_2
    notify_session_change(WTS_SESSION_LOCK, 5); // [手順] - 問い合わせが失敗する状態で WTS_SESSION_LOCK を処理する。
    get_ret = cplat_internal_service_session_users_get(&session_id, &actual_user, nullptr); // [手順] - 記録を取得する。

    // Assert_2
    ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(0, std::memcmp(&bob_id_, &g_session_events[0].user,
                             sizeof(bob_id_))); // [確認_正常系] - イベントのユーザーが記録した bob の識別子であること。
    EXPECT_EQ(CPLAT_OK, get_ret);               // [確認_正常系] - 記録が残っていること。
    EXPECT_EQ(0, std::memcmp(&bob_id_, &actual_user,
                             sizeof(bob_id_))); // [確認_正常系] - 記録が bob の識別子のままであること。
}

// 記録がなく問い合わせも失敗した場合に、ユーザーが NONE のイベントになることの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, session_change_without_record_and_query_dispatches_none_user)
{
    // Arrange
    cplat_session_id session_id = make_session_id("5");
    cplat_account_id actual_user = {};
    ON_CALL(mock_wtsapi32_, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(fake_wts_query_fails)); // [状態] - OS の問い合わせが失敗する状態にする。

    // Pre-Assert

    // Act
    notify_session_change(WTS_SESSION_LOCK, 5); // [手順] - 記録のない状態で WTS_SESSION_LOCK を処理する。

    // Assert
    ASSERT_EQ(1U, g_session_events.size()); // [確認_異常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_NONE),
              g_session_events[0].user.kind); // [確認_異常系] - ユーザーの kind が CPLAT_ACCOUNT_KIND_NONE であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              cplat_internal_service_session_users_get(&session_id, &actual_user,
                                                       nullptr)); // [確認_異常系] - ユーザーが記録されないこと。
}

// 開始時の記録で、ユーザーのいるセッションだけを記録することの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, record_session_users_records_sessions_with_user)
{
    // Arrange
    cplat_session_id session_ids[] = {make_session_id("0"), make_session_id("1"), make_session_id("2"),
                                      make_session_id("3")};
    cplat_account_id actual_user = {};
    g_wts_sessions.push_back(
        make_wts_session(0, WTSDisconnected, L"", L"")); // [状態] - ユーザー名が空のセッション 0 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(1, WTSActive, L"alice", L"HOST")); // [状態] - alice のセッション 1 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(2, WTSDisconnected, L"bob", L"CORP")); // [状態] - bob のセッション 2 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(3, WTSListen, L"carol", L"HOST")); // [状態] - リスナーのセッション 3 を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_account_lookup_name(StrEq("HOST\\alice"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(alice_id_),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_account_lookup_name() が "HOST\alice" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から alice の識別子と CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_account_lookup_name(StrEq("CORP\\bob"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(bob_id_),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_account_lookup_name() が "CORP\bob" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から bob の識別子と CPLAT_OK を返す。

    // Act
    test_service_windows_record_session_users(); // [手順] - 開始時の記録を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_internal_service_session_users_get(
                                       &session_ids[0], &actual_user,
                                       nullptr)); // [確認_正常系] - ユーザー名が空のセッション 0 が記録されないこと。
    EXPECT_EQ(CPLAT_OK, cplat_internal_service_session_users_get(
                            &session_ids[1], &actual_user,
                            nullptr)); // [確認_正常系] - セッション 1 の get が CPLAT_OK であること。
    EXPECT_EQ(0,
              std::memcmp(&alice_id_, &actual_user,
                          sizeof(alice_id_))); // [確認_正常系] - セッション 1 のユーザーが alice の識別子であること。
    EXPECT_EQ(CPLAT_OK, cplat_internal_service_session_users_get(
                            &session_ids[2], &actual_user,
                            nullptr)); // [確認_正常系] - セッション 2 の get が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&bob_id_, &actual_user,
                             sizeof(bob_id_))); // [確認_正常系] - セッション 2 のユーザーが bob の識別子であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_internal_service_session_users_get(
                                       &session_ids[3], &actual_user,
                                       nullptr)); // [確認_正常系] - リスナーのセッション 3 が記録されないこと。
}

// 開始時の記録が、on_event の登録がない場合に行われないことの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, record_session_users_is_skipped_without_on_event)
{
    // Arrange
    cplat_session_id session_id = make_session_id("1");
    cplat_account_id actual_user = {};
    cplat_service_definition def_without_event = def_;
    def_without_event.on_event = nullptr; // [状態] - on_event が nullptr のサービス定義を用意する。
    test_service_windows_set_definition(&def_without_event);
    g_wts_sessions.push_back(
        make_wts_session(1, WTSActive, L"alice", L"HOST")); // [状態] - alice のセッション 1 を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_wtsapi32_, WTSEnumerateSessionsW(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - WTSEnumerateSessionsW() が呼び出されないこと。

    // Act
    test_service_windows_record_session_users(); // [手順] - 開始時の記録を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              cplat_internal_service_session_users_get(&session_id, &actual_user,
                                                       nullptr)); // [確認_異常系] - 何も記録されないこと。
}

// 開始時の記録で、セッションの列挙が失敗しても続行し、警告のトレースを出すことの確認
// [サブ手順参照 名前=serviceWindowsSessionTest.SetUp]
TEST_F(serviceWindowsSessionTest, record_session_users_continues_when_enumeration_fails)
{
    // Arrange
    cplat_session_id session_id = make_session_id("1");
    cplat_account_id actual_user = {};
    g_wts_sessions.push_back(
        make_wts_session(1, WTSActive, L"alice", L"HOST")); // [状態] - alice のセッション 1 を用意する。
    ON_CALL(mock_wtsapi32_, WTSEnumerateSessionsW(_, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(fake_wts_enumerate_fails)); // [状態] - 列挙が失敗する状態にする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("列挙できない")))
        .WillOnce(Return(CPLAT_OK)); // [Pre-Assert確認_異常系] - 列挙に失敗した旨の警告が 1 回出ること。
                                     // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。

    // Act
    test_service_windows_record_session_users(); // [手順] - 開始時の記録を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              cplat_internal_service_session_users_get(&session_id, &actual_user,
                                                       nullptr)); // [確認_異常系] - 何も記録されないこと。
}

#endif /* PLATFORM_WINDOWS */
