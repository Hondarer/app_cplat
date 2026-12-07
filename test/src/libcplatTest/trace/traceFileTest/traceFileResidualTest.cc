#include "traceFileRegistryTest.h"

#include <testfw.h>
#include "../../../cplat_test_timespan.h"

#include <mock_cplat.h>
#include <mock_stdio.h>

#include <cplat/trace/trace_file.h>
#include <cplat/trace/backends/file/trace_file_internal.h>

#include "trace_file.inject.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

using testing::_;
using testing::DoDefault;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

using traceFileResidualTest = traceFileRegistryTest;

// レジストリの初回ロック生成が失敗した場合に再試行や NULL ロック操作をしないことの確認
// [サブ手順参照 名前=traceFileRegistryTest.SetUp]
TEST_F(traceFileResidualTest, registry_initialization_failure_is_retained)
{
    // Arrange
    auto &mock = mock_cplat;
    ASSERT_TRUE(CreateTemporaryDirectory()); // [状態確認] - 一時ディレクトリを作成できること。
    const std::string path = (temporary_directory / "registry-failure.log").string();

    // Pre-Assert
    EXPECT_CALL(mock, cplat_local_lock_create(_))
        .WillOnce(Return(
            CPLAT_ERR_OUT_OF_MEMORY)); // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_create() から CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock, cplat_local_lock_lock(_, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_local_lock_lock() が呼び出されないこと。

    // Act
    cplat_trace_file_sink *first =
        cplat_trace_file_sink_create(path.c_str(), 0, 0, 0); // [手順] - 初回生成を失敗させる。
    cplat_trace_file_sink *second =
        cplat_trace_file_sink_create(path.c_str(), 0, 0, 0); // [手順] - 初回失敗後に再度生成する。

    // Assert
    EXPECT_EQ(nullptr, first);                   // [確認_異常系] - 初回生成が失敗すること。
    EXPECT_EQ(nullptr, second);                  // [確認_異常系] - 再度の生成も安全に失敗すること。
    EXPECT_FALSE(std::filesystem::exists(path)); // [確認_異常系] - 初期化失敗時にログ ファイルが存在しないこと。
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]
