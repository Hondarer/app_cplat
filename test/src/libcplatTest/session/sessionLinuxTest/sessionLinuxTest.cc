#include <testfw.h>
#include <mock_cplat.h>
#include <mock_systemd.h>

#include <cplat/account/account.h>
#include <cplat/account/account_internal.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/string.h>
#include <cplat/runtime/process_internal.h>
#include <cplat/session/session.h>
#include <cplat/session/session_id.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/types.h>
#include <vector>

using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

namespace
{

/** make_filled_info() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** 偽のセッションの情報。sd-login の mock が参照する。 */
struct FakeSession
{
    std::string id;    // logind のセッション ID。
    std::string klass; // sd_session_get_class() が返すクラス。
    std::string state; // sd_session_get_state() が返す状態。
    int uid_result;    // sd_session_get_uid() の戻り値。
    uid_t uid;         // sd_session_get_uid() が返す uid。
    int remote;        // sd_session_is_remote() の戻り値。
    int reserved;      // 構造体の末尾の境界合わせ。使わない。
};

/** sd-login の mock が参照する偽のセッションの一覧。各テストが設定する。 */
std::vector<FakeSession> g_sessions;

/** sd_seat_get_active() の mock が返す戻り値。 */
int g_active_result = 0;

/** sd_seat_get_active() の mock が返すセッション ID。NULL は「なし」を表す。 */
const char *g_active_session = nullptr;

/** 偽のセッションの情報を作る。 */
FakeSession make_session(const char *id, const char *klass, const char *state, uid_t uid, int remote)
{
    FakeSession session;

    session.id = id;
    session.klass = klass;
    session.state = state;
    session.uid_result = 0;
    session.uid = uid;
    session.remote = remote;
    session.reserved = 0;

    return session;
}

/** ID から偽のセッションの情報を探す。なければ NULL。 */
const FakeSession *find_session(const char *id)
{
    for (const FakeSession &session : g_sessions)
    {
        if (session.id == id)
        {
            return &session;
        }
    }

    return nullptr;
}

/** sd_get_sessions() の mock の動作。偽のセッションの ID を、malloc した配列で返す。 */
int fake_get_sessions(const char *, int, const char *, char ***sessions)
{
    char **ids = static_cast<char **>(std::malloc((g_sessions.size() + 1U) * sizeof(char *)));
    size_t index = 0U;

    for (const FakeSession &session : g_sessions)
    {
        ids[index] = strdup(session.id.c_str());
        index++;
    }

    ids[index] = nullptr;
    *sessions = ids;

    return static_cast<int>(g_sessions.size());
}

/** sd_get_sessions() の mock の動作。-ENOENT で失敗する。 */
int fake_get_sessions_enoent(const char *, int, const char *, char ***)
{
    return -ENOENT;
}

/** sd_session_get_class() の mock の動作。 */
int fake_get_class(const char *, int, const char *, const char *session, char **klass)
{
    const FakeSession *found = find_session(session);

    if (found == nullptr)
    {
        return -ENXIO;
    }

    *klass = strdup(found->klass.c_str());

    return 0;
}

/** sd_session_get_state() の mock の動作。 */
int fake_get_state(const char *, int, const char *, const char *session, char **state)
{
    const FakeSession *found = find_session(session);

    if (found == nullptr)
    {
        return -ENXIO;
    }

    *state = strdup(found->state.c_str());

    return 0;
}

/** sd_session_get_uid() の mock の動作。 */
int fake_get_uid(const char *, int, const char *, const char *session, uid_t *uid)
{
    const FakeSession *found = find_session(session);

    if (found == nullptr)
    {
        return -ENXIO;
    }

    if (found->uid_result < 0)
    {
        return found->uid_result;
    }

    *uid = found->uid;

    return 0;
}

/** sd_session_is_remote() の mock の動作。 */
int fake_is_remote(const char *, int, const char *, const char *session)
{
    const FakeSession *found = find_session(session);

    if (found == nullptr)
    {
        return -ENXIO;
    }

    return found->remote;
}

/** sd_seat_get_active() の mock の動作。g_active_result と g_active_session を返す。 */
int fake_seat_get_active(const char *, int, const char *, const char *, char **session, uid_t *)
{
    if (g_active_result < 0)
    {
        return g_active_result;
    }

    if (g_active_session != nullptr)
    {
        *session = strdup(g_active_session);
    }

    return g_active_result;
}

/** sd-login の mock の既定の動作を、偽のセッションの参照へ差し替える。 */
void install_fake_systemd(NiceMock<Mock_systemd> &mock_systemd)
{
    ON_CALL(mock_systemd, sd_get_sessions(_, _, _, _)).WillByDefault(Invoke(fake_get_sessions));
    ON_CALL(mock_systemd, sd_session_get_class(_, _, _, _, _)).WillByDefault(Invoke(fake_get_class));
    ON_CALL(mock_systemd, sd_session_get_state(_, _, _, _, _)).WillByDefault(Invoke(fake_get_state));
    ON_CALL(mock_systemd, sd_session_get_uid(_, _, _, _, _)).WillByDefault(Invoke(fake_get_uid));
    ON_CALL(mock_systemd, sd_session_is_remote(_, _, _, _)).WillByDefault(Invoke(fake_is_remote));
    ON_CALL(mock_systemd, sd_seat_get_active(_, _, _, _, _, _)).WillByDefault(Invoke(fake_seat_get_active));
}

/** 情報の配列をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
void fill_infos(cplat_session_info *infos, size_t count)
{
    std::memset(infos, kFillByte, sizeof(*infos) * count);
}

/** 情報が fill_infos() の値から変わっていないかを返す。 */
bool is_filled_info(const cplat_session_info &info)
{
    cplat_session_info filled;

    std::memset(&filled, kFillByte, sizeof(filled));

    return std::memcmp(&info, &filled, sizeof(info)) == 0;
}

/** 識別子をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
cplat_session_id make_filled_id()
{
    cplat_session_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_session_id &id)
{
    cplat_session_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** 文字列からセッション識別子を作る。 */
cplat_session_id make_id(const char *text)
{
    cplat_session_id id = {};

    std::strncpy(id.text, text, sizeof(id.text) - 1U);

    return id;
}

/** 数値の uid から、USER の識別子を作る。 */
cplat_account_id make_user_id(uint32_t uid)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_number(uid, CPLAT_ACCOUNT_KIND_USER, &id);

    return id;
}

/** 詳細へ、書き換わったことが分かる値を入れた構造体を作る。 */
cplat_error make_dirty_detail()
{
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};

    return detail;
}

