#include <testfw.h>
#include <cplat/base/error.h>
#include <cplat/base/error_internal.h>
#include <cplat/base/result.h>
#include <cplat/base/result_internal.h>

#include <errno.h>

#if defined(PLATFORM_LINUX)
    #include <netdb.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif

#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

/* 値はライブラリの ABI の一部であり、既存の値を変更してはならない */
static_assert(std::is_trivially_copyable<cplat_error>::value, "cplat: cplat_error must be trivially copyable");
static_assert(CPLAT_ERROR_DOMAIN_NONE == 0, "cplat: domain values are part of the ABI");
static_assert(CPLAT_ERROR_DOMAIN_ERRNO == 1, "cplat: domain values are part of the ABI");
static_assert(CPLAT_ERROR_DOMAIN_WINDOWS == 2, "cplat: domain values are part of the ABI");
static_assert(CPLAT_CAUSE_NONE == 0, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_OTHER == 1, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_NOT_FOUND == 2, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_ALREADY_EXISTS == 3, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_ACCESS_DENIED == 4, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_SHARING_VIOLATION == 5, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_NOT_A_DIRECTORY == 6, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_IS_A_DIRECTORY == 7, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_DIRECTORY_NOT_EMPTY == 8, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_NAME_TOO_LONG == 9, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_INVALID_ARGUMENT == 10, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_OUT_OF_MEMORY == 11, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_DISK_FULL == 12, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_BUSY == 13, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_TIMEOUT == 14, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_INTERRUPTED == 15, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_BROKEN_PIPE == 16, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_TOO_MANY_OPEN_FILES == 17, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_READ_ONLY == 18, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_BUFFER_TOO_SMALL == 19, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_UNSUPPORTED == 20, "cplat: cause values are part of the ABI");
static_assert(CPLAT_CAUSE_IO_ERROR == 21, "cplat: new cause values must be appended");

class errorTest : public Test
{
};

// capture_errno が domain、結果、コードを保持することの確認
TEST_F(errorTest, capture_errno_preserves_domain_result_and_code)
{
    // Arrange
    cplat_error error;

    cplat_error_clear(&error); // [状態] - 詳細エラーを空の値で初期化する。

    // [状態確認] - error.domain が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, error.domain);

    // Pre-Assert

    // Act
    cplat_error_capture_errno(&error, ENOENT); // [手順] - ENOENT を指定して cplat_error_capture_errno() を呼び出す。

    // Assert
    EXPECT_EQ(1, cplat_error_is_set(&error)); // [確認_正常系] - cplat_error_is_set() の戻り値が 1 であること。

    // [確認_正常系] - cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, cplat_error_get_domain(&error));

    // [確認_正常系] - cplat_error_get_errno() の戻り値が ENOENT であること。
    EXPECT_EQ(ENOENT, cplat_error_get_errno(&error));

    // [確認_正常系] - cplat_error_to_result() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_error_to_result(&error));

    // [確認_正常系] - ENOENT に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_CAUSE_NOT_FOUND, cplat_error_get_cause(&error));

    // [確認_正常系] - CPLAT_CAUSE_NOT_FOUND に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&error, CPLAT_CAUSE_NOT_FOUND));
}

// capture_current_errno が現在の errno を保持することの確認
TEST_F(errorTest, capture_current_errno_preserves_current_value)
{
    // Arrange
    cplat_error error;

    errno = ENOENT; // [状態] - 現在の errno を ENOENT に設定する。

    // Pre-Assert

    // Act
    // [手順] - 現在の errno の状態で cplat_error_capture_current_errno() を呼び出す。
    cplat_error_capture_current_errno(&error);

    // Assert
    // [確認_正常系] - cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, cplat_error_get_domain(&error));

    // [確認_正常系] - cplat_error_get_errno() の戻り値が ENOENT であること。
    EXPECT_EQ(ENOENT, cplat_error_get_errno(&error));
}

