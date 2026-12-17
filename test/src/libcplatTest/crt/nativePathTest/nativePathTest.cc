#include <cplat/base/platform.h>

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/crt/path.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/crt/native_path.h>
    #include <mock_windows.h>

    #include <cerrno>
    #include <cstdint>
    #include <cstring>
    #include <string>

using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;

namespace
{

// 接頭辞を付ける、完全なパスの長さのしきい値 [wchar_t]。
const size_t kThreshold = CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD;

// GetFullPathNameW の差し替えが返す絶対パス。テストごとに設定する。
std::wstring g_full_path;

// GetFullPathNameW の差し替えが受け取った入力。
std::wstring g_full_path_input;

// Win32 の契約どおりに g_full_path を返す。
// 容量が足りない場合は終端を含む必要な要素数を返し、足りる場合は終端を含まない長さを返す。
DWORD fake_get_full_path_name(const char *, const int, const char *, LPCWSTR file_name, DWORD buffer_capacity,
                              LPWSTR buffer, LPWSTR *)
{
    const DWORD needed = static_cast<DWORD>(g_full_path.size() + 1U);

    g_full_path_input = file_name;
    if (buffer_capacity < needed)
    {
        return needed;
    }

    std::memcpy(buffer, g_full_path.c_str(), needed * sizeof(wchar_t));
    return needed - 1U;
}

// 絶対パスの差し替えを設定する。
void setup_full_path(NiceMock<Mock_windows> &mock_windows, const std::wstring &full_path)
{
    g_full_path = full_path;
    g_full_path_input.clear();
    ON_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _)).WillByDefault(Invoke(fake_get_full_path_name));
}

// 変換した領域を取り出して解放する。wpath が NULL の場合は空を返す。
std::wstring take_wpath(wchar_t *wpath)
{
    std::wstring result = wpath != nullptr ? std::wstring(wpath) : std::wstring();
    cplat_free(wpath);
    return result;
}

// 長さ total_wchar_len [wchar_t] のドライブの絶対パス ("C:\aaa...") を返す。
std::wstring make_drive_path(size_t total_wchar_len)
{
    return L"C:\\" + std::wstring(total_wchar_len - 3U, L'a');
}

// 長さ total_wchar_len [wchar_t] の共有の絶対パス ("\\server\share\aaa...") を返す。
std::wstring make_unc_path(size_t total_wchar_len)
{
    const std::wstring head = L"\\\\server\\share\\";
    return head + std::wstring(total_wchar_len - head.size(), L'u');
}

} // namespace

// utf8_path と wpath_out が NULL の場合に引数不正になることの確認
TEST(nativePathTest, null_arguments_return_invalid_argument)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath =
        reinterpret_cast<wchar_t *>(static_cast<uintptr_t>(0x1)); // [状態] - wpath を非 NULL の値で初期化する。
    cplat_error detail;

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetFullPathNameW() が呼び出されないこと。

    // Act
    int rc_path = cplat_internal_native_path_from_utf8(
        nullptr, &wpath,
        &detail); // [手順] - utf8_path に nullptr を渡して cplat_internal_native_path_from_utf8() を呼び出す。
    const bool wpath_cleared = (wpath == nullptr);
    int rc_out = cplat_internal_native_path_from_utf8(
        "C:/a", nullptr,
        &detail); // [手順] - wpath_out に nullptr を渡して cplat_internal_native_path_from_utf8() を呼び出す。
    int rc_full = cplat_internal_full_path_from_utf8(
        nullptr, &wpath,
        nullptr); // [手順] - utf8_path に nullptr を渡して cplat_internal_full_path_from_utf8() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              rc_path);         // [確認_異常系] - utf8_path が NULL の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(wpath_cleared); // [確認_異常系] - wpath が nullptr になること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              rc_out); // [確認_異常系] - wpath_out が NULL の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        rc_full); // [確認_異常系] - cplat_internal_full_path_from_utf8() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 不正な UTF-8 を置換せず、GetFullPathNameW を呼ばずに失敗することの確認
TEST(nativePathTest, invalid_utf8_returns_invalid_encoding)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    cplat_error detail;

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetFullPathNameW() が呼び出されないこと。

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "C:/\xC3\x28", &wpath,
        &detail); // [手順] - 不正な UTF-8 を渡して cplat_internal_native_path_from_utf8() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(nullptr, wpath);                 // [確認_異常系] - wpath が nullptr であること。
    EXPECT_EQ(EILSEQ, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EILSEQ であること。
}