/** 代役のプロセスのハンドル。代役の cplat_internal_process_start_launch() が成功時に返す。 */
cplat_process *const kFakeProcess = reinterpret_cast<cplat_process *>(static_cast<uintptr_t>(0x30U));

/** 出力先へ入れる、書き換わったことが分かる値。 */
cplat_process *const kDirtyProcess = reinterpret_cast<cplat_process *>(static_cast<uintptr_t>(0x20U));

/** 代役の cplat_internal_process_start_launch() が記録する内容と、返す結果。 */
struct LaunchRecord
{
    const cplat_process_options *options; // 受け取った options のポインター。
    cplat_process *process_out_on_entry;  // 呼び出し時点の出力先の値。
    cplat_internal_process_launch launch; // 受け取った launch の内容の複製。
    int calls;                            // 呼び出し回数。
    int launch_is_null;                   // launch が NULL だった場合は 0 以外。
    int result;                           // 返す結果コード。
    int reserved;                         // 構造体の末尾の境界合わせ。使わない。
};

/** 代役の記録。各テストが初期化する。 */
LaunchRecord g_launch = {};

/** 代役の記録を、成功を返す既定の状態へ戻す。 */
void reset_launch_record()
{
    std::memset(&g_launch, 0, sizeof(g_launch));
    g_launch.result = CPLAT_OK;
}

/** 起動オプションの検証を通る値を作る。 */
cplat_session_process_options make_valid_options(const cplat_account_token *token)
{
    cplat_session_process_options options = {};

    options.session_id = make_id("2");
    options.token = token;

    return options;
}

/** セッション向けのトークンを作る。 */
cplat_account_token make_bound_token(const char *session_text, char **session_env)
{
    cplat_account_token token = {};

    token.session_bound = 1;
    token.bound_session = make_id(session_text);
    token.session_env = session_env;

    return token;
}

/** 代役の cplat_internal_account_token_create_from_uid() が受け取った uid。 */
uid_t g_token_factory_uid = 0;

/** 代役の cplat_internal_account_token_create_from_uid() の呼び出し回数。 */
int g_token_factory_calls = 0;

/** 代役の cplat_internal_account_token_create_from_uid() が返す結果コード。 */
int g_token_factory_result = CPLAT_OK;

/** sd_session_get_display() の mock の動作。":0" を、malloc した領域で返す。 */
int fake_get_display(const char *, int, const char *, const char *, char **display)
{
    *display = strdup(":0");

    return 0;
}

/** sd_session_get_display() の mock の動作。-ENOENT で失敗する。 */
int fake_get_display_enoent(const char *, int, const char *, const char *, char **)
{
    return -ENOENT;
}

/** 代役が返すトークンの元になる情報を、既定の値へ戻す。 */
void reset_token_factory()
{
    g_token_factory_uid = 0;
    g_token_factory_calls = 0;
    g_token_factory_result = CPLAT_OK;
}

/** トークンの session_env を、文字列の並びにして返す。NULL は空の並びにする。 */
std::vector<std::string> collect_session_env(const cplat_account_token *token)
{
    std::vector<std::string> entries;

    if (token->session_env != nullptr)
    {
        for (char *const *entry = token->session_env; *entry != nullptr; entry++)
        {
            entries.push_back(*entry);
        }
    }

    return entries;
}

} // namespace

/** 代役: uid から起動用のトークンを作る内部関数。受け取った uid を記録し、g_token_factory_result を返す。 */
extern "C" int cplat_internal_account_token_create_from_uid(uid_t uid, cplat_account_token **token_out,
                                                            cplat_error *detail_out)
{
    g_token_factory_calls++;
    g_token_factory_uid = uid;

    if (g_token_factory_result != CPLAT_OK)
    {
        if (detail_out != nullptr)
        {
            detail_out->domain = CPLAT_ERROR_DOMAIN_ERRNO;
            detail_out->result = g_token_factory_result;
            detail_out->code = 5UL;
        }

        return g_token_factory_result;
    }

    cplat_account_token *token = static_cast<cplat_account_token *>(cplat_calloc(1U, sizeof(*token)));

    token->uid = uid;
    token->gid = 100;
    token->name = cplat_strdup("alice");
    token->home = cplat_strdup("/home/alice");
    token->shell = cplat_strdup("/bin/sh");
    *token_out = token;

    return CPLAT_OK;
}

/** 代役: 子プロセスを起動する内部関数。受け取った引数を記録し、g_launch.result を返す。 */
extern "C" int cplat_internal_process_start_launch(const cplat_process_options *options,
                                                   const cplat_internal_process_launch *launch,
                                                   cplat_process **process_out, cplat_error *detail_out)
{
    g_launch.calls++;
    g_launch.options = options;
    g_launch.launch_is_null = (launch == nullptr) ? 1 : 0;
    if (launch != nullptr)
    {
        g_launch.launch = *launch;
    }
    g_launch.process_out_on_entry = *process_out;

    if (detail_out != nullptr)
    {
        detail_out->domain = CPLAT_ERROR_DOMAIN_ERRNO;
        detail_out->result = g_launch.result;
        detail_out->code = 7UL;
    }

    if (g_launch.result == CPLAT_OK)
    {
        *process_out = kFakeProcess;
    }

    return g_launch.result;
}

