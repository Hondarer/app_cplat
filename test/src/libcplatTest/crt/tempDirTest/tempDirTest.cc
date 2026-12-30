#include <cplat/base/macro.h>
#include <cplat/base/platform.h>

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/temp_dir_internal.h>

#if defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>

    #include <cerrno>
    #include <cstring>
    #include <cwchar>
    #include <string>

using testing::_;
using testing::DoDefault;
using testing::NiceMock;
using testing::Return;

namespace
{
// 初期の要素数 [wchar_t] (終端 NUL を含む)。
constexpr DWORD kInitialWcharCount = MAX_PATH + 2U;

// 初期の要素数に収まる長さの上限 [wchar_t] (終端 NUL を含まない)。
constexpr DWORD kInitialWcharLen = kInitialWcharCount - 1U;
int g_fake_temp_path2_calls = 0;

DWORD WINAPI fake_get_temp_path2_success(DWORD buffer_capacity, LPWSTR buffer)
{
    static const wchar_t kSystemTemp[] = L"C:\\CustomSystemTemp\\";
    const DWORD needed = (DWORD)(CPLAT_COUNTOF(kSystemTemp) - 1U);

    ++g_fake_temp_path2_calls;
    if (buffer != nullptr && buffer_capacity > needed)
    {
        std::memcpy(buffer, kSystemTemp, sizeof(kSystemTemp));
    }
    return needed;
}

DWORD WINAPI fake_get_temp_path2_default_system_temp(DWORD buffer_capacity, LPWSTR buffer)
{
    static const wchar_t kDefaultSystemTemp[] = L"C:\\Windows\\SystemTemp\\";
    const DWORD needed = (DWORD)(CPLAT_COUNTOF(kDefaultSystemTemp) - 1U);

    if (buffer != nullptr && buffer_capacity > needed)
    {
        std::memcpy(buffer, kDefaultSystemTemp, sizeof(kDefaultSystemTemp));
    }
    return needed;
}
} // namespace

class tempDirTest : public testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    NiceMock<Mock_windows> mock_windows_;

    // [サブ手順 名前=tempDirTest.SetUp]
    void SetUp() override
    {
        g_fake_temp_path2_calls = 0;
        cplat_internal_temp_dir_set_resolver_for_test(nullptr);
    }
    // [サブ手順終了]

    // [サブ手順 名前=tempDirTest.TearDown]
    void TearDown() override
    {
        cplat_internal_temp_dir_set_resolver_for_test(nullptr);
    }
    // [サブ手順終了]
};

