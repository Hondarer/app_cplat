#include <testfw.h>
#include <cplat/base/result.h>
#include <cplat/base/result_internal.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_WINDOWS */

#include <errno.h>
#include <set>
#include <utility>
#include <vector>

/* result.h の値の意図しない変更を検知する。見直しにより意図して変更した場合は本テストの期待値も併せて更新する。 */
static_assert(CPLAT_OK == 0, "cplat: CPLAT_OK の ABI 値が一致しません。");
static_assert(CPLAT_SKIPPED == 1, "cplat: CPLAT_SKIPPED の ABI 値が一致しません。");
static_assert(CPLAT_ERR_UNKNOWN == -1, "cplat: CPLAT_ERR_UNKNOWN の ABI 値が一致しません。");
static_assert(CPLAT_ERR_INVALID_ARGUMENT == -2, "cplat: CPLAT_ERR_INVALID_ARGUMENT の ABI 値が一致しません。");
static_assert(CPLAT_ERR_UNSUPPORTED == -3, "cplat: CPLAT_ERR_UNSUPPORTED の ABI 値が一致しません。");
static_assert(CPLAT_ERR_PERMISSION_DENIED == -4, "cplat: CPLAT_ERR_PERMISSION_DENIED の ABI 値が一致しません。");
static_assert(CPLAT_ERR_NOT_FOUND == -6, "cplat: CPLAT_ERR_NOT_FOUND の ABI 値が一致しません。");
static_assert(CPLAT_ERR_DUPLICATE_DEFINITION == -5, "cplat: CPLAT_ERR_DUPLICATE_DEFINITION の ABI 値が一致しません。");
static_assert(CPLAT_ERR_DUPLICATE_KEY == -7, "cplat: CPLAT_ERR_DUPLICATE_KEY の ABI 値が一致しません。");
static_assert(CPLAT_ERR_IDENTITY_MISMATCH == -8, "cplat: CPLAT_ERR_IDENTITY_MISMATCH の ABI 値が一致しません。");
static_assert(CPLAT_ERR_VERSION_MISMATCH == -9, "cplat: CPLAT_ERR_VERSION_MISMATCH の ABI 値が一致しません。");
static_assert(CPLAT_ERR_OUT_OF_MEMORY == -10, "cplat: CPLAT_ERR_OUT_OF_MEMORY の ABI 値が一致しません。");
static_assert(CPLAT_ERR_BUSY == -11, "cplat: CPLAT_ERR_BUSY の ABI 値が一致しません。");
static_assert(CPLAT_ERR_TIMEOUT == -12, "cplat: CPLAT_ERR_TIMEOUT の ABI 値が一致しません。");
static_assert(CPLAT_ERR_LIMIT_EXCEEDED == -13, "cplat: CPLAT_ERR_LIMIT_EXCEEDED の ABI 値が一致しません。");
static_assert(CPLAT_ERR_BUFFER_TOO_SMALL == -14, "cplat: CPLAT_ERR_BUFFER_TOO_SMALL の ABI 値が一致しません。");
static_assert(CPLAT_ERR_CORRUPT_DESCRIPTOR == -15, "cplat: CPLAT_ERR_CORRUPT_DESCRIPTOR の ABI 値が一致しません。");
static_assert(CPLAT_ERR_STORAGE_FULL == -16, "cplat: CPLAT_ERR_STORAGE_FULL の ABI 値が一致しません。");
static_assert(CPLAT_ERR_UNKNOWN_OPTION == -20, "cplat: CPLAT_ERR_UNKNOWN_OPTION の ABI 値が一致しません。");
static_assert(CPLAT_ERR_MISSING_VALUE == -21, "cplat: CPLAT_ERR_MISSING_VALUE の ABI 値が一致しません。");
static_assert(CPLAT_ERR_UNEXPECTED_VALUE == -22, "cplat: CPLAT_ERR_UNEXPECTED_VALUE の ABI 値が一致しません。");
static_assert(CPLAT_ERR_INVALID_INTEGER == -23, "cplat: CPLAT_ERR_INVALID_INTEGER の ABI 値が一致しません。");
static_assert(CPLAT_ERR_OUT_OF_RANGE == -24, "cplat: CPLAT_ERR_OUT_OF_RANGE の ABI 値が一致しません。");
static_assert(CPLAT_ERR_MISSING_REQUIRED == -25, "cplat: CPLAT_ERR_MISSING_REQUIRED の ABI 値が一致しません。");
static_assert(CPLAT_ERR_DUPLICATE_OPTION == -26, "cplat: CPLAT_ERR_DUPLICATE_OPTION の ABI 値が一致しません。");
static_assert(CPLAT_ERR_TOO_MANY_ARGUMENTS == -27, "cplat: CPLAT_ERR_TOO_MANY_ARGUMENTS の ABI 値が一致しません。");
static_assert(CPLAT_ERR_TOO_MANY_OCCURRENCES == -28, "cplat: CPLAT_ERR_TOO_MANY_OCCURRENCES の ABI 値が一致しません。");
static_assert(CPLAT_ERR_INVALID_PATTERN == -29, "cplat: CPLAT_ERR_INVALID_PATTERN の ABI 値が一致しません。");
static_assert(CPLAT_ERR_INVALID_ENCODING == -30, "cplat: CPLAT_ERR_INVALID_ENCODING の ABI 値が一致しません。");
static_assert(CPLAT_ERR_EOF == -40, "cplat: CPLAT_ERR_EOF の ABI 値が一致しません。");
static_assert(CPLAT_ERR_CANCELED == -41, "cplat: CPLAT_ERR_CANCELED の ABI 値が一致しません。");
static_assert(CPLAT_ERR_IN_PROGRESS == -42, "cplat: CPLAT_ERR_IN_PROGRESS の ABI 値が一致しません。");
static_assert(CPLAT_ERR_WOULD_BLOCK == -43, "cplat: CPLAT_ERR_WOULD_BLOCK の ABI 値が一致しません。");

