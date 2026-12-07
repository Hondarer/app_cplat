#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include <mock_fcntl.h>
#include <mock_signal.h>
#include <mock_systemd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include <cplat/service/service.h>
#include <cplat/service/service_internal.h>
#include <cplat/service/service_linux_events.h>
#include <cplat/service/service_session_users.h>
#include "service_linux_events.inject.h"

using testing::_;
using testing::AnyNumber;
using testing::DoAll;
using testing::HasSubstr;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Not;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

#include "serviceLinuxTestSupport.h"

/* ============================================================
 *  セッションの OS イベントのテスト
 * ============================================================ */

namespace
{

/** セッションのイベントのテストで、on_event に配送されたイベントの付加情報。 */
std::vector<cplat_service_event_info> g_session_events;

/** SessionNew と SessionRemoved の通知に含まれるオブジェクトのパス。 */
const char *const k_session_object_path = "/org/freedesktop/login1/session/_31";

/** セッション識別子の最大長 (終端を除く) を超える 64 文字の識別子。 */
const char *const k_too_long_session_id = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

extern "C"
{
    static void session_test_on_event(const cplat_service_event_info *info, void *user_data)
    {
        (void)user_data;
        g_session_events.push_back(*info);
    }
}

cplat_account_id make_user_id(const uint32_t uid)
{
    cplat_account_id id;

    std::memset(&id, 0, sizeof(id));
    id.kind = CPLAT_ACCOUNT_KIND_USER;
    id.size = 4U;
    std::memcpy(id.value, &uid, sizeof(uid));
    return id;
}

cplat_session_id make_session_id(const char *text)
{
    cplat_session_id id;

    std::memset(&id, 0, sizeof(id));
    std::strncpy(id.text, text, sizeof(id.text) - 1U);
    return id;
}

/** PropertiesChanged の辞書の 1 個のプロパティ。 */
struct FakeProperty
{
    const char *name;
    int is_bool;
    int value;
};

/**
 *  PropertiesChanged のメッセージの読み取りを、決まった順序で再現する代役。
 *  メッセージの操作 (read_basic、enter_container、exit_container、skip) を数え、
 *  fail_at 番目 (0 始まり) の操作で -EIO を返す。
 */
class FakePropertiesMessage
{
  public:
    FakePropertiesMessage(const char *path, const char *interface_name, std::vector<FakeProperty> properties)
        : path_(path), interface_name_(interface_name), properties_(std::move(properties))
    {
    }

    void set_fail_at(const int fail_at)
    {
        fail_at_ = fail_at;
    }

    int operation_count() const
    {
        return operations_;
    }

    void install(Mock_systemd &mock)
    {
        ON_CALL(mock, sd_bus_message_get_path(_, _, _, k_dummy_message)).WillByDefault(Return(path_.c_str()));
        ON_CALL(mock, sd_bus_message_read_basic(_, _, _, k_dummy_message, _, _))
            .WillByDefault(Invoke([this](const char *, const int, const char *, sd_bus_message *, char type, void *out)
                                  { return read_basic(type, out); }));
        ON_CALL(mock, sd_bus_message_enter_container(_, _, _, k_dummy_message, _, _))
            .WillByDefault(Invoke([this](const char *, const int, const char *, sd_bus_message *, char type,
                                         const char *contents) { return enter_container(type, contents); }));
        ON_CALL(mock, sd_bus_message_exit_container(_, _, _, k_dummy_message))
            .WillByDefault(
                Invoke([this](const char *, const int, const char *, sd_bus_message *) { return next_result(1); }));
        ON_CALL(mock, sd_bus_message_skip(_, _, _, k_dummy_message, _))
            .WillByDefault(Invoke([this](const char *, const int, const char *, sd_bus_message *, const char *)
                                  { return next_result(0); }));
    }

  private:
    int next_result(const int success)
    {
        int current = operations_;
        operations_++;
        return (current == fail_at_) ? -EIO : success;
    }

