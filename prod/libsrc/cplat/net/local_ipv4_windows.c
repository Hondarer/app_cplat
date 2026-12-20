/**
 *******************************************************************************
 *  @file           local_ipv4_windows.c
 *  @brief          Windows で自局の IPv4 アドレスを列挙します。
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <iphlpapi.h>
    #pragma comment(lib, "iphlpapi.lib")
    #include <cplat/base/result_internal.h>
    #include <cplat/net/endpoint.h>

/* Doxygen コメントは、宣言に記載 */

int cplat_net_local_ipv4_addresses(uint32_t *addresses_out, const size_t capacity, size_t *count_out)
{
    /* IP_ADAPTER_ADDRESSES のアラインメントを満たす固定の作業領域を使う。 */
    IP_ADAPTER_ADDRESSES adapters[65536U / sizeof(IP_ADAPTER_ADDRESSES)];
    ULONG size = (ULONG)sizeof(adapters);
    ULONG status;
    size_t count = 0;

    if ((count_out == NULL) || ((addresses_out == NULL) && (capacity != 0)))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* ユニキャスト以外の情報を省き、該当するアドレスがない場合は空の一覧として扱う。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getadaptersaddresses
     */
    status = GetAdaptersAddresses(AF_INET,
                                  GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER |
                                      GAA_FLAG_SKIP_FRIENDLY_NAME,
                                  NULL, adapters, &size);
    if (status == ERROR_NO_DATA)
    {
        *count_out = 0;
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

    for (const IP_ADAPTER_ADDRESSES *adapter = adapters; adapter != NULL; adapter = adapter->Next)
    {
        if (adapter->OperStatus == IfOperStatusUp)
        {
            for (const IP_ADAPTER_UNICAST_ADDRESS *item = adapter->FirstUnicastAddress; item != NULL; item = item->Next)
            {
                const SOCKADDR *address = item->Address.lpSockaddr;
                if ((address != NULL) && (address->sa_family == AF_INET))
                {
                    if (count < capacity)
                    {
                        addresses_out[count] = ((const SOCKADDR_IN *)address)->sin_addr.s_addr;
                    }

                    ++count;
                }
            }
        }
    }

    *count_out = count;

    return ((addresses_out != NULL) && (capacity < count)) ? CPLAT_ERR_BUFFER_TOO_SMALL : CPLAT_OK;
}
#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
