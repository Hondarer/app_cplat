/**
 *******************************************************************************
 *  @file           local_ipv4_linux.c
 *  @brief          Linux で自局の IPv4 アドレスを列挙します。
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)
    #include <errno.h>
    #include <ifaddrs.h>
    #include <net/if.h>
    #include <netinet/in.h>
    #include <cplat/base/result_internal.h>
    #include <cplat/net/endpoint.h>

/* Doxygen コメントは、宣言に記載 */

int cplat_net_local_ipv4_addresses(uint32_t *addresses_out, const size_t capacity, size_t *count_out)
{
    struct ifaddrs *head = NULL;
    size_t count = 0;

    if ((count_out == NULL) || ((addresses_out == NULL) && (capacity != 0)))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* ifa_addr が NULL の項目もある。リストの所有権は先頭ポインターで管理する。
     * see: https://man7.org/linux/man-pages/man3/getifaddrs.3.html
     */
    if (getifaddrs(&head) != 0)
    {
        return cplat_internal_result_from_errno(errno);
    }

    for (const struct ifaddrs *item = head; item != NULL; item = item->ifa_next)
    {
        if (((item->ifa_flags & IFF_UP) != 0U) && (item->ifa_addr != NULL) && (item->ifa_addr->sa_family == AF_INET))
        {
            if (count < capacity)
            {
                addresses_out[count] = ((const struct sockaddr_in *)item->ifa_addr)->sin_addr.s_addr;
            }

            ++count;
        }
    }

    if (head != NULL)
    {
        freeifaddrs(head);
    }

    *count_out = count;

    return ((addresses_out != NULL) && (capacity < count)) ? CPLAT_ERR_BUFFER_TOO_SMALL : CPLAT_OK;
}
#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
