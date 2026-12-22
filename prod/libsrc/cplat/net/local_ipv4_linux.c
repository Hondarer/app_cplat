/**
 *******************************************************************************
 *  @file           local_ipv4_linux.c
 *  @brief          Linux で自局の IPv4 アドレスの列挙と、インターフェイスの MTU の取得を行います。
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)
    #include <errno.h>
    #include <ifaddrs.h>
    #include <net/if.h>
    #include <netinet/in.h>
    #include <stdbool.h>
    #include <string.h>
    #include <sys/ioctl.h>
    #include <sys/socket.h>
    #include <unistd.h>
    #include <cplat/base/result_internal.h>
    #include <cplat/net/endpoint.h>

/**
 *  @brief          対象のアドレスを持つインターフェイスの MTU の最小値を求めます。
 *  @param[in]      head    getifaddrs() で取得した一覧の先頭。空の一覧では NULL。
 *  @param[in]      fd      問い合わせに使うソケット。
 *  @param[in]      address 対象のアドレス。@ref CPLAT_IPV4_ADDR_ANY はループバック以外のすべてを表します。
 *  @param[out]     mtu_out 最小値の格納先。成功した場合だけ変更します。NULL は指定できません。
 *  @return         共通結果コードを返します。対象がない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
 */
static int find_smallest_mtu(const struct ifaddrs *head, int fd, uint32_t address, uint32_t *mtu_out);

/**
 *  @brief          インターフェイスの MTU を名前で問い合わせます。
 *  @param[in]      fd      問い合わせに使うソケット。
 *  @param[in]      name    インターフェイスの名前。NULL は指定できません。
 *  @param[out]     mtu_out MTU の格納先。成功した場合だけ変更します。NULL は指定できません。
 *  @return         共通結果コードを返します。インターフェイスがない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
 */
static int query_mtu(int fd, const char *name, uint32_t *mtu_out);

static bool is_active_ipv4(const struct ifaddrs *item);
static uint32_t get_ipv4_address(const struct ifaddrs *item);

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
        if (is_active_ipv4(item))
        {
            if (count < capacity)
            {
                addresses_out[count] = get_ipv4_address(item);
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

/* Doxygen コメントは、宣言に記載 */

int cplat_net_local_ipv4_mtu(const uint32_t address, uint32_t *mtu_out)
{
    struct ifaddrs *head = NULL;
    int result;
    int fd;

    if (mtu_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (getifaddrs(&head) != 0)
    {
        return cplat_internal_result_from_errno(errno);
    }

    /* MTU の問い合わせには、種類を問わず任意のソケットを使える。
     * see: https://man7.org/linux/man-pages/man7/netdevice.7.html
     */
    fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd == -1)
    {
        result = cplat_internal_result_from_errno(errno);
    }
    else
    {
        result = find_smallest_mtu(head, fd, address, mtu_out);
        (void)close(fd); /* 問い合わせだけに使い、失敗しても結果が変わらないため、戻り値は明示的に破棄する */
    }

    if (head != NULL)
    {
        freeifaddrs(head);
    }

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int find_smallest_mtu(const struct ifaddrs *head, const int fd, const uint32_t address, uint32_t *mtu_out)
{
    uint32_t smallest = 0;
    bool is_found = false;

    for (const struct ifaddrs *item = head; item != NULL; item = item->ifa_next)
    {
        bool is_target = false;

        if (is_active_ipv4(item))
        {
            if (address == CPLAT_IPV4_ADDR_ANY)
            {
                is_target = ((item->ifa_flags & IFF_LOOPBACK) == 0U);
            }
            else
            {
                is_target = (get_ipv4_address(item) == address);
            }
        }

        if (is_target)
        {
            uint32_t mtu = 0;
            int ret = query_mtu(fd, item->ifa_name, &mtu);

            if (ret == CPLAT_OK)
            {
                if (!is_found || (mtu < smallest))
                {
                    smallest = mtu;
                }

                is_found = true;
            }
            else if (ret != CPLAT_ERR_NOT_FOUND)
            {
                return ret;
            }
            else
            {
                /* 一覧の取得後に取り除かれたインターフェイスは、初めからないものとして扱う。 */
            }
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

static int query_mtu(const int fd, const char *name, uint32_t *mtu_out)
{
    struct ifreq request = {0};
    size_t name_len = strlen(name);

    if (name_len >= sizeof(request.ifr_name))
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    memcpy(request.ifr_name, name, name_len);

    if (ioctl(fd, SIOCGIFMTU, &request) == -1)
    {
        /* 名前に対応するインターフェイスがない場合は ENODEV になる。
         * see: https://github.com/torvalds/linux/blob/master/net/core/dev_ioctl.c
         */
        if (errno == ENODEV)
        {
            return CPLAT_ERR_NOT_FOUND;
        }

        return cplat_internal_result_from_errno(errno);
    }

    if (request.ifr_mtu < 0)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    *mtu_out = (uint32_t)request.ifr_mtu;

    return CPLAT_OK;
}

static bool is_active_ipv4(const struct ifaddrs *item)
{
    return ((item->ifa_flags & IFF_UP) != 0U) && (item->ifa_addr != NULL) && (item->ifa_addr->sa_family == AF_INET);
}

static uint32_t get_ipv4_address(const struct ifaddrs *item)
{
    return ((const struct sockaddr_in *)item->ifa_addr)->sin_addr.s_addr;
}
#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
