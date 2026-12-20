#include "fileTestCommon.h"

#include <cplat/base/result.h>
#include <cplat/crt/file.h>
#include <mock_unistd.h>
#include <sys/mock_stat.h>

#include <errno.h>
#include <stdio.h>
#include <limits>

#if defined(PLATFORM_LINUX)

using testing::_;
using testing::Assign;
using testing::DoAll;
using testing::DoDefault;
using testing::NiceMock;
using testing::Return;

class fileFailureInjectionTest : public Test
{
  protected:
    cplat_file file_ = {};

    // [サブ手順 名前=fileFailureInjectionTest.SetUp]
    void SetUp() override
    {
        cplat_file_init(&file_);
        file_.handle = kFakeFd;
        file_.writable = 1;
    }
    // [サブ手順終了]

    // [サブ手順 名前=fileFailureInjectionTest.TearDown]
    void TearDown() override
    {
        file_.handle = -1;
    }
    // [サブ手順終了]
};

// サイズ変更に失敗した場合に errno が通知されることの確認
// Windows の cplat_file_set_size は SetEndOfFile を使うため、この失敗経路は Linux のみに存在する
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, set_size_reports_errno_when_ftruncate_fails)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ftruncate() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - ftruncate() から 1 回目は errno に EIO を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_unistd, ftruncate(_, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EIO), Return(-1)))
        .WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_file_set_size(&file_, 16u, &detail); // [手順] - cplat_file_set_size() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_set_size() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EIO であること。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// サイズ取得に失敗した場合に errno が通知されることの確認
// Windows の cplat_file_get_size は GetFileSizeEx を使うため、この失敗経路は Linux のみに存在する
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, get_size_reports_errno_when_fstat_fails)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    size_t size = 0u;
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fstat() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - fstat() から 1 回目は errno に EBADF を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)))
        .WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_file_get_size(&file_, &size, &detail); // [手順] - cplat_file_get_size() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_get_size() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// ファイル識別の取得に失敗した場合に errno が通知されることの確認