// set_last がコピーし NULL でクリアすることの確認
TEST_F(errorTest, set_last_copies_saved_error_and_null_clears_it)
{
    // Arrange
    const cplat_error saved_error = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_NOT_FOUND, ENOENT};
    cplat_error copied_error;
    cplat_error cleared_error;

    cplat_error_clear_last(); // [状態] - 現在のスレッドの TLS 詳細エラーを空にする。

    // Pre-Assert

    // Act
    cplat_error_set_last(&saved_error);   // [手順] - 保存済みの詳細エラーを指定して cplat_error_set_last() を呼び出す。
    cplat_error_get_last(&copied_error);  // [手順] - 設定後の状態で cplat_error_get_last() を呼び出す。
    cplat_error_set_last(nullptr);        // [手順] - nullptr を指定して cplat_error_set_last() を呼び出す。
    cplat_error_get_last(&cleared_error); // [手順] - クリア後の状態で cplat_error_get_last() を呼び出す。

    // Assert
    // [確認_正常系] - copied_error.domain が saved_error.domain と一致すること。
    EXPECT_EQ(saved_error.domain, copied_error.domain);

    // [確認_正常系] - copied_error.result が saved_error.result と一致すること。
    EXPECT_EQ(saved_error.result, copied_error.result);

    // [確認_正常系] - copied_error.code が saved_error.code と一致すること。
    EXPECT_EQ(saved_error.code, copied_error.code);

    // [確認_正常系] - cleared_error.domain が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, cleared_error.domain);
    EXPECT_EQ(CPLAT_OK, cleared_error.result); // [確認_正常系] - cleared_error.result が CPLAT_OK であること。
    EXPECT_EQ(0UL, cleared_error.code);        // [確認_正常系] - cleared_error.code が 0UL であること。
}

// アクセサーが NULL、空、ドメイン不一致を拒否することの確認
TEST_F(errorTest, accessors_reject_null_empty_and_mismatched_domain)
{
    // Arrange
    cplat_error empty;
    cplat_error windows_error = {CPLAT_ERROR_DOMAIN_WINDOWS, CPLAT_ERR_UNKNOWN, 5UL};
    cplat_error invalid_error = {CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0UL};
    const int invalid_domain_value = 99;

    cplat_error_capture_errno(&empty, 0); // [状態] - errno 0 を取り込んで空の値を作る。

    // [状態] - 未知のドメイン値を持つ不正な詳細エラーを用意する。
    std::memcpy(&invalid_error.domain, &invalid_domain_value, sizeof(invalid_error.domain));

    // Pre-Assert

    // Act
    cplat_error_clear(nullptr); // [手順] - 詳細エラーに nullptr を指定して cplat_error_clear() を呼び出す。

    // [手順] - 格納先に nullptr を指定して cplat_error_capture_errno() を呼び出す。
    cplat_error_capture_errno(nullptr, ENOENT);
    cplat_error_get_last(nullptr); // [手順] - 格納先に nullptr を指定して cplat_error_get_last() を呼び出す。

    // [手順] - nullptr を指定して cplat_error_is_set() を呼び出す。
    const int null_is_set = cplat_error_is_set(nullptr);

    // [手順] - nullptr を指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain null_domain = cplat_error_get_domain(nullptr);

    // [手順] - nullptr を指定して cplat_error_get_errno() を呼び出す。
    const int null_errno = cplat_error_get_errno(nullptr);

    // [手順] - nullptr を指定して cplat_error_to_result() を呼び出す。
    const int null_result = cplat_error_to_result(nullptr);

    // [手順] - nullptr を指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause null_cause = cplat_error_get_cause(nullptr);

    // [手順] - nullptr を指定して cplat_error_is() を呼び出す。
    const int null_matches = cplat_error_is(nullptr, CPLAT_CAUSE_NONE);

    // [手順] - 空の詳細エラーを指定して cplat_error_is_set() を呼び出す。
    const int empty_is_set = cplat_error_is_set(&empty);

    // [手順] - Windows ドメインの詳細エラーを指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain mismatched_domain = cplat_error_get_domain(&windows_error);

    // [手順] - Windows ドメインの詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause windows_cause = cplat_error_get_cause(&windows_error);

    // [手順] - 未知のドメインを持つ詳細エラーを指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain invalid_domain = cplat_error_get_domain(&invalid_error);

    // [手順] - 未知のドメインを持つ詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause invalid_cause = cplat_error_get_cause(&invalid_error);

    // [手順] - Windows ドメインの詳細エラーを指定して cplat_error_get_errno() を呼び出す。
    const int mismatched_errno = cplat_error_get_errno(&windows_error);

    // Assert
    EXPECT_EQ(0, null_is_set); // [確認_異常系] - nullptr に対する cplat_error_is_set() の戻り値が 0 であること。

    // [確認_異常系] - nullptr に対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, null_domain);
    EXPECT_EQ(0, null_errno); // [確認_異常系] - nullptr に対する cplat_error_get_errno() の戻り値が 0 であること。

    // [確認_異常系] - nullptr に対する cplat_error_to_result() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_result);

    // [確認_異常系] - nullptr に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_NONE であること。
    EXPECT_EQ(CPLAT_CAUSE_NONE, null_cause);
    EXPECT_EQ(0, null_matches); // [確認_異常系] - nullptr に対する cplat_error_is() の戻り値が 0 であること。
    EXPECT_EQ(0, empty_is_set); // [確認_正常系] - 空の詳細エラーに対する cplat_error_is_set() の戻り値が 0 であること。

    // [確認_正常系] - 空の詳細エラーに対する cplat_error_to_result() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_error_to_result(&empty));

    // [確認_正常系] - 空の詳細エラーに対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_NONE であること。
    EXPECT_EQ(CPLAT_CAUSE_NONE, cplat_error_get_cause(&empty));

    // [確認_正常系] - Windows ドメインに対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, mismatched_domain);
#if defined(PLATFORM_LINUX)
    // [確認_正常系] - Linux で Windows ドメインのコード 5 に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OTHER であること。
    EXPECT_EQ(CPLAT_CAUSE_OTHER, windows_cause);
#elif defined(PLATFORM_WINDOWS)
    // [確認_正常系] - Windows で Windows ドメインのコード 5 に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_ACCESS_DENIED であること。
    EXPECT_EQ(CPLAT_CAUSE_ACCESS_DENIED, windows_cause);
#endif /* PLATFORM_ */
    // [確認_異常系] - 未知のドメインに対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, invalid_domain);

    // [確認_異常系] - 未知のドメインに対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OTHER であること。
    EXPECT_EQ(CPLAT_CAUSE_OTHER, invalid_cause);

    // [確認_異常系] - Windows ドメインに対する cplat_error_get_errno() の戻り値が 0 であること。
    EXPECT_EQ(0, mismatched_errno);
}

