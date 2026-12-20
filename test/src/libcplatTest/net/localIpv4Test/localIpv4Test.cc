#include <testfw.h>
#include <cplat/net/endpoint.h>
#ifdef _WIN32
    #include <cplat/base/windows_sdk.h>
    #include <mock_iphlpapi.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <arpa/inet.h>
    #include <cerrno>
    #include <net/if.h>
    #include <mock_ifaddrs.h>
#endif

using namespace testing;

namespace
{
struct InterfaceList
{
#ifdef _WIN32
    Mock_iphlpapi mock;
#else
    Mock_ifaddrs mock;
#endif
    // [サブ手順 名前=InterfaceList]
    // [状態] - ループバック、通常の IPv4、IPv6、アドレスなし、停止中の IPv4 を順に用意する。
    sockaddr_in6 ipv6{};
    sockaddr_in loopback{};
    sockaddr_in second{};
    uint32_t padding = 0; // 後続の一覧を 8 バイト境界に揃える。
#ifdef _WIN32
    IP_ADAPTER_ADDRESSES down{};
    IP_ADAPTER_UNICAST_ADDRESS items[5]{};
#else
    ifaddrs items[5]{};
#endif

    InterfaceList()
    {
        loopback.sin_family = AF_INET;
        loopback.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        second.sin_family = AF_INET;
        second.sin_addr.s_addr = htonl(0xc0000201U);
        ipv6.sin6_family = AF_INET6;
        sockaddr *addresses[] = {reinterpret_cast<sockaddr *>(&loopback), reinterpret_cast<sockaddr *>(&second),
                                 reinterpret_cast<sockaddr *>(&ipv6), nullptr, reinterpret_cast<sockaddr *>(&second)};
        for (size_t i = 0; i < 5; ++i)
        {
#ifdef _WIN32
            items[i].Address.lpSockaddr = addresses[i];
            items[i].Next = i < 3 ? &items[i + 1] : nullptr;
#else
            items[i].ifa_addr = addresses[i];
            items[i].ifa_flags = i == 4 ? 0U : static_cast<unsigned>(IFF_UP);
            items[i].ifa_next = i < 4 ? &items[i + 1] : nullptr;
#endif
        }
#ifdef _WIN32
        down.OperStatus = IfOperStatusDown;
        down.FirstUnicastAddress = &items[4];
#endif
    }
    // [サブ手順終了]

    // [サブ手順 名前=InterfaceList.expectEnumeration]
    void expectEnumeration()
    {
#ifdef _WIN32
        // [Pre-Assert確認_正常系] - GetAdaptersAddresses() に AF_INET が渡ること。
        // [Pre-Assert手順] - GetAdaptersAddresses() からアダプターの一覧を返す。
        EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
            .WillOnce(WithArg<6>(Invoke(
                [this](PIP_ADAPTER_ADDRESSES head) -> ULONG
                {
                    *head = {};
                    head->OperStatus = IfOperStatusUp;
                    head->FirstUnicastAddress = items;
                    head->Next = &down;
                    return NO_ERROR;
                })));
#else
        // [Pre-Assert確認_正常系] - getifaddrs() が 1 回呼ばれること。
        // [Pre-Assert手順] - getifaddrs() から指定した一覧を返す。
        EXPECT_CALL(mock, getifaddrs(_, _, _, _)).WillOnce(DoAll(SetArgPointee<3>(&items[0]), Return(0)));
        // [Pre-Assert確認_正常系] - freeifaddrs() に一覧の先頭が渡ること。
        // [Pre-Assert手順] - freeifaddrs() からテスト用の一覧を解放せずに戻る。
        EXPECT_CALL(mock, freeifaddrs(_, _, _, &items[0])).WillOnce(Return());
#endif
    }
    // [サブ手順終了]
};
} // namespace

// 空の一覧の確認
TEST(localIpv4Test, empty)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};

#ifdef _WIN32
    Mock_iphlpapi mock;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetAdaptersAddresses() に AF_INET が渡ること。
    // [Pre-Assert手順] - GetAdaptersAddresses() から ERROR_NO_DATA を返す。
    EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
        .WillOnce(Return(ERROR_NO_DATA));
#else
    Mock_ifaddrs mock;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - getifaddrs() が 1 回呼ばれること。
    // [Pre-Assert手順] - getifaddrs() から指定した一覧を返す。
    EXPECT_CALL(mock, getifaddrs(_, _, _, _)).WillOnce(DoAll(SetArgPointee<3>(nullptr), Return(0)));
    // [Pre-Assert確認_正常系] - freeifaddrs() が呼ばれないこと。
    EXPECT_CALL(mock, freeifaddrs(_, _, _, _)).Times(0);
#endif

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 2, &count);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 空の一覧に対応する結果が返ること。
    EXPECT_EQ(0U, count);        // [確認_正常系] - 全件数が 0 であること。
    EXPECT_EQ(0U, output[0]);    // [確認_正常系] - 1 番目の要素が変更されないこと。
    EXPECT_EQ(0U, output[1]);    // [確認_正常系] - 2 番目の要素が変更されないこと。
}

// ループバックだけの一覧の確認
// [サブ手順参照 名前=InterfaceList]
TEST(localIpv4Test, loopback_only)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};
    InterfaceList list;
#ifdef _WIN32
    list.items[0].Next = nullptr;
#else
    list.items[0].ifa_next = nullptr;
#endif

    // Pre-Assert
    list.expectEnumeration(); // [サブ手順参照 名前=InterfaceList.expectEnumeration]

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 2, &count);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - ループバックだけの一覧に対応する結果が返ること。
    EXPECT_EQ(1U, count);        // [確認_正常系] - 全件数が 1 であること。
    EXPECT_EQ(list.loopback.sin_addr.s_addr,
              output[0]);     // [確認_正常系] - 1 番目の要素がネットワーク バイト オーダーのアドレスと一致すること。
    EXPECT_EQ(0U, output[1]); // [確認_正常系] - 2 番目の要素が変更されないこと。
}

