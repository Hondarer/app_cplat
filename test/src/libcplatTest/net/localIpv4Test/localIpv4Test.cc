#include <testfw.h>
#include <cplat/net/endpoint.h>
#include <iterator>
#include <list>
#include <utility>
#include <vector>
#ifdef _WIN32
    #include <cplat/base/windows_sdk.h>
    #include <mock_iphlpapi.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <arpa/inet.h>
    #include <cerrno>
    #include <cstring>
    #include <net/if.h>
    #include <mock_ifaddrs.h>
    #include <mock_ioctl.h>
    #include <mock_unistd.h>
    #include <sys/mock_socket.h>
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

constexpr uint32_t kInitialMtu = 12345U; // 出力が変更されないことを確かめるための初期値
constexpr uint32_t kUp = 1U;
constexpr uint32_t kLoopback = 2U;
#ifdef _WIN32
constexpr uint32_t kLoopbackMtu = UINT32_MAX;
#else
constexpr uint32_t kLoopbackMtu = 65536U;
constexpr int kFakeFd = 1234;
#endif

// インターフェイス 1 つの定義。addresses はホスト バイト オーダー。空の場合は IPv6 アドレスだけを持つ。
struct InterfaceSpec
{
    const char *name;
    std::vector<uint32_t> addresses;
    uint32_t mtu;
    uint32_t flags;
};

struct MtuInterfaces
{
#ifdef _WIN32
    Mock_iphlpapi mock;
    std::list<IP_ADAPTER_UNICAST_ADDRESS> items;
    std::vector<IP_ADAPTER_ADDRESSES> adapters;
#else
    Mock_ifaddrs mock;
    Mock_sys_socket mock_socket;
    Mock_ioctl mock_ioctl;
    Mock_unistd mock_unistd;
    std::list<ifaddrs> items;
#endif
    std::vector<InterfaceSpec> specs;
    std::list<sockaddr_in> ipv4;
    sockaddr_in6 ipv6{};
    uint32_t padding = 0; // 構造体の大きさを 8 バイト境界に揃える。

    // [サブ手順 名前=MtuInterfaces]
    // [状態] - 指定した名前、アドレス、MTU、稼働状態を持つインターフェイスの一覧を用意する。
    explicit MtuInterfaces(std::vector<InterfaceSpec> interfaces) : specs(std::move(interfaces))
    {
        ipv6.sin6_family = AF_INET6;
#ifdef _WIN32
        adapters.resize(specs.size());
#endif
        for (size_t i = 0; i < specs.size(); ++i)
        {
            std::vector<sockaddr *> addresses;
            for (uint32_t address : specs[i].addresses)
            {
                ipv4.push_back({});
                ipv4.back().sin_family = AF_INET;
                ipv4.back().sin_addr.s_addr = htonl(address);
                addresses.push_back(reinterpret_cast<sockaddr *>(&ipv4.back()));
            }

            if (addresses.empty())
            {
                addresses.push_back(reinterpret_cast<sockaddr *>(&ipv6));
            }

#ifdef _WIN32
            adapters[i].OperStatus = (specs[i].flags & kUp) != 0U ? IfOperStatusUp : IfOperStatusDown;
            adapters[i].IfType =
                (specs[i].flags & kLoopback) != 0U ? IF_TYPE_SOFTWARE_LOOPBACK : IF_TYPE_ETHERNET_CSMACD;
            adapters[i].Luid.Value = i + 1;
            adapters[i].Mtu = specs[i].mtu;
            adapters[i].Next = i + 1 < specs.size() ? &adapters[i + 1] : nullptr;
            for (size_t j = addresses.size(); j > 0; --j)
            {
                items.push_back({});
                items.back().Address.lpSockaddr = addresses[j - 1];
                items.back().Next = adapters[i].FirstUnicastAddress;
                adapters[i].FirstUnicastAddress = &items.back();
            }
#else
            for (sockaddr *address : addresses)
            {
                ifaddrs item{};
                item.ifa_name = const_cast<char *>(specs[i].name);
                item.ifa_addr = address;
                item.ifa_flags = ((specs[i].flags & kUp) != 0U ? static_cast<unsigned>(IFF_UP) : 0U) |
                                 ((specs[i].flags & kLoopback) != 0U ? static_cast<unsigned>(IFF_LOOPBACK) : 0U);
                items.push_back(item);
                if (items.size() > 1)
                {
                    std::prev(items.end(), 2)->ifa_next = &items.back();
                }
            }
#endif
        }
    }
    // [サブ手順終了]

