#include <testfw.h>

#include <mock_cplat.h>

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/net/endpoint.h>
#include <errno.h>

#if defined(PLATFORM_LINUX)
    #include <arpa/mock_inet.h>
    #include <mock_netdb.h>

    #include <arpa/inet.h>
    #include <netdb.h>
    #include <netinet/in.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/net/socket_internal.h>
    #include <mock_winsock.h>
#endif /* PLATFORM_ */

#include <cstring>

using testing::_;
using testing::Assign;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;

namespace
{

#if defined(PLATFORM_WINDOWS)
class Mock_socket_internal
{
  public:
    MOCK_METHOD(int, startup, (cplat_error *));
};

Mock_socket_internal *s_mock_socket_internal = nullptr;
#endif /* PLATFORM_WINDOWS */

// [サブ手順 名前=endpointTest.expect_detail]
void expect_detail(const cplat_error &detail, const cplat_error_domain domain, const int result,
                   const unsigned long code)
{
    EXPECT_EQ(domain, detail.domain);
    // [確認_正常系] - detail.domain が domain と一致すること。
    EXPECT_EQ(result, detail.result);
    // [確認_正常系] - detail.result が result と一致すること。
    EXPECT_EQ(code, detail.code);
    // [確認_正常系] - detail.code が code と一致すること。
}
// [サブ手順終了]

} // namespace

#if defined(PLATFORM_WINDOWS)

/* Doxygen コメントは、宣言に記載 */

extern "C" int cplat_internal_socket_startup(cplat_error *detail_out)
{
    if (s_mock_socket_internal == nullptr)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return s_mock_socket_internal->startup(detail_out);
}
#endif /* PLATFORM_WINDOWS */

class endpointTest : public Test
{
  protected:
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_arpa_inet> mock_arpa_inet_;
    NiceMock<Mock_netdb> mock_netdb_;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_socket_internal> mock_socket_internal_;
    NiceMock<Mock_winsock> mock_winsock_;

    // [サブ手順 名前=endpointTest.SetUp]
    void SetUp() override
    {
        s_mock_socket_internal = &mock_socket_internal_;
        ON_CALL(mock_socket_internal_, startup(_))
            .WillByDefault([](cplat_error *detail_out) { return cplat_internal_error_report_success(detail_out); });
        // [状態] - startup() から、成功を報告した結果を返すように既定動作を設定する。
        ON_CALL(mock_winsock_, WSAGetLastError).WillByDefault(Return(0));
        // [状態] - WSAGetLastError() から 0 を返すように既定動作を設定する。
    }
    // [サブ手順終了]

    // [サブ手順 名前=endpointTest.TearDown]
    void TearDown() override
    {
        s_mock_socket_internal = nullptr;
    }
    // [サブ手順終了]
#endif /* PLATFORM_WINDOWS */
};

// IPv4 の解析が NULL 引数を拒否することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, parse_rejects_null_arguments)
{
    // Arrange
    uint32_t address = 0U;

    // Pre-Assert

    // Act
    int actual_ret_null_text =
        cplat_ipv4_parse(nullptr, &address); // [手順] - text に nullptr を指定して cplat_ipv4_parse() を呼び出す。
    int actual_ret_null_output = cplat_ipv4_parse(
        "192.0.2.1", nullptr); // [手順] - address_out に nullptr を指定して cplat_ipv4_parse() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_text); // [確認_異常系] - text が nullptr の cplat_ipv4_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_output); // [確認_異常系] - address_out が nullptr の cplat_ipv4_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 不正な IPv4 文字列が拒否されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, parse_rejects_malformed_text)
{
    // Arrange
    uint32_t address = 0xA5A5A5A5U;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_arpa_inet_, inet_pton(_, _, _, _, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - inet_pton() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_pton() から形式不正を示す 0 を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, inet_pton(_, _, _, _, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - inet_pton() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_pton() から形式不正を示す 0 を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_parse(
        "not-an-ip", &address); // [手順] - 不正な IPv4 文字列 "not-an-ip" を指定して cplat_ipv4_parse() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - 不正な文字列を指定した cplat_ipv4_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        0xA5A5A5A5U,
        address); // [確認_異常系] - address が 0xA5A5A5A5U であること。(解析に失敗して address_out が変更されないことの確認)
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 正しい IPv4 文字列がネットワーク バイト オーダーの値へ変換されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, parse_converts_valid_text)
{
    // Arrange
    uint32_t address = 0U;
    const uint32_t expected = cplat_ipv4_addr_loopback();

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_arpa_inet_, inet_pton(_, _, _, _, _, _))
        .WillOnce(
            [expected](const char *, const int, const char *, int, const char *, void *dst)
            {
                static_cast<struct in_addr *>(dst)->s_addr = expected;
                return 1;
            });
    // [Pre-Assert確認_正常系] - inet_pton() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_pton() から、ループバック アドレスを格納して成功を示す 1 を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, inet_pton(_, _, _, _, _, _))
        .WillOnce(
            [expected](const char *, const int, const char *, INT, PCSTR, PVOID dst)
            {
                static_cast<IN_ADDR *>(dst)->S_un.S_addr = expected;
                return 1;
            });
    // [Pre-Assert確認_正常系] - inet_pton() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_pton() から、ループバック アドレスを格納して成功を示す 1 を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_parse(
        "127.0.0.1", &address); // [手順] - ループバック アドレス "127.0.0.1" を指定して cplat_ipv4_parse() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - 正しい IPv4 文字列を指定した cplat_ipv4_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        expected,
        address); // [確認_正常系] - address が expected と一致すること。(cplat_ipv4_parse() がネットワーク バイト オーダーのアドレスを格納することの確認)
}
// [サブ手順参照 名前=endpointTest.TearDown]

