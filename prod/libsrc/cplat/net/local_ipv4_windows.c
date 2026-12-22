/**
 *******************************************************************************
 *  @file           local_ipv4_windows.c
 *  @brief          Windows で自局の IPv4 アドレスの列挙と、インターフェイスの MTU の取得を行います。
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <iphlpapi.h>
    #pragma comment(lib, "iphlpapi.lib")
    #include <stdbool.h>
    #include <cplat/base/result_internal.h>
    #include <cplat/net/endpoint.h>

    /* アダプター情報を受け取る作業領域の要素数。全体で約 64 [KiB] になる。 */
    #define ADAPTERS_CAPACITY (65536U / sizeof(IP_ADAPTER_ADDRESSES))

/**
 *  @brief          IPv4 のアダプターの一覧を取得します。
 *  @param[out]     adapters      一覧を格納する作業領域。NULL は指定できません。
 *  @param[in]      adapters_size @p adapters のサイズ [byte]。
 *  @param[out]     head_out      一覧の先頭の格納先。アダプターがない場合は NULL を格納します。成功した場合だけ変更します。
 *  @return         共通結果コードを返します。作業領域が足りない場合は @ref CPLAT_ERR_OUT_OF_RANGE を返します。
 */
static int get_adapters(IP_ADAPTER_ADDRESSES *adapters, ULONG adapters_size, const IP_ADAPTER_ADDRESSES **head_out);

/**
 *  @brief          アダプターが指定したアドレスを持つかどうかを判定します。
 *  @param[in]      adapter 判定するアダプター。NULL は指定できません。
 *  @param[in]      address 探すアドレス。@ref CPLAT_IPV4_ADDR_ANY はいずれかの IPv4 アドレスを表します。
 *  @return         該当するアドレスを持つ場合は true、持たない場合は false を返します。
 */
static bool has_ipv4_address(const IP_ADAPTER_ADDRESSES *adapter, uint32_t address);

static bool is_ipv4(const IP_ADAPTER_UNICAST_ADDRESS *item);
static uint32_t get_ipv4_address(const IP_ADAPTER_UNICAST_ADDRESS *item);

/* Doxygen コメントは、宣言に記載 */

int cplat_net_local_ipv4_addresses(uint32_t *addresses_out, const size_t capacity, size_t *count_out)
{
    /* IP_ADAPTER_ADDRESSES のアラインメントを満たす固定の作業領域を使う。 */
    IP_ADAPTER_ADDRESSES adapters[ADAPTERS_CAPACITY];
    const IP_ADAPTER_ADDRESSES *head = NULL;
    size_t count = 0;
    int ret;

    if ((count_out == NULL) || ((addresses_out == NULL) && (capacity != 0)))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = get_adapters(adapters, (ULONG)sizeof(adapters), &head);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    for (const IP_ADAPTER_ADDRESSES *adapter = head; adapter != NULL; adapter = adapter->Next)
    {
        if (adapter->OperStatus == IfOperStatusUp)
        {
            for (const IP_ADAPTER_UNICAST_ADDRESS *item = adapter->FirstUnicastAddress; item != NULL; item = item->Next)
            {
                if (is_ipv4(item))
                {
                    if (count < capacity)
                    {
                        addresses_out[count] = get_ipv4_address(item);
                    }

                    ++count;
                }
            }
        }
    }

    *count_out = count;

    return ((addresses_out != NULL) && (capacity < count)) ? CPLAT_ERR_BUFFER_TOO_SMALL : CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_net_local_ipv4_mtu(const uint32_t address, uint32_t *mtu_out)
{
    /* IP_ADAPTER_ADDRESSES のアラインメントを満たす固定の作業領域を使う。 */
    IP_ADAPTER_ADDRESSES adapters[ADAPTERS_CAPACITY];
    const IP_ADAPTER_ADDRESSES *head = NULL;
    uint32_t smallest = 0;
    bool is_found = false;
    int ret;

    if (mtu_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = get_adapters(adapters, (ULONG)sizeof(adapters), &head);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    for (const IP_ADAPTER_ADDRESSES *adapter = head; adapter != NULL; adapter = adapter->Next)
    {
        bool is_target = (adapter->OperStatus == IfOperStatusUp) && has_ipv4_address(adapter, address);

        if ((address == CPLAT_IPV4_ADDR_ANY) && (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK))
        {
            is_target = false;
        }

        if (is_target)
        {
            /* Mtu の単位は [byte]。ループバックなどの上限のないアダプターでは 0xFFFFFFFF であり、そのまま UINT32_MAX になる。
             * see: https://learn.microsoft.com/en-us/windows/win32/api/iptypes/ns-iptypes-ip_adapter_addresses_lh
             */
            uint32_t mtu = (uint32_t)adapter->Mtu;

            if (!is_found || (mtu < smallest))
            {
                smallest = mtu;
            }

            is_found = true;
        }
    }

    if (!is_found)
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    *mtu_out = smallest;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int get_adapters(IP_ADAPTER_ADDRESSES *adapters, const ULONG adapters_size,
                        const IP_ADAPTER_ADDRESSES **head_out)
{
    ULONG size = adapters_size;
    ULONG status;

    /* ユニキャスト以外の情報を省き、該当するアドレスがない場合は空の一覧として扱う。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getadaptersaddresses
     */
    status = GetAdaptersAddresses(AF_INET,
                                  GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER |
                                      GAA_FLAG_SKIP_FRIENDLY_NAME,
                                  NULL, adapters, &size);
    if (status == ERROR_NO_DATA)
    {
        *head_out = NULL;
        return CPLAT_OK;
    }

    if (status == ERROR_BUFFER_OVERFLOW)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    if (status != NO_ERROR)
    {
        return cplat_internal_result_from_windows_error(status);
    }

    *head_out = adapters;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static bool has_ipv4_address(const IP_ADAPTER_ADDRESSES *adapter, const uint32_t address)
{
    for (const IP_ADAPTER_UNICAST_ADDRESS *item = adapter->FirstUnicastAddress; item != NULL; item = item->Next)
    {
        if (is_ipv4(item) && ((address == CPLAT_IPV4_ADDR_ANY) || (get_ipv4_address(item) == address)))
        {
            return true;
        }
    }

    return false;
}

static bool is_ipv4(const IP_ADAPTER_UNICAST_ADDRESS *item)
{
    return (item->Address.lpSockaddr != NULL) && (item->Address.lpSockaddr->sa_family == AF_INET);
}

static uint32_t get_ipv4_address(const IP_ADAPTER_UNICAST_ADDRESS *item)
{
    return ((const SOCKADDR_IN *)item->Address.lpSockaddr)->sin_addr.s_addr;
}
#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