// 各 errno が単一の要因へ変換されることの確認
TEST_F(errorTest, errno_values_map_to_one_cause)
{
    // Arrange
    const std::vector<std::pair<int, cplat_error_cause>> cases = {{ENOENT, CPLAT_CAUSE_NOT_FOUND},
                                                                  {EEXIST, CPLAT_CAUSE_ALREADY_EXISTS},
                                                                  {EACCES, CPLAT_CAUSE_ACCESS_DENIED},
                                                                  {ENOTDIR, CPLAT_CAUSE_NOT_A_DIRECTORY},
                                                                  {EISDIR, CPLAT_CAUSE_IS_A_DIRECTORY},
                                                                  {ENOTEMPTY, CPLAT_CAUSE_DIRECTORY_NOT_EMPTY},
                                                                  {ENAMETOOLONG, CPLAT_CAUSE_NAME_TOO_LONG},
                                                                  {EINVAL, CPLAT_CAUSE_INVALID_ARGUMENT},
                                                                  {ENOMEM, CPLAT_CAUSE_OUT_OF_MEMORY},
                                                                  {ENOSPC, CPLAT_CAUSE_DISK_FULL},
                                                                  {EBUSY, CPLAT_CAUSE_BUSY},
                                                                  {ETIMEDOUT, CPLAT_CAUSE_TIMEOUT},
                                                                  {EINTR, CPLAT_CAUSE_INTERRUPTED},
                                                                  {EPIPE, CPLAT_CAUSE_BROKEN_PIPE},
                                                                  {EMFILE, CPLAT_CAUSE_TOO_MANY_OPEN_FILES},
                                                                  {EROFS, CPLAT_CAUSE_READ_ONLY},
                                                                  {ERANGE, CPLAT_CAUSE_BUFFER_TOO_SMALL},
                                                                  {ENOTSUP, CPLAT_CAUSE_UNSUPPORTED},
                                                                  {ESRCH, CPLAT_CAUSE_NOT_FOUND},
                                                                  {EIO, CPLAT_CAUSE_IO_ERROR}};
    cplat_error error;
    std::vector<cplat_error_cause> actual_causes;
    std::vector<int> actual_matches;

    // Pre-Assert

    // Act
    for (const std::pair<int, cplat_error_cause> &item : cases)
    {
        // [手順] - 各 errno を順番に指定して cplat_error_capture_errno() を呼び出す。
        cplat_error_capture_errno(&error, item.first);
        actual_causes.push_back(cplat_error_get_cause(&error));
        actual_matches.push_back(cplat_error_is(&error, item.second));
    }

    // Assert
    for (std::size_t index = 0U; index < cases.size(); ++index)
    {
        // [確認_正常系 回数=20] - cases[index].first に対する cplat_error_get_cause() の戻り値が cases[index].second と一致すること。
        EXPECT_EQ(cases[index].second, actual_causes[index]);

        // [確認_正常系 回数=20] - cases[index].second に対する cplat_error_is() の戻り値が 1 であること。
        EXPECT_EQ(1, actual_matches[index]);
    }
}