// file_id.c は fileIdTest が担当するため、ここでは cplat_internal_file_id_from_handle の失敗を注入して伝達を確認する
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, get_id_reports_errno_when_fstat_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file_id id = {};
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_file_id_from_handle() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_file_id_from_handle() から、detail に EBADF を設定して CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeFd, _, _))
        .WillOnce(
            [](int, cplat_file_id *, cplat_error *detail_out)
            {
                cplat_error_capture_errno(detail_out, EBADF);
                return CPLAT_ERR_UNKNOWN;
            });

    // Act
    int actual_ret = cplat_file_get_id(&file_, &id, &detail); // [手順] - cplat_file_get_id() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_get_id() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// NULL のファイル ハンドル初期化が安全に完了することの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, init_accepts_null)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_file_init(nullptr); // [手順] - nullptr を指定して cplat_file_init() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(nullptr を渡した cplat_file_init() がクラッシュしないことの確認)
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 既存ハンドルのクローズに失敗した場合にオープン処理を中断することの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, open_reports_close_failure_before_opening_new_path)
{
    // Arrange
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);
    file.handle = std::numeric_limits<int>::max(); // [状態] - クローズできない無効なファイル記述子を設定する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_open(
        &file, kPath, CPLAT_FILE_OPEN_READ,
        &detail); // [手順] - 既存ハンドルを持つ状態で別のファイルを指定して cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_OK 以外であること。(既存ハンドルのクローズ失敗が返ったことの確認)
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 書き込み長 0 の場合に OS API を呼ばず成功することの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, write_succeeds_for_zero_length)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_write(&file_, nullptr, 0u,
                         &detail); // [手順] - nullptr バッファーと長さ 0 を指定して cplat_file_write() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 長さ 0 の cplat_file_write() の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// オープン済みファイルへの NULL バッファー付き書き込みが拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, write_rejects_null_buffer_for_positive_length)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_write(
        &file_, nullptr, 1u,
        &detail); // [手順] - オープン済みファイルに nullptr バッファーと長さ 1 を指定して cplat_file_write() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr バッファーを渡した cplat_file_write() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 読み取り長 0 の場合に OS API を呼ばず成功することの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, read_succeeds_for_zero_length)
{
    // Arrange
    char buf[1] = {};
    size_t read = 99u;
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_read(&file_, buf, 0u, &read,
                                     &detail); // [手順] - 長さ 0 を指定して cplat_file_read() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 長さ 0 の cplat_file_read() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - read が 0u であること。(長さ 0 の読み取りで読み取りバイト数が 0 であることの確認)
    EXPECT_EQ(0u, read);
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// オープン済みファイルからの NULL バッファー付き読み取りが拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, read_rejects_null_buffer_when_open)
{
    // Arrange
    size_t read = 0u;
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_read(
        &file_, nullptr, 1u, &read,
        &detail); // [手順] - オープン済みファイルに nullptr バッファーと長さ 1 を指定して cplat_file_read() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr バッファーを渡した cplat_file_read() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// オープン済みファイルからの NULL 出力先付き読み取りが拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, read_rejects_null_output_when_open)
{
    // Arrange
    char buffer[1] = {};
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_read(
        &file_, buffer, 1u, nullptr,
        &detail); // [手順] - オープン済みファイルに nullptr の読み取りバイト数出力先を指定して cplat_file_read() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr 出力先を渡した cplat_file_read() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// オープン済みファイルのサイズ取得で NULL 出力先が拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, get_size_rejects_null_output_when_open)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_get_size(
        &file_, nullptr,
        &detail); // [手順] - オープン済みファイルに nullptr のサイズ出力先を指定して cplat_file_get_size() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr 出力先を渡した cplat_file_get_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// オープン済みファイルの ID 取得で NULL 出力先が拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, get_id_rejects_null_output_when_open)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_get_id(
        &file_, nullptr,
        &detail); // [手順] - オープン済みファイルに nullptr の ID 出力先を指定して cplat_file_get_id() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr 出力先を渡した cplat_file_get_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 未オープンのファイルに対する flush が拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, flush_rejects_unopened_file)
{
    // Arrange
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_flush(&file,
                         &detail); // [手順] - 未オープンのファイルを指定して cplat_file_flush() を呼び出す。

    // Assert
    // [確認_異常系] - 未オープンのファイルに対する cplat_file_flush() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// NULL のファイル クローズが拒否されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, close_rejects_null_file)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_close(nullptr,
                                      &detail); // [手順] - nullptr を指定して cplat_file_close() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr を渡した cplat_file_close() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 無効なファイル記述子への書き込み失敗が通知されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, write_reports_os_failure)
{
    // Arrange
    cplat_file file;
    cplat_error detail;
    const char byte = 'x';
    cplat_file_init(&file);
    file.handle = std::numeric_limits<int>::max();
    file.writable = 1; // [状態] - 無効な記述子を書き込み可能状態で用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_write(&file, &byte, sizeof(byte),
                         &detail); // [手順] - 無効な記述子と 1 バイトを指定して cplat_file_write() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_write() の戻り値が CPLAT_OK 以外であること。(OS の書き込み失敗が通知されたことの確認)
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 無効なファイル記述子からの読み取り失敗が通知されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, read_reports_os_failure)
{
    // Arrange
    cplat_file file;
    char buf[1] = {};
    size_t read = 0u;
    cplat_error detail;
    cplat_file_init(&file);
    file.handle = std::numeric_limits<int>::max(); // [状態] - 無効なファイル記述子を用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_read(&file, buf, sizeof(buf), &read,
                        &detail); // [手順] - 無効な記述子と 1 バイトの読み取りを指定して cplat_file_read() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_read() の戻り値が CPLAT_OK 以外であること。(OS の読み取り失敗が通知されたことの確認)
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 無効なファイル記述子の flush 失敗が通知されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, flush_reports_os_failure)
{
    // Arrange
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);
    file.handle = std::numeric_limits<int>::max(); // [状態] - 無効なファイル記述子を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_flush(&file,
                                      &detail); // [手順] - 無効な記述子を指定して cplat_file_flush() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_flush() の戻り値が CPLAT_OK 以外であること。(OS の flush 失敗が通知されたことの確認)
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 読み取りがシグナルで中断された場合に再試行されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, read_retries_after_interrupt)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    unsigned char buffer[4] = {0u, 0u, 0u, 0u};
    size_t read_bytes = 0u;
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - read() が 2 回呼び出されること。
    // [Pre-Assert手順] - read() から 1 回目は errno に EINTR を設定して -1、2 回目は 4 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(Return(4));

    // Act
    int actual_ret = cplat_file_read(&file_, buffer, sizeof(buffer), &read_bytes,
                                     &detail); // [手順] - cplat_file_read() を呼び出す。

    // Assert
    // [確認_正常系] - 中断後に再試行した cplat_file_read() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - read_bytes が 4 であること。(再試行後の読み取りバイト数が 4 であることの確認)
    EXPECT_EQ((size_t)4, read_bytes);
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 書き込みがシグナルで中断された場合に再試行されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, write_retries_after_interrupt)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    const unsigned char buffer[4] = {1u, 2u, 3u, 4u};
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - write() が 2 回呼び出されること。
    // [Pre-Assert手順] - write() から 1 回目は errno に EINTR を設定して -1、2 回目は 4 を返す。
    EXPECT_CALL(mock_unistd, write(_, _, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(Return(4));

    // Act
    int actual_ret = cplat_file_write(&file_, buffer, sizeof(buffer),
                                      &detail); // [手順] - cplat_file_write() を呼び出す。

    // Assert
    // [確認_正常系] - 中断後に再試行した cplat_file_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

// 無効なファイル記述子のクローズ失敗が通知されることの確認
// [サブ手順参照 名前=fileFailureInjectionTest.SetUp]
TEST_F(fileFailureInjectionTest, close_reports_os_failure)
{
    // Arrange
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);
    file.handle = std::numeric_limits<int>::max(); // [状態] - 無効なファイル記述子を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_close(&file,
                                      &detail); // [手順] - 無効な記述子を指定して cplat_file_close() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_close() の戻り値が CPLAT_OK 以外であること。(OS のクローズ失敗が通知されたことの確認)
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EBADF であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail));
}
// [サブ手順参照 名前=fileFailureInjectionTest.TearDown]