// GetTempPath2W を解決できた場合に GetTempPath2W を呼び GetTempPathW を呼ばないことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, uses_resolved_get_temp_path2w_without_calling_get_temp_pathw)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_正常系] - fake_kernel32 と "GetTempPath2W" と等しい文字列を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から fake_get_temp_path2_success のアドレスを返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, testing::StrEq("GetTempPath2W")))
        .WillOnce(Return(reinterpret_cast<FARPROC>(fake_get_temp_path2_success)));
    EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - GetTempPath2W 解決時は GetTempPathW() が呼び出されないこと。

    // Act
    int rc = cplat_internal_get_temp_dir_w(
        &dir, &wchar_len,
        &detail); // [手順] - GetTempPath2W を解決できる状態で cplat_internal_get_temp_dir_w() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);                                      // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_fake_temp_path2_calls);                        // [確認_正常系] - GetTempPath2W が 1 回呼ばれること。
    ASSERT_NE(nullptr, dir);                                      // [確認_正常系] - dir が nullptr 以外であること。
    EXPECT_STREQ(L"C:\\CustomSystemTemp\\", dir);                 // [確認_正常系] - SystemTemp のパスが返ること。
    EXPECT_EQ(std::wcslen(L"C:\\CustomSystemTemp\\"), wchar_len); // [確認_正常系] - wchar_len が一致すること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// GetTempPath2W が未解決の場合に GetTempPathW へフォールバックすることの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, falls_back_to_get_temp_pathw_when_get_proc_address_returns_null)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_正常系] - fake_kernel32 と "GetTempPath2W" と等しい文字列を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, testing::StrEq("GetTempPath2W")))
        .WillOnce(Return(nullptr));
    // [Pre-Assert確認_正常系] - kInitialWcharCount を指定した GetTempPathW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTempPathW() から、バッファーへフォールバック先のパスを書き込んで、その長さを返す。
    EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _))
        .WillOnce(
            [](const char *, int, const char *, DWORD buffer_capacity, LPWSTR buf) -> DWORD
            {
                static const wchar_t kFallback[] = L"C:\\Users\\test\\AppData\\Local\\Temp\\";
                const DWORD needed = (DWORD)(CPLAT_COUNTOF(kFallback) - 1U);
                if (buf != nullptr && buffer_capacity > needed)
                {
                    std::memcpy(buf, kFallback, sizeof(kFallback));
                }
                return needed;
            });

    // Act
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len,
                                           &detail); // [手順] - GetProcAddress() が NULL を返す状態で呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, dir);                                       // [確認_正常系] - dir が nullptr 以外であること。
    EXPECT_STREQ(L"C:\\Users\\test\\AppData\\Local\\Temp\\", dir); // [確認_正常系] - フォールバック結果が返ること。
    // [確認_正常系] - 長さが一致すること。
    EXPECT_EQ(std::wcslen(L"C:\\Users\\test\\AppData\\Local\\Temp\\"), wchar_len);

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// テスト用の resolver で既定の SystemTemp (C:\Windows\SystemTemp) を返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, returns_default_system_temp_via_resolver)
{
    // Arrange
    wchar_t *dir = reinterpret_cast<wchar_t *>(static_cast<uintptr_t>(0x1));
    size_t wchar_len = 0U;
    cplat_error detail;
    cplat_internal_temp_dir_set_resolver_for_test(fake_get_temp_path2_default_system_temp);

    // Pre-Assert

    // Act
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail); // [手順] - resolver 差し替えで呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);                         // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, dir);                         // [確認_正常系] - dir が nullptr 以外であること。
    EXPECT_STREQ(L"C:\\Windows\\SystemTemp\\", dir); // [確認_正常系] - 既定の SystemTemp がそのまま返ること。
    EXPECT_EQ(std::wcslen(L"C:\\Windows\\SystemTemp\\"), wchar_len); // [確認_正常系] - 長さが一致すること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// 戻り値が 0 の場合に GetLastError() を詳細エラーとして返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, returns_windows_error_when_api_returns_zero)
{
    // Arrange
    wchar_t *dir = reinterpret_cast<wchar_t *>(static_cast<uintptr_t>(0x1));
    size_t wchar_len = 99U;
    cplat_error detail;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_異常系] - fake_kernel32 を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, _)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - kInitialWcharCount を指定した GetTempPathW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTempPathW() から 0 を返す。
    EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _)).WillOnce(Return(0U));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows_, GetLastError(_, _, _)).WillOnce(Return(ERROR_ACCESS_DENIED));

    // Act
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail); // [手順] - API が 0 を返す状態で呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(nullptr, dir);                    // [確認_異常系] - 失敗時は dir_out に NULL が格納されること。
    EXPECT_EQ(0U, wchar_len);                   // [確認_異常系] - wchar_len_out が 0 であること。
    // [確認_異常系] - domain が Win32 であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, cplat_error_get_domain(&detail));
    // [確認_異常系] - 詳細が保持されること。
    EXPECT_EQ((unsigned long)ERROR_ACCESS_DENIED, cplat_error_get_windows_error(&detail));
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// 戻り値が容量 - 1 の場合に 1 回で成功することの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, succeeds_at_capacity_minus_one)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_正常系] - fake_kernel32 を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, _)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_正常系] - kInitialWcharCount を指定した GetTempPathW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTempPathW() から、バッファーへ容量 - 1 の長さのパスを書き込んで、その長さを返す。
    EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _))
        .WillOnce(
            [](const char *, int, const char *, DWORD buffer_capacity, LPWSTR buf) -> DWORD
            {
                const DWORD target_len = buffer_capacity - 1U;
                for (DWORD i = 0U; i < target_len - 1U; ++i)
                {
                    buf[i] = L'a';
                }
                buf[target_len - 1U] = L'\\';
                buf[target_len] = L'\0';
                return target_len;
            });

    // Act
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail); // [手順] - 境界値 capacity - 1 で呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);                // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, dir);                // [確認_正常系] - dir が nullptr 以外であること。
    EXPECT_EQ(kInitialWcharLen, wchar_len); // [確認_正常系] - wchar_len が MAX_PATH + 1 であること。
    EXPECT_EQ(L'\\', dir[wchar_len - 1U]);  // [確認_正常系] - 末尾の文字が保持されていること。
    EXPECT_EQ(L'\0', dir[wchar_len]);       // [確認_正常系] - NUL 終端されていること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// 戻り値が容量と等しい場合、および容量 + 1 の場合に n + 1 で確保し直して成功することの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, reallocates_when_return_equals_or_exceeds_capacity)
{
    // Arrange
    wchar_t *dir_equal = nullptr;
    wchar_t *dir_plus_one = nullptr;
    size_t len_equal = 0U;
    size_t len_plus_one = 0U;
    cplat_error detail;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_正常系] - fake_kernel32 を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, _)).WillOnce(Return(nullptr));
    {
        testing::InSequence seq;
        // [Pre-Assert確認_正常系] - kInitialWcharCount を指定した GetTempPathW() が 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から kInitialWcharCount を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _)).WillOnce(Return(kInitialWcharCount));
        // [Pre-Assert確認_正常系] - kInitialWcharCount + 1U を指定した GetTempPathW() が続けて 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から、バッファーへ "C:\\" を書き込んで 3 を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount + 1U, _))
            .WillOnce(
                [](const char *, int, const char *, DWORD buffer_capacity, LPWSTR buf) -> DWORD
                {
                    (void)buffer_capacity;
                    buf[0] = L'C';
                    buf[1] = L':';
                    buf[2] = L'\\';
                    buf[3] = L'\0';
                    return 3U;
                });
        // [Pre-Assert確認_正常系] - kInitialWcharCount を指定した GetTempPathW() が続けて 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から kInitialWcharCount + 1U を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _))
            .WillOnce(Return(kInitialWcharCount + 1U));
        // [Pre-Assert確認_正常系] - kInitialWcharCount + 2U を指定した GetTempPathW() が続けて 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から、バッファーへ "D:\\" を書き込んで 3 を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount + 2U, _))
            .WillOnce(
                [](const char *, int, const char *, DWORD buffer_capacity, LPWSTR buf) -> DWORD
                {
                    (void)buffer_capacity;
                    buf[0] = L'D';
                    buf[1] = L':';
                    buf[2] = L'\\';
                    buf[3] = L'\0';
                    return 3U;
                });
    }

    // Act
    int rc_equal = cplat_internal_get_temp_dir_w(&dir_equal, &len_equal, &detail); // [手順] - n == 容量 の場合。
    int rc_plus_one =
        cplat_internal_get_temp_dir_w(&dir_plus_one, &len_plus_one, &detail); // [手順] - n == 容量 + 1 の場合。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc_equal);       // [確認_正常系] - n == 容量の再試行で CPLAT_OK が返ること。
    EXPECT_STREQ(L"C:\\", dir_equal);    // [確認_正常系] - 再試行で得たパスが格納されること。
    EXPECT_EQ(3U, len_equal);            // [確認_正常系] - 長さが一致すること。
    ASSERT_EQ(CPLAT_OK, rc_plus_one);    // [確認_正常系] - n == 容量 + 1 の再試行で CPLAT_OK が返ること。
    EXPECT_STREQ(L"D:\\", dir_plus_one); // [確認_正常系] - 再試行で得たパスが格納されること。
    EXPECT_EQ(3U, len_plus_one);         // [確認_正常系] - 長さが一致すること。

    // Cleanup
    cplat_free(dir_equal);
    cplat_free(dir_plus_one);
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// 2 回の呼び直しでも収まらない場合に CPLAT_ERR_BUFFER_TOO_SMALL (ERROR_INSUFFICIENT_BUFFER) を返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, returns_buffer_too_small_when_retries_exhausted)
{
    // Arrange
    wchar_t *dir = reinterpret_cast<wchar_t *>(static_cast<uintptr_t>(0x1));
    size_t wchar_len = 99U;
    cplat_error detail;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_異常系] - fake_kernel32 を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, _)).WillOnce(Return(nullptr));
    {
        testing::InSequence seq;
        // [Pre-Assert確認_異常系] - kInitialWcharCount を指定した GetTempPathW() が 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から kInitialWcharCount + 1U を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _))
            .WillOnce(Return(kInitialWcharCount + 1U));
        // [Pre-Assert確認_異常系] - kInitialWcharCount + 2U を指定した GetTempPathW() が 続けて 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から kInitialWcharCount + 5U を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount + 2U, _))
            .WillOnce(Return(kInitialWcharCount + 5U));
        // [Pre-Assert確認_異常系] - kInitialWcharCount + 6U を指定した GetTempPathW() が続けて 1 回呼び出されること。
        // [Pre-Assert手順] - GetTempPathW() から kInitialWcharCount + 10U を返す。
        EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount + 6U, _))
            .WillOnce(Return(kInitialWcharCount + 10U));
    }

    // Act
    int rc =
        cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail); // [手順] - 3 回とも領域不足の値を返す状態で呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(nullptr, dir);                   // [確認_異常系] - 失敗時は dir_out に NULL が格納されること。
    EXPECT_EQ(0U, wchar_len);                  // [確認_異常系] - wchar_len_out が 0 であること。
    // [確認_異常系] - domain が Win32 であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, cplat_error_get_domain(&detail));
    // [確認_異常系] - 詳細が ERROR_INSUFFICIENT_BUFFER であること。
    EXPECT_EQ((unsigned long)ERROR_INSUFFICIENT_BUFFER, cplat_error_get_windows_error(&detail));
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// 領域確保の失敗時に CPLAT_ERR_OUT_OF_MEMORY を返すことの確認 (初回および再確保時)
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, returns_out_of_memory_when_malloc_fails)
{
    // Arrange
    wchar_t *dir = reinterpret_cast<wchar_t *>(static_cast<uintptr_t>(0x1));
    size_t wchar_len = 0U;
    cplat_error detail_first;
    cplat_error detail_retry;
    const HMODULE fake_kernel32 = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x1234));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetModuleHandleW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleHandleW() から fake_kernel32 を返す。
    EXPECT_CALL(mock_windows_, GetModuleHandleW(_, _, _, _)).WillOnce(Return(fake_kernel32));
    // [Pre-Assert確認_異常系] - fake_kernel32 を指定した GetProcAddress() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。
    EXPECT_CALL(mock_windows_, GetProcAddress(_, _, _, fake_kernel32, _)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - cplat_malloc() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲し、3 回目は nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_malloc(_)).WillOnce(Return(nullptr)).WillOnce(DoDefault()).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - kInitialWcharCount を指定した GetTempPathW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTempPathW() から kInitialWcharCount を返す。
    EXPECT_CALL(mock_windows_, GetTempPathW(_, _, _, kInitialWcharCount, _)).WillOnce(Return(kInitialWcharCount));

    // Act
    int rc_first = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail_first); // [手順] - 初回確保の失敗。
    int rc_retry = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail_retry); // [手順] - 再確保時の失敗。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc_first); // [確認_異常系] - 初回失敗が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, dir);                      // [確認_異常系] - dir が NULL であること。
    EXPECT_EQ(ENOMEM, cplat_error_get_errno(&detail_first)); // [確認_異常系] - detail が ENOMEM であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc_retry); // [確認_異常系] - 再確保失敗が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(ENOMEM, cplat_error_get_errno(&detail_retry)); // [確認_異常系] - detail が ENOMEM であること。
}
// [サブ手順参照 名前=tempDirTest.TearDown]