// user のクラスの 2 件と greeter のクラスの 1 件を、状態、フラグ、ユーザーつきで列挙できることの確認
TEST(sessionLinuxTest, enumerate_returns_user_and_greeter_sessions)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(
        make_session("2", "user", "active", 1000, 0)); // [状態] - user で active のセッション "2" を用意する。
    g_sessions.push_back(make_session("c1", "user", "online", 1001,
                                      1)); // [状態] - user で online かつリモートのセッション "c1" を用意する。
    g_sessions.push_back(
        make_session("c2", "greeter", "active", 120, 0)); // [状態] - greeter のセッション "c2" を用意する。
    cplat_session_info infos[8];
    fill_infos(infos, 8U);                                   // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                                      // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail();                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected_user_2 = make_user_id(1000U);  // [状態] - セッション "2" の期待するユーザーを作る。
    cplat_account_id expected_user_c1 = make_user_id(1001U); // [状態] - セッション "c1" の期待するユーザーを作る。
    cplat_account_id none_user = {};                         // [状態] - 未設定のユーザーを、ゼロ初期化で用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sd_get_sessions() が 1 回呼び出されること。
    EXPECT_CALL(mock_systemd, sd_get_sessions(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - sd_session_get_class() が 3 回呼び出されること。
    EXPECT_CALL(mock_systemd, sd_session_get_class(_, _, _, _, _)).Times(3);
    // [Pre-Assert確認_正常系] - greeter 以外のセッションのユーザーは問い合わせてよいこと。
    EXPECT_CALL(mock_systemd, sd_session_get_uid(_, _, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_正常系] - greeter のセッションのユーザーは問い合わせないこと。
    EXPECT_CALL(mock_systemd, sd_session_get_uid(_, _, _, StrEq("c2"), _)).Times(0);

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 8U, &count,
                                &detail); // [手順] - capacity に 8 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(3U, count);                        // [確認_正常系] - 件数が 3 であること。
    EXPECT_STREQ("2", infos[0].session_id.text); // [確認_正常系] - 1 件目の識別子が "2" であること。
    // [確認_正常系] - 1 件目の状態が CPLAT_SESSION_STATE_ACTIVE であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_ACTIVE, infos[0].state);
    EXPECT_EQ(0U, infos[0].flags); // [確認_正常系] - 1 件目のフラグが 0 であること。
    // [確認_正常系] - 1 件目のユーザーが uid 1000 の識別子であること。
    EXPECT_EQ(0, std::memcmp(&expected_user_2, &infos[0].user, sizeof(infos[0].user)));
    EXPECT_STREQ("c1", infos[1].session_id.text); // [確認_正常系] - 2 件目の識別子が "c1" であること。
    // [確認_正常系] - 2 件目の状態が CPLAT_SESSION_STATE_DISCONNECTED であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_DISCONNECTED, infos[1].state);
    // [確認_正常系] - 2 件目のフラグが CPLAT_SESSION_FLAG_REMOTE であること。
    EXPECT_EQ(CPLAT_SESSION_FLAG_REMOTE, infos[1].flags);
    // [確認_正常系] - 2 件目のユーザーが uid 1001 の識別子であること。
    EXPECT_EQ(0, std::memcmp(&expected_user_c1, &infos[1].user, sizeof(infos[1].user)));
    EXPECT_STREQ("c2", infos[2].session_id.text); // [確認_正常系] - 3 件目の識別子が "c2" であること。
    // [確認_正常系] - 3 件目の状態が CPLAT_SESSION_STATE_NO_USER であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_NO_USER, infos[2].state);
    EXPECT_EQ(0U, infos[2].flags); // [確認_正常系] - 3 件目のフラグが 0 であること。
    // [確認_正常系] - 3 件目のユーザーが未設定 (kind が NONE) であること。
    EXPECT_EQ(0, std::memcmp(&none_user, &infos[2].user, sizeof(infos[2].user)));
    EXPECT_TRUE(is_filled_info(infos[3])); // [確認_正常系] - 4 件目以降が書き換えられていないこと。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// online でも active でもない状態が OTHER になることの確認
TEST(sessionLinuxTest, enumerate_maps_unknown_state_to_other)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(
        make_session("4", "user", "closing", 1000, 0)); // [状態] - closing のセッション "4" を用意する。
    cplat_session_info infos[2];
    fill_infos(infos, 2U); // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;    // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 2U, &count, nullptr); // [手順] - detail_out に NULL を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);            // [確認_正常系] - 件数が 1 であること。
    // [確認_正常系] - 状態が CPLAT_SESSION_STATE_OTHER であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_OTHER, infos[0].state);
}

// manager のクラスのセッションを結果に含めないことの確認
TEST(sessionLinuxTest, enumerate_excludes_manager_class)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - user のセッション "2" を用意する。
    g_sessions.push_back(
        make_session("c9", "manager", "active", 1000, 0)); // [状態] - manager のセッション "c9" を用意する。
    cplat_session_info infos[4];
    fill_infos(infos, 4U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - manager 以外のセッションの状態は問い合わせてよいこと。
    EXPECT_CALL(mock_systemd, sd_session_get_state(_, _, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_正常系] - manager のセッションの状態は問い合わせないこと。
    EXPECT_CALL(mock_systemd, sd_session_get_state(_, _, _, StrEq("c9"), _)).Times(0);

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 4U, &count,
                                &detail); // [手順] - capacity に 4 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);                        // [確認_正常系] - 件数が 1 であること (manager を含まない)。
    EXPECT_STREQ("2", infos[0].session_id.text); // [確認_正常系] - 1 件目の識別子が "2" であること。
    EXPECT_TRUE(is_filled_info(infos[1]));       // [確認_正常系] - 2 件目が書き換えられていないこと。
    EXPECT_EQ(CPLAT_OK, detail.result);          // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// 64 文字の ID のセッションを結果に含めないことの確認
TEST(sessionLinuxTest, enumerate_excludes_session_id_that_does_not_fit)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    std::string long_id(64U, 'a');       // [状態] - 'a' が 64 文字の ID を用意する。
    g_sessions.clear();
    g_sessions.push_back(
        make_session(long_id.c_str(), "user", "active", 1000, 0)); // [状態] - 64 文字の ID のセッションを用意する。
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - user のセッション "2" を用意する。
    cplat_session_info infos[4];
    fill_infos(infos, 4U); // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;    // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 長すぎない ID のセッションのクラスは問い合わせてよいこと。
    EXPECT_CALL(mock_systemd, sd_session_get_class(_, _, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_正常系] - 64 文字の ID のセッションのクラスは問い合わせないこと。
    EXPECT_CALL(mock_systemd, sd_session_get_class(_, _, _, StrEq(long_id.c_str()), _)).Times(0);

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 4U, &count, nullptr); // [手順] - capacity に 4 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);                        // [確認_正常系] - 件数が 1 であること (64 文字の ID を含まない)。
    EXPECT_STREQ("2", infos[0].session_id.text); // [確認_正常系] - 1 件目の識別子が "2" であること。
    EXPECT_TRUE(is_filled_info(infos[1]));       // [確認_正常系] - 2 件目が書き換えられていないこと。
}

// 63 文字の ID のセッションを結果に含めることの確認
TEST(sessionLinuxTest, enumerate_includes_session_id_with_63_characters)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    std::string max_id(63U, 'b');        // [状態] - 'b' が 63 文字の ID を用意する。
    g_sessions.clear();
    g_sessions.push_back(
        make_session(max_id.c_str(), "user", "active", 1000, 0)); // [状態] - 63 文字の ID のセッションを用意する。
    cplat_session_info infos[2];
    fill_infos(infos, 2U); // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;    // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 2U, &count, nullptr); // [手順] - capacity に 2 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                        // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);                                   // [確認_正常系] - 件数が 1 であること。
    EXPECT_STREQ(max_id.c_str(), infos[0].session_id.text); // [確認_正常系] - 識別子が 63 文字の ID であること。
}