    int read_basic(const char type, void *out)
    {
        if (next_result(1) < 0)
        {
            return -EIO;
        }

        if (type == 's')
        {
            const char **text = static_cast<const char **>(out);
            if (interface_read_ != 0)
            {
                *text = properties_[current_].name;
            }
            else
            {
                interface_read_ = 1;
                *text = interface_name_.c_str();
            }
            return 1;
        }

        if (type == 'b')
        {
            *static_cast<int *>(out) = properties_[current_].value;
            return 1;
        }

        return -EINVAL;
    }

    int enter_container(const char type, const char *contents)
    {
        if (next_result(1) < 0)
        {
            return -EIO;
        }

        if (type == SD_BUS_TYPE_DICT_ENTRY)
        {
            if (entered_ >= properties_.size())
            {
                return 0;
            }
            current_ = entered_;
            entered_++;
            return 1;
        }

        if ((type == SD_BUS_TYPE_ARRAY) || ((type == SD_BUS_TYPE_VARIANT) && (std::strcmp(contents, "b") == 0)))
        {
            return 1;
        }

        return -EINVAL;
    }

    std::string path_;
    std::string interface_name_;
    std::vector<FakeProperty> properties_;
    size_t entered_ = 0U;
    size_t current_ = 0U;
    int operations_ = 0;
    int fail_at_ = -1;
    int interface_read_ = 0;
    int reserved_ = 0; // 構造体の末尾の境界合わせ。使わない。
};

class serviceLinuxSessionTest : public ::testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    NiceMock<Mock_systemd> mock_systemd_;
    cplat_service_definition def_ = {};

    // [サブ手順 名前=serviceLinuxSessionTest.SetUp]
    void SetUp() override
    {
        g_session_events.clear();
        def_ = make_run_def(false, true);
        def_.on_event = session_test_on_event;
        cplat_internal_service_session_users_clear();
        test_svc_linux_events_set_definition(&def_);
        test_svc_linux_events_set_phase(1);
        ON_CALL(mock_systemd_, sd_session_get_uid(_, _, _, _, _))
            .WillByDefault(
                Return(-ENXIO)); // [状態] - sd_session_get_uid() から -ENXIO を返すように既定動作を設定する。
        ON_CALL(mock_systemd_, sd_session_is_remote(_, _, _, _))
            .WillByDefault(Return(0)); // [状態] - sd_session_is_remote() から 0 を返すように既定動作を設定する。
    }
    // [サブ手順終了]

    void TearDown() override
    {
        test_svc_linux_events_set_phase(0);
        test_svc_linux_events_set_definition(nullptr);
        cplat_internal_service_session_users_clear();
    }

    void allow_any_trace()
    {
        EXPECT_CALL(mock_cplat_, cplat_tracer_write_with_source(_, _, _, _, _, _)).Times(AnyNumber());
        EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, _, _, _)).Times(AnyNumber());
    }

    /** SessionNew と SessionRemoved の通知から、セッション識別子とオブジェクトのパスを読む設定をする。 */
    void install_session_signal(const char *session_text)
    {
        ON_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_message, _, _))
            .WillByDefault(Invoke(
                [session_text](const char *, const int, const char *, sd_bus_message *, char type, void *out)
                {
                    *static_cast<const char **>(out) = (type == 's') ? session_text : k_session_object_path;
                    return 1;
                }));
    }

    /** セッションのユーザーの問い合わせ (sd_session_get_uid、sd_session_is_remote) の結果を設定する。 */
    void install_session_user(const char *session_text, const uid_t uid, const int remote)
    {
        ON_CALL(mock_systemd_, sd_session_get_uid(_, _, _, StrEq(session_text), _))
            .WillByDefault(Invoke(
                [uid](const char *, const int, const char *, const char *, uid_t *uid_out)
                {
                    *uid_out = uid;
                    return 0;
                }));
        ON_CALL(mock_systemd_, sd_session_is_remote(_, _, _, StrEq(session_text))).WillByDefault(Return(remote));
    }
};

} // namespace

