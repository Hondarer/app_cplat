#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_transport.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>
#include <mock_cplat.h>

#include "../cplat_ipc_test_endpoint_name.h"
#include "../cplat_ipc_test_peer_inject.h"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#if defined(PLATFORM_LINUX)
    #include <unistd.h>
#endif

using testing::_;
using testing::DoAll;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StartsWith;
using testing::StrEq;

namespace
{

// 列挙型の定義にない値 (99) を、-Wconversion の警告を出さずに作る。
template <typename E> E out_of_range_enum()
{
    static_assert(sizeof(E) == sizeof(int), "列挙型は int と同じ大きさであること");
    const int value = 99;
    E result;
    std::memcpy(&result, &value, sizeof(result));

    return result;
}

// 偽の conn_get_peer_user が返す結果と、呼び出しの記録。
struct FakePeer
{
    const cplat_ipc_internal_transport_conn *last_conn;
    int rc;
    int calls;
    cplat_account_id id;
    int pad; // 明示的なアラインメント。
};

FakePeer g_peer{};

// 偽の接続の実体。アドレスだけを使う。
int g_fake_conn_token = 0;

cplat_ipc_internal_transport_conn *fake_conn()
{
    return reinterpret_cast<cplat_ipc_internal_transport_conn *>(&g_fake_conn_token);
}

// 結果コードが失敗の場合も識別子を書き込み、結果コードを見ない実装を検出できるようにする。
int fake_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out, cplat_error *detail_out)
{
    (void)detail_out;
    g_peer.calls++;
    g_peer.last_conn = conn;
    *id_out = g_peer.id;

    return g_peer.rc;
}

// 接続相手のユーザーの取得だけを差し替えた操作の表を返す。
cplat_ipc_internal_transport_ops fake_peer_ops()
{
    cplat_ipc_internal_transport_ops ops{};
    ops.conn_get_peer_user = fake_conn_get_peer_user;

    return ops;
}

// 詳細エラーが、errno の値 code を記録しているかを返す。
bool is_errno_detail(const cplat_error &detail, int code)
{
    return (detail.domain == CPLAT_ERROR_DOMAIN_ERRNO) && (detail.code == static_cast<unsigned long>(code));
}

// 共通サービス空間の、サーバーのユーザーが server_user の解決済みエンドポイントを返す。
cplat_ipc_internal_resolved_endpoint system_resolved_endpoint(const cplat_account_id &server_user)
{
    cplat_ipc_internal_resolved_endpoint resolved{};
    resolved.scope = CPLAT_IPC_SCOPE_SYSTEM;
    resolved.server_user = server_user;

    return resolved;
}

// 同一ユーザー空間の解決済みエンドポイントを返す。
cplat_ipc_internal_resolved_endpoint user_resolved_endpoint()
{
    cplat_ipc_internal_resolved_endpoint resolved{};
    resolved.scope = CPLAT_IPC_SCOPE_USER;

    return resolved;
}

class ipcEndpointTest : public ::testing::Test
{
  protected:
    // 論理エンドポイントを、既定の名前空間とインスタンス名、宛先名 "svc" で組み立てる。
    static cplat_ipc_endpoint make_endpoint(cplat_ipc_scope scope)
    {
        cplat_ipc_endpoint ep{};

        ep.scope = scope;
        ep.target_name = "svc";

        if (scope == CPLAT_IPC_SCOPE_CUSTOM)
        {
            ep.custom_dir = "/var/tmp/cplat_ipc_endpoint_test";
        }

        return ep;
    }

    // 文字列の 64 ビット FNV-1a ハッシュを、ipc_endpoint.c の名前と同じ 16 桁の 16 進数で返す。
    static std::string fnv1a_hex(const std::string &text)
    {
        uint64_t hash = 14695981039346656037ULL;
        char buffer[32];

        for (const char ch : text)
        {
            hash ^= static_cast<uint64_t>(static_cast<unsigned char>(ch));
            hash *= 1099511628211ULL;
        }

        std::snprintf(buffer, sizeof(buffer), "%016llx", static_cast<unsigned long long>(hash));

        return buffer;
    }
};

// 引数の検査: エンドポイントまたは解決結果の格納先が NULL の場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsNullArguments)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int null_endpoint_rc = cplat_ipc_internal_endpoint_resolve(nullptr, &resolved, nullptr);
    const int null_resolved_rc = cplat_ipc_internal_endpoint_resolve(&ep, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              null_endpoint_rc); // [確認_異常系] - エンドポイントが NULL の場合に拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_resolved_rc); // [確認_異常系] - 格納先が NULL の場合に拒否すること。
}

// スコープの検査: 未知の値は、詳細エラーに EINVAL を記録して CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsUnknownScope)
{
    // Arrange
    cplat_ipc_endpoint unknown_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    unknown_ep.scope = out_of_range_enum<cplat_ipc_scope>();
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_error detail{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&unknown_ep, &resolved, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc);    // [確認_異常系] - 未知のスコープを拒否すること。
    EXPECT_EQ('\0', resolved.address[0]);         // [確認_異常系] - 解決結果を空にすること。
    EXPECT_TRUE(is_errno_detail(detail, EINVAL)); // [確認_異常系] - 詳細エラーに EINVAL を記録すること。
}

// 共通サービス空間で server_user を指定しない場合は、Linux では root、Windows では LocalSystem を期待し、
// 指定した場合は、そのユーザーを期待することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcEndpointTest, ResolveSystemScopeSetsExpectedServerUser)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    const char *const default_user = "0";
#else  /* PLATFORM_WINDOWS */
    const char *const default_user = "S-1-5-18";