// capacity が足りない場合に capacity 件を格納して BUFFER_TOO_SMALL を返し、総数を返すことの確認
TEST(sessionLinuxTest, enumerate_returns_buffer_too_small_and_total_count)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - セッション "2" を用意する。
    g_sessions.push_back(make_session("3", "user", "online", 1001, 0)); // [状態] - セッション "3" を用意する。
    g_sessions.push_back(make_session("4", "user", "online", 1002, 0)); // [状態] - セッション "4" を用意する。
    cplat_session_info infos[4];
    fill_infos(infos, 4U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 2U, &count, &detail); // [手順] - capacity に 2 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ(3U, count);                        // [確認_異常系] - 件数が総数の 3 であること。
    EXPECT_STREQ("2", infos[0].session_id.text); // [確認_異常系] - 1 件目の識別子が "2" であること。
    EXPECT_STREQ("3", infos[1].session_id.text); // [確認_異常系] - 2 件目の識別子が "3" であること。
    EXPECT_TRUE(is_filled_info(infos[2]));       // [確認_異常系] - 3 件目が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// capacity が 0 で sessions_out が NULL の場合に、総数だけを返すことの確認
TEST(sessionLinuxTest, enumerate_returns_total_count_when_capacity_is_zero_and_sessions_is_null)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - セッション "2" を用意する。
    g_sessions.push_back(make_session("3", "user", "online", 1001, 0)); // [状態] - セッション "3" を用意する。
    size_t count = 99U; // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        nullptr, 0U, &count,
        nullptr); // [手順] - sessions_out に NULL、capacity に 0 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ(2U, count); // [確認_異常系] - 件数が総数の 2 であること。
}

// セッションがなく、capacity が 0 で sessions_out が NULL の場合に CPLAT_OK と 0 件を返すことの確認
TEST(sessionLinuxTest, enumerate_returns_ok_and_zero_when_no_sessions_and_capacity_is_zero)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();                  // [状態] - セッションを 0 件にする。
    size_t count = 99U;                  // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        nullptr, 0U, &count,
        nullptr); // [手順] - sessions_out に NULL、capacity に 0 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0U, count);            // [確認_正常系] - 件数が 0 であること。
}

// sd_get_sessions() が失敗した場合に、結果コードと詳細を報告することの確認
TEST(sessionLinuxTest, enumerate_reports_error_when_get_sessions_fails)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    cplat_session_info infos[2];
    fill_infos(infos, 2U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_get_sessions() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_get_sessions() から -ENOENT を返す。
    EXPECT_CALL(mock_systemd, sd_get_sessions(_, _, _, _)).WillOnce(Invoke(fake_get_sessions_enoent));

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 2U, &count, &detail); // [手順] - cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が errno ENOENT に対応する CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    EXPECT_EQ(99U, count);                 // [確認_異常系] - 件数が書き換えられていないこと。
    EXPECT_TRUE(is_filled_info(infos[0])); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    EXPECT_EQ(static_cast<unsigned long>(ENOENT), detail.code); // [確認_異常系] - 詳細の値が ENOENT であること。
}

// sd_session_get_uid() が失敗したセッションのユーザーが NONE になることの確認
TEST(sessionLinuxTest, enumerate_sets_user_none_when_get_uid_fails)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - セッション "2" を用意する。
    g_sessions.back().uid_result = -ENODATA; // [状態] - セッション "2" の uid の取得を失敗させる。
    cplat_session_info infos[2];
    fill_infos(infos, 2U);           // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;              // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_account_id none_user = {}; // [状態] - 未設定のユーザーを、ゼロ初期化で用意する。

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 2U, &count, nullptr); // [手順] - cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);                        // [確認_正常系] - 件数が 1 であること (セッションは含める)。
    EXPECT_STREQ("2", infos[0].session_id.text); // [確認_正常系] - 識別子が "2" であること。
    // [確認_正常系] - 状態が CPLAT_SESSION_STATE_ACTIVE であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_ACTIVE, infos[0].state);
    // [確認_正常系] - ユーザーが未設定 (kind が NONE) であること。
    EXPECT_EQ(0, std::memcmp(&none_user, &infos[0].user, sizeof(infos[0].user)));
}

// count_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionLinuxTest, enumerate_returns_invalid_argument_when_count_out_is_null)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    cplat_session_info infos[2];
    fill_infos(infos, 2U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_get_sessions() が呼び出されないこと。
    EXPECT_CALL(mock_systemd, sd_get_sessions(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 2U, nullptr, &detail); // [手順] - count_out に NULL を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_info(infos[0])); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// capacity が 0 でないのに sessions_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionLinuxTest, enumerate_returns_invalid_argument_when_sessions_out_is_null_and_capacity_is_not_zero)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    size_t count = 99U;                  // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_get_sessions() が呼び出されないこと。
    EXPECT_CALL(mock_systemd, sd_get_sessions(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_enumerate(
        nullptr, 1U, &count,
        nullptr); // [手順] - sessions_out に NULL、capacity に 1 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(99U, count); // [確認_異常系] - 件数が書き換えられていないこと。
}

// アクティブなコンソールのセッションを取得できることの確認
TEST(sessionLinuxTest, get_active_console_returns_active_session)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;       // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);        // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_active_result = 0;                       // [状態] - sd_seat_get_active() を成功させる。
    g_active_session = "c1";                   // [状態] - アクティブなセッションを "c1" にする。
    cplat_session_id id = make_filled_id();    // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_session_id expected = make_id("c1"); // [状態] - 期待する識別子を作る。
    cplat_error detail = make_dirty_detail();  // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sd_seat_get_active() が seat0 を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_systemd, sd_seat_get_active(_, _, _, StrEq("seat0"), _, _)).Times(1);

    // Act
    int actual_ret =
        cplat_session_get_active_console(&id, &detail); // [手順] - cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が "c1" で、残りが 0 であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// sd_seat_get_active() が -ENXIO を返す場合に NOT_FOUND を返し、errno を記録することの確認
TEST(sessionLinuxTest, get_active_console_returns_not_found_when_seat_get_active_returns_enxio)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;      // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);       // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_active_result = -ENXIO;                 // [状態] - sd_seat_get_active() を -ENXIO で失敗させる。
    g_active_session = nullptr;               // [状態] - アクティブなセッションをなしにする。
    cplat_session_id id = make_filled_id();   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_session_get_active_console(&id, &detail); // [手順] - cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    EXPECT_EQ(static_cast<unsigned long>(ENXIO), detail.code); // [確認_異常系] - 詳細の値が ENXIO であること。
}

// sd_seat_get_active() が -ENODATA を返す場合に NOT_FOUND を返すことの確認
TEST(sessionLinuxTest, get_active_console_returns_not_found_when_seat_get_active_returns_enodata)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;      // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);       // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_active_result = -ENODATA;               // [状態] - sd_seat_get_active() を -ENODATA で失敗させる。
    g_active_session = nullptr;               // [状態] - アクティブなセッションをなしにする。
    cplat_session_id id = make_filled_id();   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_session_get_active_console(&id, &detail); // [手順] - cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(static_cast<unsigned long>(ENODATA), detail.code); // [確認_異常系] - 詳細の値が ENODATA であること。
}

// sd_seat_get_active() が成功してもセッションがない場合に NOT_FOUND を返すことの確認
TEST(sessionLinuxTest, get_active_console_returns_not_found_when_no_active_session)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;    // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);     // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_active_result = 0;                    // [状態] - sd_seat_get_active() を成功させる。
    g_active_session = nullptr;             // [状態] - アクティブなセッションをなしにする。
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_session_get_active_console(
        &id, nullptr); // [手順] - detail_out に NULL を指定して cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
}