// 未知の errno が OTHER へ変換されることの確認
TEST_F(errorTest, unknown_errno_maps_to_other)
{
    // Arrange
    cplat_error error;

    // Pre-Assert

    // Act
    // [手順] - 対応表にない EDOM を指定して cplat_error_capture_errno() を呼び出す。
    cplat_error_capture_errno(&error, EDOM);

    // Assert
    // [確認_正常系] - EDOM に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OTHER であること。
    EXPECT_EQ(CPLAT_CAUSE_OTHER, cplat_error_get_cause(&error));
}

#if defined(ENOSYS)
// ENOSYS が UNSUPPORTED の要因へ変換されることの確認
TEST_F(errorTest, enosys_maps_to_unsupported)
{
    // Arrange
    cplat_error error;

    // Pre-Assert

    // Act
    cplat_error_capture_errno(&error, ENOSYS); // [手順] - ENOSYS を指定して cplat_error_capture_errno() を呼び出す。

    // Assert
    // [確認_正常系] - ENOSYS に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_CAUSE_UNSUPPORTED, cplat_error_get_cause(&error));
}
#endif

// errno の成功値と明示結果コードが詳細エラーへ記録されることの確認
TEST_F(errorTest, report_errno_records_success_and_explicit_result)
{
    // Arrange
    cplat_error detail;
    cplat_error last_error;

    // Pre-Assert

    // Act
    // [手順] - errno に 0 を指定して cplat_internal_error_report_errno() を呼び出す。
    int success_result = cplat_internal_error_report_errno(&detail, 0);

    // [手順] - ENOENT を指定して cplat_internal_error_report_errno() を呼び出す。
    int mapped_result = cplat_internal_error_report_errno(&detail, ENOENT);

    // [手順] - EIO と CPLAT_ERR_BUSY を指定して cplat_internal_error_report_errno_as() を呼び出す。
    int explicit_result = cplat_internal_error_report_errno_as(&detail, EIO, CPLAT_ERR_BUSY);
    cplat_error_get_last(&last_error); // [手順] - 最後に記録された状態で cplat_error_get_last() を呼び出す。

    // Assert
    // [確認_正常系] - errno 0 を指定した cplat_internal_error_report_errno() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, success_result);

    // [確認_正常系] - ENOENT を指定した cplat_internal_error_report_errno() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, mapped_result);

    // [確認_正常系] - 明示結果を指定した cplat_internal_error_report_errno_as() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, explicit_result);

    // [確認_正常系] - detail.domain が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);

    // [確認_正常系] - cplat_error_get_errno() の戻り値が EIO であること。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail));

    // [確認_正常系] - TLS 詳細エラーに対する cplat_error_to_result() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, cplat_error_to_result(&last_error));
}

// 汎用の errno の報告が EAGAIN を cplat_internal_result_from_errno() と同じく CPLAT_ERR_BUSY にすることの確認
TEST_F(errorTest, report_errno_maps_eagain_to_busy)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    // [手順] - EAGAIN を指定して cplat_internal_error_report_errno() を呼び出す。
    int actual_result = cplat_internal_error_report_errno(&detail, EAGAIN);

    // Assert
    // [確認_正常系] - cplat_internal_error_report_errno() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, actual_result);

    // [確認_正常系] - 戻り値が cplat_internal_result_from_errno() の変換と一致すること。
    EXPECT_EQ(cplat_internal_result_from_errno(EAGAIN), actual_result);

    // [確認_正常系] - detail.domain が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);

    // [確認_正常系] - detail.result が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, detail.result);

    // [確認_正常系] - cplat_error_get_errno() の戻り値が EAGAIN であること。
    EXPECT_EQ(EAGAIN, cplat_error_get_errno(&detail));
}

// 成功報告が詳細エラーと TLS の双方をクリアすることの確認
TEST_F(errorTest, report_success_clears_detail_and_last_error)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, EIO};
    cplat_error last_error;

    // Pre-Assert

    // Act
    // [手順] - 詳細エラーを指定して cplat_internal_error_report_success() を呼び出す。
    int result = cplat_internal_error_report_success(&detail);
    cplat_error_get_last(&last_error); // [手順] - 更新後の状態で cplat_error_get_last() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_internal_error_report_success() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);

    // [確認_正常系] - detail.domain が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);

    // [確認_正常系] - last_error.domain が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, last_error.domain);
}