#endif /* PLATFORM_LINUX */
    const cplat_ipc_endpoint default_ep = make_endpoint(CPLAT_IPC_SCOPE_SYSTEM);
    cplat_ipc_endpoint specified_ep = make_endpoint(CPLAT_IPC_SCOPE_SYSTEM);
    specified_ep.server_user = other_user_id(); // [状態] - 2 つ目の宛先に、サーバーのユーザーを指定する。
    cplat_ipc_internal_resolved_endpoint default_resolved{};
    cplat_ipc_internal_resolved_endpoint specified_resolved{};
    char default_text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = "";

    // Act
    const int default_rc = cplat_ipc_internal_endpoint_resolve(&default_ep, &default_resolved, nullptr);
    const int specified_rc = cplat_ipc_internal_endpoint_resolve(&specified_ep, &specified_resolved, nullptr);
    // [手順] - 指定しない場合の期待するユーザーを、文字列にする。
    const int text_rc = cplat_account_id_to_string(default_text, sizeof(default_text), &default_resolved.server_user);

    // Assert
    EXPECT_EQ(CPLAT_OK, default_rc);   // [確認_正常系] - server_user の指定がない宛先を解決できること。
    EXPECT_EQ(CPLAT_OK, specified_rc); // [確認_正常系] - server_user を指定した宛先を解決できること。
    EXPECT_EQ(CPLAT_OK, text_rc);      // [確認_正常系] - 期待するユーザーを文字列にできること。
    // [確認_正常系] - 指定がない場合は、OS の管理用のユーザーを期待すること。
    EXPECT_STREQ(default_user, default_text);
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, default_resolved.server_user.kind); // [確認_正常系] - 種別がユーザーであること。
    // [確認_正常系] - 指定した場合は、そのユーザーを期待すること。
    EXPECT_NE(0, cplat_account_id_equals(&specified_ep.server_user, &specified_resolved.server_user));
}

// 共通サービス空間以外の server_user の指定と、ユーザーではない server_user を、
// 詳細エラーに EINVAL を記録して拒否することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcEndpointTest, ResolveRejectsInvalidServerUser)
{
    // Arrange
    cplat_ipc_endpoint endpoints[3] = {make_endpoint(CPLAT_IPC_SCOPE_USER), make_endpoint(CPLAT_IPC_SCOPE_CUSTOM),
                                       make_endpoint(CPLAT_IPC_SCOPE_SYSTEM)};
    endpoints[0].server_user = self_user_id(); // [状態] - 同一ユーザー空間に、自身のユーザーを指定する。
    endpoints[1].server_user = self_user_id(); // [状態] - 隔離ディレクトリ空間に、自身のユーザーを指定する。
    endpoints[2].server_user = self_user_id();
    endpoints[2].server_user.kind = CPLAT_ACCOUNT_KIND_GROUP; // [状態] - 共通サービス空間に、グループを指定する。
    int rcs[3];
    cplat_error details[3]{};

    // Act
    for (size_t i = 0U; i < 3U; ++i)
    {
        cplat_ipc_internal_resolved_endpoint resolved{};

        rcs[i] = cplat_ipc_internal_endpoint_resolve(&endpoints[i], &resolved, &details[i]);
    }

    // Assert
    for (size_t i = 0U; i < 3U; ++i)
    {
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rcs[i]);    // [確認_異常系] - 引数不正を返すこと。
        EXPECT_TRUE(is_errno_detail(details[i], EINVAL)); // [確認_異常系] - 詳細エラーに EINVAL を記録すること。
    }
}

// 識別子の検査: 名前空間、インスタンス名、宛先名に使えない文字や空の宛先名がある場合に、
// CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsInvalidTokens)
{
    // Arrange
    cplat_ipc_endpoint bad_ns = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    bad_ns.namespace_name = "bad.ns";
    cplat_ipc_endpoint bad_inst = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    bad_inst.instance_name = "bad/inst";
    cplat_ipc_endpoint null_target = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    null_target.target_name = nullptr;
    cplat_ipc_endpoint empty_target = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    empty_target.target_name = "";
    cplat_ipc_endpoint bad_target = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    bad_target.target_name = "bad target";
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int bad_ns_rc = cplat_ipc_internal_endpoint_resolve(&bad_ns, &resolved, nullptr);
    const int bad_inst_rc = cplat_ipc_internal_endpoint_resolve(&bad_inst, &resolved, nullptr);
    const int null_target_rc = cplat_ipc_internal_endpoint_resolve(&null_target, &resolved, nullptr);
    const int empty_target_rc = cplat_ipc_internal_endpoint_resolve(&empty_target, &resolved, nullptr);
    const int bad_target_rc = cplat_ipc_internal_endpoint_resolve(&bad_target, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_ns_rc); // [確認_異常系] - 使えない文字を含む名前空間を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              bad_inst_rc); // [確認_異常系] - 使えない文字を含むインスタンス名を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_target_rc);  // [確認_異常系] - 宛先名が NULL の場合に拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_target_rc); // [確認_異常系] - 宛先名が空の場合に拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_target_rc);   // [確認_異常系] - 使えない文字を含む宛先名を拒否すること。
}

// 名前空間、インスタンス名、宛先名に、宛先の名前の区切り文字 '.' を使えないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-014; uuid=1ac7bf65-3e4d-4418-8773-c1687a07281e
TEST_F(ipcEndpointTest, ResolveRejectsSeparatorInNames)
{
    // Arrange
    cplat_ipc_endpoint endpoints[3] = {make_endpoint(CPLAT_IPC_SCOPE_CUSTOM), make_endpoint(CPLAT_IPC_SCOPE_CUSTOM),
                                       make_endpoint(CPLAT_IPC_SCOPE_CUSTOM)};
    endpoints[0].namespace_name = "a.b"; // [状態] - 名前空間に '.' を含める。
    endpoints[1].instance_name = "a.b";  // [状態] - インスタンス名に '.' を含める。
    endpoints[2].target_name = "a.b";    // [状態] - 宛先名に '.' を含める。
    int rcs[3];

    // Act
    for (size_t i = 0U; i < 3U; ++i)
    {
        cplat_ipc_internal_resolved_endpoint resolved{};

        // [手順] - '.' を含む名前を解決する。
        rcs[i] = cplat_ipc_internal_endpoint_resolve(&endpoints[i], &resolved, nullptr);
    }

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rcs[0]); // [確認_異常系] - '.' を含む名前空間を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rcs[1]); // [確認_異常系] - '.' を含むインスタンス名を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rcs[2]); // [確認_異常系] - '.' を含む宛先名を拒否すること。
}

