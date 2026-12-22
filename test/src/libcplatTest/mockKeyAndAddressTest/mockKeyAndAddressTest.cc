#include <testfw.h>
#include <mock_cplat.h>

using namespace testing;

TEST(mockKeyAndAddressTest, delegates_to_library)
{
    // Arrange
    NiceMock<Mock_cplat> mock;
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - cplat_hkdf_sha256() を呼び出す。
    int derive = cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 0, nullptr, 0);
    // [手順] - 件数の格納先を省いて cplat_net_local_ipv4_addresses() を呼び出す。
    int list = cplat_net_local_ipv4_addresses(nullptr, 0, nullptr);
    // [手順] - MTU の格納先を省いて cplat_net_local_ipv4_mtu() を呼び出す。
    int mtu = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, derive);                 // [確認_正常系] - 実関数で鍵を導出できること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, list); // [確認_異常系] - 実関数が引数の誤りを検出すること。
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, mtu);
}

TEST(mockKeyAndAddressTest, overrides_functions)
{
    // Arrange
    Mock_cplat mock;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_hkdf_sha256() が 1 回呼ばれること。
    // [Pre-Assert手順] - cplat_hkdf_sha256() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock, cplat_hkdf_sha256(nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));
    // [Pre-Assert確認_正常系] - cplat_net_local_ipv4_addresses() が 1 回呼ばれること。
    // [Pre-Assert手順] - cplat_net_local_ipv4_addresses() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock, cplat_net_local_ipv4_addresses(nullptr, 0, nullptr)).WillOnce(Return(CPLAT_ERR_UNKNOWN));
    // [Pre-Assert確認_正常系] - cplat_net_local_ipv4_mtu() が CPLAT_IPV4_ADDR_ANY、nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_net_local_ipv4_mtu() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock, cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, nullptr)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    // [手順] - cplat_hkdf_sha256() を呼び出す。
    int derive = cplat_hkdf_sha256(nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0);
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int list = cplat_net_local_ipv4_addresses(nullptr, 0, nullptr);
    // [手順] - cplat_net_local_ipv4_mtu() を呼び出す。
    int mtu = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, derive); // [確認_正常系] - 鍵導出に設定した値が返ること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, list);   // [確認_正常系] - 列挙に設定した値が返ること。
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, mtu);
}