// ソケット errno が待機要因と通常要因を区別して記録されることの確認
TEST_F(errorTest, report_socket_errno_uses_socket_domain_and_would_block_cause)
{
    // Arrange
    cplat_error error;
    cplat_error last_error;

    // Pre-Assert

    // Act
    // [手順] - EAGAIN を指定して cplat_internal_error_report_socket_errno() を呼び出す。
    int blocked_result = cplat_internal_error_report_socket_errno(&error, EAGAIN);

    // [手順] - EAGAIN を記録した詳細エラーを指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain blocked_domain = cplat_error_get_domain(&error);

    // [手順] - ソケット EAGAIN を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause blocked_cause = cplat_error_get_cause(&error);

    // [手順] - errno に 0 を指定して cplat_internal_error_report_socket_errno() を呼び出す。
    int success_result = cplat_internal_error_report_socket_errno(&error, 0);
    cplat_error_get_last(&last_error); // [手順] - ソケット成功後の状態で cplat_error_get_last() を呼び出す。

    // Assert
    // [確認_正常系] - EAGAIN に対する cplat_internal_error_report_socket_errno() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, blocked_result);

    // [確認_正常系] - ソケット EAGAIN に対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_SOCKET_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, blocked_domain);

    // [確認_正常系] - ソケット EAGAIN に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, blocked_cause);

    // [確認_正常系] - errno 0 に対する cplat_internal_error_report_socket_errno() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, success_result);

    // [確認_正常系] - last_error.domain が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, last_error.domain);
}

#if defined(PLATFORM_LINUX) && defined(EWOULDBLOCK) && (EWOULDBLOCK != EAGAIN)
// EWOULDBLOCK が EAGAIN と異なる errno 値でも待つ必要がある結果へ変換されることの確認
TEST_F(errorTest, report_socket_ewouldblock_maps_to_would_block)
{
    // Arrange
    cplat_error error = {};

    // Pre-Assert

    // Act
    // [手順] - EWOULDBLOCK を指定して変換する。
    const int actual_result = cplat_internal_error_report_socket_errno(&error, EWOULDBLOCK);

    // Assert
    // [確認_正常系] - EWOULDBLOCK が CPLAT_ERR_WOULD_BLOCK へ変換されること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_result);

    // [確認_正常系] - 詳細エラーの要因が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&error));
}
#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// 対象の不在を表す Win32 エラーで、結果コードと要因がそろって「存在しない」になることの確認
TEST_F(errorTest, report_windows_missing_target_errors_agree_on_result_and_cause)
{
    // Arrange
    // [状態] - ファイル、途中のフォルダー、ドライブ、共有のサーバー、共有の名前がない場合の、5 つのエラーを用意する。
    const std::vector<unsigned long> error_codes = {ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND, ERROR_INVALID_DRIVE,
                                                    ERROR_BAD_NETPATH, ERROR_BAD_NET_NAME};
    std::vector<int> actual_results;
    std::vector<cplat_error> actual_details;

    // Pre-Assert

    // Act
    for (const unsigned long error_code : error_codes)
    {
        cplat_error detail = {};

        // [手順] - 各エラーを順番に指定して cplat_internal_error_report_windows_error() を呼び出す。
        actual_results.push_back(cplat_internal_error_report_windows_error(&detail, error_code));
        actual_details.push_back(detail);
    }

    // Assert
    for (std::size_t index = 0U; index < error_codes.size(); ++index)
    {
        // [確認_正常系 回数=5] - error_codes[index] に対する戻り値が CPLAT_ERR_NOT_FOUND であること。
        EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_results[index]);

        // [確認_正常系 回数=5] - error_codes[index] に対する詳細の要因が CPLAT_CAUSE_NOT_FOUND であること。
        EXPECT_EQ(CPLAT_CAUSE_NOT_FOUND, cplat_error_get_cause(&actual_details[index]));

        // [確認_正常系 回数=5] - 詳細のコードが error_codes[index] のままであること。
        EXPECT_EQ(error_codes[index], cplat_error_get_windows_error(&actual_details[index]));
    }
}

// Winsock の待つ必要がある結果が専用コードと要因へ変換されることの確認
TEST_F(errorTest, report_winsock_would_block_maps_to_result_and_cause)
{
    // Arrange
    cplat_error error = {};

    // Pre-Assert

    // Act
    // [手順] - WSAEWOULDBLOCK を指定して変換する。
    const int actual_result = cplat_internal_error_report_winsock_error(&error, WSAEWOULDBLOCK);

    // Assert
    // [確認_正常系] - WSAEWOULDBLOCK が CPLAT_ERR_WOULD_BLOCK へ変換されること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_result);

    // [確認_正常系] - 詳細エラーの要因が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&error));
}
#endif /* PLATFORM_WINDOWS */