// sd_seat_get_active() がほかの errno で失敗した場合に、errno に対応する結果コードを返すことの確認
TEST(sessionLinuxTest, get_active_console_reports_errno_when_seat_get_active_fails)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;      // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);       // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_active_result = -EACCES;                // [状態] - sd_seat_get_active() を -EACCES で失敗させる。
    g_active_session = nullptr;               // [状態] - アクティブなセッションをなしにする。
    cplat_session_id id = make_filled_id();   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_session_get_active_console(&id, &detail); // [手順] - cplat_session_get_active_console() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が errno EACCES に対応する CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);
    EXPECT_EQ(static_cast<unsigned long>(EACCES), detail.code); // [確認_異常系] - 詳細の値が EACCES であること。
}

// 出力先が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionLinuxTest, get_active_console_returns_invalid_argument_when_output_is_null)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;      // [状態] - systemd の mock を用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_seat_get_active() が呼び出されないこと。
    EXPECT_CALL(mock_systemd, sd_seat_get_active(_, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_get_active_console(
        nullptr, &detail); // [手順] - session_id_out に NULL を指定して cplat_session_get_active_console() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// token_open_user の LIMITED が、セッションのユーザーのトークンへ、セッションの環境変数の 4 変数を持たせることの確認
TEST(sessionLinuxTest, token_open_user_returns_token_with_session_env_when_limited)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - user のセッション "2" を用意する。
    reset_token_factory();                                              // [状態] - トークンを作る代役を初期化する。
    cplat_session_id session_id = make_id("2");                         // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = nullptr;                               // [状態] - 出力先を用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - セッション "2" の sd_session_get_class() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_session_get_class() は、"user" を返す。
    EXPECT_CALL(mock_systemd, sd_session_get_class(_, _, _, StrEq("2"), _)).WillOnce(Invoke(fake_get_class));
    // [Pre-Assert確認_正常系] - セッション "2" の sd_session_get_display() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_session_get_display() は、":0" を返す。
    EXPECT_CALL(mock_systemd, sd_session_get_display(_, _, _, StrEq("2"), _)).WillOnce(Invoke(fake_get_display));

    // Act
    int actual_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, &token,
        &detail); // [手順] - LIMITED を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);           // [確認_正常系] - 出力先が NULL でないこと。
    EXPECT_EQ(1, g_token_factory_calls); // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(static_cast<uid_t>(1000), g_token_factory_uid); // [確認_正常系] - 代役へ渡る uid が 1000 であること。
    std::vector<std::string> env = collect_session_env(token);
    ASSERT_EQ(4U, env.size());                           // [確認_正常系] - セッションの環境変数が 4 個であること。
    EXPECT_EQ("XDG_SESSION_ID=2", env[0]);               // [確認_正常系] - 1 個目が XDG_SESSION_ID=2 であること。
    EXPECT_EQ("XDG_RUNTIME_DIR=/run/user/1000", env[1]); // [確認_正常系] - 2 個目が XDG_RUNTIME_DIR であること。
    // [確認_正常系] - 3 個目が DBUS_SESSION_BUS_ADDRESS であること。
    EXPECT_EQ("DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus", env[2]);
    EXPECT_EQ("DISPLAY=:0", env[3]);              // [確認_正常系] - 4 個目が DISPLAY=:0 であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。

    // Post
    cplat_account_token_dispose(token); // [後始末] - トークンを破棄する。
}

// sd_session_get_display() が失敗した場合に、DISPLAY を除く 3 変数を持たせることの確認
TEST(sessionLinuxTest, token_open_user_omits_display_when_get_display_fails)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("c1", "user", "active", 1001, 0)); // [状態] - user のセッション "c1" を用意する。
    reset_token_factory();                                               // [状態] - トークンを作る代役を初期化する。
    cplat_session_id session_id = make_id("c1"); // [状態] - セッション "c1" の識別子を用意する。
    cplat_account_token *token = nullptr;        // [状態] - 出力先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - セッション "c1" の sd_session_get_class() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_session_get_class() は、"user" を返す。
    EXPECT_CALL(mock_systemd, sd_session_get_class(_, _, _, StrEq("c1"), _)).WillOnce(Invoke(fake_get_class));
    // [Pre-Assert確認_正常系] - セッション "c1" の sd_session_get_display() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_session_get_display() は、-ENOENT を返す。
    EXPECT_CALL(mock_systemd, sd_session_get_display(_, _, _, StrEq("c1"), _))
        .WillOnce(Invoke(fake_get_display_enoent));

    // Act
    int actual_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, &token,
        nullptr); // [手順] - LIMITED を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);       // [確認_正常系] - 出力先が NULL でないこと。
    std::vector<std::string> env = collect_session_env(token);
    ASSERT_EQ(3U, env.size());                           // [確認_正常系] - セッションの環境変数が 3 個であること。
    EXPECT_EQ("XDG_SESSION_ID=c1", env[0]);              // [確認_正常系] - 1 個目が XDG_SESSION_ID=c1 であること。
    EXPECT_EQ("XDG_RUNTIME_DIR=/run/user/1001", env[1]); // [確認_正常系] - 2 個目が XDG_RUNTIME_DIR であること。
    // [確認_正常系] - 3 個目が DBUS_SESSION_BUS_ADDRESS であること。
    EXPECT_EQ("DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1001/bus", env[2]);
    EXPECT_STREQ("c1", token->bound_session.text); // [確認_正常系] - bound_session が "c1" であること。

    // Post
    cplat_account_token_dispose(token); // [後始末] - トークンを破棄する。
}