    // [サブ手順 名前=MtuInterfaces.expectList]
    void expectList()
    {
#ifdef _WIN32
        // [Pre-Assert確認_正常系] - GetAdaptersAddresses() が AF_INET を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - GetAdaptersAddresses() から用意した一覧を返す。
        EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
            .WillOnce(WithArg<6>(Invoke(
                [this](PIP_ADAPTER_ADDRESSES head) -> ULONG
                {
                    *head = adapters.front();
                    return NO_ERROR;
                })));
#else
        // [Pre-Assert確認_正常系] - getifaddrs() が 1 回呼び出されること。
        // [Pre-Assert手順] - getifaddrs() から用意した一覧を返す。
        EXPECT_CALL(mock, getifaddrs(_, _, _, _)).WillOnce(DoAll(SetArgPointee<3>(&items.front()), Return(0)));
        // [Pre-Assert確認_正常系] - freeifaddrs() が一覧の先頭を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - freeifaddrs() からテスト用の一覧を解放せずに戻る。
        EXPECT_CALL(mock, freeifaddrs(_, _, _, &items.front())).WillOnce(Return());
#endif
    }
    // [サブ手順終了]

#ifdef _WIN32
    DWORD answerMtu(PMIB_IPINTERFACE_ROW row) const
    {
        for (size_t i = 0; i < specs.size(); ++i)
        {
            if (row->InterfaceLuid.Value == adapters[i].Luid.Value)
            {
                row->NlMtu = specs[i].mtu;
                return NO_ERROR;
            }
        }

        return ERROR_NOT_FOUND;
    }
#else
    // [サブ手順 名前=MtuInterfaces.expectSocket]
    void expectSocket()
    {
        // [Pre-Assert確認_正常系] - socket() が AF_INET を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - socket() から kFakeFd を返す。
        EXPECT_CALL(mock_socket, socket(_, _, _, AF_INET, _, _)).WillOnce(Return(kFakeFd));
        // [Pre-Assert確認_正常系] - close() が kFakeFd を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, kFakeFd)).WillOnce(Return(0));
    }
    // [サブ手順終了]

    int answerMtu(void *arg) const
    {
        auto *request = static_cast<ifreq *>(arg);
        for (const InterfaceSpec &spec : specs)
        {
            if (std::strcmp(spec.name, request->ifr_name) == 0)
            {
                request->ifr_mtu = static_cast<int>(spec.mtu);
                return 0;
            }
        }

        errno = ENODEV;
        return -1;
    }
#endif

    // [サブ手順 名前=MtuInterfaces.expectQuery]
    void expectQuery()
    {
#ifdef _WIN32
        expectList(); // [サブ手順参照 名前=MtuInterfaces.expectList]
        // [Pre-Assert確認_正常系] - GetIpInterfaceEntry() が AF_INET を指定して任意の回数呼び出されること。
        // [Pre-Assert手順] - GetIpInterfaceEntry() から、LUID が一致するインターフェイスの MTU を返す。
        EXPECT_CALL(mock, GetIpInterfaceEntry(_, _, _, Pointee(Field(&MIB_IPINTERFACE_ROW::Family, AF_INET))))
            .WillRepeatedly(WithArg<3>(Invoke([this](PMIB_IPINTERFACE_ROW row) { return answerMtu(row); })));
#else
        expectList();   // [サブ手順参照 名前=MtuInterfaces.expectList]
        expectSocket(); // [サブ手順参照 名前=MtuInterfaces.expectSocket]
        // [Pre-Assert確認_正常系] - ioctl() が kFakeFd、SIOCGIFMTU を指定して任意の回数呼び出されること。
        // [Pre-Assert手順] - ioctl() から、名前が一致するインターフェイスの MTU を返す。
        EXPECT_CALL(mock_ioctl, ioctl(_, _, _, kFakeFd, SIOCGIFMTU, NotNull()))
            .WillRepeatedly(WithArg<5>(Invoke([this](void *arg) { return answerMtu(arg); })));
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

// 指定したアドレスを持つインターフェイスの MTU の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_specified_address)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback},
                              {"eth0", {0xc0000201U}, 1500U, kUp},
                              {"eth1", {0xc0000202U}, 9000U, kUp},
                              {"eth2", {0xc0000203U}, 576U, 0U},
                              {"tun0", {0xc0000204U}, 1400U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 192.0.2.2 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000202U), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 9000 であること。
    EXPECT_EQ(9000U, mtu);
}

// 2 番目のアドレスを指定した場合の MTU の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_secondary_address)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1500U, kUp}, {"eth1", {0xc0000202U, 0xc0000203U}, 9000U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - eth1 の 2 番目のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000203U), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 9000 であること。
    EXPECT_EQ(9000U, mtu);
}