static_assert(CPLAT_ERR_MALFORMED_DEFINITION == -31, "cplat: malformed definition code ABI");
static_assert(CPLAT_ERR_MULTIPLE_LINES == -32, "cplat: CPLAT_ERR_MULTIPLE_LINES の ABI 値が一致しません。");
static_assert(CPLAT_ERR_AUTHENTICATION_FAILED == -50, "cplat: authentication code ABI");
static_assert(CPLAT_ERR_CORRUPT_DATA == -51, "cplat: corrupt data code ABI");

/* result.h が定義するエラー コードの一覧 (CPLAT_OK を除く)。 */
static std::vector<int> all_error_codes()
{
    return std::vector<int>{CPLAT_ERR_UNKNOWN,
                            CPLAT_ERR_INVALID_ARGUMENT,
                            CPLAT_ERR_UNSUPPORTED,
                            CPLAT_ERR_PERMISSION_DENIED,
                            CPLAT_ERR_DUPLICATE_DEFINITION,
                            CPLAT_ERR_DUPLICATE_KEY,
                            CPLAT_ERR_IDENTITY_MISMATCH,
                            CPLAT_ERR_VERSION_MISMATCH,
                            CPLAT_ERR_OUT_OF_MEMORY,
                            CPLAT_ERR_BUSY,
                            CPLAT_ERR_TIMEOUT,
                            CPLAT_ERR_LIMIT_EXCEEDED,
                            CPLAT_ERR_BUFFER_TOO_SMALL,
                            CPLAT_ERR_CORRUPT_DESCRIPTOR,
                            CPLAT_ERR_STORAGE_FULL,
                            CPLAT_ERR_UNKNOWN_OPTION,
                            CPLAT_ERR_MISSING_VALUE,
                            CPLAT_ERR_UNEXPECTED_VALUE,
                            CPLAT_ERR_INVALID_INTEGER,
                            CPLAT_ERR_OUT_OF_RANGE,
                            CPLAT_ERR_MISSING_REQUIRED,
                            CPLAT_ERR_DUPLICATE_OPTION,
                            CPLAT_ERR_TOO_MANY_ARGUMENTS,
                            CPLAT_ERR_TOO_MANY_OCCURRENCES,
                            CPLAT_ERR_INVALID_PATTERN,
                            CPLAT_ERR_INVALID_ENCODING,
                            CPLAT_ERR_MALFORMED_DEFINITION,
                            CPLAT_ERR_MULTIPLE_LINES,
                            CPLAT_ERR_EOF,
                            CPLAT_ERR_CANCELED,
                            CPLAT_ERR_IN_PROGRESS,
                            CPLAT_ERR_WOULD_BLOCK,
                            CPLAT_ERR_AUTHENTICATION_FAILED,
                            CPLAT_ERR_CORRUPT_DATA};
}

class resultTest : public Test
{
};