// 変換後の長さが PLATFORM_LONG_PATH_WCHAR_COUNT を超える入力が ENAMETOOLONG で失敗することの確認
TEST(nativePathTest, input_longer_than_long_path_max_returns_name_too_long)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    cplat_error detail;
    const std::string input =
        "C:/" + std::string(PLATFORM_LONG_PATH_WCHAR_COUNT, 'a'); // [状態] - 終端を含めて上限を超える入力を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetFullPathNameW() が呼び出されないこと。

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        input.c_str(), &wpath,
        &detail); // [手順] - 上限を超える入力で cplat_internal_native_path_from_utf8() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(nullptr, wpath);                 // [確認_異常系] - wpath が nullptr であること。
    EXPECT_EQ(ENAMETOOLONG,
              cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が ENAMETOOLONG であること。
}

// 絶対パスがしきい値未満の場合に、入力を変えずに返すことの確認
TEST(nativePathTest, absolute_path_below_threshold_returns_input_unchanged)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    const std::wstring full =
        make_drive_path(kThreshold - 1U); // [状態] - 絶対パスの長さがしきい値 - 1 文字になるようにする。
    setup_full_path(mock_windows, full);

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(testing::AtLeast(1)); // [Pre-Assert確認_正常系] - GetFullPathNameW() が呼び出されること。

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "rel/dir/a.txt", &wpath, nullptr); // [手順] - 相対パスで cplat_internal_native_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(std::wstring(L"rel/dir/a.txt"),
              actual); // [確認_正常系] - 結果が入力のままで、接頭辞も区切りの変更もないこと。
    EXPECT_EQ(std::wstring(L"rel/dir/a.txt"),
              g_full_path_input); // [確認_正常系] - GetFullPathNameW() へ入力のパスを渡したこと。
}

// 絶対パスがちょうどしきい値の場合に、ドライブのパスへ \\?\ を前置することの確認
TEST(nativePathTest, absolute_drive_path_at_threshold_gets_extended_prefix)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    const std::wstring full =
        make_drive_path(kThreshold); // [状態] - 絶対パスの長さがちょうどしきい値になるようにする。
    setup_full_path(mock_windows, full);

    // Pre-Assert

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "rel/a.txt", &wpath, nullptr); // [手順] - 相対パスで cplat_internal_native_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(L"\\\\?\\" + full, actual); // [確認_正常系] - 結果が絶対パスへ \\?\ を前置した形であること。
}

// 共有の絶対パスがしきい値以上の場合に、先頭の \\ を \\?\UNC\ へ置き換えることの確認
TEST(nativePathTest, absolute_unc_path_at_threshold_gets_extended_unc_prefix)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    const std::wstring full = make_unc_path(kThreshold + 10U); // [状態] - しきい値を超える共有の絶対パスを用意する。
    setup_full_path(mock_windows, full);

    // Pre-Assert

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "//server/share/x", &wpath,
        nullptr); // [手順] - 共有のパスで cplat_internal_native_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - 結果が \\?\UNC\server\share\... の形であること。
    EXPECT_EQ(L"\\\\?\\UNC\\" + full.substr(2U), actual);
}

// 拡張パスとデバイスのパスを GetFullPathNameW へ渡さず、区切りを \ へそろえて返すことの確認
TEST(nativePathTest, extended_and_device_paths_skip_get_full_path_name)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath_extended = nullptr;
    wchar_t *wpath_slash = nullptr;
    wchar_t *wpath_device = nullptr;
    wchar_t *wpath_mixed = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - GetFullPathNameW() が呼び出されないこと。

    // Act
    int rc_extended = cplat_internal_native_path_from_utf8("\\\\?\\C:\\a\\..\\b", &wpath_extended,
                                                           nullptr); // [手順] - \\?\ で始まるパスを渡す。
    int rc_slash =
        cplat_internal_native_path_from_utf8("//?/C:/a/b", &wpath_slash, nullptr); // [手順] - //?/ で始まるパスを渡す。
    int rc_device = cplat_internal_native_path_from_utf8("//./pipe/x", &wpath_device,
                                                         nullptr); // [手順] - //./ で始まるパスを渡す。
    int rc_mixed = cplat_internal_native_path_from_utf8("/\\?/UNC/server/share/a", &wpath_mixed,
                                                        nullptr); // [手順] - 区切りが混在し //?/ に当たるパスを渡す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc_extended); // [確認_正常系] - \\?\ のパスの戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, rc_slash);    // [確認_正常系] - //?/ のパスの戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, rc_device);   // [確認_正常系] - //./ のパスの戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, rc_mixed);    // [確認_正常系] - 区切りが混在するパスの戻り値が CPLAT_OK であること。
    // [確認_正常系] - \\?\ のパスが絶対化されずにそのまま返ること。
    EXPECT_EQ(std::wstring(L"\\\\?\\C:\\a\\..\\b"), take_wpath(wpath_extended));
    // [確認_正常系] - //?/ のパスの区切りが \ へそろうこと。
    EXPECT_EQ(std::wstring(L"\\\\?\\C:\\a\\b"), take_wpath(wpath_slash));
    // [確認_正常系] - //./ のパスの区切りが \ へそろうこと。
    EXPECT_EQ(std::wstring(L"\\\\.\\pipe\\x"), take_wpath(wpath_device));
    // [確認_正常系] - 混在した区切りが \ へそろうこと。
    EXPECT_EQ(std::wstring(L"\\\\?\\UNC\\server\\share\\a"), take_wpath(wpath_mixed));
}