// token_open_user が、ELEVATED で UNSUPPORTED を返し、OS の問い合わせをせず、出力先を NULL にすることの確認
TEST(sessionLinuxTest, token_open_user_returns_unsupported_when_elevated)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;        // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);         // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    reset_token_factory();                      // [状態] - トークンを作る代役を初期化する。
    cplat_session_id session_id = make_id("2"); // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_session_get_uid() が呼び出されないこと。
    EXPECT_CALL(mock_systemd, sd_session_get_uid(_, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED, &token,
        &detail); // [手順] - ELEVATED を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(nullptr, token);                    // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_token_factory_calls);          // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// sd_session_get_uid() が -ENXIO を返す場合に NOT_FOUND を返し、errno を記録することの確認
TEST(sessionLinuxTest, token_open_user_returns_not_found_when_get_uid_returns_enxio)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - user のセッション "2" を用意する。
    g_sessions[0].uid_result = -ENXIO;          // [状態] - sd_session_get_uid() を -ENXIO で失敗させる。
    reset_token_factory();                      // [状態] - トークンを作る代役を初期化する。
    cplat_session_id session_id = make_id("2"); // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, &token,
        &detail); // [手順] - LIMITED を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_token_factory_calls);        // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    EXPECT_EQ(static_cast<unsigned long>(ENXIO), detail.code); // [確認_異常系] - 詳細の値が ENXIO であること。
}

// greeter のセッションで NOT_FOUND を返し、トークンを作らず、詳細をクリアすることの確認
TEST(sessionLinuxTest, token_open_user_returns_not_found_when_session_is_greeter)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(
        make_session("c3", "greeter", "active", 120, 0)); // [状態] - greeter のセッション "c3" を用意する。
    reset_token_factory();                                // [状態] - トークンを作る代役を初期化する。
    cplat_session_id session_id = make_id("c3");          // [状態] - セッション "c3" の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_session_get_display() が呼び出されないこと。
    EXPECT_CALL(mock_systemd, sd_session_get_display(_, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, &token,
        &detail); // [手順] - LIMITED を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_token_factory_calls);        // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// トークンを作る内部関数が失敗した場合に、その結果と詳細を返すことの確認
TEST(sessionLinuxTest, token_open_user_propagates_failure_of_token_creation)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd; // [状態] - systemd の mock を用意する。
    install_fake_systemd(mock_systemd);  // [状態] - sd-login の mock を、偽のセッションを返す動作にする。
    g_sessions.clear();
    g_sessions.push_back(make_session("2", "user", "active", 1000, 0)); // [状態] - user のセッション "2" を用意する。
    reset_token_factory();                                              // [状態] - トークンを作る代役を初期化する。
    g_token_factory_result = CPLAT_ERR_NOT_FOUND; // [状態] - 代役を CPLAT_ERR_NOT_FOUND で失敗させる。
    cplat_session_id session_id = make_id("2");   // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, &token,
        &detail); // [手順] - LIMITED を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                          // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(1, g_token_factory_calls);                // [確認_異常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain); // [確認_異常系] - 代役が記録した詳細のドメインが保たれること。
    EXPECT_EQ(5UL, detail.code);                        // [確認_異常系] - 代役が記録した詳細の値が保たれること。
}

// token_open_user の引数が不正な場合に INVALID_ARGUMENT を返し、出力先を書き換えないことの確認
TEST(sessionLinuxTest, token_open_user_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    cplat_session_id session_id = make_id("2"); // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_account_token *const original = token; // [状態] - 出力先の元の値を控える。

    // Act
    int null_session_ret = cplat_session_token_open_user(
        nullptr, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_token_open_user() を呼び出す。
    int bad_elevation_ret = cplat_session_token_open_user(
        &session_id, static_cast<cplat_session_token_elevation>(0), &token,
        nullptr); // [手順] - elevation に未定義の値 0 を指定して cplat_session_token_open_user() を呼び出す。
    int null_token_ret = cplat_session_token_open_user(
        &session_id, CPLAT_SESSION_TOKEN_ELEVATION_LIMITED, nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_session_ret);
    // [確認_異常系] - elevation が未定義の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_elevation_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
    EXPECT_EQ(original, token); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// token_logon が、引数の検証の後に UNSUPPORTED を返し、出力先を NULL にすることの確認
TEST(sessionLinuxTest, token_logon_returns_unsupported_after_validation)
{
    // Arrange
    cplat_session_id session_id = make_id("2"); // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_token_logon(&session_id, "alice", "secret", &token,
                                               &detail); // [手順] - cplat_session_token_logon() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(nullptr, token);                    // [確認_異常系] - 出力先が NULL になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// token_logon の引数が不正な場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionLinuxTest, token_logon_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    cplat_session_id session_id = make_id("2"); // [状態] - セッション "2" の識別子を用意する。
    cplat_account_token *token = nullptr;       // [状態] - 出力先を用意する。

    // Act
    int null_session_ret = cplat_session_token_logon(
        nullptr, "alice", "secret", &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_token_logon() を呼び出す。
    int null_name_ret =
        cplat_session_token_logon(&session_id, nullptr, "secret", &token,
                                  nullptr); // [手順] - name に NULL を指定して cplat_session_token_logon() を呼び出す。
    int empty_name_ret = cplat_session_token_logon(
        &session_id, "", "secret", &token,
        nullptr); // [手順] - name に空文字列を指定して cplat_session_token_logon() を呼び出す。
    int null_password_ret = cplat_session_token_logon(
        &session_id, "alice", nullptr, &token,
        nullptr); // [手順] - password に NULL を指定して cplat_session_token_logon() を呼び出す。
    int null_token_ret = cplat_session_token_logon(
        &session_id, "alice", "secret", nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_token_logon() を呼び出す。

    // Assert
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_session_ret);
    // [確認_異常系] - name が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_name_ret);
    // [確認_異常系] - name が空の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_name_ret);
    // [確認_異常系] - password が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_password_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
}

// token_from_id が、引数の検証の後に UNSUPPORTED を返し、出力先を NULL にすることの確認
TEST(sessionLinuxTest, token_from_id_returns_unsupported_after_validation)
{
    // Arrange
    cplat_session_id session_id = make_id("2");     // [状態] - セッション "2" の識別子を用意する。
    cplat_account_id user_id = make_user_id(1000U); // [状態] - uid 1000 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_token_from_id(&session_id, &user_id, &token,
                                                 &detail); // [手順] - cplat_session_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(nullptr, token);                    // [確認_異常系] - 出力先が NULL になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// token_from_id の引数が不正な場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionLinuxTest, token_from_id_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    cplat_session_id session_id = make_id("2");     // [状態] - セッション "2" の識別子を用意する。
    cplat_account_id user_id = make_user_id(1000U); // [状態] - uid 1000 の識別子を用意する。
    cplat_account_token *token = nullptr;           // [状態] - 出力先を用意する。

    // Act
    int null_session_ret = cplat_session_token_from_id(
        nullptr, &user_id, &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_token_from_id() を呼び出す。
    int null_id_ret = cplat_session_token_from_id(
        &session_id, nullptr, &token,
        nullptr); // [手順] - id に NULL を指定して cplat_session_token_from_id() を呼び出す。
    int null_token_ret = cplat_session_token_from_id(
        &session_id, &user_id, nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_token_from_id() を呼び出す。

    // Assert
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_session_ret);
    // [確認_異常系] - id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_id_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
}

// token_from_id の id がユーザー以外の種別の場合に、Windows と同じく INVALID_ARGUMENT を返すことの確認
TEST(sessionLinuxTest, token_from_id_returns_invalid_argument_when_id_is_not_user)
{
    // Arrange
    cplat_session_id session_id = make_id("2");      // [状態] - セッション "2" の識別子を用意する。
    cplat_account_id group_id = make_user_id(1000U); // [状態] - id 1000 の識別子を用意する。
    group_id.kind = CPLAT_ACCOUNT_KIND_GROUP;        // [状態] - 種別を GROUP にする。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_token_from_id(
        &session_id, &group_id, &token,
        &detail); // [手順] - GROUP の識別子を指定して cplat_session_token_from_id() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - 検証で失敗し、出力先が書き換えられないこと。
    EXPECT_EQ(reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U)), token);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
}

