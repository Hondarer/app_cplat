/**
 *******************************************************************************
 *  @file           file.c
 *  @brief          低レベルのファイル I/O を抽象化する API を実装します。
 *
 *  ファイルのオープン、書き込み、同一性取得、クローズを OS 非依存のインターフェイスで提供します。
 *
 *******************************************************************************
 */

#include <cplat/crt/file.h>
#include <cplat/crt/path.h>
#include <cplat/crt/file_id_internal.h>

#include <cplat/base/result.h>
#include <cplat/base/error_internal.h>

#include <errno.h>
#include <string.h>

#if defined(PLATFORM_LINUX)
    #include <fcntl.h>
    #include <sys/stat.h>
    #include <unistd.h>

    /* 新規ファイル作成時のパーミッション 8 進モード (rw-r--r--)。変更時は作成ファイルの既定権限だけが変わる。 */
    #define CRT_FILE_CREATE_MODE (0644)

    /* 所有者だけの読み書きのパーミッション 8 進モード (rw-------)。 */
    #define CRT_FILE_OWNER_ONLY_MODE (0600)
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/crt/native_path.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/win32/win32.h>
    #include <aclapi.h>
    #include <sddl.h>
    #include <wchar.h>
#endif /* PLATFORM_ */

static int file_is_open(const cplat_file *file);
#if defined(PLATFORM_WINDOWS)
static int owner_only_read_user(PTOKEN_USER *user_out, cplat_error *detail_out);
static int owner_only_build_descriptor(PSECURITY_DESCRIPTOR *sd_out, cplat_error *detail_out);
static int owner_only_verify(HANDLE handle, cplat_error *detail_out);
static int owner_only_sid_is_allowed(PSID sid, PSID user_sid);
#endif /* PLATFORM_WINDOWS */

/* Doxygen コメントは、宣言に記載 */

