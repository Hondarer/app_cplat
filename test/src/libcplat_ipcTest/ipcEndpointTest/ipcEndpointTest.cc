#include <cplat/account/account.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_transport.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>
#include <mock_cplat.h>

#include "../cplat_ipc_test_peer_inject.h"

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
using testing::EndsWith;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::SetArrayArgument;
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

class ipcEndpointTest : public ::testing::Test
{
  protected:
    // 論理エンドポイントを、既定の名前空間とインスタンス名、宛先名 "svc" で組み立てる。
    static cplat_ipc_endpoint make_endpoint(cplat_ipc_scope scope)
    {
        cplat_ipc_endpoint ep{};

        ep.scope = scope;
        ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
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

// スコープの検査: SYSTEM は CPLAT_ERR_UNSUPPORTED、未知の値は CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsUnsupportedAndUnknownScope)
{
    // Arrange
    cplat_ipc_endpoint system_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    system_ep.scope = CPLAT_IPC_SCOPE_SYSTEM;
    cplat_ipc_endpoint unknown_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    unknown_ep.scope = out_of_range_enum<cplat_ipc_scope>();
    cplat_ipc_internal_resolved_endpoint system_resolved{};
    cplat_ipc_internal_resolved_endpoint unknown_resolved{};

    // Act
    const int system_rc = cplat_ipc_internal_endpoint_resolve(&system_ep, &system_resolved, nullptr);
    const int unknown_rc = cplat_ipc_internal_endpoint_resolve(&unknown_ep, &unknown_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, system_rc);       // [確認_異常系] - SYSTEM スコープを未サポートとして返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, unknown_rc); // [確認_異常系] - 未知のスコープを拒否すること。
    EXPECT_EQ('\0', system_resolved.address[0]);       // [確認_異常系] - SYSTEM では解決結果を空にすること。
    EXPECT_EQ('\0', unknown_resolved.address[0]);      // [確認_異常系] - 未知のスコープでは解決結果を空にすること。
}

// 通信方式の検査: 未知の通信方式は CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsUnknownBackend)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    ep.backend = out_of_range_enum<cplat_ipc_backend>();
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 未知の通信方式を拒否すること。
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

#if defined(PLATFORM_LINUX)

// 通信方式 DEFAULT と AF_UNIX が、どちらも AF_UNIX へ解決されることを確認する。
TEST_F(ipcEndpointTest, ResolveMapsDefaultBackendToAfUnix)
{
    // Arrange
    cplat_ipc_endpoint default_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    default_ep.backend = CPLAT_IPC_BACKEND_DEFAULT;
    const cplat_ipc_endpoint af_unix_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint default_resolved{};
    cplat_ipc_internal_resolved_endpoint af_unix_resolved{};

    // Act
    const int default_rc = cplat_ipc_internal_endpoint_resolve(&default_ep, &default_resolved, nullptr);
    const int af_unix_rc = cplat_ipc_internal_endpoint_resolve(&af_unix_ep, &af_unix_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, default_rc);                                // [確認_正常系] - DEFAULT で解決できること。
    EXPECT_EQ(CPLAT_OK, af_unix_rc);                                // [確認_正常系] - AF_UNIX で解決できること。
    EXPECT_EQ(CPLAT_IPC_BACKEND_AF_UNIX, default_resolved.backend); // [確認_正常系] - DEFAULT が AF_UNIX になること。
    EXPECT_EQ(CPLAT_IPC_BACKEND_AF_UNIX, af_unix_resolved.backend); // [確認_正常系] - AF_UNIX のままであること。
}

// USER スコープで、cplat-ipc-u<uid>-<ns>-<inst>-<target> の抽象名へ解決することを確認する。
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
    EXPECT_EQ("cplat-ipc-u" + uid_text + "-ns1-inst1-svc",
              std::string(resolved.address));        // [確認_正常系] - 実効 uid を含む抽象名になること。
    EXPECT_EQ(CPLAT_IPC_SCOPE_USER, resolved.scope); // [確認_正常系] - スコープを引き継ぐこと。
    EXPECT_EQ('\0', resolved.parent_dir[0]);         // [確認_正常系] - 親ディレクトリが空であること。
    EXPECT_EQ(CPLAT_OK, default_rc);                 // [確認_正常系] - 既定の名前で解決できること。
    EXPECT_EQ(
        "cplat-ipc-u" + uid_text + "-cplat-ipc-default-svc",
        std::string(default_resolved.address)); // [確認_正常系] - 既定の名前空間とインスタンス名の抽象名になること。
}

// CUSTOM スコープで、cplat-ipc-c-<hash>-<ns>-<target> の抽象名へ解決し、
// custom_dir が異なればハッシュが異なることを確認する。
TEST_F(ipcEndpointTest, ResolveCustomScopeBuildsAbstractNameFromDirHash)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    ep.namespace_name = "ns1";
    cplat_ipc_endpoint other_ep = ep;
    other_ep.custom_dir = "/var/tmp/cplat_ipc_endpoint_test_other";
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_ipc_internal_resolved_endpoint other_resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);
    const int other_rc = cplat_ipc_internal_endpoint_resolve(&other_ep, &other_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);       // [確認_正常系] - 解決できること。
    EXPECT_EQ(CPLAT_OK, other_rc); // [確認_正常系] - 別の custom_dir でも解決できること。
    EXPECT_EQ("cplat-ipc-c-" + fnv1a_hex(ep.custom_dir) + "-ns1-svc",
              std::string(resolved.address)); // [確認_正常系] - custom_dir のハッシュを含む抽象名になること。
    EXPECT_STRNE(resolved.address, other_resolved.address); // [確認_正常系] - custom_dir が異なれば名前が異なること。
}