// 識別子に使える文字 (英数字、'-'、'_') の境界を確認する。使えない文字は、各範囲の直前と直後の文字で確かめる。
TEST_F(ipcEndpointTest, ResolveChecksTokenCharacterBoundaries)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    cplat_ipc_internal_resolved_endpoint resolved{};
    const char *const valid_target = "azAZ09-_";

    // '/' は '0' の直前、':' は '9' の直後、'@' は 'A' の直前、'[' は 'Z' の直後、'`' は 'a' の直前、'{' は 'z' の直後。
    const char *const invalid_targets[] = {"/", ":", "@", "[", "`", "{"};

    // Act
    ep.target_name = valid_target;
    const int valid_rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);
    int invalid_rc[6];

    for (size_t i = 0U; i < 6U; ++i)
    {
        ep.target_name = invalid_targets[i];
        invalid_rc[i] = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, valid_rc); // [確認_正常系] - 範囲の両端の文字と '-'、'_' を受け付けること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_rc[0]); // [確認_異常系] - '0' の直前の文字を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_rc[1]); // [確認_異常系] - '9' の直後の文字を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_rc[2]); // [確認_異常系] - 'A' の直前の文字を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_rc[3]); // [確認_異常系] - 'Z' の直後の文字を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_rc[4]); // [確認_異常系] - 'a' の直前の文字を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_rc[5]); // [確認_異常系] - 'z' の直後の文字を拒否すること。
}

// CUSTOM スコープで custom_dir が NULL または空の場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsCustomScopeWithoutCustomDir)
{
    // Arrange
    cplat_ipc_endpoint null_dir = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    null_dir.custom_dir = nullptr;
    cplat_ipc_endpoint empty_dir = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    empty_dir.custom_dir = "";
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int null_rc = cplat_ipc_internal_endpoint_resolve(&null_dir, &resolved, nullptr);
    const int empty_rc = cplat_ipc_internal_endpoint_resolve(&empty_dir, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_rc);  // [確認_異常系] - custom_dir が NULL の場合に拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_rc); // [確認_異常系] - custom_dir が空の場合に拒否すること。
}

// 名前空間とインスタンス名が NULL または空の場合に、既定値 (cplat-ipc、default) で解決することを確認する。
TEST_F(ipcEndpointTest, ResolveUsesDefaultNamespaceAndInstanceForNullOrEmpty)
{
    // Arrange
    cplat_ipc_endpoint null_names = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_endpoint empty_names = make_endpoint(CPLAT_IPC_SCOPE_USER);
    empty_names.namespace_name = "";
    empty_names.instance_name = "";
    cplat_ipc_internal_resolved_endpoint null_resolved{};
    cplat_ipc_internal_resolved_endpoint empty_resolved{};

    // Act
    const int null_rc = cplat_ipc_internal_endpoint_resolve(&null_names, &null_resolved, nullptr);
    const int empty_rc = cplat_ipc_internal_endpoint_resolve(&empty_names, &empty_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, null_rc);                                // [確認_正常系] - 名前が NULL の場合に解決できること。
    EXPECT_EQ(CPLAT_OK, empty_rc);                               // [確認_正常系] - 名前が空の場合に解決できること。
    EXPECT_STREQ(null_resolved.address, empty_resolved.address); // [確認_正常系] - NULL と空で同じ解決結果になること。
    EXPECT_NE(nullptr,
              std::strstr(null_resolved.address, "cplat-ipc")); // [確認_正常系] - 既定の名前空間が含まれること。
    EXPECT_NE(nullptr,
              std::strstr(null_resolved.address, "default")); // [確認_正常系] - 既定のインスタンス名が含まれること。
}

// 3 つのスコープで、名前の境目だけが異なる組と、インスタンス名だけが異なる組が、別の名前へ解決することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-014; uuid=1ac7bf65-3e4d-4418-8773-c1687a07281e
TEST_F(ipcEndpointTest, ResolveDistinguishesNameTuples)
{
    // Arrange
    const cplat_ipc_scope scopes[3] = {CPLAT_IPC_SCOPE_USER, CPLAT_IPC_SCOPE_CUSTOM, CPLAT_IPC_SCOPE_SYSTEM};

    for (const cplat_ipc_scope scope : scopes)
    {
        // [状態] - つなぐと同じ文字列になる ("a-b", "c") と ("a", "b-c")、インスタンス名だけが異なる組を用意する。
        const char *const names[4][3] = {
            {"ns", "a-b", "c"},
            {"ns", "a", "b-c"},
            {"ns-a", "b", "c"},
            {"ns", "a", "c"},
        };
        std::string addresses[4];

        // Act
        for (size_t i = 0U; i < 4U; ++i)
        {
            cplat_ipc_endpoint ep = make_endpoint(scope);
            cplat_ipc_internal_resolved_endpoint resolved{};

            ep.namespace_name = names[i][0];
            ep.instance_name = names[i][1];
            ep.target_name = names[i][2];

            // [手順] - 各組を解決する。
            // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
            ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
            addresses[i] = resolved.address;
        }

        // Assert
        // [確認_正常系 回数=3] - インスタンス名と宛先名の境目が違えば、名前が異なること。
        EXPECT_NE(addresses[0], addresses[1]);

        // [確認_正常系 回数=3] - 名前空間とインスタンス名の境目が違えば、名前が異なること。
        EXPECT_NE(addresses[0], addresses[2]);
        EXPECT_NE(addresses[0], addresses[3]); // [確認_正常系 回数=3] - インスタンス名だけが違えば、名前が異なること。
    }
}

// CUSTOM スコープで、インスタンス名を省略すると default と同じ名前へ解決することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-014; uuid=1ac7bf65-3e4d-4418-8773-c1687a07281e
TEST_F(ipcEndpointTest, ResolveCustomScopeUsesDefaultInstance)
{
    // Arrange
    const cplat_ipc_endpoint omitted_ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM); // [状態] - インスタンス名を省略する。
    cplat_ipc_endpoint default_ep = omitted_ep;
    default_ep.instance_name = "default";
    cplat_ipc_internal_resolved_endpoint omitted_resolved{};
    cplat_ipc_internal_resolved_endpoint default_resolved{};

    // Act
    const int omitted_rc = cplat_ipc_internal_endpoint_resolve(&omitted_ep, &omitted_resolved, nullptr);
    const int default_rc = cplat_ipc_internal_endpoint_resolve(&default_ep, &default_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, omitted_rc); // [確認_正常系] - インスタンス名を省略しても解決できること。
    EXPECT_EQ(CPLAT_OK, default_rc); // [確認_正常系] - インスタンス名に default を指定して解決できること。

    // [確認_正常系] - 省略した場合と default を指定した場合が、同じ名前であること。
    EXPECT_STREQ(default_resolved.address, omitted_resolved.address);

    // [確認_正常系] - 名前にインスタンス名 default が含まれること。
    EXPECT_NE(std::string::npos,
              std::string(omitted_resolved.address).find(join_endpoint_name({"", "default", "svc"})));
}

#if defined(PLATFORM_LINUX)

