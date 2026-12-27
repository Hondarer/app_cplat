/**
 *******************************************************************************
 *  @file           owner_only_file_linux.c
 *  @brief          作成したファイルを所有者限定にして確かめる内部 API を実装します (Linux)。
 *******************************************************************************
 */

#include <cplat/crt/owner_only_file_linux.h>

#if defined(PLATFORM_LINUX)

    #include <errno.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #include <unistd.h>

    /* 確かめる権限のビット。特殊なビット (setuid、setgid、sticky) も含める。 */
    #define OWNER_ONLY_FILE_PERMISSION_BITS 07777

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_owner_only_file_protect(const int fd)
{
    struct stat st;
    int fchmod_errno = 0;

    /*
     * open() のモードは umask で狭まるため、作成後に 0600 へそろえる。
     * 所有者を保持できないファイル システムでは、権限がすでに 0600 でも EPERM で失敗することがある。
     * see: https://man7.org/linux/man-pages/man2/open.2.html
     * see: https://man7.org/linux/man-pages/man2/chmod.2.html
     */
    if (fchmod(fd, CPLAT_INTERNAL_OWNER_ONLY_FILE_MODE) != 0)
    {
        fchmod_errno = errno;
    }

    /*
     * 権限を保持できないファイル システムには、fchmod() が成功しても権限が変わらないものがある。
     * see: https://man7.org/linux/man-pages/man2/stat.2.html
     */
    if (fstat(fd, &st) != 0)
    {
        return errno;
    }

    if ((st.st_mode & OWNER_ONLY_FILE_PERMISSION_BITS) != CPLAT_INTERNAL_OWNER_ONLY_FILE_MODE)
    {
        if (fchmod_errno != 0 && fchmod_errno != EPERM && fchmod_errno != ENOTSUP)
        {
            return fchmod_errno;
        }

        return ENOTSUP;
    }

    if (st.st_uid != geteuid())
    {
        return ENOTSUP;
    }

    return 0;
}

#endif /* PLATFORM_LINUX */