// SessionNew で、ユーザーとリモートのフラグを伴うログオンが配送され、記録されることの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, session_new_dispatches_logon_with_user_and_remote_flag)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id expected_user = make_user_id(1000U);
    cplat_account_id recorded_user = {};
    unsigned int recorded_flags = 0U;
    allow_any_trace();
    install_session_signal("c1");
    install_session_user("c1", 1000, 1);

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_session_get_uid(_, _, _, StrEq("c1"), _))
        .Times(
            1); // [Pre-Assert確認_正常系] - セッション "c1" を指定して sd_session_get_uid() が 1 回呼び出されること。

    // Act
    int actual_ret = test_svc_linux_events_on_session_new(k_dummy_message); // [手順] - SessionNew の処理を呼び出す。
    int get_ret = cplat_internal_service_session_users_get(&session_id, &recorded_user,
                                                           &recorded_flags); // [手順] - 記録を取得する。

    // Assert
    EXPECT_EQ(0, actual_ret);               // [確認_正常系] - 処理の戻り値が 0 であること。
    ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(
        CPLAT_SERVICE_EVENT_SESSION_LOGON,
        g_session_events[0].type); // [確認_正常系] - イベント種別が CPLAT_SERVICE_EVENT_SESSION_LOGON であること。
    EXPECT_STREQ("c1", g_session_events[0].session_id.text); // [確認_正常系] - セッション識別子が "c1" であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              g_session_events[0].flags); // [確認_正常系] - フラグが CPLAT_SERVICE_EVENT_FLAG_REMOTE であること。
    EXPECT_EQ(0, std::memcmp(&expected_user, &g_session_events[0].user,
                             sizeof(expected_user))); // [確認_正常系] - ユーザーが uid 1000 であること。
    EXPECT_EQ(CPLAT_OK, get_ret);                     // [確認_正常系] - 記録の get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected_user, &recorded_user,
                             sizeof(expected_user))); // [確認_正常系] - 記録したユーザーが uid 1000 であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              recorded_flags); // [確認_正常系] - 記録したフラグが CPLAT_SERVICE_EVENT_FLAG_REMOTE であること。
}

// sd_session_get_uid が失敗した場合に、ユーザーが NONE のログオンが配送されることの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, session_new_without_uid_dispatches_logon_without_user)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id recorded_user = {};
    allow_any_trace();
    install_session_signal("c1");

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_session_get_uid(_, _, _, StrEq("c1"), _))
        .WillOnce(Return(-ENXIO)); // [Pre-Assert確認_異常系] - sd_session_get_uid() が 1 回呼び出されること。
                                   // [Pre-Assert手順] - sd_session_get_uid() から -ENXIO を返す。

    // Act
    int actual_ret = test_svc_linux_events_on_session_new(k_dummy_message); // [手順] - SessionNew の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret);               // [確認_異常系] - 処理の戻り値が 0 であること。
    ASSERT_EQ(1U, g_session_events.size()); // [確認_異常系] - 配送されたイベントが 1 件であること。
    EXPECT_EQ(
        CPLAT_SERVICE_EVENT_SESSION_LOGON,
        g_session_events[0].type); // [確認_異常系] - イベント種別が CPLAT_SERVICE_EVENT_SESSION_LOGON であること。
    EXPECT_EQ(static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_NONE),
              g_session_events[0].user.kind); // [確認_異常系] - ユーザーの kind が CPLAT_ACCOUNT_KIND_NONE であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              cplat_internal_service_session_users_get(&session_id, &recorded_user,
                                                       nullptr)); // [確認_異常系] - ユーザーが記録されないこと。
}