// USER スコープで、cplat-ipc-u<uid>.<ns>.<inst>.<target> の抽象名へ解決することを確認する。
TEST_F(ipcEndpointTest, ResolveUserScopeBuildsAbstractName)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    ep.namespace_name = "ns1";
    ep.instance_name = "inst1";
    cplat_ipc_endpoint default_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    const std::string uid_text = std::to_string(static_cast<unsigned long>(geteuid()));
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_ipc_internal_resolved_endpoint default_resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);
    const int default_rc = cplat_ipc_internal_endpoint_resolve(&default_ep, &default_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 解決できること。
    EXPECT_EQ(join_endpoint_name({"cplat-ipc-u" + uid_text, "ns1", "inst1", "svc"}),
              std::string(resolved.address));        // [確認_正常系] - 実効 uid を含む抽象名になること。
    EXPECT_EQ(CPLAT_IPC_SCOPE_USER, resolved.scope); // [確認_正常系] - スコープを引き継ぐこと。
    EXPECT_EQ(CPLAT_OK, default_rc);                 // [確認_正常系] - 既定の名前で解決できること。
    EXPECT_EQ(
        join_endpoint_name({"cplat-ipc-u" + uid_text, "cplat-ipc", "default", "svc"}),
        std::string(default_resolved.address)); // [確認_正常系] - 既定の名前空間とインスタンス名の抽象名になること。
}

// CUSTOM スコープで、cplat-ipc-c-<hash>.<ns>.<inst>.<target> の抽象名へ解決し、custom_dir が異なればハッシュが異なること、
// Linux ではファイル名に使える '\\' を '/' と同じ文字として扱わないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-014; uuid=1ac7bf65-3e4d-4418-8773-c1687a07281e
TEST_F(ipcEndpointTest, ResolveCustomScopeBuildsAbstractNameFromDirHash)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    ep.namespace_name = "ns1";
    ep.instance_name = "inst1";
    cplat_ipc_endpoint other_ep = ep;
    other_ep.custom_dir = "\\var/tmp/cplat_ipc_endpoint_test"; // [状態] - '/' と '\\' の違いだけがあるパスにする。
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_ipc_internal_resolved_endpoint other_resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);
    const int other_rc = cplat_ipc_internal_endpoint_resolve(&other_ep, &other_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);       // [確認_正常系] - 解決できること。
    EXPECT_EQ(CPLAT_OK, other_rc); // [確認_正常系] - 別の custom_dir でも解決できること。
    EXPECT_EQ(join_endpoint_name({"cplat-ipc-c-" + fnv1a_hex(ep.custom_dir), "ns1", "inst1", "svc"}),
              std::string(resolved.address)); // [確認_正常系] - custom_dir のハッシュを含む抽象名になること。
    EXPECT_STRNE(resolved.address, other_resolved.address); // [確認_正常系] - custom_dir が異なれば名前が異なること。
}

// USER と CUSTOM のスコープの抽象名が、107 バイトまで受け付け、108 バイトを CPLAT_ERR_INVALID_ARGUMENT で拒否し、
// 名前を空にすることを、3 つの名前の長さの合計の上限で確認する。
// cplat-req: id=CPLAT-IPC-CONS-002; uuid=08b7ed11-7030-4e96-ace2-d58e1e66da12
TEST_F(ipcEndpointTest, ResolveChecksAbstractNameLengthBoundary)
{
    // Arrange
    const size_t uid_digits = std::to_string(static_cast<unsigned long>(geteuid())).size();

    // [状態] - 名前の長さの合計の上限を、USER は 93 から実効 uid の桁数を引いた値、CUSTOM は 76 とする。
    const size_t max_names_len[2] = {93U - uid_digits, 76U};
    cplat_ipc_endpoint endpoints[2] = {make_endpoint(CPLAT_IPC_SCOPE_USER), make_endpoint(CPLAT_IPC_SCOPE_CUSTOM)};

    for (size_t i = 0U; i < 2U; ++i)
    {
        cplat_ipc_endpoint &ep = endpoints[i];

        // [状態] - 1 バイトの名前空間とインスタンス名に宛先名を足して、合計を上限ちょうどと、1 バイト多い長さにする。
        ep.namespace_name = "n";
        ep.instance_name = "i";
        const std::string exact_target(max_names_len[i] - 2U, 't');
        const std::string over_target(max_names_len[i] - 1U, 't');
        cplat_ipc_internal_resolved_endpoint exact_resolved{};
        cplat_ipc_internal_resolved_endpoint over_resolved{};

        // Act
        ep.target_name = exact_target.c_str();

        // [手順] - 上限ちょうどの名前を解決する。
        const int exact_rc = cplat_ipc_internal_endpoint_resolve(&ep, &exact_resolved, nullptr);
        ep.target_name = over_target.c_str();

        // [手順] - 上限より 1 バイト長い名前を解決する。
        const int over_rc = cplat_ipc_internal_endpoint_resolve(&ep, &over_resolved, nullptr);

        // Assert
        EXPECT_EQ(CPLAT_OK, exact_rc); // [確認_正常系 回数=2] - 上限ちょうどの名前を受け付けること。

        // [確認_正常系 回数=2] - 解決した名前が 107 バイトであること。
        EXPECT_EQ(107U, std::strlen(exact_resolved.address));
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_rc); // [確認_異常系 回数=2] - 1 バイト長い名前を拒否すること。
        EXPECT_EQ('\0', over_resolved.address[0]);      // [確認_異常系 回数=2] - 拒否した場合は、名前を空にすること。
    }
}