void cplat_file_init(cplat_file *file)
{
    if (file == NULL)
    {
        return;
    }

#if defined(PLATFORM_LINUX)
    file->handle = -1;
#elif defined(PLATFORM_WINDOWS)
    file->handle = INVALID_HANDLE_VALUE;
#endif /* PLATFORM_ */
    file->writable = 0;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_open(cplat_file *file, const char *path, int flags, cplat_error *detail_out)
{
    if (file == NULL || path == NULL || flags < 0)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    if ((flags & CPLAT_FILE_OPEN_CREATE_NEW) != 0 && (flags & CPLAT_FILE_OPEN_CREATE) == 0)
    {
        /*
         * CREATE_NEW は CREATE との併用が必須である。単独指定は Linux では O_EXCL が黙って無視され、
         * Windows では OPEN_EXISTING 相当の動作となるため、意図と乖離しないよう明示的に失敗させる。
         */
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    if ((flags & CPLAT_FILE_OPEN_OWNER_ONLY) != 0)
    {
        /*
         * OWNER_ONLY は CREATE_NEW と CREATE の両方が必須である。
         * 新規作成時にのみ意味を持つフラグであり、既存ファイルを開く場合は権限の変更を行わない。
         */
        if ((flags & CPLAT_FILE_OPEN_CREATE_NEW) == 0 || (flags & CPLAT_FILE_OPEN_CREATE) == 0)
        {
            return cplat_internal_error_report_errno(detail_out, EINVAL);
        }
    }

    {
        const int close_result = cplat_file_close(file, detail_out);

        if (close_result != CPLAT_OK)
        {
            return close_result;
        }
    }

#if defined(PLATFORM_LINUX)
    {
        int open_flags;
        int has_read = (flags & CPLAT_FILE_OPEN_READ) != 0;
        int has_write = (flags & CPLAT_FILE_OPEN_WRITE) != 0;
        int owner_only = (flags & CPLAT_FILE_OPEN_OWNER_ONLY) != 0;
        int create_mode = owner_only ? CRT_FILE_OWNER_ONLY_MODE : CRT_FILE_CREATE_MODE;

        if (!has_read && !has_write)
        {
            has_write = 1; /* 既定は書き込み専用として扱い、CPLAT_FILE_OPEN_WRITE が指定されているものとして扱う */
        }

        if (has_read && has_write)
        {
            open_flags = O_RDWR;
        }
        else if (has_read)
        {
            open_flags = O_RDONLY;
        }
        else
        {
            open_flags = O_WRONLY;
        }

        if ((flags & CPLAT_FILE_OPEN_CREATE) != 0)
        {
            open_flags |= O_CREAT;
        }

        if ((flags & CPLAT_FILE_OPEN_CREATE_NEW) != 0)
        {
            open_flags |= O_EXCL;
        }

        if ((flags & CPLAT_FILE_OPEN_TRUNCATE) != 0)
        {
            open_flags |= O_TRUNC;
        }

        if ((flags & CPLAT_FILE_OPEN_APPEND) != 0)
        {
            open_flags |= O_APPEND;
        }

        if ((flags & CPLAT_FILE_OPEN_WRITE_THROUGH) != 0)
        {
    #if defined(O_DSYNC)
            open_flags |= O_DSYNC;
    #elif defined(O_SYNC)
            open_flags |= O_SYNC;
    #endif /* O_DSYNC / O_SYNC */
        }

        file->handle = open(path, open_flags, create_mode);

        if (file_is_open(file))
        {
            /* OWNER_ONLY の場合は、作成後の権限が実際に設定されたことを確かめる */
            if (owner_only)
            {
                struct stat st;

                /*
                 * open() の mode は umask で狭まるため、作成後に 0600 へそろえる。
                 * see: https://man7.org/linux/man-pages/man2/open.2.html
                 */
                if (fchmod(file->handle, CRT_FILE_OWNER_ONLY_MODE) != 0 || fstat(file->handle, &st) != 0)
                {
                    const int errno_value = errno;

                    (void)close(file->handle);
                    file->handle = -1;
                    (void)unlink(path);
                    return cplat_internal_error_report_errno(detail_out, errno_value);
                }

                /*
                 * 権限ビットが 0600 で、所有者が実効ユーザーであることを確かめる。
                 * see: https://man7.org/linux/man-pages/man2/stat.2.html
                 */
                if ((st.st_mode & 07777) != CRT_FILE_OWNER_ONLY_MODE || st.st_uid != geteuid())
                {
                    (void)close(file->handle);
                    file->handle = -1;
                    (void)unlink(path);
                    return cplat_internal_error_report_errno(detail_out, ENOTSUP);
                }
            }

            file->writable = has_write;
            return cplat_internal_error_report_success(detail_out);
        }
        else
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wpath = NULL;
        int ret;

        /*
         * このハンドルによって他プロセスの読み取り、書き込み、削除を妨げない。
         * Linux の open() には対応する共有拒否モードがない (file.h の cplat_file_open 参照)。
         */
        DWORD share_mode = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        DWORD desired_access;
        DWORD creation_disposition;
        DWORD file_flags = FILE_ATTRIBUTE_NORMAL;
        int use_append_access;
        int has_read = (flags & CPLAT_FILE_OPEN_READ) != 0;
        int has_write = (flags & CPLAT_FILE_OPEN_WRITE) != 0;
        int owner_only = (flags & CPLAT_FILE_OPEN_OWNER_ONLY) != 0;
        LARGE_INTEGER pos;
        SECURITY_ATTRIBUTES sa = {0};
        PSECURITY_DESCRIPTOR psd = NULL;

        if (!has_read && !has_write)
        {
            has_write = 1; /* 既定は書き込み専用として扱い、CPLAT_FILE_OPEN_WRITE が指定されているものとして扱う */
        }

        ret = cplat_internal_native_path_from_utf8(path, &wpath, detail_out);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        if ((flags & CPLAT_FILE_OPEN_WRITE_THROUGH) != 0)
        {
            file_flags |= FILE_FLAG_WRITE_THROUGH;
        }

        if ((flags & CPLAT_FILE_OPEN_CREATE) != 0 && (flags & CPLAT_FILE_OPEN_CREATE_NEW) != 0)
        {
            /* 新規作成のみ許可する。既存ファイルがある場合は失敗させる。 */
            creation_disposition = CREATE_NEW;
        }
        else if ((flags & CPLAT_FILE_OPEN_CREATE) != 0)
        {
            if ((flags & CPLAT_FILE_OPEN_TRUNCATE) != 0)
            {
                creation_disposition = CREATE_ALWAYS;
            }
            else
            {
                creation_disposition = OPEN_ALWAYS;
            }
        }
        else if ((flags & CPLAT_FILE_OPEN_TRUNCATE) != 0)
        {
            creation_disposition = TRUNCATE_EXISTING;
        }
        else
        {
            creation_disposition = OPEN_EXISTING;
        }

        if (has_write)
        {
            /*
             * APPEND かつ TRUNCATE なしのとき FILE_APPEND_DATA で開くと書き込みが EOF へ原子的に向かう。
             * FILE_READ_ATTRIBUTES は後続の GetFileSizeEx (cplat_file_get_size) に必要。
             * TRUNCATE ありの場合は既存ファイルをゼロ化して先頭から書くため GENERIC_WRITE を使う。
             */
            use_append_access = ((flags & CPLAT_FILE_OPEN_APPEND) != 0) && ((flags & CPLAT_FILE_OPEN_TRUNCATE) == 0);
            if (use_append_access != 0)
            {
                desired_access = FILE_APPEND_DATA | FILE_READ_ATTRIBUTES;
            }
            else
            {
                desired_access = GENERIC_WRITE;
            }

            if (has_read)
            {
                desired_access |= GENERIC_READ;
            }
        }
        else
        {
            use_append_access = 0;
            desired_access = GENERIC_READ;
        }

        /*
         * OWNER_ONLY の場合は、継承しない DACL で、実行ユーザー、Administrators、SYSTEM だけを許可して作成する。
         * see: https://learn.microsoft.com/en-us/windows/win32/secauthz/security-descriptor-string-format
         */
        if (owner_only)
        {
            const int sd_rc = owner_only_build_descriptor(&psd, detail_out);

            /* 作成後に GetSecurityInfo で DACL を読み直すため、READ_CONTROL を加える */
            desired_access |= READ_CONTROL;

            if (sd_rc != CPLAT_OK)
            {
                cplat_free(wpath);
                return sd_rc;
            }

            sa.nLength = (DWORD)sizeof(sa);
            sa.lpSecurityDescriptor = psd;
            sa.bInheritHandle = FALSE;
        }

        file->handle =
            CreateFileW(wpath, desired_access, share_mode, owner_only ? &sa : NULL, creation_disposition, file_flags, NULL);

        if (psd != NULL)
        {
            (void)LocalFree(psd); /* 作成後は不要。LocalFree の戻り値は使わない */
            psd = NULL;
        }

        if (!file_is_open(file))
        {
            const DWORD error_code = GetLastError();

            cplat_free(wpath);
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        /* OWNER_ONLY の場合は、作成したファイルの DACL を読み直して確かめる */
        if (owner_only)
        {
            const int verify_rc = owner_only_verify(file->handle, detail_out);

            if (verify_rc != CPLAT_OK)
            {
                (void)CloseHandle(file->handle);
                file->handle = INVALID_HANDLE_VALUE;
                (void)DeleteFileW(wpath);
                cplat_free(wpath);
                return verify_rc;
            }
        }

        cplat_free(wpath);

        file->writable = has_write;

        /*
         * GENERIC_WRITE 経路の APPEND: 手動で末尾へシークする。
         * FILE_APPEND_DATA 経路は OS が書き込みを EOF へ原子的に向けるためシーク不要。
         */
        if (use_append_access == 0 && (flags & CPLAT_FILE_OPEN_APPEND) != 0)
        {
            pos.QuadPart = 0;

            if (!SetFilePointerEx(file->handle, pos, NULL, FILE_END))
            {
                const DWORD error_code = GetLastError();

                (void)cplat_file_close(file, NULL); /* 末尾へのシークの失敗を返す経路のため、戻り値は明示的に破棄する */
                return cplat_internal_error_report_windows_error(detail_out, error_code);
            }
        }

        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_write(cplat_file *file, const void *buf, size_t size, cplat_error *detail_out)
{
    if (!file_is_open(file) || (buf == NULL && size > 0u))
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    if (!file->writable)
    {
        return cplat_internal_error_report_errno(detail_out, EACCES);
    }

    if (size == 0u)
    {
        return cplat_internal_error_report_success(detail_out);
    }

#if defined(PLATFORM_LINUX)
    {
        const char *cursor = (const char *)buf;
        size_t remaining = size;

        while (remaining > 0u)
        {
            ssize_t written;

            /*
             * シグナルによる中断を吸収する。転送済みのバイトがある場合、write は
             * 成功として転送量を返すため、この再試行は転送量を重複させない。
             */
            do
            {
                written = write(file->handle, cursor, remaining);
            } while ((written < 0) && (errno == EINTR));

            if (written <= 0)
            {
                return cplat_internal_error_report_errno(detail_out, errno);
            }

            cursor += (size_t)written;
            remaining -= (size_t)written;
        }

        return cplat_internal_error_report_success(detail_out);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        const char *cursor = (const char *)buf;
        size_t remaining = size;

        while (remaining > 0u)
        {
            DWORD chunk;

            /* WriteFile の DWORD 境界に合わせるため、コーディング規範の例外として UINT32_MAX を維持する。 */
            if (remaining > (size_t)UINT32_MAX)
            {
                chunk = UINT32_MAX;
            }
            else
            {
                chunk = (DWORD)remaining;
            }

            DWORD written = 0;

            if (!WriteFile(file->handle, cursor, chunk, &written, NULL))
            {
                return cplat_internal_error_report_windows_error(detail_out, GetLastError());
            }

            if (written == 0u)
            {
                return cplat_internal_error_report_errno(detail_out, EIO);
            }

            cursor += (size_t)written;
            remaining -= (size_t)written;
        }

        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_set_size(cplat_file *file, size_t size, cplat_error *detail_out)
{
    if (!file_is_open(file))
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    {
        if (ftruncate(file->handle, (off_t)size) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        return cplat_internal_error_report_success(detail_out);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        LARGE_INTEGER pos;

        pos.QuadPart = (LONGLONG)size;

        if (!SetFilePointerEx(file->handle, pos, NULL, FILE_BEGIN))
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        if (!SetEndOfFile(file->handle))
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_read(cplat_file *file, void *buf, const size_t size, size_t *read_out, cplat_error *detail_out)
{
    if (!file_is_open(file) || buf == NULL || read_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    *read_out = 0u;

    if (size == 0u)
    {
        return cplat_internal_error_report_success(detail_out);
    }

#if defined(PLATFORM_LINUX)
    {
        ssize_t bytes;

        /* シグナルによる中断を吸収する。EINTR を利用者へ観測させない規範に従う。 */
        do
        {
            bytes = read(file->handle, buf, size);
        } while ((bytes < 0) && (errno == EINTR));

        if (bytes < 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        *read_out = (size_t)bytes;
        return cplat_internal_error_report_success(detail_out);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        DWORD chunk;
        DWORD bytes = 0;

        /* ReadFile の DWORD 境界に合わせるため、コーディング規範の例外として UINT32_MAX を維持する。 */
        if (size > (size_t)UINT32_MAX)
        {
            chunk = UINT32_MAX;
        }
        else
        {
            chunk = (DWORD)size;
        }

        if (!ReadFile(file->handle, buf, chunk, &bytes, NULL))
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        *read_out = (size_t)bytes;
        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_get_size(const cplat_file *file, size_t *size_out, cplat_error *detail_out)
{
    if (!file_is_open(file) || size_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    {
        struct stat st;

        if (fstat(file->handle, &st) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        *size_out = (size_t)st.st_size;
        return cplat_internal_error_report_success(detail_out);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        LARGE_INTEGER size;

        if (!GetFileSizeEx(file->handle, &size))
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        *size_out = (size_t)size.QuadPart;
        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_get_id(const cplat_file *file, cplat_file_id *id_out, cplat_error *detail_out)
{
    if (!file_is_open(file) || id_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    return cplat_internal_file_id_from_handle(file->handle, id_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_get_path_id(const char *path, cplat_file_id *id_out, cplat_error *detail_out)
{
    if (path == NULL || id_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    {
        struct stat st;

        if (stat(path, &st) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        id_out->volume = (uint64_t)st.st_dev;

        /* st_ino を uint64_t にして先頭 8 バイトへ格納し、残り 8 バイトは 0 にする。 */
        {
            const uint64_t ino_value = (uint64_t)st.st_ino;

            (void)memcpy(&id_out->index[0], &ino_value, sizeof(ino_value));
            (void)memset(&id_out->index[sizeof(ino_value)], 0, sizeof(id_out->index) - sizeof(ino_value));
        }

        return cplat_internal_error_report_success(detail_out);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wpath = NULL;
        int ret;
        HANDLE handle;
        int result;

        ret = cplat_internal_native_path_from_utf8(path, &wpath, detail_out);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        /*
         * 属性読み取り専用で開くため、他プロセスの共有モードの影響を受けない。
         * FILE_FLAG_BACKUP_SEMANTICS を指定し、ディレクトリも開けるようにする。
         */
        handle = CreateFileW(wpath, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                             OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (handle == INVALID_HANDLE_VALUE)
        {
            const DWORD error_code = GetLastError();

            cplat_free(wpath);
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        cplat_free(wpath);

        result = cplat_internal_file_id_from_handle(handle, id_out, detail_out);

        if (!CloseHandle(handle))
        {
            /* 識別子の取得に成功していても、ハンドルのクローズの失敗を返す。 */
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        return result;
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_id_equals(const cplat_file_id *left, const cplat_file_id *right)
{
    return cplat_internal_file_id_equals(left, right);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_flush(cplat_file *file, cplat_error *detail_out)
{
    if (!file_is_open(file))
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    if (fsync(file->handle) != 0)
    {
        const int errno_value = errno;

        return cplat_internal_error_report_errno(detail_out, errno_value);
    }
#elif defined(PLATFORM_WINDOWS)
    if (!FlushFileBuffers(file->handle))
    {
        const DWORD error_code = GetLastError();

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }
#endif /* PLATFORM_ */

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_file_close(cplat_file *file, cplat_error *detail_out)
{
    if (file == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    if (file->handle != -1)
    {
        const int handle = file->handle;

        file->handle = -1;

        if (close(handle) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }
    }
#elif defined(PLATFORM_WINDOWS)
    if (file->handle != INVALID_HANDLE_VALUE)
    {
        const HANDLE handle = file->handle;

        file->handle = INVALID_HANDLE_VALUE;

        if (!CloseHandle(handle))
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }
    }
#endif /* PLATFORM_ */

    return cplat_internal_error_report_success(detail_out);
}

static int file_is_open(const cplat_file *file)
{
    if (file == NULL)
    {
        return 0;
    }

#if defined(PLATFORM_LINUX)
    return file->handle != -1;
#elif defined(PLATFORM_WINDOWS)
    return file->handle != INVALID_HANDLE_VALUE;
#endif /* PLATFORM_ */
}

#if defined(PLATFORM_WINDOWS)
/*
 * プロセス トークンのユーザー (SID を含む) を読み取る。成功時は *user_out を cplat_free() で解放する。
 */
static int owner_only_read_user(PTOKEN_USER *user_out, cplat_error *detail_out)
{
    HANDLE token = NULL;
    DWORD needed = 0U;
    PTOKEN_USER user;

    *user_out = NULL;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    (void)GetTokenInformation(token, TokenUser, NULL, 0U, &needed); /* 必要な大きさだけを得る */
    if (needed == 0U)
    {
        const DWORD error_code = GetLastError();

        (void)CloseHandle(token);
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    user = (PTOKEN_USER)cplat_malloc((size_t)needed);
    if (user == NULL)
    {
        (void)CloseHandle(token);
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    if (!GetTokenInformation(token, TokenUser, user, needed, &needed))
    {
        const DWORD error_code = GetLastError();

        cplat_free(user);
        (void)CloseHandle(token);
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    (void)CloseHandle(token);
    *user_out = user;

    return CPLAT_OK;
}

/*
 * 継承しない DACL で、SYSTEM、Administrators、実行ユーザーにフル アクセスを許可する記述子を作る。
 * 成功時は *sd_out を LocalFree() で解放する。
 * 所有者の権利 (OW) ではなく実行ユーザーの SID を指定する。昇格したプロセスでは所有者が
 * Administrators になることがあり、実行ユーザーを確実に含めるためである。
 */
static int owner_only_build_descriptor(PSECURITY_DESCRIPTOR *sd_out, cplat_error *detail_out)
{
    static const wchar_t prefix[] = L"D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FA;;;";
    static const wchar_t suffix[] = L")";
    PTOKEN_USER user = NULL;
    LPWSTR sid_text = NULL;
    wchar_t *sddl;
    size_t sddl_len;
    int rc;

    *sd_out = NULL;

    rc = owner_only_read_user(&user, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if (!ConvertSidToStringSidW(user->User.Sid, &sid_text))
    {
        const DWORD error_code = GetLastError();

        cplat_free(user);
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    cplat_free(user);

    sddl_len = wcslen(prefix) + wcslen(sid_text) + wcslen(suffix) + 1U;
    sddl = (wchar_t *)cplat_malloc(sddl_len * sizeof(wchar_t));
    if (sddl == NULL)
    {
        (void)LocalFree(sid_text);
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    (void)wcscpy_s(sddl, sddl_len, prefix);
    (void)wcscat_s(sddl, sddl_len, sid_text);
    (void)wcscat_s(sddl, sddl_len, suffix);
    (void)LocalFree(sid_text);

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, sd_out, NULL))
    {
        const DWORD error_code = GetLastError();

        cplat_free(sddl);
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    cplat_free(sddl);

    return CPLAT_OK;
}

/*
 * SID が、許可してよい 3 つ (実行ユーザー、Administrators、SYSTEM) のいずれかであれば 1 を返す。
 */
static int owner_only_sid_is_allowed(PSID sid, PSID user_sid)
{
    BYTE buffer[SECURITY_MAX_SID_SIZE];
    DWORD size;

    if (EqualSid(sid, user_sid))
    {
        return 1;
    }

    size = (DWORD)sizeof(buffer);
    if (CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, buffer, &size) && EqualSid(sid, buffer))
    {
        return 1;
    }

    size = (DWORD)sizeof(buffer);
    if (CreateWellKnownSid(WinLocalSystemSid, NULL, buffer, &size) && EqualSid(sid, buffer))
    {
        return 1;
    }

    return 0;
}

/*
 * 作成したファイルの DACL が保護されていて (継承しない)、許可の ACE が 3 つの SID だけであることを確かめる。
 * DACL がない場合 (FAT など、権限を保持できないファイル システム) は CPLAT_ERR_UNSUPPORTED を返す。
 * see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo
 */
static int owner_only_verify(HANDLE handle, cplat_error *detail_out)
{
    PSECURITY_DESCRIPTOR sd = NULL;
    PACL dacl = NULL;
    PTOKEN_USER user = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0U;
    DWORD revision = 0U;
    DWORD result;
    DWORD index;
    int rc;

    result = GetSecurityInfo(handle, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &dacl, NULL, &sd);
    if (result != ERROR_SUCCESS)
    {
        return cplat_internal_error_report_windows_error(detail_out, result);
    }

    if (dacl == NULL)
    {
        (void)LocalFree(sd);
        return cplat_internal_error_report_errno(detail_out, ENOTSUP);
    }

    if (!GetSecurityDescriptorControl(sd, &control, &revision) || (control & SE_DACL_PROTECTED) == 0U)
    {
        (void)LocalFree(sd);
        return cplat_internal_error_report_errno(detail_out, EACCES);
    }

    rc = owner_only_read_user(&user, detail_out);
    if (rc != CPLAT_OK)
    {
        (void)LocalFree(sd);
        return rc;
    }

    for (index = 0U; index < (DWORD)dacl->AceCount; index++)
    {
        void *ace = NULL;
        const ACE_HEADER *header;

        if (!GetAce(dacl, index, &ace))
        {
            rc = cplat_internal_error_report_windows_error(detail_out, GetLastError());
            break;
        }

        header = (const ACE_HEADER *)ace;
        if (header->AceType == ACCESS_DENIED_ACE_TYPE)
        {
            continue; /* 拒否の ACE は読める範囲を広げない */
        }

        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE ||
            !owner_only_sid_is_allowed((PSID)&((ACCESS_ALLOWED_ACE *)ace)->SidStart, user->User.Sid))
        {
            rc = cplat_internal_error_report_errno(detail_out, EACCES);
            break;
        }
    }

    cplat_free(user);
    (void)LocalFree(sd);

    if (rc == CPLAT_OK)
    {
        return cplat_internal_error_report_success(detail_out);
    }

    return rc;
}
#endif /* PLATFORM_WINDOWS */

/* Doxygen コメントは、宣言に記載 */

int cplat_file_copy_security(const char *src_path, const char *dst_path, cplat_error *detail_out)
{
    if (src_path == NULL || dst_path == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    {
        struct stat st;

        /* 引き継ぎ元の属性を取得 */
        if (stat(src_path, &st) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        /* 所有者とグループを設定 (root 権限が必要な場合がある) */
        if (chown(dst_path, st.st_uid, st.st_gid) != 0)
        {
            /* EPERM は権限不足を意味する。操作自体の失敗としてそのまま返す。 */
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        /* ファイル モード (権限ビット) を設定 */
        if (chmod(dst_path, st.st_mode & 07777) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        return cplat_internal_error_report_success(detail_out);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wsrc_path = NULL;
        wchar_t *wdst_path = NULL;
        PSECURITY_DESCRIPTOR psd = NULL;
        PSID owner = NULL;
        PSID group = NULL;
        PACL dacl = NULL;
        PSECURITY_DESCRIPTOR dst_sd = NULL;
        PSID dst_owner = NULL;
        PSID dst_group = NULL;
        SECURITY_DESCRIPTOR_CONTROL control = 0U;
        DWORD revision = 0U;
        SECURITY_INFORMATION set_info;
        DWORD result;
        int ret;

        ret = cplat_internal_native_path_from_utf8(src_path, &wsrc_path, detail_out);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = cplat_internal_native_path_from_utf8(dst_path, &wdst_path, detail_out);
        if (ret != CPLAT_OK)
        {
            cplat_free(wsrc_path);
            return ret;
        }

        /*
         * 引き継ぎ元の所有者、グループ、DACL を取得する。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getnamedsecurityinfow
         */
        result = GetNamedSecurityInfoW(wsrc_path, SE_FILE_OBJECT,
                                       OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION |
                                           DACL_SECURITY_INFORMATION,
                                       &owner, &group, &dacl, NULL, &psd);
        if (result == ERROR_SUCCESS && !GetSecurityDescriptorControl(psd, &control, &revision))
        {
            result = GetLastError();
            (void)LocalFree(psd);
            psd = NULL;
        }
        if (result != ERROR_SUCCESS)
        {
            cplat_free(wsrc_path);
            cplat_free(wdst_path);

            if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND)
            {
                return cplat_internal_error_report_errno(detail_out, ENOENT);
            }
            else if (result == ERROR_ACCESS_DENIED)
            {
                return cplat_internal_error_report_errno(detail_out, EACCES);
            }

            return cplat_internal_error_report_windows_error(detail_out, result);
        }

        /*
         * 引き継ぎ先に所有者、グループ、DACL を設定する。
         * 継承の保護の有無も引き継ぐ。指定しないと、引き継ぎ先の親ディレクトリから継承する ACE が加わり、
         * 引き継ぎ元と読める利用者が変わるためである。
         * 所有者とグループは、引き継ぎ先と異なる場合だけ指定する。同じ値でも指定すると WRITE_OWNER の権利が要り、
         * 実行ユーザーに変更 (M) の権利しかないディレクトリでは拒否されるためである。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-setnamedsecurityinfow
         */
        set_info = DACL_SECURITY_INFORMATION;
        result = GetNamedSecurityInfoW(wdst_path, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION,
                                       &dst_owner, &dst_group, NULL, NULL, &dst_sd);
        if (result != ERROR_SUCCESS)
        {
            LocalFree(psd);
            cplat_free(wsrc_path);
            cplat_free(wdst_path);

            if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND)
            {
                return cplat_internal_error_report_errno(detail_out, ENOENT);
            }
            else if (result == ERROR_ACCESS_DENIED)
            {
                return cplat_internal_error_report_errno(detail_out, EACCES);
            }

            return cplat_internal_error_report_windows_error(detail_out, result);
        }

        if (owner != NULL && (dst_owner == NULL || !EqualSid(owner, dst_owner)))
        {
            set_info |= OWNER_SECURITY_INFORMATION;
        }

        if (group != NULL && (dst_group == NULL || !EqualSid(group, dst_group)))
        {
            set_info |= GROUP_SECURITY_INFORMATION;
        }

        LocalFree(dst_sd);
        set_info |= ((control & SE_DACL_PROTECTED) != 0U) ? PROTECTED_DACL_SECURITY_INFORMATION
                                                          : UNPROTECTED_DACL_SECURITY_INFORMATION;
        result = SetNamedSecurityInfoW(wdst_path, SE_FILE_OBJECT, set_info, owner, group, dacl, NULL);
        if (result != ERROR_SUCCESS)
        {
            LocalFree(psd);
            cplat_free(wsrc_path);
            cplat_free(wdst_path);

            if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND)
            {
                return cplat_internal_error_report_errno(detail_out, ENOENT);
            }
            else if (result == ERROR_ACCESS_DENIED)
            {
                return cplat_internal_error_report_errno(detail_out, EACCES);
            }
            else if (result == ERROR_NOT_SUPPORTED)
            {
                return cplat_internal_error_report_errno(detail_out, ENOTSUP);
            }

            return cplat_internal_error_report_windows_error(detail_out, result);
        }

        LocalFree(psd);
        cplat_free(wsrc_path);
        cplat_free(wdst_path);

        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}