#if defined(PLATFORM_WINDOWS)
// Winsock が利用できない場合、IPv4 解析が初期化失敗の結果コードを返すことの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, parse_returns_unknown_when_winsock_is_not_ready)
{
    // Arrange
    uint32_t address = 0U;

    // Pre-Assert
    EXPECT_CALL(mock_socket_internal_, startup(_))
        .WillOnce([](cplat_error *detail_out)
                  { return cplat_internal_error_report_winsock_error(detail_out, WSASYSNOTREADY); });
    // [Pre-Assert確認_異常系] - startup() が 1 回呼び出されること。
    // [Pre-Assert手順] - startup() から、WSASYSNOTREADY を Winsock エラーとして報告した結果を返す。

    // Act
    int actual_ret =
        cplat_ipv4_parse("127.0.0.1", &address); // [手順] - 初期化が失敗する状態で cplat_ipv4_parse() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - 初期化に失敗した cplat_ipv4_parse() の戻り値が CPLAT_ERR_UNKNOWN であること。
}
// [サブ手順参照 名前=endpointTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// 名前解決が NULL 引数を拒否することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_rejects_null_arguments)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

    // Pre-Assert

    // Act
    int actual_ret_null_text = cplat_ipv4_resolve(
        nullptr, &address, &detail); // [手順] - text に nullptr を指定して cplat_ipv4_resolve() を呼び出す。
    int actual_ret_null_output = cplat_ipv4_resolve(
        "localhost", nullptr, &detail); // [手順] - address_out に nullptr を指定して cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_text); // [確認_異常系] - text が nullptr の cplat_ipv4_resolve() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_output); // [確認_異常系] - address_out が nullptr の cplat_ipv4_resolve() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    // 詳細エラーに errno ドメインと EINVAL が記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_INVALID_ARGUMENT, static_cast<unsigned long>(EINVAL));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 名前解決の失敗時に GAI エラーが返されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_reports_lookup_failure)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
               struct addrinfo **result)
            {
                *result = nullptr;
                return EAI_AGAIN;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果に nullptr を格納して EAI_AGAIN を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, PCSTR, PCSTR, const ADDRINFOA *, PADDRINFOA *result)
            {
                *result = nullptr;
                return EAI_AGAIN;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果に nullptr を格納して EAI_AGAIN を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_resolve(
        "example.invalid", &address,
        &detail); // [手順] - 名前解決が失敗する状態で "example.invalid" を指定して cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        actual_ret); // [確認_異常系] - 名前解決に失敗した cplat_ipv4_resolve() の戻り値が CPLAT_ERR_BUSY であること。
    // 詳細エラーに getaddrinfo ドメインとエラー コードが記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_GAI, CPLAT_ERR_BUSY,
#if defined(PLATFORM_LINUX)
                  static_cast<unsigned long>(EAI_AGAIN));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
#else
                  static_cast<unsigned long>(EAI_AGAIN));