// すべての結果コードが相異なる値であることの確認
TEST_F(resultTest, all_codes_are_distinct)
{
    // Arrange
    std::vector<int> codes = all_error_codes(); // [状態] - result.h が定義する全エラー コードを列挙する。
    std::set<int> unique_codes;

    codes.push_back(CPLAT_OK);      // [状態] - 比較対象に CPLAT_OK を加える。
    codes.push_back(CPLAT_SKIPPED); // [状態] - 比較対象に CPLAT_SKIPPED を加える。

    // Pre-Assert

    // Act
    // [手順] - 重複を排除するために全コードを指定して unique_codes.insert() を呼び出す。
    unique_codes.insert(codes.begin(), codes.end());

    // Assert
    // [確認_正常系] - unique_codes.size() の戻り値が codes.size() の戻り値と一致すること。(全コードに重複がないことの確認)
    EXPECT_EQ(codes.size(), unique_codes.size());
}

// CPLAT_OK のみが 0 で、エラー コードがすべて負値であることの確認
TEST_F(resultTest, only_ok_is_zero_and_all_errors_are_negative)
{
    // Arrange
    const std::vector<int> error_codes = all_error_codes(); // [状態] - CPLAT_OK を除く全エラー コードを列挙する。
    size_t non_negative_count = 0U;

    // Pre-Assert

    // Act
    for (int code : error_codes)
    {
        if (code >= 0)
        {
            non_negative_count++; // [手順] - 0 以上の値を持つエラー コードを数える。
        }
    }

    // Assert
    EXPECT_EQ(0, CPLAT_OK);      // [確認_正常系] - CPLAT_OK が 0 であること。
    EXPECT_EQ(1, CPLAT_SKIPPED); // [確認_正常系] - CPLAT_SKIPPED が 1 であること。
    // [確認_正常系] - non_negative_count が 0U であること。(0 以上のエラー コードが存在しないことの確認)
    EXPECT_EQ(0U, non_negative_count);
    EXPECT_FALSE(error_codes.empty()); // [確認_正常系] - error_codes.empty() の戻り値が false であること。
}

// パスまたはバッファーの長さ超過を共通結果コードへ変換できることの確認
TEST_F(resultTest, length_errors_map_to_buffer_too_small)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - ENAMETOOLONG を指定して cplat_internal_result_from_errno() を呼び出す。
    const int name_too_long_result = cplat_internal_result_from_errno(ENAMETOOLONG);
    // [手順] - ERANGE を指定して cplat_internal_result_from_errno() を呼び出す。
    const int range_result = cplat_internal_result_from_errno(ERANGE);

    // Assert
    // [確認_正常系] - ENAMETOOLONG に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, name_too_long_result);
    // [確認_正常系] - ERANGE に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, range_result);
}

// 代表的な errno が対応する共通結果コードへ変換されることの確認
TEST_F(resultTest, errno_values_map_to_expected_results)
{
    // Arrange
    const std::vector<std::pair<int, int>> cases = {// [状態] - errno と期待する共通結果コードの対応表を用意する。
                                                    {EINVAL, CPLAT_ERR_INVALID_ARGUMENT},
                                                    {EACCES, CPLAT_ERR_PERMISSION_DENIED},
                                                    {EPERM, CPLAT_ERR_PERMISSION_DENIED},
                                                    {ETIMEDOUT, CPLAT_ERR_TIMEOUT},
                                                    {EBUSY, CPLAT_ERR_BUSY},
                                                    {EAGAIN, CPLAT_ERR_BUSY},
                                                    {ENOMEM, CPLAT_ERR_OUT_OF_MEMORY},
                                                    {EILSEQ, CPLAT_ERR_INVALID_ENCODING},
                                                    {ENOENT, CPLAT_ERR_NOT_FOUND},
                                                    {ESRCH, CPLAT_ERR_NOT_FOUND},
                                                    {ENAMETOOLONG, CPLAT_ERR_BUFFER_TOO_SMALL},
                                                    {ERANGE, CPLAT_ERR_BUFFER_TOO_SMALL},
                                                    {ENOTSUP, CPLAT_ERR_UNSUPPORTED},
                                                    {EOPNOTSUPP, CPLAT_ERR_UNSUPPORTED},
                                                    {ENOSYS, CPLAT_ERR_UNSUPPORTED},
                                                    {EIO, CPLAT_ERR_UNKNOWN}};
    std::vector<int> actual;

    // Pre-Assert

    // Act
    for (const std::pair<int, int> &item : cases)
    {
        // [手順] - 対応表の errno を順番に指定して cplat_internal_result_from_errno() を呼び出す。
        actual.push_back(cplat_internal_result_from_errno(item.first));
    }

    // Assert
    // [確認_正常系] - actual.size() の戻り値が cases.size() の戻り値と一致すること。
    ASSERT_EQ(cases.size(), actual.size());
    for (std::size_t index = 0U; index < cases.size(); ++index)
    {
        // [確認_正常系 回数=16] - cases[index].first に対する cplat_internal_result_from_errno() の戻り値が cases[index].second と一致すること。
        EXPECT_EQ(cases[index].second, actual[index]);
    }
}