// ループバックのアドレスを指定した場合の MTU の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_loopback_address)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback},
                              {"eth0", {0xc0000201U}, 1500U, kUp},
                              {"eth1", {0xc0000202U}, 9000U, kUp},
                              {"eth2", {0xc0000203U}, 576U, 0U},
                              {"tun0", {0xc0000204U}, 1400U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 127.0.0.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(INADDR_LOOPBACK), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が kLoopbackMtu であること。
    EXPECT_EQ(kLoopbackMtu, mtu);
}

// 任意のアドレスでの最小値の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_smallest)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback},
                              {"eth0", {0xc0000201U}, 1500U, kUp},
                              {"eth1", {0xc0000202U}, 9000U, kUp},
                              {"eth2", {0xc0000203U}, 576U, 0U},
                              {"tun0", {0xc0000204U}, 1400U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1400 であること。(停止中の 576 を含めないことの確認)
    EXPECT_EQ(1400U, mtu);
}

// 任意のアドレスでのループバックの除外の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_excludes_loopback)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, 1000U, kUp | kLoopback}, {"eth0", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。(ループバックの 1000 を含めないことの確認)
    EXPECT_EQ(1500U, mtu);
}

// 任意のアドレスでの IPv6 だけのインターフェイスの除外の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_excludes_ipv6_only)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {}, 1280U, kUp}, {"eth1", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。(IPv6 だけのインターフェイスの 1280 を含めないことの確認)
    EXPECT_EQ(1500U, mtu);
}

// ループバックだけの環境での任意のアドレスの確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_loopback_only)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// 同じアドレスを持つ複数のインターフェイスでの最小値の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_same_address)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 9000U, kUp},
                              {"eth1", {0xc0000201U}, 1450U, kUp},
                              {"eth2", {0xc0000201U}, 1500U, kUp},
                              {"eth3", {0xc0000202U}, 1400U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 192.0.2.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000201U), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1450 であること。(ほかのアドレスの 1400 を含めないことの確認)
    EXPECT_EQ(1450U, mtu);
}

// 自局にないアドレスを指定した場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_not_found)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback},
                              {"eth0", {0xc0000201U}, 1500U, kUp},
                              {"eth1", {0xc0000202U}, 9000U, kUp},
                              {"eth2", {0xc0000203U}, 576U, 0U},
                              {"tun0", {0xc0000204U}, 1400U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 自局にないアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000263U), &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// 停止中のインターフェイスのアドレスを指定した場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_interface_down)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback},
                              {"eth0", {0xc0000201U}, 1500U, kUp},
                              {"eth1", {0xc0000202U}, 9000U, kUp},
                              {"eth2", {0xc0000203U}, 576U, 0U},
                              {"tun0", {0xc0000204U}, 1400U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 停止中のインターフェイスのアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000203U), &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// 空の一覧での MTU の取得の確認
TEST(localIpv4Test, mtu_empty)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
#ifdef _WIN32
    Mock_iphlpapi mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetAdaptersAddresses() が AF_INET を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetAdaptersAddresses() から ERROR_NO_DATA を返す。
    EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
        .WillOnce(Return(ERROR_NO_DATA));