// dir_out に NULL を渡した場合に CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
TEST_F(tempDirTest, rejects_null_dir_out)
{
    // Arrange
    size_t wchar_len = 123U;
    cplat_error detail;

    // Pre-Assert

    // Act
    int rc = cplat_internal_get_temp_dir_w(nullptr, &wchar_len, &detail); // [手順] - dir_out = nullptr で呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc);         // [確認_異常系] - CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail)); // [確認_異常系] - EINVAL が記録されること。
}
// [サブ手順参照 名前=tempDirTest.TearDown]

namespace
{
/* "C:\" に続けて fill_count 個の 'a' を並べたパスを作ります。 */
std::wstring make_drive_path(size_t fill_count)
{
    return std::wstring(L"C:\\") + std::wstring(fill_count, L'a');
}

/* 環境変数の値を退避します。定義がない場合は has_value を false にします。 */
struct saved_env
{
    bool has_value;
    std::wstring value;
};

saved_env save_env(const wchar_t *name)
{
    saved_env saved = {false, std::wstring()};
    const DWORD needed = GetEnvironmentVariableW(name, nullptr, 0U);
    if (needed > 0U)
    {
        std::wstring buffer((size_t)needed, L'\0');
        const DWORD written = GetEnvironmentVariableW(name, &buffer[0], needed);
        buffer.resize((size_t)written);
        saved.has_value = true;
        saved.value = buffer;
    }
    return saved;
}

void restore_env(const wchar_t *name, const saved_env &saved)
{
    SetEnvironmentVariableW(name, saved.has_value ? saved.value.c_str() : nullptr);
}
} // namespace