/*
 * cplat_file_open (CPLAT_FILE_OPEN_OWNER_ONLY)
 */

// OWNER_ONLY の fchmod 失敗時にファイルが削除され、エラーが通知されることの確認
TEST_F(fileFailureInjectionTest, open_owner_only_reports_fchmod_failure)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fchmod() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - fchmod() から 1 回目は errno に EPERM を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_sys_stat, fchmod(_, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EPERM), Return(-1)))
        .WillRepeatedly(DoDefault());
    // [Pre-Assert確認_異常系] - unlink() が 1 回呼び出されること。(失敗時にファイルが削除されることの確認)
    EXPECT_CALL(mock_unistd, unlink(_, _, _, _)).Times(1).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_OWNER_ONLY,
                        &detail); // [手順] - OWNER_ONLY で cplat_file_open() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EPERM であること。
    EXPECT_EQ(EPERM, cplat_error_get_errno(&detail));
}

// OWNER_ONLY の fstat 失敗時にファイルが削除され、エラーが通知されることの確認
TEST_F(fileFailureInjectionTest, open_owner_only_reports_fstat_failure)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);

    // Pre-Assert
    // fchmod は成功させる
    ON_CALL(mock_sys_stat, fchmod(_, _, _, _, _)).WillByDefault(Return(0));
    // [Pre-Assert確認_異常系] - fstat() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - fstat() から 1 回目は errno に EIO を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EIO), Return(-1)))
        .WillRepeatedly(DoDefault());
    // [Pre-Assert確認_異常系] - unlink() が 1 回呼び出されること。(失敗時にファイルが削除されることの確認)
    EXPECT_CALL(mock_unistd, unlink(_, _, _, _)).Times(1).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_OWNER_ONLY,
                        &detail); // [手順] - OWNER_ONLY で cplat_file_open() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EIO であること。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail));
}

// OWNER_ONLY で権限が 0600 以外だった場合にファイルが削除されることの確認
TEST_F(fileFailureInjectionTest, open_owner_only_rejects_wrong_permission)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);

    // Pre-Assert
    // fchmod は成功させる
    ON_CALL(mock_sys_stat, fchmod(_, _, _, _, _)).WillByDefault(Return(0));
    // fstat は成功するが、権限を 0644 (期待する 0600 ではない) として返す
    // [Pre-Assert確認_異常系] - fstat() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - fstat() から 1 回目は st_mode を 0644、st_uid を geteuid() として 0 を返す。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, struct stat *buf)
            {
                buf->st_mode = S_IFREG | 0644; // 0644 は期待される 0600 と異なる
                buf->st_uid = geteuid();
                return 0;
            })
        .WillRepeatedly(DoDefault());
    // [Pre-Assert確認_異常系] - unlink() が 1 回呼び出されること。(失敗時にファイルが削除されることの確認)
    EXPECT_CALL(mock_unistd, unlink(_, _, _, _)).Times(1).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_OWNER_ONLY,
                        &detail); // [手順] - OWNER_ONLY で cplat_file_open() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が ENOTSUP であること。
    EXPECT_EQ(ENOTSUP, cplat_error_get_errno(&detail));
}