// process_start が、launch の各項目と options->process を内部関数へ渡し、プロセスと結果コードを伝えることの確認
TEST(sessionLinuxTest, process_start_passes_launch_and_returns_process_when_succeeds)
{
    // Arrange
    reset_launch_record(); // [状態] - 内部関数の代役の記録を初期化する。
    char env_entry_1[] = "XDG_SESSION_ID=2";
    char env_entry_2[] = "DISPLAY=:0";
    char *session_env[] = {env_entry_1, env_entry_2, nullptr}; // [状態] - トークンのセッションの環境変数を用意する。
    cplat_account_token token =
        make_bound_token("2", session_env); // [状態] - セッション "2" 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    options.process.working_directory = "/tmp"; // [状態] - options->process が渡ることを見分ける値を設定する。
    cplat_process *process = kDirtyProcess;     // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail();   // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_session_process_start(&options, &process, &detail); // [手順] - cplat_session_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);               // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);                  // [確認_正常系] - 代役が 1 回呼び出されること。
    EXPECT_EQ(0, g_launch.launch_is_null);         // [確認_正常系] - 代役へ launch が渡ること。
    EXPECT_EQ(&options.process, g_launch.options); // [確認_正常系] - 代役へ options->process が渡ること。
    // [確認_正常系] - launch.token がオプションのトークンであること。
    EXPECT_EQ(static_cast<const cplat_account_token *>(&token), g_launch.launch.token);
    // [確認_正常系] - launch.load_user_environment が 1 であること。
    EXPECT_EQ(1, g_launch.launch.load_user_environment);
    EXPECT_EQ(0, g_launch.launch.allow_token_fallback); // [確認_正常系] - launch.allow_token_fallback が 0 であること。
    EXPECT_EQ(nullptr, g_launch.launch.desktop);        // [確認_正常系] - launch.desktop が NULL であること。
    // [確認_正常系] - launch.session_env がトークンの配列であること。
    EXPECT_EQ(static_cast<char *const *>(session_env), g_launch.launch.session_env);
    EXPECT_EQ(nullptr, g_launch.process_out_on_entry); // [確認_正常系] - 代役の呼び出し時点で出力先が NULL であること。
    EXPECT_EQ(kFakeProcess, process);                  // [確認_正常系] - 出力先が代役の返したプロセスであること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain); // [確認_正常系] - 詳細のドメインが代役の設定した値であること。
    EXPECT_EQ(7UL, detail.code);                        // [確認_正常系] - 詳細のコードが代役の設定した値であること。
}

// NO_USER_ENVIRONMENT の指定で、launch.load_user_environment が 0、launch.session_env が NULL になることの確認
TEST(sessionLinuxTest, process_start_disables_user_environment_when_flag_is_set)
{
    // Arrange
    reset_launch_record(); // [状態] - 内部関数の代役の記録を初期化する。
    char env_entry[] = "XDG_SESSION_ID=2";
    char *session_env[] = {env_entry, nullptr}; // [状態] - トークンのセッションの環境変数を用意する。
    cplat_account_token token =
        make_bound_token("2", session_env); // [状態] - セッション "2" 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    options.flags = CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT;     // [状態] - NO_USER_ENVIRONMENT を指定する。
    cplat_process *process = nullptr;                                   // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_session_process_start(
        &options, &process,
        nullptr); // [手順] - detail_out に NULL を指定して cplat_session_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);    // [確認_正常系] - 代役が 1 回呼び出されること。
    // [確認_正常系] - launch.load_user_environment が 0 であること。
    EXPECT_EQ(0, g_launch.launch.load_user_environment);
    EXPECT_EQ(nullptr, g_launch.launch.session_env); // [確認_正常系] - launch.session_env が NULL であること。
    // [確認_正常系] - launch.token がオプションのトークンであること。
    EXPECT_EQ(static_cast<const cplat_account_token *>(&token), g_launch.launch.token);
    EXPECT_EQ(0, g_launch.launch.allow_token_fallback); // [確認_正常系] - launch.allow_token_fallback が 0 であること。
}

// トークンが session_env を持たない場合に、launch.session_env が NULL になることの確認
TEST(sessionLinuxTest, process_start_passes_null_session_env_when_token_has_none)
{
    // Arrange
    reset_launch_record(); // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token =
        make_bound_token("2", nullptr); // [状態] - 環境変数を持たない、セッション "2" 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    cplat_process *process = nullptr;                                   // [状態] - 出力先を用意する。

    // Act
    int actual_ret =
        cplat_session_process_start(&options, &process, nullptr); // [手順] - cplat_session_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                 // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);                    // [確認_正常系] - 代役が 1 回呼び出されること。
    EXPECT_EQ(nullptr, g_launch.launch.session_env); // [確認_正常系] - launch.session_env が NULL であること。
}

