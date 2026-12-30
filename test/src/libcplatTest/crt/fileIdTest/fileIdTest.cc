/**
 *******************************************************************************
 *  @file           fileIdTest.cc
 *  @brief          ファイル識別子内部 API の単体テスト
 *
 *  cplat_internal_file_id_from_handle() と cplat_internal_file_id_equals() をテストします。
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/crt/file.h>
#include <cplat/crt/file_id_internal.h>

#if defined(PLATFORM_LINUX)
    #include <sys/mock_stat.h>
    #include <sys/stat.h>
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif /* PLATFORM_ */

#include <cerrno>
#include <cstring>

using testing::_;
using testing::NiceMock;
using testing::Return;

class fileIdTest : public testing::Test
{
  protected:
    void SetUp() override {}

    void TearDown() override {}

#if defined(PLATFORM_LINUX)
    // stat 構造体を設定するヘルパー (dev, ino)
    static void fill_stat(struct stat *st, dev_t dev, ino_t ino)
    {
        (void)std::memset(st, 0, sizeof(*st));
        st->st_dev = dev;
        st->st_ino = ino;
    }

    static constexpr int kFakeFd = 7;
#elif defined(PLATFORM_WINDOWS)
    static constexpr HANDLE kFakeHandle = reinterpret_cast<HANDLE>(static_cast<intptr_t>(0x12345678));
#endif /* PLATFORM_ */
};

// ============================================================================
// cplat_internal_file_id_equals のテスト
// ============================================================================

// 両方の引数が NULL の場合に 0 を返すことの確認
TEST_F(fileIdTest, equals_both_null_returns_zero)
{
    // Arrange
    // (引数は NULL のため準備不要)

    // Act
    const int result = cplat_internal_file_id_equals(nullptr, nullptr); // [手順] - 両方の引数を NULL にして呼び出す。

    // Assert
    EXPECT_EQ(0, result); // [確認_異常系] - 戻り値が 0 であること。
}

// left が NULL の場合に 0 を返すことの確認
TEST_F(fileIdTest, equals_left_null_returns_zero)
{
    // Arrange
    cplat_file_id right;
    (void)std::memset(&right, 0, sizeof(right));

    // Act
    const int result = cplat_internal_file_id_equals(nullptr, &right); // [手順] - left を NULL にして呼び出す。

    // Assert
    EXPECT_EQ(0, result); // [確認_異常系] - 戻り値が 0 であること。
}

// right が NULL の場合に 0 を返すことの確認
TEST_F(fileIdTest, equals_right_null_returns_zero)
{
    // Arrange
    cplat_file_id left;
    (void)std::memset(&left, 0, sizeof(left));

    // Act
    const int result = cplat_internal_file_id_equals(&left, nullptr); // [手順] - right を NULL にして呼び出す。

    // Assert
    EXPECT_EQ(0, result); // [確認_異常系] - 戻り値が 0 であること。
}

// volume が異なる場合に 0 を返すことの確認
TEST_F(fileIdTest, equals_different_volume_returns_zero)
{
    // Arrange
    cplat_file_id left;
    cplat_file_id right;
    (void)std::memset(&left, 0, sizeof(left));
    (void)std::memset(&right, 0, sizeof(right));
    left.volume = 100;
    right.volume = 200; // [状態] - volume が異なる 2 つの識別子を用意する。

    // Act
    const int result = cplat_internal_file_id_equals(&left, &right); // [手順] - 2 つの識別子を比較する。

    // Assert
    EXPECT_EQ(0, result); // [確認_正常系] - 戻り値が 0 であること (等しくない)。
}

// index が異なる場合に 0 を返すことの確認
TEST_F(fileIdTest, equals_different_index_returns_zero)
{
    // Arrange
    cplat_file_id left;
    cplat_file_id right;
    (void)std::memset(&left, 0, sizeof(left));
    (void)std::memset(&right, 0, sizeof(right));
    left.volume = 100;
    right.volume = 100;
    left.index[0] = 1;
    right.index[0] = 2; // [状態] - volume は同じで index が異なる 2 つの識別子を用意する。

    // Act
    const int result = cplat_internal_file_id_equals(&left, &right); // [手順] - 2 つの識別子を比較する。

    // Assert
    EXPECT_EQ(0, result); // [確認_正常系] - 戻り値が 0 であること (等しくない)。
}

