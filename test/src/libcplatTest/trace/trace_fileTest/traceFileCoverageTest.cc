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

namespace
{

constexpr uint64_t kFileIndex = 100;

static void set_file_id(cplat_file_id *id_out, const uint64_t volume, const uint64_t index)
{
    id_out->volume = volume;
    id_out->index = index;
}

} // namespace

class traceFileCoverageTest : public traceFileRegistryTest
{
  protected:
    // [サブ手順 名前=traceFileCoverageTest.SetUp]
    void SetUp() override
    {
        traceFileRegistryTest::SetUp(); // [サブ手順参照 名前=traceFileRegistryTest.SetUp]

        ON_CALL(mock_cplat, cplat_utc_time_now(_))
            .WillByDefault(
                [](cplat_utc_time *timestamp)
                {
                    timestamp->tv_sec = 1714100645LL;
                    timestamp->tv_nsec = 678000000;
                    return CPLAT_OK;
                }); // [状態] - cplat_utc_time_now() から、固定の現在時刻を設定して戻るように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, _, _, _))
            .WillByDefault(
                [](cplat_local_time *, int, char *buf, const size_t buf_size)
                {
                    snprintf(buf, buf_size, "%s", "2026-04-26T03:04:05.678+09:00");
                    return CPLAT_OK;
                });
        // [状態] - cplat_local_time_format_rfc3339() から、"2026-04-26T03:04:05.678+09:00" を格納して CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_file_open(_, _, _, _)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_file_open() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_file_get_size(_, _, _))
            .WillByDefault(
                [](const cplat_file *, size_t *size_out, cplat_error *)
                {
                    *size_out = 0;
                    return CPLAT_OK;
                });
        // [状態] - cplat_file_get_size() から、サイズに 0 を設定して CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_file_write(_, _, _, _)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_file_write() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_file_close(_, _)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_file_close() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_remove(_, _)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_remove() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_rename(_, _, _)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_rename() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_file_get_id(_, _, _))
            .WillByDefault(
                [](const cplat_file *, cplat_file_id *id_out, cplat_error *)
                {
                    set_file_id(id_out, 1, kFileIndex);
                    return CPLAT_OK;
                });
        // [状態] - cplat_file_get_id() から、固定のファイル同一性を設定して CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_file_get_path_id(_, _, _))
            .WillByDefault(
                [](const char *, cplat_file_id *id_out, cplat_error *)
                {
                    set_file_id(id_out, 1, kFileIndex);
                    return CPLAT_OK;
                });
        // [状態] - cplat_file_get_path_id() から、固定のファイル同一性を設定して CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_interprocess_lock_open(_, _))
            .WillByDefault(
                [](const char *, cplat_interprocess_lock **lock)
                {
                    static int dummy_lock = 0;
                    *lock = (cplat_interprocess_lock *)&dummy_lock;
                    return CPLAT_OK;
                });
        // [状態] - cplat_interprocess_lock_open() から、ダミーのロックを設定して CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_interprocess_lock_lock(_, _)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_interprocess_lock_lock() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_interprocess_lock_unlock(_)).WillByDefault(Return(CPLAT_OK));
        // [状態] - cplat_interprocess_lock_unlock() から CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat, cplat_interprocess_lock_dispose(_)).WillByDefault(Return());
        // [状態] - cplat_interprocess_lock_dispose() から戻るように既定動作を設定する。
    }
    // [サブ手順終了]
};