// SYSTEM スコープで、/run/<ns>/<inst>/<target>/socket のパスへ解決し、107 バイトまで受け付けて、
// 108 バイトを CPLAT_ERR_INVALID_ARGUMENT で拒否することを確認する。
// cplat-req: id=CPLAT-IPC-CONS-002; uuid=08b7ed11-7030-4e96-ace2-d58e1e66da12
TEST_F(ipcEndpointTest, ResolveSystemScopeBuildsSocketPathWithinLimit)
{
    // Arrange
    const cplat_ipc_endpoint default_ep = make_endpoint(CPLAT_IPC_SCOPE_SYSTEM);
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_SYSTEM);
    ep.namespace_name = "n";
    ep.instance_name = "i";

    // "/run/n/i/" (9) + "/socket" (7) = 16 バイトの固定部分に、宛先名を足して 107 バイトと 108 バイトにする。
    const std::string exact_target(107U - 16U, 't');
    const std::string over_target(108U - 16U, 't');
    cplat_ipc_internal_resolved_endpoint default_resolved{};
    cplat_ipc_internal_resolved_endpoint exact_resolved{};
    cplat_ipc_internal_resolved_endpoint over_resolved{};
    cplat_error detail{};

    // Act
    const int default_rc = cplat_ipc_internal_endpoint_resolve(&default_ep, &default_resolved, nullptr);
    ep.target_name = exact_target.c_str();
    const int exact_rc = cplat_ipc_internal_endpoint_resolve(&ep, &exact_resolved, nullptr);
    ep.target_name = over_target.c_str();
    const int over_rc = cplat_ipc_internal_endpoint_resolve(&ep, &over_resolved, &detail);

    // Assert
    EXPECT_EQ(CPLAT_OK, default_rc); // [確認_正常系] - 既定の名前で解決できること。
    // [確認_正常系] - 名前空間、インスタンス名、宛先名のディレクトリの下のパスになること。
    EXPECT_STREQ("/run/cplat-ipc/default/svc/socket", default_resolved.address);
    EXPECT_EQ(CPLAT_IPC_SCOPE_SYSTEM, default_resolved.scope); // [確認_正常系] - スコープを引き継ぐこと。
    EXPECT_EQ(CPLAT_OK, exact_rc);                             // [確認_正常系] - 107 バイトのパスを受け付けること。
    EXPECT_EQ(107U, std::strlen(exact_resolved.address));      // [確認_正常系] - 解決したパスが 107 バイトであること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_rc);            // [確認_異常系] - 108 バイトのパスを拒否すること。
    EXPECT_EQ('\0', over_resolved.address[0]);                 // [確認_異常系] - 拒否した場合は、パスを空にすること。
    EXPECT_TRUE(is_errno_detail(detail, EINVAL));              // [確認_異常系] - 詳細エラーに EINVAL を記録すること。
}

// SYSTEM スコープで、パスの書式化に失敗した場合に、CPLAT_ERR_INVALID_ARGUMENT を返し、パスを空にすることを確認する。
TEST_F(ipcEndpointTest, ResolveSystemScopeRejectsSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_SYSTEM);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SYSTEM の書式を指定した cplat_snprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_BUFFER_TOO_SMALL を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, StartsWith("/run/"))).WillOnce(Return(CPLAT_ERR_BUFFER_TOO_SMALL));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 書式化の失敗を引数不正として返すこと。
    EXPECT_EQ('\0', resolved.address[0]);      // [確認_異常系] - パスを空にすること。
}

#endif // PLATFORM_LINUX

// USER スコープで、実効ユーザーの取得に失敗した場合に、その結果コードを返すことを確認する。
TEST_F(ipcEndpointTest, ResolveUserScopeReturnsAccountGetCurrentFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 実効ユーザーを指定した cplat_account_get_current() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 取得の失敗の結果コードを返すこと。
}

// USER スコープで、ユーザー識別子の文字列化に失敗した場合に、その結果コードを返すことを確認する。
TEST_F(ipcEndpointTest, ResolveUserScopeReturnsAccountIdToStringFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_account_id_to_string() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_BUFFER_TOO_SMALL を返す。
    EXPECT_CALL(mock_cplat, cplat_account_id_to_string(_, _, _)).WillOnce(Return(CPLAT_ERR_BUFFER_TOO_SMALL));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 文字列化の失敗の結果コードを返すこと。
}

#if defined(PLATFORM_LINUX)

// USER スコープで、名前の書式化に失敗した場合に、CPLAT_ERR_INVALID_ARGUMENT を返し、名前を空にすることを確認する。
TEST_F(ipcEndpointTest, ResolveUserScopeRejectsSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - USER の書式を指定した cplat_snprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_BUFFER_TOO_SMALL を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, StartsWith("cplat-ipc-u")))
        .WillOnce(Return(CPLAT_ERR_BUFFER_TOO_SMALL));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 書式化の失敗を引数不正として返すこと。
    EXPECT_EQ('\0', resolved.address[0]);      // [確認_異常系] - 名前を空にすること。
}

// CUSTOM スコープで、名前の書式化に失敗した場合に、CPLAT_ERR_INVALID_ARGUMENT を返し、名前を空にすることを確認する。
TEST_F(ipcEndpointTest, ResolveCustomScopeRejectsSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CUSTOM の書式を指定した cplat_snprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_BUFFER_TOO_SMALL を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, StartsWith("cplat-ipc-c-")))
        .WillOnce(Return(CPLAT_ERR_BUFFER_TOO_SMALL));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 書式化の失敗を引数不正として返すこと。
    EXPECT_EQ('\0', resolved.address[0]);      // [確認_異常系] - 名前を空にすること。
}

#endif // PLATFORM_LINUX

#if defined(PLATFORM_WINDOWS)

// 3 つのスコープで、それぞれの書式のパイプ名へ解決し、USER の名前が一時ディレクトリに左右されないことを確認する。
TEST_F(ipcEndpointTest, ResolveBuildsPipeNames)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_ipc_endpoint custom_ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    custom_ep.namespace_name = "ns1";
    custom_ep.instance_name = "inst1";
    cplat_ipc_endpoint user_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    user_ep.namespace_name = "ns1";
    user_ep.instance_name = "inst1";
    cplat_ipc_endpoint system_ep = user_ep;
    system_ep.scope = CPLAT_IPC_SCOPE_SYSTEM;
    const cplat_account_id self = self_user_id();
    char self_text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = "";
    // [状態確認] - 自身のユーザーの識別子を文字列にできること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_to_string(self_text, sizeof(self_text), &self));
    cplat_ipc_internal_resolved_endpoint custom_resolved{};
    cplat_ipc_internal_resolved_endpoint user_resolved{};
    cplat_ipc_internal_resolved_endpoint system_resolved{};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_path_get_temp_dir() が呼び出されないこと。
    EXPECT_CALL(mock_cplat, cplat_path_get_temp_dir(_, _, _)).Times(0);

    // Act
    const int custom_rc = cplat_ipc_internal_endpoint_resolve(&custom_ep, &custom_resolved, nullptr);
    const int user_rc = cplat_ipc_internal_endpoint_resolve(&user_ep, &user_resolved, nullptr);
    const int system_rc = cplat_ipc_internal_endpoint_resolve(&system_ep, &system_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, custom_rc);                           // [確認_正常系] - CUSTOM で解決できること。
    EXPECT_EQ(CPLAT_OK, user_rc);                             // [確認_正常系] - USER で解決できること。
    EXPECT_EQ(CPLAT_OK, system_rc);                           // [確認_正常系] - SYSTEM で解決できること。
    EXPECT_EQ(CPLAT_IPC_SCOPE_CUSTOM, custom_resolved.scope); // [確認_正常系] - CUSTOM のスコープを引き継ぐこと。
    EXPECT_EQ(CPLAT_IPC_SCOPE_USER, user_resolved.scope);     // [確認_正常系] - USER のスコープを引き継ぐこと。
    EXPECT_EQ(CPLAT_IPC_SCOPE_SYSTEM, system_resolved.scope); // [確認_正常系] - SYSTEM のスコープを引き継ぐこと。
    // [確認_正常系] - CUSTOM のパイプ名に custom_dir のハッシュが含まれること。
    EXPECT_EQ(join_endpoint_name({"\\\\.\\pipe\\ns1", "c", fnv1a_hex(custom_ep.custom_dir), "inst1", "svc"}),
              std::string(custom_resolved.address));
    // [確認_正常系] - USER のパイプ名に、自身のユーザーの SID が含まれること。
    EXPECT_EQ(join_endpoint_name({"\\\\.\\pipe\\ns1", "u", self_text, "inst1", "svc"}),
              std::string(user_resolved.address));
    // [確認_正常系] - SYSTEM のパイプ名が、実行するユーザーに左右されないこと。
    EXPECT_EQ(join_endpoint_name({"\\\\.\\pipe\\ns1", "s", "inst1", "svc"}), std::string(system_resolved.address));
}