class tempDirLongEnvTest : public tempDirTest
{
  protected:
    saved_env saved_tmp_ = {false, std::wstring()};
    saved_env saved_temp_ = {false, std::wstring()};

    // [サブ手順 名前=tempDirLongEnvTest.SetUp]
    void SetUp() override
    {
        tempDirTest::SetUp();
        saved_tmp_ = save_env(L"TMP");
        saved_temp_ = save_env(L"TEMP");
        cplat_internal_temp_dir_set_resolver_for_test(fake_get_temp_path2_success);
    }
    // [サブ手順終了]

    // [サブ手順 名前=tempDirLongEnvTest.TearDown]
    void TearDown() override
    {
        restore_env(L"TMP", saved_tmp_);
        restore_env(L"TEMP", saved_temp_);
        tempDirTest::TearDown();
    }
    // [サブ手順終了]
};

// TMP の完全なパスが末尾の区切りを含めて 262 文字の場合に、OS の関数を呼ばずに TMP を返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
// [サブ手順参照 名前=tempDirLongEnvTest.SetUp]
TEST_F(tempDirLongEnvTest, uses_tmp_without_os_call_when_length_is_262)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const std::wstring tmp = make_drive_path(258U); // [状態] - 261 文字のドライブのパスを用意する。
    SetEnvironmentVariableW(L"TMP", tmp.c_str());   // [状態] - TMP に 261 文字のパスを設定する。

    // Pre-Assert

    // Act
    // [手順] - TMP が 261 文字の状態で cplat_internal_get_temp_dir_w() を呼び出す。
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail);

    // Assert
    ASSERT_EQ(CPLAT_OK, rc); // [確認_正常系] - cplat_internal_get_temp_dir_w() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - g_fake_temp_path2_calls が 0 であること。(OS の関数を呼ばなかったことの確認)
    EXPECT_EQ(0, g_fake_temp_path2_calls);
    ASSERT_NE(nullptr, dir); // [確認_正常系] - dir が nullptr 以外であること。
    // [確認_正常系] - dir が tmp に "\\" を付けた文字列と一致すること。
    EXPECT_EQ(tmp + L"\\", std::wstring(dir));
    EXPECT_EQ(262U, wchar_len); // [確認_正常系] - wchar_len が 262 であること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirLongEnvTest.TearDown]