// errno 0 と非成功結果をソケット エラーとして記録するとドメインが保持されることの確認
TEST_F(errorTest, report_socket_errno_as_keeps_domain_when_result_is_not_success)
{
    // Arrange
    cplat_error error;

    // Pre-Assert

    // Act
    // [手順] - errno に 0 と非成功結果を指定して cplat_internal_error_report_socket_errno_as() を呼び出す。
    int result = cplat_internal_error_report_socket_errno_as(&error, 0, CPLAT_ERR_UNKNOWN);

    // Assert
    // [確認_正常系] - cplat_internal_error_report_socket_errno_as() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);

    // [確認_正常系] - error.domain が CPLAT_ERROR_DOMAIN_SOCKET_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, error.domain);
}

// getaddrinfo のエラー コードが要因と結果へ分類されることの確認
TEST_F(errorTest, report_gai_error_maps_standard_codes_and_unknown_code)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    cplat_error error;
#endif

    // Pre-Assert

    // Act
#if defined(PLATFORM_LINUX)
    // [手順] - EAI_NONAME を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int not_found_result = cplat_internal_error_report_gai_error(&error, EAI_NONAME);

    // [手順] - EAI_NONAME を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause not_found_cause = cplat_error_get_cause(&error);

    // [手順] - EAI_AGAIN を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int again_result = cplat_internal_error_report_gai_error(&error, EAI_AGAIN);

    // [手順] - EAI_AGAIN を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause again_cause = cplat_error_get_cause(&error);

    // [手順] - EAI_MEMORY を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int memory_result = cplat_internal_error_report_gai_error(&error, EAI_MEMORY);

    // [手順] - EAI_MEMORY を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause memory_cause = cplat_error_get_cause(&error);

    // [手順] - EAI_FAMILY を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int family_result = cplat_internal_error_report_gai_error(&error, EAI_FAMILY);

    // [手順] - EAI_FAMILY を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause family_cause = cplat_error_get_cause(&error);

    // [手順] - EAI_BADFLAGS を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int flags_result = cplat_internal_error_report_gai_error(&error, EAI_BADFLAGS);

    // [手順] - EAI_BADFLAGS を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause flags_cause = cplat_error_get_cause(&error);

    // [手順] - 未知の EAI 値を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int unknown_result = cplat_internal_error_report_gai_error(&error, -9999);

    // [手順] - 未知の EAI 値を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause unknown_cause = cplat_error_get_cause(&error);

    // [手順] - EAI 0 を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int success_result = cplat_internal_error_report_gai_error(&error, 0);
#else
    int success_result = CPLAT_OK;
#endif

    // Assert
#if defined(PLATFORM_LINUX)
    // [確認_正常系] - EAI_NONAME に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, not_found_result);

    // [確認_正常系] - EAI_NONAME に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_CAUSE_NOT_FOUND, not_found_cause);

    // [確認_正常系] - EAI_AGAIN に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, again_result);

    // [確認_正常系] - EAI_AGAIN に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_BUSY であること。
    EXPECT_EQ(CPLAT_CAUSE_BUSY, again_cause);

    // [確認_正常系] - EAI_MEMORY に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_result);

    // [確認_正常系] - EAI_MEMORY に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_CAUSE_OUT_OF_MEMORY, memory_cause);

    // [確認_正常系] - EAI_FAMILY に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, family_result);

    // [確認_正常系] - EAI_FAMILY に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_CAUSE_UNSUPPORTED, family_cause);

    // [確認_正常系] - EAI_BADFLAGS に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, flags_result);

    // [確認_正常系] - EAI_BADFLAGS に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_CAUSE_INVALID_ARGUMENT, flags_cause);

    // [確認_異常系] - 未知の EAI 値に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, unknown_result);

    // [確認_異常系] - 未知の EAI 値に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OTHER であること。
    EXPECT_EQ(CPLAT_CAUSE_OTHER, unknown_cause);
#endif
    EXPECT_EQ(CPLAT_OK, success_result); // [確認_正常系] - success_result が CPLAT_OK であること。
}

