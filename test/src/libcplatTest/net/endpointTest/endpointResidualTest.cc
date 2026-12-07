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
