#include <testfw.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include <cplat/base/error.h>
#include <cplat/test/syslog_test.h>
#include <cplat/base/platform.h>
#include <cplat/account/account.h>
#include <cplat/account/account_token.h>
#include <cplat/argparser/argparser.h>
#include <cplat/clock/clock.h>
#include <cplat/clock/timespan.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/deadline.h>
#include <cplat/clock/utc_time.h>
#include <cplat/clock/local_time.h>
#include <cplat/compress/compress.h>
#include <cplat/console/console.h>
#include <cplat/crt/fcntl.h>
#include <cplat/crt/file.h>
#include <cplat/crt/path.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/string.h>
#include <cplat/crt/sys/stat.h>
#include <cplat/crt/time.h>
#include <cplat/crt/unistd.h>
#include <cplat/base/error_message.h>
#include <cplat/crypto/crypto.h>
#include <cplat/crypto/random.h>
#include <cplat/net/byteorder.h>
#include <cplat/net/endpoint.h>
#include <cplat/net/socket.h>
#include <cplat/hashtable/hashtable.h>
#include <cplat/mmap/mmap.h>
#include <cplat/prompt/pinned_prompt.h>
#include <cplat/prompt/prompt.h>
#include <cplat/runtime/abort.h>
#include <cplat/runtime/elevated_process.h>
#include <cplat/locale/ui_language.h>
#include <cplat/runtime/host.h>
#include <cplat/runtime/memory_lock.h>
#include <cplat/regex/regex.h>

#include <cplat/runtime/module.h>
#include <cplat/runtime/process.h>
#include <cplat/runtime/shutdown.h>
#include <cplat/runtime/sym_loader.h>
#include <cplat/service/service.h>
#include <cplat/session/session.h>
#include <cplat/session/session_id.h>
#include <cplat/string_catalog/filter.h>
#include <cplat/string_catalog/string_catalog.h>
#include <cplat/sync/sync.h>
#include <cplat/trace/trace_file.h>
#include <cplat/trace/tracer.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/account_token_windows.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/runtime/process_priority_windows.h>
    #include <cplat/runtime/process_windows.h>
    #include <cplat/session/session_windows.h>
    #include <cplat/trace/etw.h>
    #include <cplat/trace/eventlog.h>
    #include <cplat/win32/win32.h>
#elif defined(PLATFORM_LINUX)
    #include <cplat/net/socket_linux.h>
    #include <cplat/runtime/process_priority_linux.h>
    #include <cplat/runtime/stack_limit_linux.h>
    #include <cplat/trace/syslog.h>
#endif /* PLATFORM_ */

// libcplat が公開エクスポートすべき関数の一覧は、mock_cplat と同じ表を使う。
// 関数を追加または削除するときは、test/include/mock_cplat_api_table.h を編集する。
// 可変長引数の関数は、test/include/mock_cplat_variadic_api_table.h を編集する。

// libcplat が公開エクスポートすべき変数の一覧。
// 現時点ではエントリなし (公開ヘッダーに dllexport 付きの変数エクスポートが存在しないため)。
// 公開ヘッダーへ変数エクスポートを追加する場合は、ここへ EXPORT_ENTRY(変数名, 型 *) の形で登録する。
// decltype(&name) はオブジェクトに対しても型 * を返すため、関数と同じ
// static_assert / kExpectedExportNames / symbol_names_match の仕組みがそのまま使える。
#define CPLAT_EXPORT_VARIABLE_TABLE(EXPORT_ENTRY)

// シグネチャの static_assert と期待シンボル名一覧を、表から生成する。
// 定型マクロ (TESTFW_EXPORT_STATIC_ASSERT_ENTRY/TESTFW_EXPORT_NAME_ENTRY) は
// framework/testfw/include/export_check.h 側の共通定義を使う。
#if defined(PLATFORM_LINUX)
    // GCC は format 属性付き関数ポインター型を std::is_same のテンプレート引数にすると、
    // ABI シグネチャ比較の対象外である format 属性を無視したことを警告するため、この比較だけ抑制する。
    // see: https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/Warning-Options.html#index-Wignored-attributes
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wignored-attributes"
#endif /* PLATFORM_LINUX */
#define MOCK_CPLAT_RET(type, name, params, args) TESTFW_EXPORT_STATIC_ASSERT_ENTRY(name, type(CPLAT_API *) params)
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET
#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) \
    TESTFW_EXPORT_STATIC_ASSERT_ENTRY(name, type(CPLAT_API *) params)
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC
CPLAT_EXPORT_VARIABLE_TABLE(TESTFW_EXPORT_STATIC_ASSERT_ENTRY)
#if defined(PLATFORM_LINUX)
    #pragma GCC diagnostic pop