// 内部関数の失敗の結果コードと詳細が、そのまま伝わり、出力先が NULL のままであることの確認
TEST(sessionLinuxTest, process_start_propagates_failure_of_launch)
{
    // Arrange
    reset_launch_record();                     // [状態] - 内部関数の代役の記録を初期化する。
    g_launch.result = CPLAT_ERR_OUT_OF_MEMORY; // [状態] - 代役が CPLAT_ERR_OUT_OF_MEMORY を返すようにする。
    cplat_account_token token = make_bound_token("2", nullptr); // [状態] - セッション "2" 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    cplat_process *process = kDirtyProcess;   // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_session_process_start(&options, &process, &detail); // [手順] - cplat_session_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);    // [確認_異常系] - 戻り値が代役の結果コードであること。
    EXPECT_EQ(1, g_launch.calls);                      // [確認_異常系] - 代役が 1 回呼び出されること。
    EXPECT_EQ(nullptr, process);                       // [確認_異常系] - 出力先が NULL であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, detail.result); // [確認_異常系] - 詳細の結果コードが代役の設定した値であること。
}

// process_start の引数が不正な場合に INVALID_ARGUMENT を返し、出力先を書き換えず、代役を呼ばないことの確認
TEST(sessionLinuxTest, process_start_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    reset_launch_record();                                      // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token = make_bound_token("2", nullptr); // [状態] - セッション "2" 向けのトークンを用意する。
    cplat_session_process_options valid = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    cplat_session_process_options null_token = valid; // [状態] - token を NULL にした起動オプションを用意する。
    null_token.token = nullptr;
    cplat_session_process_options bad_pad = valid; // [状態] - pad を 1 にした起動オプションを用意する。
    bad_pad.pad = 1U;
    cplat_session_process_options bad_flags = valid; // [状態] - 未定義のビットを立てた起動オプションを用意する。
    bad_flags.flags = 0x00000002U;
    cplat_session_process_options has_desktop = valid; // [状態] - desktop を指定した起動オプションを用意する。
    has_desktop.desktop = "winsta0\\default";
    cplat_session_process_options has_identity =
        valid; // [状態] - process.identity を非ゼロにした起動オプションを用意する。
    has_identity.process.identity.kind = CPLAT_PROCESS_IDENTITY_TOKEN;
    cplat_process *process = kDirtyProcess; // [状態] - 出力先へ、書き換わったことが分かる値を入れる。

    // Act
    int null_options_ret = cplat_session_process_start(
        nullptr, &process, nullptr); // [手順] - options に NULL を指定して cplat_session_process_start() を呼び出す。
    int null_process_ret = cplat_session_process_start(
        &valid, nullptr, nullptr); // [手順] - process_out に NULL を指定して cplat_session_process_start() を呼び出す。
    int null_token_ret = cplat_session_process_start(
        &null_token, &process,
        nullptr); // [手順] - token が NULL の起動オプションで cplat_session_process_start() を呼び出す。
    int bad_pad_ret = cplat_session_process_start(
        &bad_pad, &process,
        nullptr); // [手順] - pad が 0 でない起動オプションで cplat_session_process_start() を呼び出す。
    int bad_flags_ret = cplat_session_process_start(
        &bad_flags, &process,
        nullptr); // [手順] - 未定義のビットがある起動オプションで cplat_session_process_start() を呼び出す。
    int has_desktop_ret = cplat_session_process_start(
        &has_desktop, &process,
        nullptr); // [手順] - desktop が NULL でない起動オプションで cplat_session_process_start() を呼び出す。
    int has_identity_ret = cplat_session_process_start(
        &has_identity, &process,
        nullptr); // [手順] - process.identity がゼロでない起動オプションで cplat_session_process_start() を呼び出す。

    // Assert
    // [確認_異常系] - options が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_options_ret);
    // [確認_異常系] - process_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_process_ret);
    // [確認_異常系] - token が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
    // [確認_異常系] - pad が 0 でない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_pad_ret);
    // [確認_異常系] - flags に未定義のビットがある場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_flags_ret);
    // [確認_異常系] - Linux で desktop が NULL でない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, has_desktop_ret);
    // [確認_異常系] - process.identity がゼロでない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, has_identity_ret);
    EXPECT_EQ(kDirtyProcess, process); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(0, g_launch.calls);      // [確認_異常系] - 代役が呼び出されないこと。
}

// セッション向けでないトークンと別のセッション向けのトークンで PERMISSION_DENIED を返し、代役を呼ばないことの確認
TEST(sessionLinuxTest, process_start_returns_permission_denied_when_token_is_not_bound_to_session)
{
    // Arrange
    reset_launch_record(); // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token unbound_token =
        {}; // [状態] - セッション向けの印を持たないトークン (cplat_account_token_* で得たもの) を用意する。
    cplat_account_token other_token =
        make_bound_token("3", nullptr); // [状態] - セッション "3" 向けのトークンを用意する。
    cplat_session_process_options unbound =
        make_valid_options(&unbound_token); // [状態] - 印のないトークンの起動オプションを用意する。
    cplat_session_process_options other = make_valid_options(
        &other_token); // [状態] - セッション "2" へ、セッション "3" 向けのトークンを指定した起動オプションを用意する。
    cplat_process *process = kDirtyProcess;   // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int unbound_ret = cplat_session_process_start(
        &unbound, &process, &detail); // [手順] - 印のないトークンで cplat_session_process_start() を呼び出す。
    cplat_error unbound_detail = detail;
    detail = make_dirty_detail();
    int other_ret = cplat_session_process_start(
        &other, &process,
        &detail); // [手順] - 別のセッション向けのトークンで cplat_session_process_start() を呼び出す。

    // Assert
    // [確認_異常系] - 印のないトークンの場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, unbound_ret);
    // [確認_異常系] - 印のないトークンの場合の詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, unbound_detail.domain);
    // [確認_異常系] - 別のセッション向けのトークンの場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_ret);
    // [確認_異常系] - 別のセッション向けのトークンの場合の詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(nullptr, process);  // [確認_異常系] - 出力先が NULL であること。
    EXPECT_EQ(0, g_launch.calls); // [確認_異常系] - 代役が呼び出されないこと。
}