#else
    Mock_ifaddrs mock;
    Mock_sys_socket mock_socket;
    Mock_unistd mock_unistd;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - getifaddrs() が 1 回呼び出されること。
    // [Pre-Assert手順] - getifaddrs() から空の一覧を返す。
    EXPECT_CALL(mock, getifaddrs(_, _, _, _)).WillOnce(DoAll(SetArgPointee<3>(nullptr), Return(0)));
    // [Pre-Assert確認_異常系] - freeifaddrs() が呼び出されないこと。
    EXPECT_CALL(mock, freeifaddrs(_, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - socket() が AF_INET を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から kFakeFd を返す。
    EXPECT_CALL(mock_socket, socket(_, _, _, AF_INET, _, _)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_異常系] - close() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, kFakeFd)).WillOnce(Return(0));
#endif

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// MTU の取得での OS の取得失敗の確認
TEST(localIpv4Test, mtu_os_failure)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
#ifdef _WIN32
    Mock_iphlpapi mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetAdaptersAddresses() が AF_INET を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetAdaptersAddresses() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
        .WillOnce(Return(ERROR_ACCESS_DENIED));
#else
    Mock_ifaddrs mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - getifaddrs() が 1 回呼び出されること。
    // [Pre-Assert手順] - getifaddrs() から権限不足を返す。
    EXPECT_CALL(mock, getifaddrs(_, _, _, _)).WillOnce(SetErrnoAndReturn(EACCES, -1));
    // [Pre-Assert確認_異常系] - freeifaddrs() が呼び出されないこと。
    EXPECT_CALL(mock, freeifaddrs(_, _, _, _)).Times(0);
#endif

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// MTU の格納先の欠落の確認
TEST(localIpv4Test, mtu_null)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - MTU の格納先を省いて cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, nullptr);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

#ifdef _WIN32
// 上限なしのインターフェイスだけがある場合の任意のアドレスの確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_unlimited)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces(
        {{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback}, {"eth0", {0xc0000201U}, 0xFFFFFFFFU, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が UINT32_MAX であること。
    EXPECT_EQ(UINT32_MAX, mtu);
}

// 上限なしと上限ありが混在する場合の任意のアドレスの確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_mixed_unlimited)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 0xFFFFFFFFU, kUp}, {"eth1", {0xc0000202U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。
    EXPECT_EQ(1500U, mtu);
}

// MTU の取得での OS の作業領域不足の確認
TEST(localIpv4Test, mtu_adapter_overflow)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    Mock_iphlpapi mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetAdaptersAddresses() が AF_INET を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetAdaptersAddresses() から ERROR_BUFFER_OVERFLOW を返す。
    EXPECT_CALL(mock, GetAdaptersAddresses(_, _, _, AF_INET, _, nullptr, NotNull(), NotNull()))
        .WillOnce(Return(ERROR_BUFFER_OVERFLOW));

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// IPv4 のインターフェイスの MTU がアダプターの MTU より小さい場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_interface_smaller_than_adapter)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1400U, kUp}});
    interfaces.adapters[0].Mtu = 1500U; // [状態] - アダプターの MTU を 1500 とする。

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 192.0.2.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000201U), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1400 であること。(アダプターの 1500 を採らないことの確認)
    EXPECT_EQ(1400U, mtu);
}

// IPv4 のインターフェイスの MTU がアダプターの MTU より大きい場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_interface_larger_than_adapter)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1500U, kUp}});
    interfaces.adapters[0].Mtu = 1400U; // [状態] - アダプターの MTU を 1400 とする。

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 192.0.2.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000201U), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。(アダプターの 1400 を採らないことの確認)
    EXPECT_EQ(1500U, mtu);
}

// ループバックの MTU をアダプターの MTU から採らないことの確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_loopback_differs_from_adapter)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback}});
    interfaces.adapters[0].Mtu = 1500U; // [状態] - アダプターの MTU を 1500 とする。

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 127.0.0.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(INADDR_LOOPBACK), &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が kLoopbackMtu であること。
    EXPECT_EQ(kLoopbackMtu, mtu);
}