// [サブ手順参照 名前=tempDirTest.TearDown]

// TMP の完全なパスが末尾の区切りを含めて 261 文字の場合に、OS の関数を呼ぶことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
// [サブ手順参照 名前=tempDirLongEnvTest.SetUp]
TEST_F(tempDirLongEnvTest, calls_os_when_length_is_261)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const std::wstring tmp = make_drive_path(257U); // [状態] - 260 文字のドライブのパスを用意する。
    SetEnvironmentVariableW(L"TMP", tmp.c_str());   // [状態] - TMP に 260 文字のパスを設定する。

    // Pre-Assert

    // Act
    // [手順] - TMP が 260 文字の状態で cplat_internal_get_temp_dir_w() を呼び出す。
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail);

    // Assert
    ASSERT_EQ(CPLAT_OK, rc); // [確認_正常系] - cplat_internal_get_temp_dir_w() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - g_fake_temp_path2_calls が 1 であること。(OS の関数に任せたことの確認)
    EXPECT_EQ(1, g_fake_temp_path2_calls);
    ASSERT_NE(nullptr, dir);                      // [確認_正常系] - dir が nullptr 以外であること。
    EXPECT_STREQ(L"C:\\CustomSystemTemp\\", dir); // [確認_正常系] - dir が "C:\\CustomSystemTemp\\" であること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirLongEnvTest.TearDown]
// [サブ手順参照 名前=tempDirTest.TearDown]