#endif /* PLATFORM_LINUX */

static const char *const kExpectedExportNames[] = {
#define MOCK_CPLAT_RET(type, name, params, args) TESTFW_EXPORT_NAME_ENTRY(name, type(CPLAT_API *) params)
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET
#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) TESTFW_EXPORT_NAME_ENTRY(name, type(CPLAT_API *) params)
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC
    CPLAT_EXPORT_VARIABLE_TABLE(TESTFW_EXPORT_NAME_ENTRY)};

static const std::map<std::string, std::string> kExpectedExportSignatures = {
#define MOCK_CPLAT_RET(type, name, params, args) TESTFW_EXPORT_SIGNATURE_ENTRY(name, type(CPLAT_API *) params)
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET
#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) \
    TESTFW_EXPORT_SIGNATURE_ENTRY(name, type(CPLAT_API *) params)
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC
    CPLAT_EXPORT_VARIABLE_TABLE(TESTFW_EXPORT_SIGNATURE_ENTRY)};

class exportTest : public Test
{
  protected:
    std::string workspace_root;
    std::string dll_path;

    // [サブ手順 名前=exportTest.SetUp]
    void SetUp() override
    {
        workspace_root = findWorkspaceRoot();
        // [状態確認] - workspace_root.empty() の戻り値が false であること。
        ASSERT_FALSE(workspace_root.empty()) << "ワークスペースルートが見つかりません";
        dll_path = workspace_root + "/app/cplat/prod/lib/libcplat" TESTFW_SHARED_LIBRARY_EXTENSION;
    }
    // [サブ手順終了]
};

// libcplat のエクスポート シンボル名が期待値テーブルと完全一致することの確認
// [サブ手順参照 名前=exportTest.SetUp]
TEST_F(exportTest, symbol_names_match)
{
    // Arrange
    std::set<std::string> expected(
        std::begin(kExpectedExportNames),
        std::end(kExpectedExportNames)); // [状態] - mock_cplat の API の表から期待シンボル名一覧を構築する。
#if defined(PLATFORM_WINDOWS)
    // _ident_manifest_libcplat_dll は gen_ident_manifest.py が自動生成するビルド識別データであり、
    // 関数ではないためシグネチャ検証の対象外としつつ、名前一致の期待値には含める。
    expected.insert(testing::identManifestSymbolName(
        "libcplat" TESTFW_SHARED_LIBRARY_EXTENSION)); // [状態] - IDENT manifest シンボル名を期待値へ追加する (Windows のみ実際にエクスポートされる)。
#endif                                                /* PLATFORM_WINDOWS */

    // Pre-Assert

    // Act
    std::set<std::string> actual = testing::getActualExportNames(
        dll_path); // [手順] - dumpbin/nm で libcplat の実際のエクスポート一覧を取得するために DLL のパスを指定して testing::getActualExportNames() を呼び出す。

    // Assert
    // [サブ手順参照 名前=testing.expectExportNamesMatch]
    testing::expectExportNamesMatch(
        expected, actual,
        kExpectedExportSignatures); // 期待シンボルとの不足/想定外がないこと (Windows / Linux とも完全一致)。
}

// 公開ヘッダーの変数宣言が dllexport マクロ (CPLAT_EXPORT) を
// 伴わずに追加されていないことの確認
// [サブ手順参照 名前=exportTest.SetUp]
TEST_F(exportTest, public_header_variables_declare_export_macro)
{
    // Arrange
    std::string include_dir =
        workspace_root +
        "/app/cplat/prod/include"; // [状態] - 公開ヘッダーのディレクトリを "/app/cplat/prod/include" に設定する。

    // Pre-Assert

    // Act
    std::vector<std::string> undecorated = testing::findUndecoratedExternVariables(
        include_dir,
        "CPLAT_EXPORT"); // [手順] - CPLAT_EXPORT を伴わない extern 変数宣言を集めるために prod/include を走査対象に指定して testing::findUndecoratedExternVariables() を呼び出す。

    // Assert
    // [確認_正常系] - undecorated.empty() の戻り値が true であること。(CPLAT_EXPORT を伴わない変数宣言が 1 件もないことの確認)
    EXPECT_TRUE(undecorated.empty()) << "CPLAT_EXPORT を伴わない変数宣言: " << testing::joinNames(undecorated);
}