#endif /* PLATFORM_ */
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 名前解決のメモリ不足時に CPLAT_ERR_OUT_OF_MEMORY が返されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_reports_out_of_memory)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
               struct addrinfo **result)
            {
                *result = nullptr;
                return EAI_MEMORY;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果に nullptr を格納して EAI_MEMORY を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, PCSTR, PCSTR, const ADDRINFOA *, PADDRINFOA *result)
            {
                *result = nullptr;
                return EAI_MEMORY;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果に nullptr を格納して EAI_MEMORY を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_resolve(
        "example.invalid", &address,
        &detail); // [手順] - 名前解決でメモリ不足が起きる状態で "example.invalid" を指定して cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - メモリ不足で失敗した cplat_ipv4_resolve() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    // 詳細エラーに getaddrinfo ドメインとエラー コードが記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_GAI, CPLAT_ERR_OUT_OF_MEMORY, static_cast<unsigned long>(EAI_MEMORY));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 名前解決の失敗時に返された解決結果が解放されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_releases_result_when_lookup_fails)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

#if defined(PLATFORM_LINUX)
    struct addrinfo resolved = {};
#elif defined(PLATFORM_WINDOWS)
    ADDRINFOA resolved = {};
#endif /* PLATFORM_ */

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
                        struct addrinfo **result)
            {
                *result = &resolved;
                return EAI_FAIL;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果を格納して EAI_FAIL を返す。
    EXPECT_CALL(mock_netdb_, freeaddrinfo(_, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, struct addrinfo *actual)
            {
                EXPECT_EQ(
                    &resolved,
                    actual); // [Pre-Assert確認_正常系] - actual が &resolved と一致すること。(freeaddrinfo() に渡す解決結果が resolved のアドレスであることの確認)
            });
    // [Pre-Assert確認_異常系] - freeaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - freeaddrinfo() から、渡された解決結果を確かめて戻る。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, PCSTR, PCSTR, const ADDRINFOA *, PADDRINFOA *result)
            {
                *result = &resolved;
                return EAI_FAIL;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果を格納して EAI_FAIL を返す。
    EXPECT_CALL(mock_winsock_, freeaddrinfo(_, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, PADDRINFOA actual)
            {
                EXPECT_EQ(
                    &resolved,
                    actual); // [Pre-Assert確認_正常系] - actual が &resolved と一致すること。(freeaddrinfo() に渡す解決結果が resolved のアドレスであることの確認)
            });
    // [Pre-Assert確認_異常系] - freeaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - freeaddrinfo() から、渡された解決結果を確かめて戻る。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_resolve(
        "example.invalid", &address,
        &detail); // [手順] - 解決結果が残る失敗の状態で "example.invalid" を指定して cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - 解決結果を残した cplat_ipv4_resolve() の戻り値が CPLAT_ERR_UNKNOWN であること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 名前解決結果が NULL の場合に失敗として扱われることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_rejects_empty_result)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
               struct addrinfo **result)
            {
                *result = nullptr;
                return 0;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果に nullptr を格納して成功を示す 0 を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, PCSTR, PCSTR, const ADDRINFOA *, PADDRINFOA *result)
            {
                *result = nullptr;
                return 0;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、解決結果に nullptr を格納して成功を示す 0 を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_resolve(
        "localhost", &address, &detail); // [手順] - 解決結果が nullptr の状態で cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        actual_ret); // [確認_異常系] - 結果が nullptr の cplat_ipv4_resolve() の戻り値が CPLAT_ERR_NOT_FOUND であること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 名前解決結果の先頭 IPv4 アドレスが返されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_returns_first_ipv4_address)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};
    const uint32_t expected = cplat_ipv4_addr_loopback();

#if defined(PLATFORM_LINUX)
    struct sockaddr_in native = {};
    struct addrinfo resolved = {};
    native.sin_addr.s_addr = expected;
    resolved.ai_addr = reinterpret_cast<struct sockaddr *>(&native);
#elif defined(PLATFORM_WINDOWS)
    SOCKADDR_IN native = {};
    ADDRINFOA resolved = {};
    native.sin_addr.S_un.S_addr = expected;
    resolved.ai_addr = reinterpret_cast<sockaddr *>(&native);
#endif /* PLATFORM_ */

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
                        struct addrinfo **result)
            {
                *result = &resolved;
                return 0;
            });
    // [Pre-Assert確認_正常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、有効な IPv4 の解決結果を格納して成功を示す 0 を返す。
    EXPECT_CALL(mock_netdb_, freeaddrinfo(_, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, struct addrinfo *actual)
            {
                EXPECT_EQ(
                    &resolved,
                    actual); // [Pre-Assert確認_正常系] - actual が &resolved と一致すること。(freeaddrinfo() に渡す解決結果が resolved のアドレスであることの確認)
            });
    // [Pre-Assert確認_正常系] - freeaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - freeaddrinfo() から、渡された解決結果を確かめて戻る。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, PCSTR, PCSTR, const ADDRINFOA *, PADDRINFOA *result)
            {
                *result = &resolved;
                return 0;
            });
    // [Pre-Assert確認_正常系] - getaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、有効な IPv4 の解決結果を格納して成功を示す 0 を返す。
    EXPECT_CALL(mock_winsock_, freeaddrinfo(_, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, PADDRINFOA actual)
            {
                EXPECT_EQ(
                    &resolved,
                    actual); // [Pre-Assert確認_正常系] - actual が &resolved と一致すること。(freeaddrinfo() に渡す解決結果が resolved のアドレスであることの確認)
            });
    // [Pre-Assert確認_正常系] - freeaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - freeaddrinfo() から、渡された解決結果を確かめて戻る。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_resolve(
        "localhost", &address,
        &detail); // [手順] - 有効な IPv4 の解決結果が得られる状態で cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - 有効な結果を指定した cplat_ipv4_resolve() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        expected,
        address); // [確認_正常系] - address が expected と一致すること。(cplat_ipv4_resolve() が先頭の IPv4 アドレスを格納することの確認)
    // 詳細エラーが記録されないこと。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0UL);
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