#if defined(PLATFORM_LINUX)
// getaddrinfo の EAI_SYSTEM が errno に基づいて分類されることの確認
TEST_F(errorTest, report_gai_error_classifies_system_error_by_errno)
{
    // Arrange
    cplat_error error;

    // Pre-Assert

    // Act
    errno = ENOMEM; // [手順] - errno に ENOMEM を設定する。

    // [手順] - errno が ENOMEM の状態で EAI_SYSTEM を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int memory_result = cplat_internal_error_report_gai_error(&error, EAI_SYSTEM);

    // [手順] - errno が ENOMEM の EAI_SYSTEM を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause memory_cause = cplat_error_get_cause(&error);

    // [手順] - errno が ENOMEM の EAI_SYSTEM の生値を取得する。
    const unsigned long memory_code = (unsigned long)error.code;
    errno = EAGAIN; // [手順] - errno に EAGAIN を設定する。

    // [手順] - errno が EAGAIN の状態で EAI_SYSTEM を指定して cplat_internal_error_report_gai_error() を呼び出す。
    int busy_result = cplat_internal_error_report_gai_error(&error, EAI_SYSTEM);

    // [手順] - errno が EAGAIN の EAI_SYSTEM を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause busy_cause = cplat_error_get_cause(&error);
    errno = EINTR; // [手順] - errno に EINTR を設定する。

    // [手順] - errno が EINTR の状態で EAI_SYSTEM を指定して cplat_internal_error_report_gai_error() を呼び出す。
    cplat_internal_error_report_gai_error(&error, EAI_SYSTEM);

    // [手順] - errno が EINTR の EAI_SYSTEM を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause interrupted_cause = cplat_error_get_cause(&error);

    // Assert
    // [確認_異常系] - errno が ENOMEM の EAI_SYSTEM に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_result);

    // [確認_異常系] - errno が ENOMEM の EAI_SYSTEM に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_CAUSE_OUT_OF_MEMORY, memory_cause);

    // [確認_異常系] - memory_code が static_cast<unsigned long>(EAI_SYSTEM) と一致すること。
    EXPECT_EQ(static_cast<unsigned long>(EAI_SYSTEM), memory_code);

    // [確認_異常系] - errno が EAGAIN の EAI_SYSTEM に対する cplat_internal_error_report_gai_error() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_result);

    // [確認_異常系] - errno が EAGAIN の EAI_SYSTEM に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_BUSY であること。
    EXPECT_EQ(CPLAT_CAUSE_BUSY, busy_cause);

    // [確認_異常系] - errno が EINTR の EAI_SYSTEM に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_INTERRUPTED であること。
    EXPECT_EQ(CPLAT_CAUSE_INTERRUPTED, interrupted_cause);
}
#endif /* PLATFORM_LINUX */