// OWNER_ONLY で所有者が実効ユーザーでない場合にファイルが削除されることの確認
TEST_F(fileFailureInjectionTest, open_owner_only_rejects_wrong_owner)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_file file;
    cplat_error detail;
    cplat_file_init(&file);

    // Pre-Assert
    // fchmod は成功させる
    ON_CALL(mock_sys_stat, fchmod(_, _, _, _, _)).WillByDefault(Return(0));
    // fstat は成功するが、所有者を別のユーザーとして返す
    // [Pre-Assert確認_異常系] - fstat() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - fstat() から 1 回目は st_mode を 0600、st_uid を geteuid()+1 として 0 を返す。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, struct stat *buf)
            {
                buf->st_mode = S_IFREG | 0600;
                buf->st_uid = geteuid() + 1; // 別のユーザー
                return 0;
            })
        .WillRepeatedly(DoDefault());
    // [Pre-Assert確認_異常系] - unlink() が 1 回呼び出されること。(失敗時にファイルが削除されることの確認)
    EXPECT_CALL(mock_unistd, unlink(_, _, _, _)).Times(1).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_OWNER_ONLY,
                        &detail); // [手順] - OWNER_ONLY で cplat_file_open() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が ENOTSUP であること。
    EXPECT_EQ(ENOTSUP, cplat_error_get_errno(&detail));
}

/*
 * cplat_file_copy_security
 */

// stat の失敗時にエラーが通知されることの確認
TEST_F(fileFailureInjectionTest, copy_security_reports_stat_failure)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - stat() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - stat() から 1 回目は errno に ENOENT を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_sys_stat, stat(_, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, ENOENT), Return(-1)))
        .WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_copy_security(kPath, kPath2, &detail); // [手順] - cplat_file_copy_security() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が ENOENT であること。
    EXPECT_EQ(ENOENT, cplat_error_get_errno(&detail));
}

// chown の失敗時にエラーが通知されることの確認
TEST_F(fileFailureInjectionTest, copy_security_reports_chown_failure)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_error detail;

    // Pre-Assert
    // stat は成功させる
    ON_CALL(mock_sys_stat, stat(_, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, const char *, struct stat *buf)
            {
                buf->st_mode = S_IFREG | 0644;
                buf->st_uid = 1000;
                buf->st_gid = 1000;
                return 0;
            });
    // [Pre-Assert確認_異常系] - chown() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - chown() から 1 回目は errno に EPERM を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_unistd, chown(_, _, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EPERM), Return(-1)))
        .WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_copy_security(kPath, kPath2, &detail); // [手順] - cplat_file_copy_security() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EPERM であること。
    EXPECT_EQ(EPERM, cplat_error_get_errno(&detail));
}

// chmod の失敗時にエラーが通知されることの確認
TEST_F(fileFailureInjectionTest, copy_security_reports_chmod_failure)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_error detail;

    // Pre-Assert
    // stat は成功させる
    ON_CALL(mock_sys_stat, stat(_, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, const char *, struct stat *buf)
            {
                buf->st_mode = S_IFREG | 0644;
                buf->st_uid = 1000;
                buf->st_gid = 1000;
                return 0;
            });
    // chown は成功させる
    ON_CALL(mock_unistd, chown(_, _, _, _, _, _)).WillByDefault(Return(0));
    // [Pre-Assert確認_異常系] - chmod() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - chmod() から 1 回目は errno に EPERM を設定して -1 を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_sys_stat, chmod(_, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EPERM), Return(-1)))
        .WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_file_copy_security(kPath, kPath2, &detail); // [手順] - cplat_file_copy_security() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_OK 以外であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EPERM であること。
    EXPECT_EQ(EPERM, cplat_error_get_errno(&detail));
}

// NULL の src_path が拒否されることの確認
TEST_F(fileFailureInjectionTest, copy_security_rejects_null_src_path)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_copy_security(nullptr, kPath2, &detail); // [手順] - nullptr を src_path に指定して呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}

// NULL の dst_path が拒否されることの確認
TEST_F(fileFailureInjectionTest, copy_security_rejects_null_dst_path)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_copy_security(kPath, nullptr, &detail); // [手順] - nullptr を dst_path に指定して呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}