// CUSTOM スコープの抽象名が、107 バイトまで受け付け、108 バイトを CPLAT_ERR_INVALID_ARGUMENT で拒否し、
// 名前を空にすることを確認する (USER スコープの境界は ipcIntegrationTest で確認する)。
TEST_F(ipcEndpointTest, ResolveCustomScopeChecksAbstractNameLengthBoundary)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    ep.namespace_name = "n";

    // "cplat-ipc-c-" (12) + ハッシュ (16) + "-n-" (3) = 31 バイトの固定部分に、宛先名を足して 107 バイトと 108 バイトにする。
    const std::string exact_target(107U - 31U, 't');
    const std::string over_target(108U - 31U, 't');
    cplat_ipc_internal_resolved_endpoint exact_resolved{};
    cplat_ipc_internal_resolved_endpoint over_resolved{};

    // Act
    ep.target_name = exact_target.c_str();
    const int exact_rc = cplat_ipc_internal_endpoint_resolve(&ep, &exact_resolved, nullptr);
    ep.target_name = over_target.c_str();
    const int over_rc = cplat_ipc_internal_endpoint_resolve(&ep, &over_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, exact_rc);                        // [確認_正常系] - 107 バイトの名前を受け付けること。
    EXPECT_EQ(107U, std::strlen(exact_resolved.address)); // [確認_正常系] - 解決した名前が 107 バイトであること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_rc);       // [確認_異常系] - 108 バイトの名前を拒否すること。
    EXPECT_EQ('\0', over_resolved.address[0]);            // [確認_異常系] - 拒否した場合は、名前を空にすること。
}

// 名前付きパイプは Linux で使えないため、CPLAT_ERR_UNSUPPORTED を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveRejectsNamedPipeOnLinux)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, rc); // [確認_異常系] - 名前付きパイプを未サポートとして返すこと。
}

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

// 通信方式 DEFAULT と AF_UNIX の操作の表が、Linux の AF_UNIX の操作の表であることを確認する。
TEST_F(ipcEndpointTest, GetOpsReturnsUnixLinuxOpsForDefaultAndAfUnix)
{
    // Arrange
    const cplat_ipc_internal_transport_ops *default_ops = nullptr;
    const cplat_ipc_internal_transport_ops *af_unix_ops = nullptr;

    // Act
    const int default_rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_DEFAULT, &default_ops, nullptr);
    const int af_unix_rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_AF_UNIX, &af_unix_ops, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, default_rc); // [確認_正常系] - DEFAULT で取得できること。
    EXPECT_EQ(CPLAT_OK, af_unix_rc); // [確認_正常系] - AF_UNIX で取得できること。
    EXPECT_NE(nullptr, default_ops); // [確認_正常系] - DEFAULT の操作の表が NULL でないこと。
    EXPECT_EQ(cplat_ipc_internal_transport_unix_linux_ops(),
              default_ops); // [確認_正常系] - DEFAULT が Linux の AF_UNIX の表であること。
    EXPECT_EQ(cplat_ipc_internal_transport_unix_linux_ops(),
              af_unix_ops); // [確認_正常系] - AF_UNIX が Linux の AF_UNIX の表であること。
}