// SessionRemoved で、記録したユーザーを伴うログオフが配送され、記録が除かれることの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, session_removed_dispatches_logoff_with_recorded_user_and_removes_record)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id expected_user = make_user_id(1000U);
    cplat_account_id recorded_user = {};
    allow_any_trace();
    install_session_signal("c1");
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(
                            &session_id, &expected_user,
                            CPLAT_SERVICE_EVENT_FLAG_REMOTE)); // [状態確認] - ユーザーの記録が成功すること。

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_session_get_uid(_, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - sd_session_get_uid() が呼び出されないこと。(ログオフでは記録の値を使うことの確認)

    // Act
    int first_ret =
        test_svc_linux_events_on_session_removed(k_dummy_message); // [手順] - SessionRemoved の処理を呼び出す。
    int get_ret =
        cplat_internal_service_session_users_get(&session_id, &recorded_user, nullptr); // [手順] - 記録を取得する。
    int second_ret = test_svc_linux_events_on_session_removed(
        k_dummy_message); // [手順] - 同じセッションの SessionRemoved の処理をもう一度呼び出す。

    // Assert
    EXPECT_EQ(0, first_ret);                // [確認_正常系] - 1 回目の処理の戻り値が 0 であること。
    EXPECT_EQ(0, second_ret);               // [確認_正常系] - 2 回目の処理の戻り値が 0 であること。
    ASSERT_EQ(2U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 2 件であること。
    EXPECT_EQ(
        CPLAT_SERVICE_EVENT_SESSION_LOGOFF,
        g_session_events[0].type); // [確認_正常系] - 1 件目の種別が CPLAT_SERVICE_EVENT_SESSION_LOGOFF であること。
    EXPECT_STREQ("c1",
                 g_session_events[0].session_id.text); // [確認_正常系] - 1 件目のセッション識別子が "c1" であること。
    EXPECT_EQ(0, std::memcmp(&expected_user, &g_session_events[0].user,
                             sizeof(expected_user))); // [確認_正常系] - 1 件目のユーザーが記録した値であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              g_session_events[0].flags);    // [確認_正常系] - 1 件目のフラグが記録した値であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, get_ret); // [確認_正常系] - 配送の後に記録が除かれていること。
    EXPECT_EQ(
        CPLAT_SERVICE_EVENT_SESSION_LOGOFF,
        g_session_events[1].type); // [確認_正常系] - 2 件目の種別が CPLAT_SERVICE_EVENT_SESSION_LOGOFF であること。
    EXPECT_EQ(static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_NONE),
              g_session_events[1]
                  .user.kind); // [確認_正常系] - 2 件目のユーザーの kind が CPLAT_ACCOUNT_KIND_NONE であること。
    EXPECT_EQ(0U, g_session_events[1].flags); // [確認_正常系] - 2 件目のフラグが 0 であること。
}

// PropertiesChanged の Active と LockedHint の真偽が、4 種別のイベントになることの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, properties_changed_maps_active_and_locked_hint_to_four_types)
{
    // Arrange
    struct Case
    {
        const char *name;
        int value;
        cplat_service_event_type expected_type;
    };
    const Case cases[] = {{"Active", 1, CPLAT_SERVICE_EVENT_SESSION_CONNECT},
                          {"Active", 0, CPLAT_SERVICE_EVENT_SESSION_DISCONNECT},
                          {"LockedHint", 1, CPLAT_SERVICE_EVENT_SESSION_LOCK},
                          {"LockedHint", 0, CPLAT_SERVICE_EVENT_SESSION_UNLOCK}};
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id expected_user = make_user_id(1000U);
    allow_any_trace();
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(
                            &session_id, &expected_user,
                            CPLAT_SERVICE_EVENT_FLAG_REMOTE)); // [状態確認] - ユーザーの記録が成功すること。

    for (const Case &test_case : cases)
    {
        // Arrange_2
        FakePropertiesMessage fake("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Session",
                                   {{test_case.name, true, test_case.value}});
        fake.install(mock_systemd_);
        g_session_events.clear();

        // Pre-Assert_2

        // Act_2
        int actual_ret = test_svc_linux_events_on_properties_changed(
            k_dummy_message); // [手順] - PropertiesChanged の処理を呼び出す。

        // Assert_2
        EXPECT_EQ(0, actual_ret);               // [確認_正常系 回数=4] - 処理の戻り値が 0 であること。
        ASSERT_EQ(1U, g_session_events.size()); // [確認_正常系 回数=4] - 配送されたイベントが 1 件であること。
        EXPECT_EQ(test_case.expected_type,
                  g_session_events[0].type); // [確認_正常系 回数=4] - イベント種別が期待の種別であること。
        EXPECT_STREQ(
            "c1", g_session_events[0].session_id.text); // [確認_正常系 回数=4] - セッション識別子が "c1" であること。
        EXPECT_EQ(0, std::memcmp(&expected_user, &g_session_events[0].user,
                                 sizeof(expected_user))); // [確認_正常系 回数=4] - ユーザーが記録した値であること。
        EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
                  g_session_events[0].flags); // [確認_正常系 回数=4] - フラグが記録した値であること。
    }
}