// 3 つのスコープのパイプ名が、先頭の \\\\.\\pipe\\ を含む 256 文字まで受け付け、257 文字を CPLAT_ERR_INVALID_ARGUMENT で
// 拒否することを、3 つの名前の長さの合計の上限で確認する。
// cplat-req: id=CPLAT-IPC-CONS-002; uuid=08b7ed11-7030-4e96-ace2-d58e1e66da12
TEST_F(ipcEndpointTest, ResolveChecksPipeNameLengthBoundary)
{
    // Arrange
    const cplat_account_id self = self_user_id();
    char self_text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = "";

    // [状態確認] - 自身のユーザーの識別子を文字列にできること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_to_string(self_text, sizeof(self_text), &self));

    // [状態] - 名前の長さの合計の上限を、USER は 242 から SID の長さを引いた値、CUSTOM は 226、SYSTEM は 243 とする。
    const size_t max_names_len[3] = {242U - std::strlen(self_text), 226U, 243U};
    cplat_ipc_endpoint endpoints[3] = {make_endpoint(CPLAT_IPC_SCOPE_USER), make_endpoint(CPLAT_IPC_SCOPE_CUSTOM),
                                       make_endpoint(CPLAT_IPC_SCOPE_SYSTEM)};

    for (size_t i = 0U; i < 3U; ++i)
    {
        cplat_ipc_endpoint &ep = endpoints[i];

        // [状態] - 1 文字の名前空間とインスタンス名に宛先名を足して、合計を上限ちょうどと、1 文字多い長さにする。
        ep.namespace_name = "n";
        ep.instance_name = "i";
        const std::string exact_target(max_names_len[i] - 2U, 't');
        const std::string over_target(max_names_len[i] - 1U, 't');
        cplat_ipc_internal_resolved_endpoint exact_resolved{};
        cplat_ipc_internal_resolved_endpoint over_resolved{};
        cplat_error detail{};

        // Act
        ep.target_name = exact_target.c_str();

        // [手順] - 上限ちょうどの名前を解決する。
        const int exact_rc = cplat_ipc_internal_endpoint_resolve(&ep, &exact_resolved, nullptr);
        ep.target_name = over_target.c_str();

        // [手順] - 上限より 1 文字長い名前を解決する。
        const int over_rc = cplat_ipc_internal_endpoint_resolve(&ep, &over_resolved, &detail);

        // Assert
        EXPECT_EQ(CPLAT_OK, exact_rc); // [確認_正常系 回数=3] - 上限ちょうどの名前を受け付けること。

        // [確認_正常系 回数=3] - 解決した名前が 256 文字であること。
        EXPECT_EQ(256U, std::strlen(exact_resolved.address));
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_rc); // [確認_異常系 回数=3] - 1 文字長い名前を拒否すること。
        EXPECT_EQ('\0', over_resolved.address[0]);      // [確認_異常系 回数=3] - 拒否した場合は、名前を空にすること。
        EXPECT_TRUE(is_errno_detail(detail, EINVAL));   // [確認_異常系 回数=3] - 詳細エラーに EINVAL を記録すること。
    }
}

// custom_dir の区切り文字だけが異なる場合は同じパイプ名へ解決し、大文字と小文字、末尾の区切り文字の有無が異なる場合は、
// 別のパイプ名へ解決することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcEndpointTest, ResolveTreatsBackslashAndSlashInCustomDirAsSame)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    const std::string expected =
        join_endpoint_name({"\\\\.\\pipe\\cplat-ipc", "c", fnv1a_hex("C:/work/ipc"), "default", "svc"});
    const char *const same_dirs[] = {"C:/work/ipc", "C:\\work\\ipc", "C:\\work/ipc"};
    const char *const other_dirs[] = {"c:/work/ipc", "C:/work/ipc/", "C:\\work\\ipc\\"};
    std::string same_names[3];
    std::string other_names[3];

    // Act
    for (size_t i = 0U; i < 3U; ++i)
    {
        cplat_ipc_internal_resolved_endpoint resolved{};

        ep.custom_dir = same_dirs[i];
        // [状態確認] - 区切り文字だけが異なるパスを解決できること。
        ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
        same_names[i] = resolved.address;

        ep.custom_dir = other_dirs[i];
        // [状態確認] - 区切り文字のほかも異なるパスを解決できること。
        ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
        other_names[i] = resolved.address;
    }

    // Assert
    EXPECT_EQ(expected, same_names[0]);        // [確認_正常系] - '/' だけのパスから求めた名前になること。
    EXPECT_EQ(expected, same_names[1]);        // [確認_正常系] - '\\' だけのパスでも、同じ名前になること。
    EXPECT_EQ(expected, same_names[2]);        // [確認_正常系] - '\\' と '/' が混ざるパスでも、同じ名前になること。
    EXPECT_NE(expected, other_names[0]);       // [確認_正常系] - 大文字と小文字が異なる場合は、別の名前になること。
    EXPECT_NE(expected, other_names[1]);       // [確認_正常系] - 末尾に区切り文字がある場合は、別の名前になること。
    EXPECT_EQ(other_names[1], other_names[2]); // [確認_正常系] - 末尾の区切り文字の種類では、名前が変わらないこと。
}