// 名前付きパイプの操作の表は Linux で取得できず、CPLAT_ERR_UNSUPPORTED を返し、NULL を返すことを確認する。
TEST_F(ipcEndpointTest, GetOpsRejectsNamedPipeOnLinux)
{
    // Arrange
    const cplat_ipc_internal_transport_ops *ops = reinterpret_cast<const cplat_ipc_internal_transport_ops *>(1);

    // Act
    const int rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_NAMED_PIPE, &ops, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, rc); // [確認_異常系] - 名前付きパイプを未サポートとして返すこと。
    EXPECT_EQ(nullptr, ops);              // [確認_異常系] - 操作の表を返さないこと。
}

#endif // PLATFORM_LINUX

#if defined(PLATFORM_WINDOWS)

// 名前付きパイプで、USER と CUSTOM のパイプ名へ解決し、書式化の失敗と一時ディレクトリの取得の失敗を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveNamedPipeBuildsPipeNames)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_ipc_endpoint custom_ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    custom_ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    custom_ep.namespace_name = "ns1";
    cplat_ipc_endpoint user_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    user_ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    user_ep.namespace_name = "ns1";
    user_ep.instance_name = "inst1";
    const std::string temp_dir = "C:/cplat_ipc_endpoint_test_temp";
    cplat_ipc_internal_resolved_endpoint custom_resolved{};
    cplat_ipc_internal_resolved_endpoint user_resolved{};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_path_get_temp_dir() が 1 回呼び出されること。
    // [Pre-Assert手順] - 固定の一時ディレクトリを返す。
    EXPECT_CALL(mock_cplat, cplat_path_get_temp_dir(_, _, _))
        .WillOnce(
            DoAll(SetArrayArgument<0>(temp_dir.c_str(), temp_dir.c_str() + temp_dir.size() + 1U), Return(CPLAT_OK)));

    // Act
    const int custom_rc = cplat_ipc_internal_endpoint_resolve(&custom_ep, &custom_resolved, nullptr);
    const int user_rc = cplat_ipc_internal_endpoint_resolve(&user_ep, &user_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, custom_rc); // [確認_正常系] - CUSTOM で解決できること。
    EXPECT_EQ(CPLAT_OK, user_rc);   // [確認_正常系] - USER で解決できること。
    EXPECT_EQ(CPLAT_IPC_BACKEND_NAMED_PIPE,
              custom_resolved.backend); // [確認_正常系] - 通信方式が名前付きパイプであること。
    EXPECT_EQ(
        "\\\\.\\pipe\\ns1-c-" + fnv1a_hex(custom_ep.custom_dir) + "-svc",
        std::string(
            custom_resolved.address)); // [確認_正常系] - CUSTOM のパイプ名に custom_dir のハッシュが含まれること。
    EXPECT_EQ(
        "\\\\.\\pipe\\ns1-u-" + fnv1a_hex(temp_dir) + "-inst1-svc",
        std::string(
            user_resolved.address)); // [確認_正常系] - USER のパイプ名に一時ディレクトリのハッシュが含まれること。
}

// 名前付きパイプで、書式化に失敗した場合に CPLAT_ERR_BUFFER_TOO_SMALL を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveNamedPipeReturnsBufferTooSmallOnSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_ipc_endpoint custom_ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    custom_ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    cplat_ipc_endpoint user_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    user_ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - パイプ名の書式を指定した cplat_snprintf() が 2 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, StartsWith("\\\\.\\pipe\\")))
        .Times(2)
        .WillRepeatedly(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int custom_rc = cplat_ipc_internal_endpoint_resolve(&custom_ep, &resolved, nullptr);
    const int user_rc = cplat_ipc_internal_endpoint_resolve(&user_ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, custom_rc); // [確認_異常系] - CUSTOM の書式化の失敗を返すこと。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, user_rc);   // [確認_異常系] - USER の書式化の失敗を返すこと。
}

