#include <testfw.h>
#include <cplat/base/error.h>
#include <cplat/base/error_internal.h>
#include <cplat/base/result.h>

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

// 未定義のエラー ドメインから格納済みの結果を返さないことの確認
TEST(errorResidualTest, invalid_domain_is_rejected)
{
    // Arrange
    cplat_error error = {};
    error.domain = static_cast<cplat_error_domain>(6);
    error.result = CPLAT_OK;

    // Pre-Assert

    // Act
    int result = cplat_error_to_result(&error); // [手順] - 未定義のドメインを変換する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 不正なドメインを引数エラーとして返すこと。
}