// 解決済みのアドレスの領域より長い custom_dir でも、パイプ名へ解決できることを確認する。
TEST_F(ipcEndpointTest, ResolveAcceptsLongCustomDir)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    const std::string long_dir = "C:/" + std::string(CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE * 2U, 'd');
    ep.custom_dir = long_dir.c_str();
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 解決できること。
    // [確認_正常系] - パス全体のハッシュを含む名前になること。
    EXPECT_EQ(join_endpoint_name({"\\\\.\\pipe\\cplat-ipc", "c", fnv1a_hex(long_dir), "default", "svc"}),
              std::string(resolved.address));
}

// パイプ名の書式化に失敗した場合に、CPLAT_ERR_INVALID_ARGUMENT を返し、名前を空にすることを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsPipeNameSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint endpoints[3] = {make_endpoint(CPLAT_IPC_SCOPE_USER), make_endpoint(CPLAT_IPC_SCOPE_CUSTOM),
                                             make_endpoint(CPLAT_IPC_SCOPE_SYSTEM)};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - パイプ名の書式を指定した cplat_snprintf() が 3 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_BUFFER_TOO_SMALL を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, StartsWith("\\\\.\\pipe\\")))
        .Times(3)
        .WillRepeatedly(Return(CPLAT_ERR_BUFFER_TOO_SMALL));

    for (const cplat_ipc_endpoint &ep : endpoints)
    {
        cplat_ipc_internal_resolved_endpoint resolved{};

        // Act
        const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

        // Assert
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 書式化の失敗を引数不正として返すこと。
        EXPECT_EQ('\0', resolved.address[0]);      // [確認_異常系] - 名前を空にすること。
    }
}

#endif // PLATFORM_WINDOWS

// 実行中の OS の操作の表を返し、格納先が NULL の場合は CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
// cplat-req: id=CPLAT-IPC-COMP-002; uuid=29ed0a8c-a46b-4931-8ee0-91d829df239f
TEST_F(ipcEndpointTest, GetOpsReturnsOpsOfRunningOs)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    const cplat_ipc_internal_transport_ops *expected = cplat_ipc_internal_transport_unix_linux_ops();
#else  /* PLATFORM_WINDOWS */
    const cplat_ipc_internal_transport_ops *expected = cplat_ipc_internal_transport_pipe_windows_ops();
#endif /* PLATFORM_LINUX */
    const cplat_ipc_internal_transport_ops *ops = nullptr;

    // Act
    const int rc = cplat_ipc_internal_transport_get_ops(&ops, nullptr);
    const int null_rc = cplat_ipc_internal_transport_get_ops(nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 取得できること。
    EXPECT_NE(nullptr, ops); // [確認_正常系] - 操作の表が NULL でないこと。
    // [確認_正常系] - Linux では Unix ドメイン ソケット、Windows では名前付きパイプの表であること。
    EXPECT_EQ(expected, ops);
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_rc); // [確認_異常系] - 格納先が NULL の場合に拒否すること。
}

// 同一ユーザー空間では、サーバーとクライアントのどちらの確認でも、自身と同じユーザーだけを許すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcEndpointTest, VerifyAcceptsOnlySameUserInUserScope)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    const cplat_ipc_internal_resolved_endpoint resolved = user_resolved_endpoint();
    const cplat_account_id self = self_user_id();
    cplat_account_id same_peer{};
    cplat_account_id other_peer{};
    g_peer = FakePeer{};
    g_peer.id = self; // [状態] - 接続相手を、自身と同じユーザーにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 実効ユーザーを指定した cplat_account_get_current() が 4 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .Times(4);

    // Act
    const int same_server_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);
    const cplat_ipc_internal_transport_conn *same_conn = g_peer.last_conn;
    const int same_client_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &same_peer, nullptr);
    g_peer.id.value[g_peer.id.size - 1U] ^= 1U; // [手順] - 接続相手を、識別子の最後のバイトだけが異なるユーザーにする。
    const int other_server_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);
    const int other_client_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &other_peer, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, same_server_rc); // [確認_正常系] - 同じユーザーのサーバーを許すこと。
    EXPECT_EQ(fake_conn(), same_conn);   // [確認_正常系] - 渡した接続の相手を問い合わせること。
    EXPECT_EQ(CPLAT_OK, same_client_rc); // [確認_正常系] - 同じユーザーのクライアントを許すこと。
    // [確認_正常系] - 確かめたクライアントのユーザーを返すこと。
    EXPECT_NE(0, cplat_account_id_equals(&self, &same_peer));
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_server_rc); // [確認_異常系] - 異なるユーザーのサーバーを拒否すること。
    // [確認_異常系] - 異なるユーザーのクライアントを拒否すること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_client_rc);
    // [確認_異常系] - 拒否した場合は、クライアントのユーザーを返さないこと。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_NONE, other_peer.kind);
}

// 共通サービス空間では、サーバーのユーザーを指定と比べ、クライアントはユーザーによらず許すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcEndpointTest, VerifyComparesServerWithExpectedUserInSystemScope)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    const cplat_account_id self = self_user_id();
    const cplat_account_id other = other_user_id();
    // [状態] - サーバーのユーザーに、自身と異なるユーザーを指定する。
    const cplat_ipc_internal_resolved_endpoint resolved = system_resolved_endpoint(other);
    cplat_account_id client_peer{};
    g_peer = FakePeer{};

    // Act
    g_peer.id = other; // [手順] - 接続相手を、指定したユーザーにする。
    const int expected_server_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);
    const int client_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &client_peer, nullptr);
    g_peer.id = self; // [手順] - 接続相手を、自身と同じで、指定とは異なるユーザーにする。
    const int own_server_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, expected_server_rc); // [確認_正常系] - 指定したユーザーのサーバーを許すこと。
    // [確認_異常系] - 自身と同じユーザーでも、指定と異なるサーバーを拒否すること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, own_server_rc);
    EXPECT_EQ(CPLAT_OK, client_rc); // [確認_正常系] - 自身と異なるユーザーのクライアントを許すこと。
    // [確認_正常系] - 確かめたクライアントのユーザーを返すこと。
    EXPECT_NE(0, cplat_account_id_equals(&other, &client_peer));
}