// 一時ディレクトリの取得に失敗した場合に、その結果コードを返すことを確認する (名前付きパイプと AF_UNIX の USER)。
TEST_F(ipcEndpointTest, ResolveUserScopeReturnsTempDirFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_ipc_endpoint pipe_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    pipe_ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    const cplat_ipc_endpoint unix_ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_path_get_temp_dir() が 2 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_path_get_temp_dir(_, _, _)).Times(2).WillRepeatedly(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int pipe_rc = cplat_ipc_internal_endpoint_resolve(&pipe_ep, &resolved, nullptr);
    const int unix_rc = cplat_ipc_internal_endpoint_resolve(&unix_ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, pipe_rc); // [確認_異常系] - 名前付きパイプで取得の失敗の結果コードを返すこと。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, unix_rc); // [確認_異常系] - AF_UNIX で取得の失敗の結果コードを返すこと。
}

// AF_UNIX の USER スコープで、<一時ディレクトリ>/<ns>/<inst>/<target>.sock へ解決することを確認する。
TEST_F(ipcEndpointTest, ResolveUserScopeBuildsSocketPath)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    ep.namespace_name = "ns1";
    ep.instance_name = "inst1";
    const std::string temp_dir = "C:/cplat_ipc_endpoint_test_temp";
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_path_get_temp_dir() が 1 回呼び出されること。
    // [Pre-Assert手順] - 固定の一時ディレクトリを返す。
    EXPECT_CALL(mock_cplat, cplat_path_get_temp_dir(_, _, _))
        .WillOnce(
            DoAll(SetArrayArgument<0>(temp_dir.c_str(), temp_dir.c_str() + temp_dir.size() + 1U), Return(CPLAT_OK)));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 解決できること。
    EXPECT_EQ(temp_dir + "/ns1/inst1/svc.sock",
              std::string(resolved.address)); // [確認_正常系] - ソケットのパスが一時ディレクトリの配下になること。
    EXPECT_EQ(
        temp_dir + "/ns1/inst1",
        std::string(resolved.parent_dir)); // [確認_正常系] - 親ディレクトリがソケットのパスのディレクトリであること。
}

// AF_UNIX の CUSTOM スコープで、custom_dir の区切りを '/' へ揃えてソケットのパスへ解決することを確認する。
TEST_F(ipcEndpointTest, ResolveCustomScopeNormalizesSeparators)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    ep.custom_dir = "C:\\cplat_ipc_endpoint_test\\dir";
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 解決できること。
    EXPECT_EQ("C:/cplat_ipc_endpoint_test/dir/svc.sock",
              std::string(resolved.address)); // [確認_正常系] - 区切りが '/' になること。
    EXPECT_EQ("C:/cplat_ipc_endpoint_test/dir",
              std::string(resolved.parent_dir)); // [確認_正常系] - 親ディレクトリが揃うこと。
}

// AF_UNIX の CUSTOM スコープで、custom_dir が作業領域に収まらない長さの場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveCustomScopeRejectsOversizedCustomDir)
{
    // Arrange
    cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    const std::string long_dir(CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE, 'd');
    ep.custom_dir = long_dir.c_str();
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 領域の長さ以上の custom_dir を拒否すること。
}

// AF_UNIX の USER スコープで、ディレクトリの書式化に失敗した場合に、CPLAT_ERR_BUFFER_TOO_SMALL を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveUserScopeReturnsBufferTooSmallOnDirSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_USER);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 一時ディレクトリ、名前空間、インスタンス名をつないだディレクトリを書式化する cplat_snprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, EndsWith("/cplat-ipc/default"))).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 書式化の失敗を CPLAT_ERR_BUFFER_TOO_SMALL で返すこと。
}

// AF_UNIX で、ソケットのパスの書式化に失敗した場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcEndpointTest, ResolveUnixSocketPathRejectsAddressSnprintfFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_ipc_endpoint ep = make_endpoint(CPLAT_IPC_SCOPE_CUSTOM);
    cplat_ipc_internal_resolved_endpoint resolved{};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - custom_dir を作業領域と parent_dir へ写す cplat_snprintf() が 2 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, StrEq("/var/tmp/cplat_ipc_endpoint_test"))).Times(2);
    // [Pre-Assert確認_異常系] - ソケットのパス (末尾が .sock) を書式化する cplat_snprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_snprintf(_, _, EndsWith(".sock"))).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int rc = cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 書式化の失敗を引数不正として返すこと。
}