#if defined(PLATFORM_WINDOWS)
TEST_F(resultTest, windows_invalid_encoding_error_maps_to_invalid_encoding)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - ERROR_NO_UNICODE_TRANSLATION を指定して変換する。
    int actual_result = cplat_internal_result_from_windows_error(ERROR_NO_UNICODE_TRANSLATION);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, actual_result); // [確認_正常系] - CPLAT_ERR_INVALID_ENCODING が返ること。
}

// ファイル、フォルダー、ドライブ、共有フォルダーの不在を表す Win32 エラーが、同じ結果コードへ変換されることの確認
TEST_F(resultTest, windows_missing_target_errors_map_to_not_found)
{
    // Arrange
    // [状態] - ファイル、途中のフォルダー、ドライブ、共有のサーバー、共有の名前がない場合の、5 つのエラーを用意する。
    const std::vector<unsigned long> error_codes = {ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND, ERROR_INVALID_DRIVE,
                                                    ERROR_BAD_NETPATH, ERROR_BAD_NET_NAME};
    std::vector<int> actual;

    // Pre-Assert

    // Act
    for (const unsigned long error_code : error_codes)
    {
        // [手順] - 各エラーを順番に指定して cplat_internal_result_from_windows_error() を呼び出す。
        actual.push_back(cplat_internal_result_from_windows_error(error_code));
    }

    // Assert
    for (std::size_t index = 0U; index < error_codes.size(); ++index)
    {
        // [確認_正常系 回数=5] - error_codes[index] に対する戻り値が CPLAT_ERR_NOT_FOUND であること。
        EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual[index]);
    }
}

// Winsock の待つ必要がある結果が専用コードへ変換されることの確認
TEST_F(resultTest, windows_would_block_maps_to_would_block)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - WSAEWOULDBLOCK を指定して変換する。
    const int actual_result = cplat_internal_result_from_winsock_error(WSAEWOULDBLOCK);

    // Assert
    // [確認_正常系] - WSAEWOULDBLOCK が CPLAT_ERR_WOULD_BLOCK へ変換されること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_result);
}

// 未サポートを表す Win32 エラーが CPLAT_ERR_UNSUPPORTED へ変換されることの確認
TEST_F(resultTest, windows_unsupported_errors_map_to_unsupported)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - ERROR_NOT_SUPPORTED を指定して cplat_internal_result_from_windows_error() を呼び出す。
    int not_supported_result = cplat_internal_result_from_windows_error(ERROR_NOT_SUPPORTED);
    // [手順] - ERROR_CALL_NOT_IMPLEMENTED を指定して cplat_internal_result_from_windows_error() を呼び出す。
    int not_implemented_result = cplat_internal_result_from_windows_error(ERROR_CALL_NOT_IMPLEMENTED);

    // Assert
    // [確認_正常系] - ERROR_NOT_SUPPORTED に対する cplat_internal_result_from_windows_error() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, not_supported_result);
    // [確認_正常系] - ERROR_CALL_NOT_IMPLEMENTED に対する cplat_internal_result_from_windows_error() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, not_implemented_result);
}
// 容量不足と名前長超過を別の errno として通知することの確認
TEST_F(resultTest, windows_buffer_errors_keep_their_distinct_meanings)
{
    // Arrange

    // Pre-Assert

    // Act
    int capacity_error = cplat_internal_errno_from_windows_error(ERROR_INSUFFICIENT_BUFFER);
    // [手順] - 二つのエラーを変換する。
    int name_error = cplat_internal_errno_from_windows_error(ERROR_BUFFER_OVERFLOW);

    // Assert
    EXPECT_EQ(ERANGE, capacity_error);   // [確認_正常系] - 容量不足を範囲エラーへ変換すること。
    EXPECT_EQ(ENAMETOOLONG, name_error); // [確認_正常系] - 名前長超過の分類を保持すること。
}
#endif /* PLATFORM_WINDOWS */