// 1 つの通知に Active と LockedHint の両方がある場合に、2 件を配送することの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, properties_changed_with_active_and_locked_hint_dispatches_two_events)
{
    // Arrange
    FakePropertiesMessage fake("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Session",
                               {{"IdleHint", true, 1}, {"LockedHint", true, 1}, {"Active", true, 0}});
    allow_any_trace();
    fake.install(mock_systemd_);

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_bus_message_skip(_, _, _, k_dummy_message, StrEq("v")))
        .Times(
            1); // [Pre-Assert確認_正常系] - 対象外のプロパティ (IdleHint) に対して sd_bus_message_skip() が 1 回呼び出されること。

    // Act
    int actual_ret =
        test_svc_linux_events_on_properties_changed(k_dummy_message); // [手順] - PropertiesChanged の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret);               // [確認_正常系] - 処理の戻り値が 0 であること。
    ASSERT_EQ(2U, g_session_events.size()); // [確認_正常系] - 配送されたイベントが 2 件であること。
    EXPECT_EQ(
        CPLAT_SERVICE_EVENT_SESSION_DISCONNECT,
        g_session_events[0].type); // [確認_正常系] - 1 件目の種別が CPLAT_SERVICE_EVENT_SESSION_DISCONNECT であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_SESSION_LOCK,
              g_session_events[1].type); // [確認_正常系] - 2 件目の種別が CPLAT_SERVICE_EVENT_SESSION_LOCK であること。
    EXPECT_EQ(
        static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_NONE),
        g_session_events[0]
            .user
            .kind); // [確認_正常系] - 記録がない場合の 1 件目のユーザーの kind が CPLAT_ACCOUNT_KIND_NONE であること。
}

