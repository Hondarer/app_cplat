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

// libcplat_ipc が公開エクスポートすべき関数の一覧。
// 関数の追加・削除は、このテーブルのみを編集する。
// 名前一致チェックとシグネチャの static_assert は、いずれも本テーブルから生成する。
#define CPLAT_IPC_EXPORT_TABLE(EXPORT_ENTRY) \
    /* cplat/ipc/ipc.h */ \
    EXPORT_ENTRY(cplat_ipc_call, \
                 int(CPLAT_IPC_API *)(const cplat_ipc_endpoint *endpoint, uint32_t method_id, \
                                      const void *request_data, size_t request_size, void *response_buffer, \
                                      size_t response_capacity, size_t *response_size_out, int *status_out, \
                                      cplat_timespan timeout, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_ipc_client_open, \
                 int(CPLAT_IPC_API *)(const cplat_ipc_endpoint *endpoint, cplat_timespan timeout, \
                                      cplat_ipc_client **client_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_ipc_client_call, \
                 int(CPLAT_IPC_API *)(cplat_ipc_client * client, uint32_t method_id, const void *request_data, \
                                      size_t request_size, void *response_buffer, size_t response_capacity, \
                                      size_t *response_size_out, int *status_out, cplat_timespan timeout, \
                                      cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_ipc_client_close, void(CPLAT_IPC_API *)(cplat_ipc_client * client)) \
    EXPORT_ENTRY(cplat_ipc_server_create, \
                 int(CPLAT_IPC_API *)(const cplat_ipc_endpoint *endpoint, const cplat_ipc_server_options *options, \
                                      cplat_ipc_server **server_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_ipc_server_register_handler, \
                 int(CPLAT_IPC_API *)(cplat_ipc_server * server, uint32_t method_id, cplat_ipc_handler_fn handler, \
                                      void *user_context)) \
    EXPORT_ENTRY(cplat_ipc_server_start, int(CPLAT_IPC_API *)(cplat_ipc_server * server, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_ipc_server_stop, \
                 int(CPLAT_IPC_API *)(cplat_ipc_server * server, cplat_timespan timeout, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_ipc_server_dispose, void(CPLAT_IPC_API *)(cplat_ipc_server * server))

// テーブルからシグネチャの static_assert と期待シンボル名一覧を生成する。
// 定型マクロ (TESTFW_EXPORT_STATIC_ASSERT_ENTRY/TESTFW_EXPORT_NAME_ENTRY) は
// framework/testfw/include/export_check.h 側の共通定義を使う。
CPLAT_IPC_EXPORT_TABLE(TESTFW_EXPORT_STATIC_ASSERT_ENTRY)

static const char *const kExpectedExportNames[] = {CPLAT_IPC_EXPORT_TABLE(TESTFW_EXPORT_NAME_ENTRY)};

static const std::map<std::string, std::string> kExpectedExportSignatures = {
    CPLAT_IPC_EXPORT_TABLE(TESTFW_EXPORT_SIGNATURE_ENTRY)};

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
        std::end(kExpectedExportNames)); // [状態] - CPLAT_IPC_EXPORT_TABLE から期待シンボル名一覧を構築する。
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
