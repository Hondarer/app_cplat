#include <testfw.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <type_traits>

#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/clock/timespan.h>
#include <cplat/ipc/ipc.h>

#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) \
    TESTFW_EXPORT_STATIC_ASSERT_ENTRY(name, type(CPLAT_IPC_API *) params)
#define MOCK_CPLAT_IPC_VOID MOCK_CPLAT_IPC_RET
#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET

static const char *const kExpectedExportNames[] = {
#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) \
    TESTFW_EXPORT_NAME_ENTRY(name, type(CPLAT_IPC_API *) params)
#define MOCK_CPLAT_IPC_VOID MOCK_CPLAT_IPC_RET
#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET
};

static const std::map<std::string, std::string> kExpectedExportSignatures = {
#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) \
    TESTFW_EXPORT_SIGNATURE_ENTRY(name, type(CPLAT_IPC_API *) params)
#define MOCK_CPLAT_IPC_VOID MOCK_CPLAT_IPC_RET
#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET
};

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
        dll_path = workspace_root + "/app/cplat/prod/lib/libcplat_ipc" TESTFW_SHARED_LIBRARY_EXTENSION;
    }
    // [サブ手順終了]
};

// libcplat_ipc のエクスポート シンボル名が期待値テーブルと完全一致することの確認
// [サブ手順参照 名前=exportTest.SetUp]
TEST_F(exportTest, symbol_names_match)
{
    // Arrange
    std::set<std::string> expected(
        std::begin(kExpectedExportNames),
        std::end(kExpectedExportNames)); // [状態] - mock_cplat_ipc_api_table.h から期待シンボル名一覧を構築する。
#if defined(PLATFORM_WINDOWS)
    // _ident_manifest_libcplat_ipc_dll は gen_ident_manifest.py が自動生成するビルド識別データであり、
    // 関数ではないためシグネチャ検証の対象外としつつ、名前一致の期待値には含める。
    expected.insert(testing::identManifestSymbolName(
        "libcplat_ipc" TESTFW_SHARED_LIBRARY_EXTENSION)); // [状態] - IDENT manifest シンボル名を期待値へ追加する (Windows のみ実際にエクスポートされる)。
#endif                                                    /* PLATFORM_WINDOWS */

    // Pre-Assert

    // Act
    std::set<std::string> actual = testing::getActualExportNames(
        dll_path); // [手順] - dumpbin/nm で libcplat_ipc の実際のエクスポート一覧を取得するために DLL のパスを指定して testing::getActualExportNames() を呼び出す。

    // Assert
    // [サブ手順参照 名前=testing.expectExportNamesMatch]
    testing::expectExportNamesMatch(
        expected, actual,
        kExpectedExportSignatures); // 期待シンボルとの不足/想定外がないこと (Windows / Linux とも完全一致)。
}