#if defined(PLATFORM_LINUX)
// 名前解決がシグナル中断後に再試行することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_retries_after_interrupt)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};
    const uint32_t expected = cplat_ipv4_addr_loopback();
    struct sockaddr_in native = {};
    struct addrinfo resolved = {};
    native.sin_addr.s_addr = expected;
    resolved.ai_addr = reinterpret_cast<struct sockaddr *>(&native);

    // Pre-Assert
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
               struct addrinfo **result)
            {
                *result = nullptr;
                errno = EINTR;
                return EAI_SYSTEM;
            })
        .WillOnce(
            [&resolved](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
                        struct addrinfo **result)
            {
                *result = &resolved;
                return 0;
            });
    // [Pre-Assert確認_正常系] - getaddrinfo() が 2 回呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から 1 回目は、errno に EINTR を設定して EAI_SYSTEM を返し、2 回目は有効な IPv4 の解決結果を格納して成功を示す 0 を返す。
    EXPECT_CALL(mock_netdb_, freeaddrinfo(_, _, _, _))
        .WillOnce(
            [&resolved](const char *, const int, const char *, struct addrinfo *actual)
            {
                EXPECT_EQ(
                    &resolved,
                    actual); // [Pre-Assert確認_正常系] - actual が &resolved と一致すること。(freeaddrinfo() に渡す解決結果が resolved のアドレスであることの確認)
            });
    // [Pre-Assert確認_正常系] - freeaddrinfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - freeaddrinfo() から、渡された解決結果を確かめて戻る。

    // Act
    int actual_ret = cplat_ipv4_resolve(
        "localhost", &address,
        &detail); // [手順] - 中断ののち成功する状態で "localhost" を指定して cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - 中断後に成功した cplat_ipv4_resolve() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        expected,
        address); // [確認_正常系] - address が expected と一致すること。(再試行で解決した IPv4 アドレスであることの確認)
    // 詳細エラーが記録されないこと。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0UL);
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// 名前解決の EAI_SYSTEM が中断以外の errno では再試行されないことの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_reports_system_error_without_retry)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

    // Pre-Assert
    EXPECT_CALL(mock_netdb_, getaddrinfo(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, const char *, const char *, const struct addrinfo *,
               struct addrinfo **result)
            {
                *result = nullptr;
                errno = ENOMEM;
                return EAI_SYSTEM;
            });
    // [Pre-Assert確認_異常系] - getaddrinfo() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - getaddrinfo() から、errno に ENOMEM を設定して EAI_SYSTEM を返す。

    // Act
    int actual_ret =
        cplat_ipv4_resolve("localhost", &address,
                           &detail); // [手順] - 中断以外の EAI_SYSTEM が返る状態で cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - EAI_SYSTEM を返した cplat_ipv4_resolve() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    // 詳細エラーに getaddrinfo ドメインと EAI_SYSTEM が記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_GAI, CPLAT_ERR_OUT_OF_MEMORY, static_cast<unsigned long>(EAI_SYSTEM));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]