// 詳細エラーの全ドメインと errno の追加分類が取得できることの確認
TEST_F(errorTest, accessors_cover_socket_gai_and_extended_errno_causes)
{
    // Arrange
    const std::vector<std::pair<int, cplat_error_cause>> cases = {
#if defined(EINPROGRESS)
        {EINPROGRESS, CPLAT_CAUSE_IN_PROGRESS},
#endif
#if defined(ECONNREFUSED)
        {ECONNREFUSED, CPLAT_CAUSE_CONNECTION_REFUSED},
#endif
#if defined(ECONNRESET)
        {ECONNRESET, CPLAT_CAUSE_CONNECTION_RESET},
#endif
#if defined(ECONNABORTED)
        {ECONNABORTED, CPLAT_CAUSE_CONNECTION_ABORTED},
#endif
#if defined(ENOTCONN)
        {ENOTCONN, CPLAT_CAUSE_NOT_CONNECTED},
#endif
#if defined(EISCONN)
        {EISCONN, CPLAT_CAUSE_ALREADY_CONNECTED},
#endif
#if defined(EADDRINUSE)
        {EADDRINUSE, CPLAT_CAUSE_ADDRESS_IN_USE},
#endif
#if defined(EADDRNOTAVAIL)
        {EADDRNOTAVAIL, CPLAT_CAUSE_ADDRESS_NOT_AVAILABLE},
#endif
#if defined(ENETDOWN)
        {ENETDOWN, CPLAT_CAUSE_NETWORK_DOWN},
#endif
#if defined(ENETUNREACH)
        {ENETUNREACH, CPLAT_CAUSE_NETWORK_UNREACHABLE},
#endif
#if defined(EHOSTUNREACH)
        {EHOSTUNREACH, CPLAT_CAUSE_HOST_UNREACHABLE},
#endif
#if defined(EMSGSIZE)
        {EMSGSIZE, CPLAT_CAUSE_MESSAGE_SIZE},
#endif
#if defined(ESHUTDOWN)
        {ESHUTDOWN, CPLAT_CAUSE_SHUTDOWN},
#endif
        {EAGAIN, CPLAT_CAUSE_BUSY},
        {EPERM, CPLAT_CAUSE_ACCESS_DENIED}};
    cplat_error error;
    cplat_error winsock_error = {CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, 1UL};
    cplat_error gai_error = {CPLAT_ERROR_DOMAIN_GAI, CPLAT_ERR_UNKNOWN, 1UL};

    // Pre-Assert

    // Act
    // [手順] - EIO を指定して cplat_internal_error_report_socket_errno() を呼び出す。
    cplat_internal_error_report_socket_errno(&error, EIO);

    // [手順] - ソケット EIO を記録した詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause socket_io_cause = cplat_error_get_cause(&error);

    // [手順] - GAI 0 を指定して cplat_internal_error_report_gai_error() を呼び出す。
    cplat_internal_error_report_gai_error(&error, 0);

    // [手順] - GAI 成功値を記録した詳細エラーを指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain gai_domain = cplat_error_get_domain(&error);

    // [手順] - WINSOCK ドメインの詳細エラーを指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain winsock_domain = cplat_error_get_domain(&winsock_error);

    // [手順] - GAI ドメインの詳細エラーを指定して cplat_error_get_domain() を呼び出す。
    const cplat_error_domain explicit_gai_domain = cplat_error_get_domain(&gai_error);

    // [手順] - 非 Windows の WINSOCK ドメインの詳細エラーを指定して cplat_error_get_cause() を呼び出す。
    const cplat_error_cause winsock_cause = cplat_error_get_cause(&winsock_error);
    std::vector<cplat_error_cause> causes;

    for (const std::pair<int, cplat_error_cause> &item : cases)
    {
        // [手順] - 追加 errno を順番に指定して cplat_error_capture_errno() を呼び出す。
        cplat_error_capture_errno(&error, item.first);
        causes.push_back(cplat_error_get_cause(&error));
    }

    // Assert
    // [確認_正常系] - ソケット EIO に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_IO_ERROR であること。
    EXPECT_EQ(CPLAT_CAUSE_IO_ERROR, socket_io_cause);

    // [確認_正常系] - GAI 成功値に対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, gai_domain);

    // [確認_正常系] - WINSOCK ドメインに対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_WINSOCK であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINSOCK, winsock_domain);

    // [確認_正常系] - GAI ドメインに対する cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_GAI であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_GAI, explicit_gai_domain);

    // [確認_正常系] - WINSOCK ドメインのコード 1 に対する cplat_error_get_cause() の戻り値が CPLAT_CAUSE_OTHER であること。
    EXPECT_EQ(CPLAT_CAUSE_OTHER, winsock_cause);
    std::vector<cplat_error_cause> expected_causes;

    for (const std::pair<int, cplat_error_cause> &item : cases)
    {
        expected_causes.push_back(item.second);
    }

    EXPECT_EQ(expected_causes, causes); // [確認_正常系] - causes が expected_causes と一致すること。
}

// 詳細エラーの要因が一致しない場合に不一致となることの確認
TEST_F(errorTest, error_is_rejects_nonmatching_cause)
{
    // Arrange
    const cplat_error error = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_NOT_FOUND, ENOENT};

    // Pre-Assert

    // Act
    // [手順] - NOT_FOUND の詳細エラーと ACCESS_DENIED を指定して cplat_error_is() を呼び出す。
    int matches = cplat_error_is(&error, CPLAT_CAUSE_ACCESS_DENIED);

    // Assert
    // [確認_異常系] - CPLAT_CAUSE_ACCESS_DENIED に対する cplat_error_is() の戻り値が 0 であること。(異なる要因と一致しないことの確認)
    EXPECT_EQ(0, matches);
}

// errno 0 と非成功結果の組合せがエラー ドメインとして保持されることの確認
TEST_F(errorTest, report_errno_as_keeps_domain_when_result_is_not_success)
{
    // Arrange
    cplat_error error;

    // Pre-Assert

    // Act
    // [手順] - errno に 0 と非成功結果を指定して cplat_internal_error_report_errno_as() を呼び出す。
    int result = cplat_internal_error_report_errno_as(&error, 0, CPLAT_ERR_UNKNOWN);

    // Assert
    // [確認_正常系] - cplat_internal_error_report_errno_as() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);

    // [確認_正常系] - error.domain が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, error.domain);
}