// OWNER_ONLY は umask によらず 0600 で、所有者を実効ユーザーとして作成することの確認
TEST_F(fileFailureInjectionTest, open_owner_only_creates_mode_0600_regardless_of_umask)
{
    // Arrange
    cplat_file file;
    struct stat st = {};
    (void)unlink(kPath);              // [状態] - 前回の実行のファイルを削除する。
    const mode_t saved = umask(0277); // [状態] - 所有者の書き込みも落とす umask (0277) にする。
    cplat_file_init(&file);

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_open(&file, kPath,
                                     CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_WRITE |
                                         CPLAT_FILE_OPEN_OWNER_ONLY,
                                     nullptr); // [手順] - OWNER_ONLY で cplat_file_open() を呼び出す。
    (void)umask(saved);
    int actual_ret_stat = stat(kPath, &st); // [手順] - 作成したファイルを stat() で調べる。
    cplat_file_close(&file, nullptr);
    (void)unlink(kPath);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);       // [確認_正常系] - cplat_file_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, actual_ret_stat);         // [確認_正常系] - stat() の戻り値が 0 であること。
    EXPECT_EQ(0600U, st.st_mode & 07777U); // [確認_正常系] - 権限ビットが 0600 であること。
    EXPECT_EQ(geteuid(), st.st_uid);       // [確認_正常系] - 所有者が実効ユーザーであること。
}

// OWNER_ONLY に CREATE_NEW がない場合は CPLAT_ERR_INVALID_ARGUMENT を返し、ファイルを作らないことの確認
TEST_F(fileFailureInjectionTest, open_owner_only_requires_create_new)
{
    // Arrange
    cplat_file file;
    struct stat st = {};
    (void)unlink(kPath); // [状態] - 前回の実行のファイルを削除する。
    cplat_file_init(&file);

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_WRITE | CPLAT_FILE_OPEN_OWNER_ONLY,
                        nullptr); // [手順] - CREATE_NEW なしで OWNER_ONLY を指定して cplat_file_open() を呼び出す。
    int actual_ret_stat = stat(kPath, &st); // [手順] - ファイルの有無を stat() で調べる。

    // Assert
    // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(-1, actual_ret_stat); // [確認_異常系] - stat() の戻り値が -1 であること。(ファイルを作らないことの確認)
}

// cplat_file_copy_security() が引き継ぎ元の権限ビットを引き継ぎ先へ設定することの確認
TEST_F(fileFailureInjectionTest, copy_security_copies_mode)
{
    // Arrange
    struct stat st = {};
    FILE *src = fopen(kPath, "w");  // [状態] - 引き継ぎ元のファイルを作る。
    FILE *dst = fopen(kPath2, "w"); // [状態] - 引き継ぎ先のファイルを作る。
    ASSERT_NE(nullptr, src);        // [状態確認] - src が nullptr 以外であること。
    ASSERT_NE(nullptr, dst);        // [状態確認] - dst が nullptr 以外であること。
    (void)fclose(src);
    (void)fclose(dst);
    ASSERT_EQ(0,
              chmod(kPath, 0640)); // [状態] - 引き継ぎ元を 0640 にする。[状態確認] - chmod() の戻り値が 0 であること。
    ASSERT_EQ(0,
              chmod(kPath2, 0600)); // [状態] - 引き継ぎ先を 0600 にする。[状態確認] - chmod() の戻り値が 0 であること。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_copy_security(kPath, kPath2, nullptr); // [手順] - cplat_file_copy_security() を呼び出す。
    int actual_ret_stat = stat(kPath2, &st);              // [手順] - 引き継ぎ先を stat() で調べる。
    (void)unlink(kPath);
    (void)unlink(kPath2);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_copy_security() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, actual_ret_stat);   // [確認_正常系] - stat() の戻り値が 0 であること。
    EXPECT_EQ(0640U, st.st_mode & 07777U); // [確認_正常系] - 引き継ぎ先の権限ビットが 0640 であること。
    EXPECT_EQ(geteuid(), st.st_uid);       // [確認_正常系] - 引き継ぎ先の所有者が実効ユーザーのままであること。
}

// 引き継ぎ元がない場合に CPLAT_ERR_NOT_FOUND を返すことの確認
TEST_F(fileFailureInjectionTest, copy_security_reports_missing_source)
{
    // Arrange
    (void)unlink(kPath); // [状態] - 引き継ぎ元を削除する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_file_copy_security(kPath, kPath2, nullptr); // [手順] - cplat_file_copy_security() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              actual_ret); // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_ERR_NOT_FOUND であること。
}

#endif /* PLATFORM_LINUX */