// セッションのインターフェイス以外の通知を配送しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, properties_changed_ignores_other_interface)
{
    // Arrange
    FakePropertiesMessage fake("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Seat",
                               {{"Active", true, 1}});
    allow_any_trace();
    fake.install(mock_systemd_);

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_bus_message_enter_container(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_message_enter_container() が呼び出されないこと。

    // Act
    int actual_ret = test_svc_linux_events_on_properties_changed(
        k_dummy_message); // [手順] - 別のインターフェイス名の PropertiesChanged の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret);              // [確認_異常系] - 処理の戻り値が 0 であること。
    EXPECT_TRUE(g_session_events.empty()); // [確認_異常系] - イベントが配送されないこと。
}

// セッション以外のパスの通知を配送しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, properties_changed_ignores_non_session_path)
{
    // Arrange
    FakePropertiesMessage fake("/org/freedesktop/login1/seat/seat0", "org.freedesktop.login1.Session",
                               {{"Active", true, 1}});
    allow_any_trace();
    fake.install(mock_systemd_);

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_message_read_basic() が呼び出されないこと。

    // Act
    int actual_ret = test_svc_linux_events_on_properties_changed(
        k_dummy_message); // [手順] - セッション以外のパスの PropertiesChanged の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret);              // [確認_異常系] - 処理の戻り値が 0 であること。
    EXPECT_TRUE(g_session_events.empty()); // [確認_異常系] - イベントが配送されないこと。

    // Arrange_2
    ON_CALL(mock_systemd_, sd_bus_message_get_path(_, _, _, k_dummy_message))
        .WillByDefault(
            Return(nullptr)); // [状態] - sd_bus_message_get_path() から nullptr を返すように既定動作を設定する。

    // Pre-Assert_2

    // Act_2
    actual_ret =
        test_svc_linux_events_on_properties_changed(k_dummy_message); // [手順] - パスのない通知の処理を呼び出す。

    // Assert_2
    EXPECT_EQ(0, actual_ret);              // [確認_異常系] - パスがない場合の処理の戻り値が 0 であること。
    EXPECT_TRUE(g_session_events.empty()); // [確認_異常系] - パスがない場合にイベントが配送されないこと。
}

// 対象外のプロパティだけの通知を配送しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, properties_changed_without_target_properties_dispatches_nothing)
{
    // Arrange
    FakePropertiesMessage fake("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Session",
                               {{"IdleHint", true, 1}, {"Name", false, 0}});
    allow_any_trace();
    fake.install(mock_systemd_);

    // Pre-Assert

    // Act
    int actual_ret = test_svc_linux_events_on_properties_changed(
        k_dummy_message); // [手順] - 対象外のプロパティだけの PropertiesChanged の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret);              // [確認_異常系] - 処理の戻り値が 0 であること。
    EXPECT_TRUE(g_session_events.empty()); // [確認_異常系] - イベントが配送されないこと。
}

// 64 文字のセッション識別子の通知を配送せず、警告のトレースを出すことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, too_long_session_id_is_not_dispatched)
{
    // Arrange
    std::string path = std::string("/org/freedesktop/login1/session/") + k_too_long_session_id;
    FakePropertiesMessage fake(path.c_str(), "org.freedesktop.login1.Session", {{"Active", true, 1}});
    allow_any_trace();
    fake.install(mock_systemd_);

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("セッション識別子")))
        .Times(
            2); // [Pre-Assert確認_異常系] - セッション識別子を扱えない旨の警告が 2 回出ること。(PropertiesChanged と SessionNew)

    // Act
    int properties_ret = test_svc_linux_events_on_properties_changed(
        k_dummy_message); // [手順] - 64 文字の識別子の PropertiesChanged の処理を呼び出す。
    install_session_signal(k_too_long_session_id);
    int new_ret = test_svc_linux_events_on_session_new(
        k_dummy_message); // [手順] - 64 文字の識別子の SessionNew の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, properties_ret);          // [確認_異常系] - PropertiesChanged の処理の戻り値が 0 であること。
    EXPECT_EQ(0, new_ret);                 // [確認_異常系] - SessionNew の処理の戻り値が 0 であること。
    EXPECT_TRUE(g_session_events.empty()); // [確認_異常系] - イベントが配送されないこと。
}