#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// Winsock の初期化に失敗した場合、名前解決が失敗することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, resolve_propagates_startup_failure)
{
    // Arrange
    uint32_t address = 0U;
    cplat_error detail = {};

    // Pre-Assert
    EXPECT_CALL(mock_socket_internal_, startup(_))
        .WillOnce([](cplat_error *detail_out)
                  { return cplat_internal_error_report_winsock_error(detail_out, WSASYSNOTREADY); });
    // [Pre-Assert確認_異常系] - startup() が 1 回呼び出されること。
    // [Pre-Assert手順] - startup() から、WSASYSNOTREADY を Winsock エラーとして報告した結果を返す。

    // Act
    int actual_ret = cplat_ipv4_resolve("localhost", &address,
                                        &detail); // [手順] - 初期化が失敗する状態で cplat_ipv4_resolve() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - 初期化に失敗した cplat_ipv4_resolve() の戻り値が CPLAT_ERR_UNKNOWN であること。
    // 詳細エラーに Winsock ドメインと OS のエラー値が記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(WSASYSNOTREADY));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// IPv4 文字列出力が NULL 引数を拒否することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, to_string_rejects_null_or_zero_sized_buffer)
{
    // Arrange
    char buffer[CPLAT_IPV4_ADDR_STRLEN] = {};
    cplat_error detail = {};

    // Pre-Assert

    // Act
    int actual_ret_null_buffer =
        cplat_ipv4_to_string(cplat_ipv4_addr_loopback(), nullptr, sizeof(buffer),
                             &detail); // [手順] - buffer に nullptr を指定して cplat_ipv4_to_string() を呼び出す。
    int actual_ret_zero_size =
        cplat_ipv4_to_string(cplat_ipv4_addr_loopback(), buffer, 0U,
                             &detail); // [手順] - buffer_size に 0 を指定して cplat_ipv4_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_buffer); // [確認_異常系] - buffer が nullptr の cplat_ipv4_to_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_zero_size); // [確認_異常系] - buffer_size が 0 の cplat_ipv4_to_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// IPv4 文字列出力が小さいバッファーを拒否することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, to_string_rejects_small_buffer)
{
    // Arrange
    char buffer[CPLAT_IPV4_ADDR_STRLEN] = {};
    cplat_error detail = {};

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_ipv4_to_string(cplat_ipv4_addr_loopback(), buffer, CPLAT_IPV4_ADDR_STRLEN - 1U,
                             &detail); // [手順] - 必要長未満のバッファーを指定して cplat_ipv4_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        actual_ret); // [確認_異常系] - 小さいバッファーを指定した cplat_ipv4_to_string() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    // 詳細エラーに errno ドメインと ERANGE が記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_BUFFER_TOO_SMALL, static_cast<unsigned long>(ERANGE));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// OS の IPv4 文字列化に失敗した場合にエラーが返されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, to_string_reports_conversion_failure)
{
    // Arrange
    char buffer[CPLAT_IPV4_ADDR_STRLEN] = {};
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_arpa_inet_, inet_ntop(_, _, _, _, _, _, _))
        .WillOnce(DoAll(Assign(&errno, EINVAL), Return(static_cast<const char *>(nullptr))));
    // [Pre-Assert確認_異常系] - inet_ntop() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_ntop() から変換失敗を示す nullptr を返す。
    // [Pre-Assert手順] - inet_ntop() から、errno に EINVAL を設定して変換失敗を示す nullptr を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, inet_ntop(_, _, _, _, _, _, _)).WillOnce(Return(static_cast<PCSTR>(nullptr)));
    // [Pre-Assert確認_異常系] - inet_ntop() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_ntop() から変換失敗を示す nullptr を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEINVAL));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEINVAL を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_ipv4_to_string(cplat_ipv4_addr_loopback(), buffer, sizeof(buffer),
                                          &detail); // [手順] - 変換が失敗する状態で cplat_ipv4_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - 文字列化に失敗した cplat_ipv4_to_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

// IPv4 アドレスがドット区切り文字列へ変換されることの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, to_string_converts_address)
{
    // Arrange
    char buffer[CPLAT_IPV4_ADDR_STRLEN] = {};
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_arpa_inet_, inet_ntop(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, const void *, char *dst, socklen_t)
            {
                std::memcpy(dst, "127.0.0.1", sizeof("127.0.0.1"));
                return static_cast<const char *>(dst);
            });
    // [Pre-Assert確認_正常系] - inet_ntop() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_ntop() から、ループバック アドレスの文字列を格納してその文字列を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, inet_ntop(_, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, INT, const void *, PSTR dst, size_t)
            {
                std::memcpy(dst, "127.0.0.1", sizeof("127.0.0.1"));
                return static_cast<PCSTR>(dst);
            });
    // [Pre-Assert確認_正常系] - inet_ntop() が 1 回呼び出されること。
    // [Pre-Assert手順] - inet_ntop() から、ループバック アドレスの文字列を格納してその文字列を返す。
#endif /* PLATFORM_ */

    // Act
    int actual_ret =
        cplat_ipv4_to_string(cplat_ipv4_addr_loopback(), buffer, sizeof(buffer),
                             &detail); // [手順] - IPv4 アドレスを指定して cplat_ipv4_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - 正常に文字列化した cplat_ipv4_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        "127.0.0.1",
        buffer); // [確認_正常系] - buffer が "127.0.0.1" であること。(cplat_ipv4_to_string() がドット区切りの IPv4 文字列を格納することの確認)
    // 詳細エラーが記録されないこと。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0UL);
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]