// TMP が末尾に区切りを持つ場合に、区切りを重ねずに返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
// [サブ手順参照 名前=tempDirLongEnvTest.SetUp]
TEST_F(tempDirLongEnvTest, keeps_single_trailing_separator)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const std::wstring tmp = make_drive_path(258U) + L"\\"; // [状態] - 末尾が区切りの 262 文字のパスを用意する。
    SetEnvironmentVariableW(L"TMP", tmp.c_str());           // [状態] - TMP に用意したパスを設定する。

    // Pre-Assert

    // Act
    // [手順] - TMP の末尾が区切りの状態で cplat_internal_get_temp_dir_w() を呼び出す。
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail);

    // Assert
    ASSERT_EQ(CPLAT_OK, rc); // [確認_正常系] - cplat_internal_get_temp_dir_w() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, g_fake_temp_path2_calls); // [確認_正常系] - g_fake_temp_path2_calls が 0 であること。
    ASSERT_NE(nullptr, dir);               // [確認_正常系] - dir が nullptr 以外であること。
    EXPECT_EQ(tmp, std::wstring(dir));     // [確認_正常系] - dir が tmp と一致すること。
    EXPECT_EQ(262U, wchar_len);            // [確認_正常系] - wchar_len が 262 であること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirLongEnvTest.TearDown]
// [サブ手順参照 名前=tempDirTest.TearDown]

// TMP が未定義で TEMP が長い場合に、OS の関数を呼ばずに TEMP を返すことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
// [サブ手順参照 名前=tempDirLongEnvTest.SetUp]
TEST_F(tempDirLongEnvTest, uses_temp_when_tmp_is_undefined)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const std::wstring temp = make_drive_path(300U); // [状態] - 303 文字のドライブのパスを用意する。
    SetEnvironmentVariableW(L"TMP", nullptr);        // [状態] - TMP の定義を削除する。
    SetEnvironmentVariableW(L"TEMP", temp.c_str());  // [状態] - TEMP に 303 文字のパスを設定する。

    // Pre-Assert

    // Act
    // [手順] - TMP が未定義で TEMP が長い状態で cplat_internal_get_temp_dir_w() を呼び出す。
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail);

    // Assert
    ASSERT_EQ(CPLAT_OK, rc); // [確認_正常系] - cplat_internal_get_temp_dir_w() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, g_fake_temp_path2_calls); // [確認_正常系] - g_fake_temp_path2_calls が 0 であること。
    ASSERT_NE(nullptr, dir);               // [確認_正常系] - dir が nullptr 以外であること。
    // [確認_正常系] - dir が temp に "\\" を付けた文字列と一致すること。
    EXPECT_EQ(temp + L"\\", std::wstring(dir));
    EXPECT_EQ(304U, wchar_len); // [確認_正常系] - wchar_len が 304 であること。

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirLongEnvTest.TearDown]
// [サブ手順参照 名前=tempDirTest.TearDown]

// TMP が短く TEMP が長い場合は、TMP を優先して OS の関数を呼ぶことの確認
// [サブ手順参照 名前=tempDirTest.SetUp]
// [サブ手順参照 名前=tempDirLongEnvTest.SetUp]
TEST_F(tempDirLongEnvTest, prefers_short_tmp_over_long_temp)
{
    // Arrange
    wchar_t *dir = nullptr;
    size_t wchar_len = 0U;
    cplat_error detail;
    const std::wstring temp = make_drive_path(300U); // [状態] - 303 文字のドライブのパスを用意する。
    SetEnvironmentVariableW(L"TMP", L"C:\\t");       // [状態] - TMP に短いパス "C:\\t" を設定する。
    SetEnvironmentVariableW(L"TEMP", temp.c_str());  // [状態] - TEMP に 303 文字のパスを設定する。

    // Pre-Assert

    // Act
    // [手順] - TMP が短く TEMP が長い状態で cplat_internal_get_temp_dir_w() を呼び出す。
    int rc = cplat_internal_get_temp_dir_w(&dir, &wchar_len, &detail);

    // Assert
    ASSERT_EQ(CPLAT_OK, rc); // [確認_正常系] - cplat_internal_get_temp_dir_w() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - g_fake_temp_path2_calls が 1 であること。(TEMP を見ずに OS の関数に任せたことの確認)
    EXPECT_EQ(1, g_fake_temp_path2_calls);

    // Cleanup
    cplat_free(dir);
}
// [サブ手順参照 名前=tempDirLongEnvTest.TearDown]
// [サブ手順参照 名前=tempDirTest.TearDown]

#else /* PLATFORM_LINUX */

TEST(tempDirTest, dummy_on_linux)
{
    // Arrange

    // Pre-Assert

    // Act

    // Assert
    SUCCEED(); // [確認_正常系] - Linux 環境では Windows 専用テストを実行せず成功とすること。
}

#endif /* PLATFORM_ */