// PropertiesChanged のメッセージの読み取りが失敗した場合に、配送しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, properties_changed_read_failure_dispatches_nothing)
{
    // Arrange
    FakePropertiesMessage baseline("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Session",
                                   {{"Active", true, 1}});
    allow_any_trace();
    baseline.install(mock_systemd_);

    // Pre-Assert

    // Act
    int baseline_ret = test_svc_linux_events_on_properties_changed(
        k_dummy_message); // [手順] - 失敗させずに PropertiesChanged の処理を呼び出す。

    // Assert
    EXPECT_EQ(0, baseline_ret);                // [確認_正常系] - 処理の戻り値が 0 であること。
    ASSERT_EQ(1U, g_session_events.size());    // [確認_正常系] - 配送されたイベントが 1 件であること。
    ASSERT_EQ(10, baseline.operation_count()); // [確認_正常系] - メッセージの操作が 10 回であること。

    for (int fail_at = 0; fail_at < 10; fail_at++)
    {
        // Arrange_2
        FakePropertiesMessage failing("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Session",
                                      {{"Active", true, 1}});
        failing.set_fail_at(fail_at);
        failing.install(mock_systemd_);
        g_session_events.clear();

        // Pre-Assert_2

        // Act_2
        int actual_ret = test_svc_linux_events_on_properties_changed(
            k_dummy_message); // [手順] - fail_at 番目の操作を失敗させて処理を呼び出す。

        // Assert_2
        EXPECT_EQ(0, actual_ret);              // [確認_異常系 回数=10] - 処理の戻り値が 0 であること。
        EXPECT_TRUE(g_session_events.empty()); // [確認_異常系 回数=10] - イベントが配送されないこと。
    }
}

// SessionNew と SessionRemoved のメッセージの読み取りが失敗した場合に、配送しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, session_signal_read_failure_dispatches_nothing)
{
    // Arrange
    allow_any_trace();

    for (int failing_type = 0; failing_type < 2; failing_type++)
    {
        // Arrange_2
        const char failing_char = (failing_type == 0) ? 's' : 'o';
        ON_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_message, _, _))
            .WillByDefault(Invoke(
                [failing_char](const char *, const int, const char *, sd_bus_message *, char type, void *out)
                {
                    if (type == failing_char)
                    {
                        return -EIO;
                    }
                    *static_cast<const char **>(out) = (type == 's') ? "c1" : k_session_object_path;
                    return 1;
                })); // [状態] - sd_bus_message_read_basic() から、failing_char の型だけ -EIO、それ以外は値を設定して 1 を返すように既定動作を設定する。

        // Pre-Assert_2

        // Act_2
        int new_ret = test_svc_linux_events_on_session_new(
            k_dummy_message); // [手順] - 読み取りを失敗させて SessionNew の処理を呼び出す。
        int removed_ret = test_svc_linux_events_on_session_removed(
            k_dummy_message); // [手順] - 読み取りを失敗させて SessionRemoved の処理を呼び出す。

        // Assert_2
        EXPECT_EQ(0, new_ret);                 // [確認_異常系 回数=2] - SessionNew の処理の戻り値が 0 であること。
        EXPECT_EQ(0, removed_ret);             // [確認_異常系 回数=2] - SessionRemoved の処理の戻り値が 0 であること。
        EXPECT_TRUE(g_session_events.empty()); // [確認_異常系 回数=2] - イベントが配送されないこと。
    }
}

// 開始時の記録で、既存のセッションのユーザーとフラグを記録することの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, record_existing_sessions_records_users_of_two_sessions)
{
    // Arrange
    cplat_session_id first_id = make_session_id("c1");
    cplat_session_id second_id = make_session_id("c2");
    cplat_account_id first_expected = make_user_id(1000U);
    cplat_account_id second_expected = make_user_id(1001U);
    cplat_account_id first_actual = {};
    cplat_account_id second_actual = {};
    unsigned int first_flags = 0xFFFFFFFFU;
    unsigned int second_flags = 0xFFFFFFFFU;
    allow_any_trace();
    install_session_user("c1", 1000, 0);
    install_session_user("c2", 1001, 1);

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_get_sessions(_, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, char ***sessions_out)
            {
                char **sessions = static_cast<char **>(std::malloc(sizeof(char *) * 3U));
                sessions[0] = ::strdup("c1");
                sessions[1] = ::strdup("c2");
                sessions[2] = nullptr;
                *sessions_out = sessions;
                return 2;
            })); // [Pre-Assert確認_正常系] - sd_get_sessions() が 1 回呼び出されること。
                 // [Pre-Assert手順] - sd_get_sessions() から、セッション "c1" と "c2" を返す。

    // Act
    test_svc_linux_events_record_existing_sessions(); // [手順] - 開始時の記録を呼び出す。
    int first_ret = cplat_internal_service_session_users_get(&first_id, &first_actual,
                                                             &first_flags); // [手順] - "c1" の記録を取得する。
    int second_ret = cplat_internal_service_session_users_get(&second_id, &second_actual,
                                                              &second_flags); // [手順] - "c2" の記録を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_ret); // [確認_正常系] - "c1" の get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&first_expected, &first_actual,
                             sizeof(first_expected))); // [確認_正常系] - "c1" のユーザーが uid 1000 であること。
    EXPECT_EQ(0U, first_flags);                        // [確認_正常系] - "c1" のフラグが 0 であること。
    EXPECT_EQ(CPLAT_OK, second_ret);                   // [確認_正常系] - "c2" の get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&second_expected, &second_actual,
                             sizeof(second_expected))); // [確認_正常系] - "c2" のユーザーが uid 1001 であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              second_flags); // [確認_正常系] - "c2" のフラグが CPLAT_SERVICE_EVENT_FLAG_REMOTE であること。
    EXPECT_TRUE(g_session_events.empty()); // [確認_正常系] - イベントが配送されないこと。
}