// index の上位 8 バイトだけが異なる場合に 0 を返すことの確認 (ReFS 128 ビット識別子の識別)
TEST_F(fileIdTest, equals_different_upper_8_bytes_returns_zero)
{
    // Arrange
    cplat_file_id left;
    cplat_file_id right;
    (void)std::memset(&left, 0, sizeof(left));
    (void)std::memset(&right, 0, sizeof(right));
    left.volume = 100;
    right.volume = 100;
    // 下位 8 バイトは同じ
    for (size_t i = 0; i < 8; ++i)
    {
        left.index[i] = static_cast<uint8_t>(i);
        right.index[i] = static_cast<uint8_t>(i);
    }
    // 上位 8 バイトは異なる (ReFS の 128 ビット識別子を想定)
    left.index[8] = 0xAA;
    right.index[8] = 0xBB; // [状態] - 上位 8 バイトだけが異なる 2 つの識別子を用意する。

    // Act
    const int result = cplat_internal_file_id_equals(&left, &right); // [手順] - 2 つの識別子を比較する。

    // Assert
    EXPECT_EQ(0, result); // [確認_正常系] - 戻り値が 0 であること (等しくない)。
}

// volume と index がすべて等しい場合に 1 を返すことの確認
TEST_F(fileIdTest, equals_same_id_returns_one)
{
    // Arrange
    cplat_file_id left;
    cplat_file_id right;
    (void)std::memset(&left, 0, sizeof(left));
    (void)std::memset(&right, 0, sizeof(right));
    left.volume = 100;
    right.volume = 100;
    for (size_t i = 0; i < sizeof(left.index); ++i)
    {
        left.index[i] = static_cast<uint8_t>(i);
        right.index[i] = static_cast<uint8_t>(i);
    } // [状態] - volume と index がすべて同じ 2 つの識別子を用意する。

    // Act
    const int result = cplat_internal_file_id_equals(&left, &right); // [手順] - 2 つの識別子を比較する。

    // Assert
    EXPECT_EQ(1, result); // [確認_正常系] - 戻り値が 1 であること (等しい)。
}

// ============================================================================
// cplat_internal_file_id_from_handle のテスト (Linux)
// ============================================================================

#if defined(PLATFORM_LINUX)

// fstat() が成功した場合に識別子を正しく格納することの確認 (Linux)
TEST_F(fileIdTest, from_handle_success_on_linux)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    cplat_file_id id;
    cplat_error detail;
    (void)std::memset(&id, 0xFF, sizeof(id)); // ゴミ値で初期化

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、dev 11、ino 22 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 11, 22);
                return 0;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeFd, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);   // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(11u, id.volume); // [確認_正常系] - volume が st_dev の値 (11) であること。

    // index の先頭 8 バイトに st_ino の値が格納されていること
    uint64_t stored_ino = 0;
    (void)std::memcpy(&stored_ino, id.index, sizeof(stored_ino));
    EXPECT_EQ(22u, stored_ino); // [確認_正常系] - index の先頭 8 バイトが st_ino の値 (22) であること。

    // index の残り 8 バイトが 0 であること
    for (size_t i = 8; i < sizeof(id.index); ++i)
    {
        EXPECT_EQ(0u, id.index[i]); // [確認_正常系] - index の残り 8 バイトが 0 であること。
    }
}

// fstat() が EBADF で失敗した場合に CPLAT_ERR_UNKNOWN を返すことの確認 (Linux)
TEST_F(fileIdTest, from_handle_ebadf_returns_unknown_on_linux)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    cplat_file_id id;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *)
            {
                errno = EBADF;
                return -1;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeFd, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);                 // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(EBADF, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EBADF であること。
}

// fstat() が EIO で失敗した場合に CPLAT_ERR_UNKNOWN を返すことの確認 (Linux)
TEST_F(fileIdTest, from_handle_eio_returns_unknown_on_linux)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    cplat_file_id id;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *)
            {
                errno = EIO;
                return -1;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeFd, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);               // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EIO であること。
}

#endif /* PLATFORM_LINUX */

// ============================================================================
// cplat_internal_file_id_from_handle のテスト (Windows)
// ============================================================================

#if defined(PLATFORM_WINDOWS)