#if defined(PLATFORM_WINDOWS)
// Winsock の初期化に失敗した場合、IPv4 文字列化が失敗することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, to_string_propagates_startup_failure)
{
    // Arrange
    char buffer[CPLAT_IPV4_ADDR_STRLEN] = {};
    cplat_error detail = {};

    // Pre-Assert
    EXPECT_CALL(mock_socket_internal_, startup(_))
        .WillOnce([](cplat_error *detail_out)
                  { return cplat_internal_error_report_winsock_error(detail_out, WSASYSNOTREADY); });
    // [Pre-Assert確認_異常系] - startup() が 1 回呼び出されること。
    // [Pre-Assert手順] - startup() から、WSASYSNOTREADY を Winsock エラーとして報告した結果を返す。

    // Act
    int actual_ret =
        cplat_ipv4_to_string(cplat_ipv4_addr_loopback(), buffer, sizeof(buffer),
                             &detail); // [手順] - 初期化が失敗する状態で cplat_ipv4_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - 初期化に失敗した cplat_ipv4_to_string() の戻り値が CPLAT_ERR_UNKNOWN であること。
    // 詳細エラーに Winsock ドメインと OS のエラー値が記録されること。
    // [サブ手順参照 名前=endpointTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(WSASYSNOTREADY));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]
#endif /* PLATFORM_WINDOWS */

#if defined(PLATFORM_WINDOWS)
// 解析開始前のソケット初期化失敗を引数不正と区別することの確認
// [サブ手順参照 名前=endpointTest.SetUp]
TEST_F(endpointTest, parse_propagates_startup_failure_without_updating_address)
{
    // Arrange
    uint32_t address = 42; // [状態] - 未更新を確認する値を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_socket_internal_, startup(_)).WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY));
    // [Pre-Assert確認_異常系] - ソケット初期化を 1 回試すこと。
    // [Pre-Assert手順] - 初期化のメモリ不足を返す。

    // Act
    int actual = cplat_ipv4_parse("127.0.0.1", &address); // [手順] - 形式が正しい IPv4 を解析する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual); // [確認_異常系] - 初期化の結果を保持すること。
    EXPECT_EQ(42U, address);                    // [確認_異常系] - 出力を保持すること。
}
// [サブ手順参照 名前=endpointTest.TearDown]
#endif

// ループバック関数がネットワーク順の 127.0.0.1 を返すことの確認
TEST(endpointResidualTest, loopback_has_network_byte_order)
{
    // Arrange

    // Pre-Assert

    // Act
    uint32_t address = cplat_ipv4_addr_loopback(); // [手順] - ループバック値を取得する。
    uint32_t host_address = cplat_ntoh32(address); // [手順] - 確認用にホスト順へ変換する。

    // Assert
    EXPECT_EQ(UINT32_C(0x7f000001), host_address); // [確認_正常系] - 127.0.0.1 の整数値と一致すること。
}