// 通信方式ごとの操作の表を取得し、DEFAULT と AF_UNIX が Windows の AF_UNIX、NAMED_PIPE が名前付きパイプの表であることを確認する。
TEST_F(ipcEndpointTest, GetOpsReturnsOpsPerBackendOnWindows)
{
    // Arrange
    const cplat_ipc_internal_transport_ops *default_ops = nullptr;
    const cplat_ipc_internal_transport_ops *af_unix_ops = nullptr;
    const cplat_ipc_internal_transport_ops *pipe_ops = nullptr;

    // Act
    const int default_rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_DEFAULT, &default_ops, nullptr);
    const int af_unix_rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_AF_UNIX, &af_unix_ops, nullptr);
    const int pipe_rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_NAMED_PIPE, &pipe_ops, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, default_rc); // [確認_正常系] - DEFAULT で取得できること。
    EXPECT_EQ(CPLAT_OK, af_unix_rc); // [確認_正常系] - AF_UNIX で取得できること。
    EXPECT_EQ(CPLAT_OK, pipe_rc);    // [確認_正常系] - NAMED_PIPE で取得できること。
    EXPECT_EQ(cplat_ipc_internal_transport_unix_windows_ops(),
              default_ops); // [確認_正常系] - DEFAULT が Windows の AF_UNIX の表であること。
    EXPECT_EQ(cplat_ipc_internal_transport_unix_windows_ops(),
              af_unix_ops); // [確認_正常系] - AF_UNIX が Windows の AF_UNIX の表であること。
    EXPECT_EQ(cplat_ipc_internal_transport_pipe_windows_ops(),
              pipe_ops); // [確認_正常系] - NAMED_PIPE が名前付きパイプの表であること。
}

#endif // PLATFORM_WINDOWS

// 操作の表の取得の引数の検査: 格納先が NULL の場合と、未知の通信方式の場合に、CPLAT_ERR_INVALID_ARGUMENT を返し、
// 未知の通信方式では NULL を返すことを確認する。
TEST_F(ipcEndpointTest, GetOpsRejectsNullOutputAndUnknownBackend)
{
    // Arrange
    const cplat_ipc_internal_transport_ops *ops = reinterpret_cast<const cplat_ipc_internal_transport_ops *>(1);

    // Act
    const int null_rc = cplat_ipc_internal_transport_get_ops(CPLAT_IPC_BACKEND_AF_UNIX, nullptr, nullptr);
    const int unknown_rc = cplat_ipc_internal_transport_get_ops(out_of_range_enum<cplat_ipc_backend>(), &ops, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_rc);    // [確認_異常系] - 格納先が NULL の場合に拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, unknown_rc); // [確認_異常系] - 未知の通信方式を拒否すること。
    EXPECT_EQ(nullptr, ops);                           // [確認_異常系] - 未知の通信方式では操作の表を返さないこと。
}

// 接続相手が自身と同じユーザーの場合だけ、CPLAT_OK を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcEndpointTest, VerifyPeerAcceptsOnlySameUser)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    g_peer = FakePeer{};
    g_peer.id = self_user_id(); // [状態] - 接続相手を、自身と同じユーザーにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 実効ユーザーを指定した cplat_account_get_current() が 2 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .Times(2);

    // Act
    const int same_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);
    const cplat_ipc_internal_transport_conn *same_conn = g_peer.last_conn;
    g_peer.id.value[g_peer.id.size - 1U] ^= 1U; // [手順] - 接続相手を、識別子の最後のバイトだけが異なるユーザーにする。
    const int other_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, same_rc);                     // [確認_正常系] - 同じユーザーを許可すること。
    EXPECT_EQ(fake_conn(), same_conn);                // [確認_正常系] - 渡した接続の相手を問い合わせること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_rc); // [確認_異常系] - 異なるユーザーを拒否すること。
}