// 開始時の記録で、セッションの列挙が失敗しても続行し、何も記録しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, record_existing_sessions_continues_when_enumeration_fails)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id actual_user = {};
    allow_any_trace();

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_get_sessions(_, _, _, _))
        .WillOnce(Return(-EIO)); // [Pre-Assert確認_異常系] - sd_get_sessions() が 1 回呼び出されること。
                                 // [Pre-Assert手順] - sd_get_sessions() から -EIO を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("列挙できない")))
        .Times(1); // [Pre-Assert確認_異常系] - 列挙に失敗した旨の警告が 1 回出ること。

    // Act
    test_svc_linux_events_record_existing_sessions(); // [手順] - 開始時の記録を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              cplat_internal_service_session_users_get(&session_id, &actual_user,
                                                       nullptr)); // [確認_異常系] - 何も記録されないこと。
}

// 動作中でない段階では、セッションのイベントを配送しないことの確認
// [サブ手順参照 名前=serviceLinuxSessionTest.SetUp]
TEST_F(serviceLinuxSessionTest, session_events_are_not_dispatched_outside_running)
{
    // Arrange
    allow_any_trace();
    install_session_user("c1", 1000, 0);

    for (int phase = 0; phase <= 2; phase += 2)
    {
        // Arrange_2
        FakePropertiesMessage fake("/org/freedesktop/login1/session/c1", "org.freedesktop.login1.Session",
                                   {{"Active", true, 1}});
        test_svc_linux_events_set_phase(phase);
        fake.install(mock_systemd_);

        // Pre-Assert_2

        // Act_2
        int properties_ret = test_svc_linux_events_on_properties_changed(
            k_dummy_message); // [手順] - PropertiesChanged の処理を呼び出す。
        install_session_signal("c1");
        int new_ret = test_svc_linux_events_on_session_new(k_dummy_message); // [手順] - SessionNew の処理を呼び出す。
        int removed_ret =
            test_svc_linux_events_on_session_removed(k_dummy_message); // [手順] - SessionRemoved の処理を呼び出す。

        // Assert_2
        EXPECT_EQ(0, properties_ret); // [確認_正常系 回数=2] - PropertiesChanged の処理の戻り値が 0 であること。
        EXPECT_EQ(0, new_ret);        // [確認_正常系 回数=2] - SessionNew の処理の戻り値が 0 であること。
        EXPECT_EQ(0, removed_ret);    // [確認_正常系 回数=2] - SessionRemoved の処理の戻り値が 0 であること。
        EXPECT_TRUE(
            g_session_events.empty()); // [確認_正常系 回数=2] - 起動中と停止中の段階ではイベントが配送されないこと。
    }
}