// サーバーの起動の前の確認が、共通サービス空間だけで自身のユーザーを指定と比べることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcEndpointTest, VerifyOwnUserComparesOnlyInSystemScope)
{
    // Arrange
    const cplat_ipc_internal_resolved_endpoint user_resolved = user_resolved_endpoint();
    const cplat_ipc_internal_resolved_endpoint own_resolved = system_resolved_endpoint(self_user_id());
    const cplat_ipc_internal_resolved_endpoint other_resolved = system_resolved_endpoint(other_user_id());
    cplat_error other_detail{};
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 実効ユーザーを指定した cplat_account_get_current() が 3 回呼び出されること。
    // [Pre-Assert手順] - 2 回目までは実体へ委譲し、3 回目は CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .WillOnce(Invoke(delegate_real_cplat_account_get_current))
        .WillOnce(Invoke(delegate_real_cplat_account_get_current))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int user_rc = cplat_ipc_internal_verify_own_user(&user_resolved, nullptr);
    const int own_rc = cplat_ipc_internal_verify_own_user(&own_resolved, nullptr);
    const int other_rc = cplat_ipc_internal_verify_own_user(&other_resolved, &other_detail);
    const int failure_rc = cplat_ipc_internal_verify_own_user(&own_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, user_rc);                       // [確認_正常系] - 同一ユーザー空間では、比べずに成功すること。
    EXPECT_EQ(CPLAT_OK, own_rc);                        // [確認_正常系] - 指定と同じユーザーで成功すること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_rc);   // [確認_異常系] - 指定と異なるユーザーを拒否すること。
    EXPECT_TRUE(is_errno_detail(other_detail, EACCES)); // [確認_異常系] - 詳細エラーに EACCES を記録すること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, failure_rc);           // [確認_異常系] - 取得の失敗の結果コードを返すこと。
}

// 自身のユーザーを取得できない場合に、接続相手を許可しないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcEndpointTest, VerifyRejectsWhenSelfUserIsUnavailable)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    const cplat_ipc_internal_resolved_endpoint resolved = user_resolved_endpoint();
    const cplat_account_id zero{};
    cplat_account_id peer{};
    g_peer = FakePeer{}; // [状態] - 接続相手の取得は成功し、0 で初期化した識別子を返すようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_account_get_current() が 3 回呼び出されること。
    // [Pre-Assert手順] - どれも接続相手と同じ値を書き込み、1 回目と 3 回目は CPLAT_ERR_UNKNOWN、2 回目は CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(zero), Return(CPLAT_ERR_UNKNOWN)))
        .WillOnce(DoAll(SetArgPointee<2>(zero), Return(CPLAT_ERR_OUT_OF_MEMORY)))
        .WillOnce(DoAll(SetArgPointee<2>(zero), Return(CPLAT_ERR_UNKNOWN)));

    // Act
    const int unknown_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);
    const int memory_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);
    const int client_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &peer, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, unknown_rc); // [確認_異常系] - 確かめられないサーバーを拒否すること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_rc);      // [確認_異常系] - メモリの不足は、その結果コードを返すこと。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, client_rc);  // [確認_異常系] - 確かめられないクライアントを拒否すること。
}

// 接続相手のユーザーを取得できない場合に、どの空間でも接続相手を許可しないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
TEST_F(ipcEndpointTest, VerifyRejectsWhenPeerUserIsUnavailable)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    const cplat_account_id self = self_user_id();
    const cplat_ipc_internal_resolved_endpoint endpoints[2] = {user_resolved_endpoint(),
                                                               system_resolved_endpoint(self)};
    g_peer = FakePeer{};
    g_peer.id = self; // [状態] - 接続相手の識別子は、自身と、指定したサーバーのユーザーの両方と同じ値にする。

    for (const cplat_ipc_internal_resolved_endpoint &resolved : endpoints)
    {
        cplat_account_id peer{};
        g_peer.calls = 0;

        // Act
        g_peer.rc = CPLAT_ERR_NOT_FOUND; // [手順] - 接続相手の取得を CPLAT_ERR_NOT_FOUND で失敗させる。
        const int server_rc = cplat_ipc_internal_verify_server(&ops, fake_conn(), &resolved, nullptr);
        const int client_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &peer, nullptr);
        g_peer.rc = CPLAT_ERR_OUT_OF_MEMORY; // [手順] - 接続相手の取得を CPLAT_ERR_OUT_OF_MEMORY で失敗させる。
        const int memory_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &peer, nullptr);
        g_peer.rc = CPLAT_ERR_WOULD_BLOCK; // [手順] - 接続相手を、データを受け取るまで識別できない状態にする。
        const int would_block_rc = cplat_ipc_internal_verify_client(&ops, fake_conn(), &resolved, &peer, nullptr);

        // Assert
        EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, server_rc); // [確認_異常系] - 確かめられないサーバーを拒否すること。
        // [確認_異常系] - 確かめられないクライアントを拒否すること。
        EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, client_rc);
        EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_rc); // [確認_異常系] - メモリの不足は、その結果コードを返すこと。
        // [確認_異常系] - 後で確かめ直す必要があることを、CPLAT_ERR_WOULD_BLOCK で返すこと。
        EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, would_block_rc);
        EXPECT_EQ(4, g_peer.calls); // [確認_異常系] - 確認のたびに、接続相手を 1 回ずつ問い合わせること。
        EXPECT_EQ(CPLAT_ACCOUNT_KIND_NONE, peer.kind); // [確認_異常系] - クライアントのユーザーを返さないこと。
    }
}

/*
 * 次の条件は、到達できない (how-to-test.md「到達できない条件への対処」手順 3)。
 * - prod/libsrc/cplat_ipc/ipc_endpoint.c の cplat_ipc_internal_endpoint_resolve と cplat_ipc_internal_transport_get_ops の、
 *   PLATFORM_LINUX でも PLATFORM_WINDOWS でもない環境の CPLAT_ERR_UNSUPPORTED を返す分岐:
 *   Linux と Windows 以外の OS では、このテストをビルドしないため。
 * - prod/libsrc/cplat_ipc/ipc_endpoint.c の is_valid_token の value == NULL の条件のうち、名前空間とインスタンス名が
 *   NULL の場合: 呼び出し元の cplat_ipc_internal_endpoint_resolve が、NULL と空を既定値へ置き換えた後に検査するため。
 *   宛先名が NULL の場合は、ResolveRejectsInvalidTokens で確認する。
 */

} // namespace