// GetFileInformationByHandleEx(FileIdInfo) が成功した場合に 16 バイトの識別子を格納することの確認 (Windows)
TEST_F(fileIdTest, from_handle_file_id_info_success_on_windows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id;
    cplat_error detail;
    (void)std::memset(&id, 0xFF, sizeof(id)); // ゴミ値で初期化

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetFileInformationByHandleEx() が FileIdInfo と FILE_ID_INFO の大きさを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - VolumeSerialNumber 0x11223344、FileId に 16 バイトの値を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandleEx(_, _, _, kFakeHandle, FileIdInfo, _,
                                                           static_cast<DWORD>(sizeof(FILE_ID_INFO))))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, FILE_INFO_BY_HANDLE_CLASS, LPVOID info, DWORD)
            {
                auto *file_id_info = static_cast<FILE_ID_INFO *>(info);
                file_id_info->VolumeSerialNumber = 0x11223344ULL;
                // 16 バイトの識別子を設定 (ReFS の 128 ビット識別子を想定)
                for (size_t i = 0; i < sizeof(file_id_info->FileId.Identifier); ++i)
                {
                    file_id_info->FileId.Identifier[i] = static_cast<BYTE>(i + 1);
                }
                return TRUE;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeHandle, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0x11223344ULL, id.volume); // [確認_正常系] - volume が VolumeSerialNumber の値であること。

    // index に 16 バイトの識別子が格納されていること
    for (size_t i = 0; i < sizeof(id.index); ++i)
    {
        EXPECT_EQ(static_cast<uint8_t>(i + 1),
                  id.index[i]); // [確認_正常系] - index に 16 バイトの識別子が格納されていること。
    }
}

// GetFileInformationByHandleEx() が ERROR_NOT_SUPPORTED で失敗した場合に GetFileInformationByHandle() へ切り替えることの確認 (Windows)
TEST_F(fileIdTest, from_handle_fallback_on_error_not_supported_on_windows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id;
    cplat_error detail;
    (void)std::memset(&id, 0xFF, sizeof(id)); // ゴミ値で初期化

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetFileInformationByHandleEx() が FileIdInfo を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetLastError(ERROR_NOT_SUPPORTED) を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandleEx(_, _, _, kFakeHandle, FileIdInfo, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, FILE_INFO_BY_HANDLE_CLASS, LPVOID, DWORD)
            {
                SetLastError(ERROR_NOT_SUPPORTED);
                return FALSE;
            });
    // [Pre-Assert確認_正常系] - GetFileInformationByHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - dwVolumeSerialNumber 0xAABBCCDD、nFileIndexHigh 0x00001111、nFileIndexLow 0x22223333 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandle(_, _, _, kFakeHandle, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPBY_HANDLE_FILE_INFORMATION info)
            {
                (void)std::memset(info, 0, sizeof(*info));
                info->dwVolumeSerialNumber = 0xAABBCCDD;
                info->nFileIndexHigh = 0x00001111;
                info->nFileIndexLow = 0x22223333;
                return TRUE;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeHandle, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0xAABBCCDDULL, id.volume); // [確認_正常系] - volume が dwVolumeSerialNumber の値であること。

    // index の先頭 8 バイトに nFileIndexHigh と nFileIndexLow を連結した値が格納されていること
    uint64_t stored_index = 0;
    (void)std::memcpy(&stored_index, id.index, sizeof(stored_index));
    const uint64_t expected_index = (static_cast<uint64_t>(0x00001111) << 32) | static_cast<uint64_t>(0x22223333);
    EXPECT_EQ(expected_index, stored_index); // [確認_正常系] - index の先頭 8 バイトが連結された値であること。

    // index の残り 8 バイトが 0 であること
    for (size_t i = 8; i < sizeof(id.index); ++i)
    {
        EXPECT_EQ(0u, id.index[i]); // [確認_正常系] - index の残り 8 バイトが 0 であること。
    }
}