// 空文字列を絶対化せずに返すことの確認
TEST(nativePathTest, empty_path_is_returned_without_get_full_path_name)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - GetFullPathNameW() が呼び出されないこと。

    // Act
    int rc = cplat_internal_native_path_from_utf8("", &wpath, nullptr); // [手順] - 空文字列を渡す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);           // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(std::wstring(), actual); // [確認_正常系] - 結果が空文字列であること。
}

// 非 ASCII のパスを UTF-16 へ変えて GetFullPathNameW へ渡すことの確認
TEST(nativePathTest, non_ascii_path_is_converted_to_utf16)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    setup_full_path(mock_windows, L"C:\\work\\\x3042");

    // Pre-Assert

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "work/\xE3\x81\x82", &wpath,
        nullptr); // [手順] - 非 ASCII を含むパスで cplat_internal_native_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                         // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(std::wstring(L"work/\x3042"), actual); // [確認_正常系] - 結果が UTF-16 のパスであること。
    EXPECT_EQ(std::wstring(L"work/\x3042"),
              g_full_path_input); // [確認_正常系] - GetFullPathNameW() へ UTF-16 のパスを渡したこと。
}

// GetFullPathNameW が失敗した場合に Win32 エラーを返すことの確認
TEST(nativePathTest, get_full_path_name_failure_reports_windows_error)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    cplat_error detail;
    ON_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, LPCWSTR, DWORD, LPWSTR, LPWSTR *) -> DWORD
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return 0U;
            }); // [状態] - GetFullPathNameW() が ERROR_ACCESS_DENIED で失敗するようにする。

    // Pre-Assert

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "rel/a", &wpath, &detail); // [手順] - 相対パスで cplat_internal_native_path_from_utf8() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(nullptr, wpath);                  // [確認_異常系] - wpath が nullptr であること。
    // [確認_異常系] - detail の Win32 エラーが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), cplat_error_get_windows_error(&detail));
}

// 必要な長さが PLATFORM_LONG_PATH_WCHAR_COUNT を超える場合に、領域を確保せず ENAMETOOLONG で失敗することの確認
TEST(nativePathTest, required_length_over_long_path_max_returns_name_too_long)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    wchar_t *wpath = nullptr;
    cplat_error detail;
    ON_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, LPCWSTR, DWORD, LPWSTR, LPWSTR *) -> DWORD
            {
                return static_cast<DWORD>(PLATFORM_LONG_PATH_WCHAR_COUNT) + 1U;
            }); // [状態] - 必要な長さとして上限より 1 大きい値を返すようにする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_malloc() が呼び出されないこと。

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "rel/a", &wpath, &detail); // [手順] - 相対パスで cplat_internal_native_path_from_utf8() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(nullptr, wpath);                 // [確認_異常系] - wpath が nullptr であること。
    EXPECT_EQ(ENAMETOOLONG,
              cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が ENAMETOOLONG であること。
}