// 任意のアドレスでの最小値を、IPv4 のインターフェイスの MTU から求めることの確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_smallest_differs_from_adapter)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1500U, kUp}, {"eth1", {0xc0000202U}, 1300U, kUp}});
    interfaces.adapters[0].Mtu = 1400U; // [状態] - eth0 のアダプターの MTU を 1400 とする。
    interfaces.adapters[1].Mtu = 9000U; // [状態] - eth1 のアダプターの MTU を 9000 とする。

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1300 であること。
    EXPECT_EQ(1300U, mtu);
}

// 対象のインターフェイスだけに MTU を問い合わせることの確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_any_queries_only_targets)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"lo", {INADDR_LOOPBACK}, kLoopbackMtu, kUp | kLoopback},
                              {"eth0", {0xc0000201U}, 1400U, 0U},
                              {"eth1", {0xc0000202U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList(); // [サブ手順参照 名前=MtuInterfaces.expectList]
    // [Pre-Assert確認_正常系] - GetIpInterfaceEntry() が AF_INET と eth1 の LUID を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetIpInterfaceEntry() から、eth1 の MTU を返す。
    EXPECT_CALL(
        interfaces.mock,
        GetIpInterfaceEntry(_, _, _,
                            Pointee(AllOf(Field(&MIB_IPINTERFACE_ROW::Family, AF_INET),
                                          Field(&MIB_IPINTERFACE_ROW::InterfaceLuid, Field(&NET_LUID::Value, 3U))))))
        .WillOnce(WithArg<3>(Invoke([&interfaces](PMIB_IPINTERFACE_ROW row) { return interfaces.answerMtu(row); })));

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。
    EXPECT_EQ(1500U, mtu);
}

// MTU の問い合わせの失敗の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_query_failure)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1400U, kUp}, {"eth1", {0xc0000202U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList(); // [サブ手順参照 名前=MtuInterfaces.expectList]
    // [Pre-Assert確認_異常系] - GetIpInterfaceEntry() が AF_INET を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetIpInterfaceEntry() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(interfaces.mock, GetIpInterfaceEntry(_, _, _, Pointee(Field(&MIB_IPINTERFACE_ROW::Family, AF_INET))))
        .WillOnce(Return(ERROR_ACCESS_DENIED));

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// 一覧の取得後に一部のインターフェイスがなくなった場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_interface_removed)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1400U, kUp}, {"eth1", {0xc0000202U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList(); // [サブ手順参照 名前=MtuInterfaces.expectList]
    // [Pre-Assert確認_正常系] - GetIpInterfaceEntry() が AF_INET を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - GetIpInterfaceEntry() から、1 回目は ERROR_NOT_FOUND、2 回目は eth1 の MTU を返す。
    EXPECT_CALL(interfaces.mock, GetIpInterfaceEntry(_, _, _, Pointee(Field(&MIB_IPINTERFACE_ROW::Family, AF_INET))))
        .WillOnce(Return(ERROR_NOT_FOUND))
        .WillOnce(WithArg<3>(Invoke([&interfaces](PMIB_IPINTERFACE_ROW row) { return interfaces.answerMtu(row); })));

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。(残ったインターフェイスの値を採ることの確認)
    EXPECT_EQ(1500U, mtu);
}

// 一覧の取得後に対象のインターフェイスがなくなった場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_all_interfaces_removed)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList(); // [サブ手順参照 名前=MtuInterfaces.expectList]
    // [Pre-Assert確認_異常系] - GetIpInterfaceEntry() が AF_INET を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetIpInterfaceEntry() から ERROR_NOT_FOUND を返す。
    EXPECT_CALL(interfaces.mock, GetIpInterfaceEntry(_, _, _, Pointee(Field(&MIB_IPINTERFACE_ROW::Family, AF_INET))))
        .WillOnce(Return(ERROR_NOT_FOUND));

    // Act
    // [手順] - 192.0.2.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000201U), &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}
#endif