// 稼働状態とアドレス種別が異なる一覧の確認
// [サブ手順参照 名前=InterfaceList]
TEST(localIpv4Test, filters_interfaces)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};
    InterfaceList list;
    // Pre-Assert
    list.expectEnumeration(); // [サブ手順参照 名前=InterfaceList.expectEnumeration]

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 2, &count);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 稼働状態とアドレス種別が異なる一覧に対応する結果が返ること。
    EXPECT_EQ(2U, count);        // [確認_正常系] - 全件数が 2 であること。
    EXPECT_EQ(list.loopback.sin_addr.s_addr,
              output[0]); // [確認_正常系] - 1 番目の要素がネットワーク バイト オーダーのアドレスと一致すること。
    EXPECT_EQ(list.second.sin_addr.s_addr,
              output[1]); // [確認_正常系] - 2 番目の要素がネットワーク バイト オーダーのアドレスと一致すること。
}

// 容量が 1 の配列の確認
// [サブ手順参照 名前=InterfaceList]
TEST(localIpv4Test, partial)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};
    InterfaceList list;
    // Pre-Assert
    list.expectEnumeration(); // [サブ手順参照 名前=InterfaceList.expectEnumeration]

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 1, &count);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result); // [確認_異常系] - 容量が 1 の配列に対応する結果が返ること。
    EXPECT_EQ(2U, count);                          // [確認_正常系] - 全件数が 2 であること。
    EXPECT_EQ(list.loopback.sin_addr.s_addr,
              output[0]);     // [確認_正常系] - 1 番目の要素がネットワーク バイト オーダーのアドレスと一致すること。
    EXPECT_EQ(0U, output[1]); // [確認_正常系] - 2 番目の要素が変更されないこと。
}

// 容量が 0 の配列の確認
// [サブ手順参照 名前=InterfaceList]
TEST(localIpv4Test, zero_capacity)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};
    InterfaceList list;
    // Pre-Assert
    list.expectEnumeration(); // [サブ手順参照 名前=InterfaceList.expectEnumeration]

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 0, &count);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result); // [確認_異常系] - 容量が 0 の配列に対応する結果が返ること。
    EXPECT_EQ(2U, count);                          // [確認_正常系] - 全件数が 2 であること。
    EXPECT_EQ(0U, output[0]);                      // [確認_正常系] - 1 番目の要素が変更されないこと。
    EXPECT_EQ(0U, output[1]);                      // [確認_正常系] - 2 番目の要素が変更されないこと。
}

// 件数だけの問い合わせの確認
// [サブ手順参照 名前=InterfaceList]
TEST(localIpv4Test, count_only)
{
    // Arrange
    size_t count = SIZE_MAX;

    InterfaceList list;
    // Pre-Assert
    list.expectEnumeration(); // [サブ手順参照 名前=InterfaceList.expectEnumeration]

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(nullptr, 0, &count);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 件数だけの問い合わせに対応する結果が返ること。
    EXPECT_EQ(2U, count);        // [確認_正常系] - 全件数が 2 であること。
}

// OS の取得失敗の確認
TEST(localIpv4Test, os_failure)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};

#ifdef _WIN32
    Mock_iphlpapi mock;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetAdaptersAddresses() に AF_INET が渡ること。
    // [Pre-Assert手順] - GetAdaptersAddresses() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
        .WillOnce(Return(ERROR_ACCESS_DENIED));
#else
    Mock_ifaddrs mock;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - getifaddrs() が 1 回呼ばれること。
    // [Pre-Assert手順] - getifaddrs() から権限不足を返す。
    EXPECT_CALL(mock, getifaddrs(_, _, _, _)).WillOnce(SetErrnoAndReturn(EACCES, -1));
    // [Pre-Assert確認_正常系] - freeifaddrs() が呼ばれないこと。
    EXPECT_CALL(mock, freeifaddrs(_, _, _, _)).Times(0);
#endif

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 2, &count);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result); // [確認_異常系] - OS の取得失敗に対応する結果が返ること。
}

#ifdef _WIN32
// OS の作業領域不足の確認
TEST(localIpv4Test, adapter_overflow)
{
    // Arrange
    size_t count = SIZE_MAX;
    uint32_t output[2] = {0, 0};

    #ifdef _WIN32
    Mock_iphlpapi mock;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetAdaptersAddresses() に AF_INET が渡ること。
    // [Pre-Assert手順] - GetAdaptersAddresses() から ERROR_BUFFER_OVERFLOW を返す。
    EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
        .WillOnce(Return(ERROR_BUFFER_OVERFLOW));
    #endif

    // Act
    // [手順] - cplat_net_local_ipv4_addresses() を呼び出す。
    int result = cplat_net_local_ipv4_addresses(output, 2, &count);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, result); // [確認_異常系] - OS の作業領域不足に対応する結果が返ること。
}
#endif

TEST(localIpv4Test, invalid_arguments)
{
    // Arrange
    size_t count = 0;

    // Pre-Assert

    // Act
    // [手順] - 出力配列を省いて容量を指定し、cplat_net_local_ipv4_addresses() を呼び出す。
    int no_array = cplat_net_local_ipv4_addresses(nullptr, 1, &count);
    // [手順] - 件数の格納先を省いて cplat_net_local_ipv4_addresses() を呼び出す。
    int no_count = cplat_net_local_ipv4_addresses(nullptr, 0, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, no_array); // [確認_異常系] - 配列と容量の矛盾を検出すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, no_count); // [確認_異常系] - 件数の格納先の欠落を検出すること。
}