// 領域の確保に失敗した場合に ENOMEM で失敗することの確認
TEST(nativePathTest, allocation_failure_returns_out_of_memory)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    wchar_t *wpath = nullptr;
    cplat_error detail;
    setup_full_path(mock_windows, make_drive_path(kThreshold));
    ON_CALL(mock_cplat, cplat_malloc(_))
        .WillByDefault(Return(nullptr)); // [状態] - cplat_malloc() が nullptr を返すようにする。

    // Pre-Assert

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "rel/a", &wpath, &detail); // [手順] - 相対パスで cplat_internal_native_path_from_utf8() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc);            // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, wpath);                         // [確認_異常系] - wpath が nullptr であること。
    EXPECT_EQ(ENOMEM, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が ENOMEM であること。
}

// 照会の後で結果が伸びた場合に、必要な長さで取得をやり直すことの確認
TEST(nativePathTest, get_full_path_name_retries_when_result_grows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    int calls = 0;
    ON_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .WillByDefault(
            [&calls](const char *, const int, const char *, LPCWSTR, DWORD buffer_capacity, LPWSTR buffer,
                     LPWSTR *) -> DWORD
            {
                ++calls;
                if (calls == 1)
                {
                    return 4U; // 照会: 終端を含めて 4 要素 ("C:\a")。
                }

                if (calls == 2)
                {
                    return 8U; // 取得: 4 要素では足りず、8 要素が必要になった。
                }

                if (buffer_capacity < 8U)
                {
                    return 8U;
                }

                std::memcpy(buffer, L"C:\\abcd", 8U * sizeof(wchar_t));
                return 7U;
            }); // [状態] - 1 回目の取得で結果が伸びたことを返し、2 回目の取得で成功するようにする。

    // Pre-Assert

    // Act
    int rc = cplat_internal_native_path_from_utf8(
        "rel/a", &wpath, nullptr); // [手順] - 相対パスで cplat_internal_native_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                   // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(std::wstring(L"rel/a"), actual); // [確認_正常系] - 結果が入力のままであること。
    EXPECT_EQ(3, calls);                       // [確認_正常系] - GetFullPathNameW() が 3 回呼び出されること。
}

// cplat_internal_full_path_from_utf8() が、長い絶対パスにも接頭辞を付けないことの確認
TEST(nativePathTest, full_path_never_gets_extended_prefix)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;
    const std::wstring full = make_drive_path(kThreshold + 20U); // [状態] - しきい値を超える絶対パスを用意する。
    setup_full_path(mock_windows, full);

    // Pre-Assert

    // Act
    int rc = cplat_internal_full_path_from_utf8(
        "rel/a", &wpath, nullptr); // [手順] - 相対パスで cplat_internal_full_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(full, actual); // [確認_正常系] - 結果が GetFullPathNameW() の返した絶対パスのままであること。
}

// cplat_internal_full_path_from_utf8() が、拡張パスを絶対化せず区切りだけそろえることの確認
TEST(nativePathTest, full_path_keeps_extended_input)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    wchar_t *wpath = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - GetFullPathNameW() が呼び出されないこと。

    // Act
    int rc = cplat_internal_full_path_from_utf8(
        "//?/C:/a/b", &wpath,
        nullptr); // [手順] - //?/ で始まるパスで cplat_internal_full_path_from_utf8() を呼び出す。
    const std::wstring actual = take_wpath(wpath);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(std::wstring(L"\\\\?\\C:\\a\\b"), actual); // [確認_正常系] - 区切りが \ へそろった拡張パスであること。
}