#ifndef _WIN32
// ソケットの作成の失敗の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_socket_failure)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList(); // [サブ手順参照 名前=MtuInterfaces.expectList]
    // [Pre-Assert確認_異常系] - socket() が 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から権限不足を返す。
    EXPECT_CALL(interfaces.mock_socket, socket(_, _, _, _, _, _)).WillOnce(SetErrnoAndReturn(EACCES, -1));
    // [Pre-Assert確認_異常系] - close() が呼び出されないこと。
    EXPECT_CALL(interfaces.mock_unistd, close(_, _, _, _)).Times(0);

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// MTU の問い合わせの失敗の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_ioctl_failure)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1400U, kUp}, {"eth1", {0xc0000202U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList();   // [サブ手順参照 名前=MtuInterfaces.expectList]
    interfaces.expectSocket(); // [サブ手順参照 名前=MtuInterfaces.expectSocket]
    // [Pre-Assert確認_異常系] - ioctl() が kFakeFd、SIOCGIFMTU を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ioctl() から権限不足を返す。
    EXPECT_CALL(interfaces.mock_ioctl, ioctl(_, _, _, kFakeFd, SIOCGIFMTU, NotNull()))
        .WillOnce(SetErrnoAndReturn(EPERM, -1));

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// 一覧の取得後に一部のインターフェイスがなくなった場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_interface_removed)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1400U, kUp}, {"eth1", {0xc0000202U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList();   // [サブ手順参照 名前=MtuInterfaces.expectList]
    interfaces.expectSocket(); // [サブ手順参照 名前=MtuInterfaces.expectSocket]
    // [Pre-Assert確認_正常系] - ioctl() が kFakeFd、SIOCGIFMTU を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - ioctl() から、1 回目は ENODEV の失敗、2 回目は eth1 の MTU を返す。
    EXPECT_CALL(interfaces.mock_ioctl, ioctl(_, _, _, kFakeFd, SIOCGIFMTU, NotNull()))
        .WillOnce(SetErrnoAndReturn(ENODEV, -1))
        .WillOnce(WithArg<5>(Invoke([&interfaces](void *arg) { return interfaces.answerMtu(arg); })));

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。(残ったインターフェイスの値を採ることの確認)
    EXPECT_EQ(1500U, mtu);
}

// 一覧の取得後に対象のインターフェイスがなくなった場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_all_interfaces_removed)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList();   // [サブ手順参照 名前=MtuInterfaces.expectList]
    interfaces.expectSocket(); // [サブ手順参照 名前=MtuInterfaces.expectSocket]
    // [Pre-Assert確認_異常系] - ioctl() が kFakeFd、SIOCGIFMTU を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ioctl() から ENODEV の失敗を返す。
    EXPECT_CALL(interfaces.mock_ioctl, ioctl(_, _, _, kFakeFd, SIOCGIFMTU, NotNull()))
        .WillOnce(SetErrnoAndReturn(ENODEV, -1));

    // Act
    // [手順] - 192.0.2.1 を指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(htonl(0xc0000201U), &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// インターフェイスの名前が長すぎる場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_name_too_long)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"interface0123456", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectList();   // [サブ手順参照 名前=MtuInterfaces.expectList]
    interfaces.expectSocket(); // [サブ手順参照 名前=MtuInterfaces.expectSocket]
    // [Pre-Assert確認_異常系] - ioctl() が呼び出されないこと。
    EXPECT_CALL(interfaces.mock_ioctl, ioctl(_, _, _, _, _, _)).Times(0);

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}

// インターフェイスの名前が最長の場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_name_longest)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"interface012345", {0xc0000201U}, 1500U, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_正常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - mtu が 1500 であること。
    EXPECT_EQ(1500U, mtu);
}

// OS が負の MTU を返した場合の確認
// [サブ手順参照 名前=MtuInterfaces]
TEST(localIpv4Test, mtu_negative)
{
    // Arrange
    uint32_t mtu = kInitialMtu;
    MtuInterfaces interfaces({{"eth0", {0xc0000201U}, 0xFFFFFFFFU, kUp}});

    // Pre-Assert
    interfaces.expectQuery(); // [サブ手順参照 名前=MtuInterfaces.expectQuery]

    // Act
    // [手順] - 任意のアドレスを指定して、cplat_net_local_ipv4_mtu() を呼び出す。
    int actual_ret = cplat_net_local_ipv4_mtu(CPLAT_IPV4_ADDR_ANY, &mtu);

    // Assert
    // [確認_異常系] - cplat_net_local_ipv4_mtu() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret);
    // [確認_異常系] - mtu が kInitialMtu であること。(出力が変更されないことの確認)
    EXPECT_EQ(kInitialMtu, mtu);
}
#endif