// 自身のユーザーを取得できない場合に、接続相手を許可しないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcEndpointTest, VerifyPeerRejectsWhenSelfUserIsUnavailable)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    const cplat_account_id zero{};
    g_peer = FakePeer{}; // [状態] - 接続相手の取得は成功し、0 で初期化した識別子を返すようにする。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_account_get_current() が 2 回呼び出されること。
    // [Pre-Assert手順] - どちらも接続相手と同じ値を書き込み、1 回目は CPLAT_ERR_UNKNOWN、2 回目は CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(zero), Return(CPLAT_ERR_UNKNOWN)))
        .WillOnce(DoAll(SetArgPointee<2>(zero), Return(CPLAT_ERR_OUT_OF_MEMORY)));

    // Act
    const int unknown_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);
    const int memory_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, unknown_rc); // [確認_異常系] - 確かめられない相手を拒否すること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_rc);      // [確認_異常系] - メモリの不足は、その結果コードを返すこと。
}

// 接続相手のユーザーを取得できない場合に、接続相手を許可しないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcEndpointTest, VerifyPeerRejectsWhenPeerUserIsUnavailable)
{
    // Arrange
    const cplat_ipc_internal_transport_ops ops = fake_peer_ops();
    g_peer = FakePeer{};
    g_peer.id = self_user_id(); // [状態] - 接続相手の識別子は、自身と同じ値にする。

    // Act
    g_peer.rc = CPLAT_ERR_NOT_FOUND; // [手順] - 接続相手の取得を CPLAT_ERR_NOT_FOUND で失敗させる。
    const int not_found_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);
    g_peer.rc = CPLAT_ERR_OUT_OF_MEMORY; // [手順] - 接続相手の取得を CPLAT_ERR_OUT_OF_MEMORY で失敗させる。
    const int memory_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);
    g_peer.rc = CPLAT_ERR_WOULD_BLOCK; // [手順] - 接続相手を、データを受け取るまで識別できない状態にする。
    const int would_block_rc = cplat_ipc_internal_verify_peer(&ops, fake_conn(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, not_found_rc); // [確認_異常系] - 確かめられない相手を拒否すること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_rc);        // [確認_異常系] - メモリの不足は、その結果コードを返すこと。
    // [確認_異常系] - 後で確かめ直す必要があることを、CPLAT_ERR_WOULD_BLOCK で返すこと。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, would_block_rc);
    EXPECT_EQ(3, g_peer.calls); // [確認_異常系] - 確認のたびに、接続相手を 1 回ずつ問い合わせること。
}

/*
 * 次の条件は、到達できない (how-to-test.md「到達できない条件への対処」手順 3)。
 * - prod/libsrc/cplat_ipc/ipc_endpoint.c の cplat_ipc_internal_transport_get_ops の、
 *   PLATFORM_LINUX でも PLATFORM_WINDOWS でもない環境の CPLAT_ERR_UNSUPPORTED を返す分岐:
 *   Linux と Windows 以外の OS では、このテストをビルドしないため。
 * - prod/libsrc/cplat_ipc/ipc_endpoint.c の is_valid_token の value == NULL の条件のうち、名前空間とインスタンス名が
 *   NULL の場合: 呼び出し元の cplat_ipc_internal_endpoint_resolve が、NULL と空を既定値へ置き換えた後に検査するため。
 *   宛先名が NULL の場合は、ResolveRejectsInvalidTokens で確認する。
 * - prod/libsrc/cplat_ipc/ipc_endpoint.c の cplat_ipc_internal_endpoint_resolve の、Windows 名前付きパイプ用の
 *   アドレス解決 (backend == AF_UNIX が偽になる分岐と、パイプ名の組み立て) を、Linux で実行する分岐:
 *   Linux では、NAMED_PIPE が先に CPLAT_ERR_UNSUPPORTED を返し、通信方式は常に AF_UNIX になるため到達できない。
 *   Windows では、ResolveNamedPipe* のテストで確認する。
 * - Windows で、resolve_unix_socket_path の custom_dir を base_dir へ写す cplat_snprintf() と、base_dir を
 *   parent_dir へ写す cplat_snprintf() が失敗する分岐: 直前の strlen() の検査で、写す文字列が宛先に収まることを
 *   確かめているため、書式化は失敗しない。
 */

} // namespace