// OS のパスを通常の形の UTF-8 へ戻す規則の確認
TEST(nativePathTest, native_path_to_utf8_restores_plain_form)
{
    // Arrange
    char drive[64] = {};
    char unc[64] = {};
    char unc_lower[64] = {};
    char device[64] = {};
    char volume[64] = {};
    char plain[64] = {};
    size_t drive_count = 0U;
    size_t unc_count = 0U;

    // Pre-Assert

    // Act
    int rc_drive = cplat_internal_native_path_to_utf8(drive, sizeof(drive), &drive_count,
                                                      L"\\\\?\\C:\\dir\\a.txt"); // [手順] - ドライブの拡張パスを戻す。
    int rc_unc = cplat_internal_native_path_to_utf8(unc, sizeof(unc), &unc_count,
                                                    L"\\\\?\\UNC\\server\\share\\a"); // [手順] - 共有の拡張パスを戻す。
    int rc_unc_lower =
        cplat_internal_native_path_to_utf8(unc_lower, sizeof(unc_lower), nullptr,
                                           L"\\\\?\\unc\\server\\share"); // [手順] - 小文字の unc の拡張パスを戻す。
    int rc_device = cplat_internal_native_path_to_utf8(device, sizeof(device), nullptr,
                                                       L"\\\\.\\pipe\\x"); // [手順] - デバイスのパスを戻す。
    int rc_volume =
        cplat_internal_native_path_to_utf8(volume, sizeof(volume), nullptr,
                                           L"\\\\?\\Volume{1}\\a"); // [手順] - ドライブ以外の拡張パスを戻す。
    int rc_plain = cplat_internal_native_path_to_utf8(plain, sizeof(plain), nullptr,
                                                      L"C:\\dir\\a.txt"); // [手順] - 接頭辞のないパスを戻す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc_drive);       // [確認_正常系] - ドライブの戻り値が CPLAT_OK であること。
    EXPECT_STREQ("C:/dir/a.txt", drive); // [確認_正常系] - ドライブのパスから接頭辞が除かれ、区切りが / であること。
    EXPECT_EQ(sizeof("C:/dir/a.txt"), drive_count);   // [確認_正常系] - バイト数が終端を含めて返ること。
    EXPECT_EQ(CPLAT_OK, rc_unc);                      // [確認_正常系] - 共有の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("//server/share/a", unc);            // [確認_正常系] - 共有のパスが // で始まる形になること。
    EXPECT_EQ(sizeof("//server/share/a"), unc_count); // [確認_正常系] - 共有のバイト数が終端を含めて返ること。
    EXPECT_EQ(CPLAT_OK, rc_unc_lower);                // [確認_正常系] - 小文字の unc の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("//server/share", unc_lower);        // [確認_正常系] - 小文字の unc でも // で始まる形になること。
    EXPECT_EQ(CPLAT_OK, rc_device);                   // [確認_正常系] - デバイスの戻り値が CPLAT_OK であること。
    EXPECT_STREQ("//./pipe/x", device);               // [確認_正常系] - デバイスのパスが接頭辞を保つこと。
    EXPECT_EQ(CPLAT_OK, rc_volume);          // [確認_正常系] - ドライブ以外の拡張パスの戻り値が CPLAT_OK であること。
    EXPECT_STREQ("//?/Volume{1}/a", volume); // [確認_正常系] - ドライブ以外の拡張パスが接頭辞を保つこと。
    EXPECT_EQ(CPLAT_OK, rc_plain);           // [確認_正常系] - 接頭辞のないパスの戻り値が CPLAT_OK であること。
    EXPECT_STREQ("C:/dir/a.txt", plain);     // [確認_正常系] - 接頭辞のないパスは区切りだけが / になること。
}

// 出力先に収まらない場合に CPLAT_ERR_BUFFER_TOO_SMALL を返すことの確認
TEST(nativePathTest, native_path_to_utf8_reports_buffer_too_small)
{
    // Arrange
    char drive[4] = {'x', 'x', 'x', 'x'};
    char unc[4] = {'x', 'x', 'x', 'x'};
    char tiny[2] = {'x', 'x'};

    // Pre-Assert

    // Act
    int rc_drive =
        cplat_internal_native_path_to_utf8(drive, sizeof(drive), nullptr,
                                           L"\\\\?\\C:\\dir"); // [手順] - 収まらないドライブの拡張パスを戻す。
    int rc_unc =
        cplat_internal_native_path_to_utf8(unc, sizeof(unc), nullptr,
                                           L"\\\\?\\UNC\\server\\share"); // [手順] - 収まらない共有の拡張パスを戻す。
    int rc_tiny =
        cplat_internal_native_path_to_utf8(tiny, sizeof(tiny), nullptr,
                                           L"\\\\?\\UNC\\server"); // [手順] - 出力先が 2 バイトの共有の拡張パスを戻す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              rc_drive);       // [確認_異常系] - ドライブの戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ('\0', drive[0]); // [確認_異常系] - ドライブの出力先が空文字列になること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              rc_unc);       // [確認_異常系] - 共有の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ('\0', unc[0]); // [確認_異常系] - 共有の出力先が空文字列になること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              rc_tiny);       // [確認_異常系] - 3 バイト未満の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ('\0', tiny[0]); // [確認_異常系] - 3 バイト未満の出力先が空文字列になること。
}

#else /* PLATFORM_LINUX */

TEST(nativePathTest, dummy_on_linux)
{
    // Arrange

    // Pre-Assert

    // Act

    // Assert
    SUCCEED(); // [確認_正常系] - Linux 環境では Windows 専用テストを実行せず成功とすること。
}

#endif /* PLATFORM_ */