// GetFileInformationByHandleEx() が ERROR_INVALID_PARAMETER で失敗した場合に GetFileInformationByHandle() へ切り替えることの確認 (Windows)
TEST_F(fileIdTest, from_handle_fallback_on_error_invalid_parameter_on_windows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id;
    cplat_error detail;
    (void)std::memset(&id, 0xFF, sizeof(id)); // ゴミ値で初期化

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetFileInformationByHandleEx() が FileIdInfo を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetLastError(ERROR_INVALID_PARAMETER) を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandleEx(_, _, _, kFakeHandle, FileIdInfo, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, FILE_INFO_BY_HANDLE_CLASS, LPVOID, DWORD)
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            });
    // [Pre-Assert確認_正常系] - GetFileInformationByHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - dwVolumeSerialNumber 0x12345678、nFileIndexHigh 0x0000AAAA、nFileIndexLow 0xBBBBCCCC を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandle(_, _, _, kFakeHandle, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPBY_HANDLE_FILE_INFORMATION info)
            {
                (void)std::memset(info, 0, sizeof(*info));
                info->dwVolumeSerialNumber = 0x12345678;
                info->nFileIndexHigh = 0x0000AAAA;
                info->nFileIndexLow = 0xBBBBCCCC;
                return TRUE;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeHandle, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0x12345678ULL, id.volume); // [確認_正常系] - volume が dwVolumeSerialNumber の値であること。

    // index の先頭 8 バイトに nFileIndexHigh と nFileIndexLow を連結した値が格納されていること
    uint64_t stored_index = 0;
    (void)std::memcpy(&stored_index, id.index, sizeof(stored_index));
    const uint64_t expected_index = (static_cast<uint64_t>(0x0000AAAA) << 32) | static_cast<uint64_t>(0xBBBBCCCC);
    EXPECT_EQ(expected_index, stored_index); // [確認_正常系] - index の先頭 8 バイトが連結された値であること。
}

// GetFileInformationByHandleEx() が ERROR_ACCESS_DENIED で失敗した場合に切り替えずにエラーを返すことの確認 (Windows)
TEST_F(fileIdTest, from_handle_no_fallback_on_access_denied_on_windows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetFileInformationByHandleEx() が FileIdInfo を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetLastError(ERROR_ACCESS_DENIED) を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandleEx(_, _, _, kFakeHandle, FileIdInfo, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, FILE_INFO_BY_HANDLE_CLASS, LPVOID, DWORD)
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            });
    // [Pre-Assert確認_異常系] - GetFileInformationByHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, GetFileInformationByHandle(_, _, _, _, _)).Times(0);

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeHandle, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED),
              cplat_error_get_windows_error(
                  &detail)); // [確認_異常系] - detail の Win32 エラーが ERROR_ACCESS_DENIED であること。
}

// GetFileInformationByHandleEx() が ERROR_GEN_FAILURE で失敗した場合に切り替えずにエラーを返すことの確認 (Windows)
// (ReFS で一時的な失敗が起きたときに 64 ビットの識別子へ落ちないようにする)
TEST_F(fileIdTest, from_handle_no_fallback_on_gen_failure_on_windows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetFileInformationByHandleEx() が FileIdInfo を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetLastError(ERROR_GEN_FAILURE) を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandleEx(_, _, _, kFakeHandle, FileIdInfo, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, FILE_INFO_BY_HANDLE_CLASS, LPVOID, DWORD)
            {
                SetLastError(ERROR_GEN_FAILURE);
                return FALSE;
            });
    // [Pre-Assert確認_異常系] - GetFileInformationByHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, GetFileInformationByHandle(_, _, _, _, _)).Times(0);

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeHandle, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_GEN_FAILURE),
              cplat_error_get_windows_error(
                  &detail)); // [確認_異常系] - detail の Win32 エラーが ERROR_GEN_FAILURE であること。
}

// 切り替え後の GetFileInformationByHandle() が失敗した場合にエラーを返すことの確認 (Windows)
TEST_F(fileIdTest, from_handle_fallback_fails_on_windows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetFileInformationByHandleEx() が FileIdInfo を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetLastError(ERROR_NOT_SUPPORTED) を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandleEx(_, _, _, kFakeHandle, FileIdInfo, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, FILE_INFO_BY_HANDLE_CLASS, LPVOID, DWORD)
            {
                SetLastError(ERROR_NOT_SUPPORTED);
                return FALSE;
            });
    // [Pre-Assert確認_異常系] - GetFileInformationByHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetLastError(ERROR_INVALID_HANDLE) を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileInformationByHandle(_, _, _, kFakeHandle, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPBY_HANDLE_FILE_INFORMATION)
            {
                SetLastError(ERROR_INVALID_HANDLE);
                return FALSE;
            });

    // Act
    const int rc = cplat_internal_file_id_from_handle(
        kFakeHandle, &id, &detail); // [手順] - cplat_internal_file_id_from_handle() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。(ERROR_INVALID_HANDLE は分類済みの結果コードに対応しない)
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);
    EXPECT_EQ(static_cast<unsigned long>(ERROR_INVALID_HANDLE),
              cplat_error_get_windows_error(
                  &detail)); // [確認_異常系] - detail の Win32 エラーが ERROR_INVALID_HANDLE であること。
}

#endif /* PLATFORM_WINDOWS */