// 完全なパス解決に失敗した場合に元のパスで sink を登録することの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, create_uses_original_path_when_full_path_resolution_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_path_get_full(_, _, _, StrEq("relative.log")))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_path_get_full() が "relative.log" と等しい文字列を指定して 1 回呼び出されること。(完全なパス解決を失敗させることの確認)
                                 // [Pre-Assert手順] - cplat_path_get_full() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_file_open(_, StrEq("relative.log"), _, _))
        .WillOnce(Return(
            CPLAT_OK)); // [Pre-Assert確認_正常系] - cplat_file_open() が "relative.log" と等しい文字列を指定して 1 回呼び出されること。(元のパスでファイルを開くことの確認)
                        // [Pre-Assert手順] - cplat_file_open() から CPLAT_OK を返す。

    // Act
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "relative.log", 0, 0,
        0); // [手順] - 完全なパス解決が失敗する状態で、"relative.log" を指定して cplat_trace_file_sink_create() を呼び出す。

    // Assert
    ASSERT_NE(nullptr,
              handle); // [確認_正常系] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// レジストリの後方検索と容量再拡張を行うことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, registry_expands_and_finds_later_sink)
{
    // Arrange
    std::vector<cplat_trace_file_sink *> handles;

    // Pre-Assert

    // Act
    for (int index = 0; index < 9; ++index)
    {
        std::string path = "registry-" + std::to_string(index) + ".log";
        handles.push_back(cplat_trace_file_sink_create(
            path.c_str(), 0, 0, 0)); // [手順] - 異なるパスを指定して cplat_trace_file_sink_create() を 9 回呼び出す。
    }
    cplat_trace_file_sink_dispose(
        handles.back()); // [手順] - レジストリの後方にある sink を指定して cplat_trace_file_sink_dispose() を呼び出す。
    handles.pop_back();

    // Assert
    for (cplat_trace_file_sink *handle : handles)
    {
        ASSERT_NE(
            nullptr,
            handle); // [確認_正常系 回数=8] - 残った 8 個の cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。
    }

    // Cleanup
    for (cplat_trace_file_sink *handle : handles)
    {
        cplat_trace_file_sink_dispose(handle);
    }
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 親ディレクトリ解決と初期サイズ取得に失敗しても sink を生成することの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, create_accepts_empty_path_and_size_query_failure)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_size(_, _, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_file_get_size() が 1 回呼び出されること。(初期ファイル サイズの取得を失敗させることの確認)
                                 // [Pre-Assert手順] - cplat_file_get_size() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "", 0, 0, 0); // [手順] - 空パスを指定して cplat_trace_file_sink_create() を呼び出す。

    // Assert
    ASSERT_NE(nullptr,
              handle); // [確認_正常系] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 共有ファイルの同一性を取得できない場合に書き込み前に開き直すことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, shared_write_reopens_when_file_identity_is_unavailable)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_id(_, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN))
        .WillOnce(
            DoDefault()); // [Pre-Assert確認_正常系] - cplat_file_get_id() が 2 回呼び出されること。(create 時に 1 回失敗させ、以降は既定動作へ委譲することの確認)
    // [Pre-Assert手順] - cplat_file_get_id() から 1 回目は CPLAT_ERR_UNKNOWN を返し、2 回目は既定動作へ委譲する。

    // Arrange
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "identity-unavailable.log", 0, 0,
        CPLAT_TRACE_FILE_SINK_SHARED); // [状態] - ファイル同一性を保持しない共有 sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_close(_, _))
        .Times(
            2); // [Pre-Assert確認_異常系] - cplat_file_close() が 2 回呼び出されること。(開き直し前と sink 破棄時にファイルを閉じることの確認)
    EXPECT_CALL(mock_cplat, cplat_file_open(_, StrEq("identity-unavailable.log"), _, _))
        .WillOnce(Return(
            CPLAT_OK)); // [Pre-Assert確認_異常系] - cplat_file_open() が "identity-unavailable.log" と等しい文字列を指定して 1 回呼び出されること。(ファイルを開き直すことの確認)
    // [Pre-Assert手順] - cplat_file_open() から CPLAT_OK を返す。

    // Act
    int result = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - 同一性不明の共有 sink と "message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result); // [確認_正常系] - cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 共有ファイルのパス同一性取得に失敗した場合に開き直すことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, shared_write_reopens_when_path_identity_query_fails)
{
    // Arrange
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "path-identity-error.log", 0, 0, CPLAT_TRACE_FILE_SINK_SHARED); // [状態] - 共有モードの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_path_id(StrEq("path-identity-error.log"), _, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_file_get_path_id() が "path-identity-error.log" と等しい文字列を指定して 1 回呼び出されること。(パスのファイル同一性の取得を失敗させることの確認)
                                 // [Pre-Assert手順] - cplat_file_get_path_id() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_file_open(_, StrEq("path-identity-error.log"), _, _))
        .WillOnce(Return(
            CPLAT_OK)); // [Pre-Assert確認_異常系] - cplat_file_open() が "path-identity-error.log" と等しい文字列を指定して 1 回呼び出されること。(ファイルを開き直すことの確認)
    // [Pre-Assert手順] - cplat_file_open() から CPLAT_OK を返す。

    // Act
    int result = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - パス同一性を取得できない共有 sink と "message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result); // [確認_正常系] - cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// volume が異なるファイルを別実体と判定することの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, shared_write_reopens_when_file_volume_changes)
{
    // Arrange
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "volume-changed.log", 0, 0, CPLAT_TRACE_FILE_SINK_SHARED); // [状態] - 共有モードの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_path_id(StrEq("volume-changed.log"), _, _))
        .WillOnce(
            [](const char *, cplat_file_id *id_out, cplat_error *)
            {
                set_file_id(id_out, 2, kFileIndex);
                return CPLAT_OK;
            }); // [Pre-Assert確認_異常系] - cplat_file_get_path_id() が "volume-changed.log" と等しい文字列を指定して 1 回呼び出されること。(volume の異なるファイル同一性を返すことの確認)
    // [Pre-Assert手順] - cplat_file_get_path_id() から、volume 2 のファイル同一性を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_file_open(_, StrEq("volume-changed.log"), _, _))
        .WillOnce(Return(
            CPLAT_OK)); // [Pre-Assert確認_異常系] - cplat_file_open() が "volume-changed.log" と等しい文字列を指定して 1 回呼び出されること。(ファイルを開き直すことの確認)
    // [Pre-Assert手順] - cplat_file_open() から CPLAT_OK を返す。

    // Act
    int result = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - volume が変化した共有 sink と "message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result); // [確認_正常系] - cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// ローテーション中の rename 失敗時に後続の移動と再オープンを行わず CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, rotation_stops_after_rename_failure)
{
    // Arrange
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "rename-error.log", 1, 2, 0); // [状態] - ローテーション設定付きの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_rename(_, _, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_rename() が 1 回だけ呼び出されること。(最初の rename 失敗で後続の rename を止めることの確認)
                                 // [Pre-Assert手順] - cplat_rename() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_file_open(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - rename 失敗後に新しいファイルを開かないこと。

    // Act
    int result = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - ローテーションが発生する 1 byte 上限の sink と "message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        result); // [確認_異常系] - cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。(rename 失敗を呼び出し元へ通知することの確認)

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// ローテーションでファイルを閉じる処理が失敗した場合に失敗を返し、次の書き込みを続けられることの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, rotation_reports_close_failure_and_continues)
{
    // Arrange
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "close-error.log", 1, 2, 0); // [状態] - ローテーション設定付きの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_close(_, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - cplat_file_close() が 1 回以上呼び出されること。(最初のローテーションで閉じる処理を失敗させることの確認)
    // [Pre-Assert手順] - cplat_file_close() から 1 回目は CPLAT_ERR_UNKNOWN を返し、2 回目以降は既定動作へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_file_write(_, _, _, _))
        .Times(
            2); // [Pre-Assert確認_正常系] - cplat_file_write() が 2 回呼び出されること。(閉じる処理の失敗後も次の書き込みを行うことの確認)

    // Act
    int first = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "first"); // [手順] - ローテーションで閉じる処理が失敗する状態で、"first" を指定して cplat_trace_file_sink_write() を呼び出す。
    int second = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "second"); // [手順] - 閉じる処理が成功する状態で、"second" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        first); // [確認_異常系] - 1 回目の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。(閉じる処理の失敗を伝達することの確認)
    EXPECT_EQ(
        CPLAT_OK,
        second); // [確認_正常系] - 2 回目の cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。(失敗の後も書き込みを続けられることの確認)

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 共有ローテーションのサイズ取得失敗とロック後の再確認を扱うことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, shared_rotation_handles_size_query_outcomes)
{
    // Arrange
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "shared-size.log", 10, 2, CPLAT_TRACE_FILE_SINK_SHARED); // [状態] - 共有モードの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_size(_, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN))
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = 10;
                return CPLAT_OK;
            })
        .WillOnce(Return(CPLAT_ERR_UNKNOWN))
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = 10;
                return CPLAT_OK;
            })
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = 9;
                return CPLAT_OK;
            }); // [Pre-Assert確認_異常系] - cplat_file_get_size() が 5 回呼び出されること。(初回取得失敗、ロック後取得失敗、ロック後上限未満の順でサイズを取得することの確認)
    // [Pre-Assert手順] - cplat_file_get_size() から 1 回目は CPLAT_ERR_UNKNOWN、2 回目はサイズ 10 の CPLAT_OK、3 回目は CPLAT_ERR_UNKNOWN、4 回目はサイズ 10 の CPLAT_OK、5 回目はサイズ 9 の CPLAT_OK を返す。

    // Act
    int initial_query_error = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "first"); // [手順] - 初回サイズ取得が失敗する状態で、"first" を指定して cplat_trace_file_sink_write() を呼び出す。
    int locked_query_error = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "second"); // [手順] - ロック後のサイズ再取得が失敗する状態で、"second" を指定して cplat_trace_file_sink_write() を呼び出す。
    int below_limit = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "third"); // [手順] - ロック後の再取得サイズが上限未満の状態で、"third" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        initial_query_error); // [確認_異常系] - 初回サイズ取得失敗時の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        locked_query_error); // [確認_異常系] - ロック後のサイズ取得失敗時の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        CPLAT_OK,
        below_limit); // [確認_正常系] - ロック後のサイズが上限未満のときの cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。(ローテーションを見送ったことの確認)

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 共有ローテーション後のプロセス間ロック解放失敗を返すことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, shared_rotation_reports_interprocess_unlock_failure)
{
    // Arrange
    cplat_trace_file_sink *handle =
        cplat_trace_file_sink_create("shared-unlock-failure.log", 10, 2,
                                     CPLAT_TRACE_FILE_SINK_SHARED); // [状態] - 共有モードの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_size(_, _, _))
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = 10;
                return CPLAT_OK;
            })
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = 10;
                return CPLAT_OK;
            })
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = 0;
                return CPLAT_OK;
            }); // [Pre-Assert確認_正常系] - cplat_file_get_size() が 3 回呼び出されること。(ロック前後に上限以上、再オープン後に 0 のサイズを取得することの確認)
    // [Pre-Assert手順] - cplat_file_get_size() から上限サイズを 2 回、その後 0 のサイズを返す。
    EXPECT_CALL(mock_cplat, cplat_interprocess_lock_unlock(_))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_interprocess_lock_unlock() が 1 回呼び出されること。
                                 // [Pre-Assert手順] - cplat_interprocess_lock_unlock() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_local_lock_unlock(_))
        .Times(
            1); // [Pre-Assert確認_正常系] - プロセス間ロック解放失敗後に cplat_local_lock_unlock() が 1 回呼び出されること。

    // Act
    int actual_ret = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - 上限に達した共有 sink でプロセス間ロック解放を失敗させて書き込む。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              actual_ret); // [確認_異常系] - cplat_trace_file_sink_write() が共有ロック解放失敗を返すこと。
    EXPECT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat));
    // [確認_正常系] - プロセス間ロック解放失敗後に、書き込みのローカル ロックを 1 回解放すること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// create のロック生成失敗とパス長上限を拒否することの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, create_rejects_lock_failure_and_long_path)
{
    // Arrange
    std::string long_path(PLATFORM_PATH_UTF8_MAX, 'x');

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
        .WillOnce(DoDefault())
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 2 回呼び出されること。(レジストリ用ロックに続く sink 用ロックを生成することの確認)
    // [Pre-Assert手順] - cplat_local_lock_create() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は CPLAT_ERR_UNKNOWN を返す。

    // Act
    cplat_trace_file_sink *lock_failure = cplat_trace_file_sink_create(
        "lock-create-error.log", 0, 0,
        0); // [手順] - ロック生成が失敗する状態で、"lock-create-error.log" を指定して cplat_trace_file_sink_create() を呼び出す。
    cplat_trace_file_sink *too_long = cplat_trace_file_sink_create(
        long_path.c_str(), 0, 0,
        0); // [手順] - PLATFORM_PATH_UTF8_MAX バイトのパスを指定して cplat_trace_file_sink_create() を呼び出す。

    // Assert
    EXPECT_EQ(
        nullptr,
        lock_failure); // [確認_異常系] - ロック生成失敗時の cplat_trace_file_sink_create() の戻り値が nullptr であること。
    EXPECT_EQ(
        nullptr,
        too_long); // [確認_異常系] - 長すぎるパス指定時の cplat_trace_file_sink_create() の戻り値が nullptr であること。
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// write が不正引数と依存処理の失敗を返すことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, write_handles_invalid_arguments_and_dependency_failures)
{
    // Arrange
    cplat_trace_file_sink *handle =
        cplat_trace_file_sink_create("write-errors.log", 0, 0, 0); // [状態] - 初期化済みの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_))
        .WillOnce(
            [](cplat_utc_time *timestamp)
            {
                timestamp->tv_sec = 1;
                timestamp->tv_nsec = -1;
                return CPLAT_OK;
            })
        .WillOnce(
            [](cplat_utc_time *timestamp)
            {
                timestamp->tv_sec = 1;
                timestamp->tv_nsec = 0;
                return CPLAT_OK;
            }); // [Pre-Assert確認_異常系] - cplat_utc_time_now() が 2 回呼び出されること。(不正値と正常値の順で時刻を解決することの確認)
    // [Pre-Assert手順] - cplat_utc_time_now() から 1 回目は不正なナノ秒を設定して戻り、2 回目は正常な時刻を設定して戻る。
    EXPECT_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, _, _, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_local_time_format_rfc3339() が 1 回呼び出されること。(正常な時刻の書式化を失敗させることの確認)
    // [Pre-Assert手順] - cplat_local_time_format_rfc3339() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int null_handle = cplat_trace_file_sink_write(
        nullptr, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - handle に nullptr を指定して cplat_trace_file_sink_write() を呼び出す。
    int null_message = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        nullptr); // [手順] - message に nullptr を指定して cplat_trace_file_sink_write() を呼び出す。

    int timestamp_error = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - 現在時刻の解決が失敗する状態で、"message" を指定して cplat_trace_file_sink_write() を呼び出す。
    int format_error = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - タイムスタンプの書式化が失敗する状態で、"message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        null_handle); // [確認_異常系] - nullptr handle の cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        null_message); // [確認_異常系] - nullptr message の cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        timestamp_error); // [確認_異常系] - 時刻解決失敗時の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        format_error); // [確認_異常系] - 時刻書式化失敗時の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// write の書式化失敗、切り詰め、ロック失敗を扱うことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, write_handles_format_truncation_and_lock_failure)
{
    // Arrange
    cplat_trace_file_sink *handle =
        cplat_trace_file_sink_create("write-format.log", 0, 0, 0); // [状態] - 初期化済みの file sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。
    std::string long_message(3000, 'x');

    // Pre-Assert
    NiceMock<Mock_stdio> mock_stdio;
    EXPECT_CALL(mock_stdio, snprintf(_, _, _, _, _, _))
        .WillOnce(Return(-1))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - snprintf() が 1 回以上呼び出されること。(トレース行の書式化を行うことの確認)
                          // [Pre-Assert手順] - snprintf() から 1 回目は -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .Times(
            1); // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が 1 回呼び出されること。(書式化失敗時にレジストリ ロックを取得することの確認)
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(
                                _, testing::Truly([](const cplat_timespan timeout)
                                                  { return cplat_test_timespan_equals_milliseconds(timeout, 100); })))
        .WillOnce(DoDefault())
        .WillOnce(Return(
            CPLAT_ERR_TIMEOUT)); // [Pre-Assert確認_異常系] - cplat_local_lock_lock() が 100 を指定して 2 回呼び出されること。(書式化成功後の書き込みロックを取得することの確認)
    // [Pre-Assert手順] - cplat_local_lock_lock() の 1 回目は本物の処理へ委譲してロックを取得し、2 回目は CPLAT_ERR_TIMEOUT を返す。
    // 1 回目を取得せずに成功とすると、続く解放で mutex の状態が崩れ、破棄が失敗するため、本物の処理へ委譲する。

    // Act
    int snprintf_error = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - トレース行の書式化が失敗する状態で、"message" を指定して cplat_trace_file_sink_write() を呼び出す。
    int truncated = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        long_message
            .c_str()); // [手順] - 行バッファーを超えるメッセージを指定して cplat_trace_file_sink_write() を呼び出す。
    int lock_error = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - 書き込みロックを取得できない状態で、"message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        snprintf_error); // [確認_異常系] - 行書式化失敗時の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        CPLAT_OK,
        truncated); // [確認_正常系] - 長大メッセージを切り詰めた cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        lock_error); // [確認_異常系] - ロック取得失敗時の cplat_trace_file_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// サイズ加算がオーバーフローする場合に加算しないことの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, write_avoids_current_size_overflow)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_get_size(_, _, _))
        .WillOnce(
            [](const cplat_file *, size_t *size_out, cplat_error *)
            {
                *size_out = (std::numeric_limits<size_t>::max)();
                return CPLAT_OK;
            }); // [Pre-Assert確認_異常系] - create 時の cplat_file_get_size() が 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_file_get_size() から、サイズに SIZE_MAX を設定して CPLAT_OK を返す。

    // Arrange
    cplat_trace_file_sink *handle =
        cplat_trace_file_sink_create("size-overflow.log", (std::numeric_limits<size_t>::max)(), 1,
                                     0); // [状態] - current_bytes が SIZE_MAX の sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_trace_file_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_file_write(_, _, _, _))
        .WillOnce(Return(CPLAT_OK)); // [Pre-Assert確認_正常系] - cplat_file_write() が 1 回呼び出されること。
                                     // [Pre-Assert手順] - cplat_file_write() から CPLAT_OK を返す。

    // Act
    int result = cplat_trace_file_sink_write(
        handle, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "message"); // [手順] - current_bytes に行長を加算するとオーバーフローする状態で、"message" を指定して cplat_trace_file_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        result); // [確認_正常系] - cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。(サイズ加算を行わずに書き込むことの確認)

    // Cleanup
    cplat_trace_file_sink_dispose(handle);
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 登録済みと未登録の sink を通常と shutdown 経路で破棄できることの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, dispose_handles_registered_and_unregistered_sinks)
{
    // Arrange
    cplat_trace_file_sink *first = cplat_trace_file_sink_create("shutdown-shared.log", 0, 0, 0);
    cplat_trace_file_sink *second = cplat_trace_file_sink_create("shutdown-shared.log", 0, 0, 0);
    cplat_trace_file_sink *normal_unregistered =
        test_trace_file_sink_create_unregistered("normal-unregistered.log", 0, 0, 0);
    cplat_trace_file_sink *shutdown_unregistered =
        test_trace_file_sink_create_unregistered("shutdown-unregistered.log", 0, 0, 0);
    ASSERT_EQ(first, second); // [状態] - 同一 sink の参照カウントが 2 の状態とする。
    // [状態確認] - 2 回目の cplat_trace_file_sink_create() の戻り値が 1 回目の cplat_trace_file_sink_create() の戻り値と一致すること。

    // Pre-Assert

    // Act
    cplat_internal_trace_file_sink_dispose_on_shutdown(
        nullptr); // [手順] - nullptr sink を指定して cplat_internal_trace_file_sink_dispose_on_shutdown() を呼び出す。
    cplat_internal_trace_file_sink_dispose_on_shutdown(
        first); // [手順] - 2 参照の sink を指定して cplat_internal_trace_file_sink_dispose_on_shutdown() を呼び出す。
    int write_result = cplat_trace_file_sink_write(
        second, CPLAT_TRACE_LEVEL_INFO, nullptr,
        "still alive"); // [手順] - 残る 1 参照の sink と "still alive" を指定して cplat_trace_file_sink_write() を呼び出す。
    cplat_internal_trace_file_sink_dispose_on_shutdown(
        second); // [手順] - 最後の参照を指定して cplat_internal_trace_file_sink_dispose_on_shutdown() を呼び出す。
    cplat_trace_file_sink_dispose(
        normal_unregistered); // [手順] - 未登録 sink を指定して cplat_trace_file_sink_dispose() を呼び出す。
    cplat_internal_trace_file_sink_dispose_on_shutdown(
        shutdown_unregistered); // [手順] - 未登録 sink を指定して cplat_internal_trace_file_sink_dispose_on_shutdown() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        write_result); // [確認_正常系] - 参照カウントが残る sink への cplat_trace_file_sink_write() の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

// 共有 sink の lock-path 確保に失敗した場合に生成を中止することの確認
// [サブ手順参照 名前=traceFileCoverageTest.SetUp]
TEST_F(traceFileCoverageTest, create_shared_returns_null_when_lock_path_allocation_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(DoDefault())
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - cplat_malloc() が 4 回以上呼び出されること。(4 回目の lock-path 確保を失敗させることの確認)
    // [Pre-Assert手順] - cplat_malloc() から 4 回目は nullptr を返し、他は製品 (prod) の処理へ委譲する。

    // Act
    cplat_trace_file_sink *handle = cplat_trace_file_sink_create(
        "lock-path-allocation.log", 0, 0,
        CPLAT_TRACE_FILE_SINK_SHARED); // [手順] - lock-path の確保が失敗する状態で、共有モードと "lock-path-allocation.log" を指定して cplat_trace_file_sink_create() を呼び出す。

    // Assert
    EXPECT_EQ(nullptr,
              handle); // [確認_異常系] - cplat_trace_file_sink_create() の戻り値が nullptr であること。
}
// [サブ手順参照 名前=traceFileRegistryTest.TearDown]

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
