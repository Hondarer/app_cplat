/**
 *******************************************************************************
 *  @file           path_disk_space.c
 *  @brief          パスがあるディスクの容量と空き容量を取得する API を実装します。
 *******************************************************************************
 */

#include <cplat/crt/path.h>
#include <cplat/base/error_internal.h>
#include <cplat/base/result.h>

#include <errno.h>
#include <stdint.h>

#if defined(PLATFORM_LINUX)
    #include <sys/statvfs.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <cplat/crt/native_path.h>
    #include <cplat/crt/stdlib.h>
    #include <string.h>
    #include <wchar.h>
#endif /* PLATFORM_ */

static int query_disk_space(const char *path, cplat_disk_space *space_out, cplat_error *detail_out);
#if defined(PLATFORM_LINUX)
static uint64_t multiply_saturated(uint64_t count, uint64_t unit);
#elif defined(PLATFORM_WINDOWS)
static int query_directory_path(const char *path, wchar_t **wdirectory_out, cplat_error *detail_out);
static void truncate_to_parent(wchar_t *wpath);
static wchar_t *duplicate_with_trailing_separator(const wchar_t *wpath);
static int is_separator(wchar_t character);
#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

int cplat_path_get_disk_space(const char *path, cplat_disk_space *space_out, cplat_error *detail_out)
{
    cplat_disk_space space;
    int ret;

    if (path == NULL || path[0] == '\0' || space_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    ret = query_disk_space(path, &space, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    *space_out = space;

    return cplat_internal_error_report_success(detail_out);
}

/*
 * OS へ照会し、成功した場合だけ *space_out に格納して CPLAT_OK を返す。
 * 失敗した場合は、結果コードを返し、OS のエラー値を detail_out に記録する。
 */
static int query_disk_space(const char *path, cplat_disk_space *space_out, cplat_error *detail_out)
{
#if defined(PLATFORM_LINUX)
    struct statvfs status;

    /*
     * ブロック数の単位は f_bsize ではなく f_frsize である。
     * f_bavail は、特権を持たないプロセスが使えるブロック数である。
     * see: https://man7.org/linux/man-pages/man3/statvfs.3.html
     */
    if (statvfs(path, &status) != 0)
    {
        const int errno_value = errno;

        /* 途中の要素がディレクトリでない場合 (ENOTDIR) も、そのパスの実体はない。 */
        if (errno_value == ENOTDIR)
        {
            return cplat_internal_error_report_errno_as(detail_out, errno_value, CPLAT_ERR_NOT_FOUND);
        }

        return cplat_internal_error_report_errno(detail_out, errno_value);
    }

    space_out->total_size = multiply_saturated((uint64_t)status.f_blocks, (uint64_t)status.f_frsize);
    space_out->free_size = multiply_saturated((uint64_t)status.f_bfree, (uint64_t)status.f_frsize);
    space_out->available_size = multiply_saturated((uint64_t)status.f_bavail, (uint64_t)status.f_frsize);

    return CPLAT_OK;
#elif defined(PLATFORM_WINDOWS)
    wchar_t *wdirectory = NULL;
    ULARGE_INTEGER available;
    ULARGE_INTEGER total;
    ULARGE_INTEGER total_free;
    int ret;

    ret = query_directory_path(path, &wdirectory, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    /*
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw
     */
    if (!GetDiskFreeSpaceExW(wdirectory, &available, &total, &total_free))
    {
        const DWORD error_code = GetLastError();

        cplat_free(wdirectory);

        return cplat_internal_error_report_windows_error(detail_out, (unsigned long)error_code);
    }

    cplat_free(wdirectory);

    space_out->total_size = (uint64_t)total.QuadPart;
    space_out->free_size = (uint64_t)total_free.QuadPart;
    space_out->available_size = (uint64_t)available.QuadPart;

    return CPLAT_OK;
#endif /* PLATFORM_ */
}

#if defined(PLATFORM_LINUX)
/*
 * ブロック数と大きさを掛ける。64 ビットに収まらない場合は UINT64_MAX を返す。
 */
static uint64_t multiply_saturated(const uint64_t count, const uint64_t unit)
{
    if (unit != 0U && count > UINT64_MAX / unit)
    {
        return UINT64_MAX;
    }

    return count * unit;
}
#elif defined(PLATFORM_WINDOWS)
/*
 * GetDiskFreeSpaceExW() へ渡すディレクトリのパスを作る。パスがファイルを指す場合は、親のディレクトリにする。
 * 成功した場合は、*wdirectory_out を cplat_free() で解放する。
 */
static int query_directory_path(const char *path, wchar_t **wdirectory_out, cplat_error *detail_out)
{
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    wchar_t *wpath = NULL;
    wchar_t *wdirectory;
    int ret;

    ret = cplat_internal_native_path_from_utf8(path, &wpath, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (!GetFileAttributesExW(wpath, GetFileExInfoStandard, &attributes))
    {
        const DWORD error_code = GetLastError();

        cplat_free(wpath);

        return cplat_internal_error_report_windows_error(detail_out, (unsigned long)error_code);
    }

    if ((attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U)
    {
        truncate_to_parent(wpath);
    }

    wdirectory = duplicate_with_trailing_separator(wpath);
    cplat_free(wpath);

    if (wdirectory == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    *wdirectory_out = wdirectory;

    return CPLAT_OK;
}

/*
 * ファイルのパスを、その場で親のディレクトリのパスにする。最後の区切りは残す。
 * 区切りがない場合は、カレント ディレクトリ (`.`、ドライブ相対パスでは `C:.`) にする。
 */
static void truncate_to_parent(wchar_t *wpath)
{
    size_t wpath_len = wcslen(wpath);

    while (wpath_len > 0U && !is_separator(wpath[wpath_len - 1U]))
    {
        wpath_len--;
    }

    if (wpath_len > 0U)
    {
        wpath[wpath_len] = L'\0';
        return;
    }

    /* ファイル名は 1 文字以上あるため、`.` と終端は元の文字列の範囲に収まる。 */
    if (wpath[0] != L'\0' && wpath[1] == L':')
    {
        wpath_len = 2U;
    }

    wpath[wpath_len] = L'.';
    wpath[wpath_len + 1U] = L'\0';
}

/*
 * パスを複製する。区切りで始まるパスは、末尾に区切りがなければ補う。確保に失敗した場合は NULL を返す。
 * GetDiskFreeSpaceExW() は、共有フォルダーのパスの末尾に `\` を求める。
 * ドライブ文字で始まるパスには補わない。`C:` (そのドライブのカレント ディレクトリ) の意味が変わるためである。
 * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw
 */
static wchar_t *duplicate_with_trailing_separator(const wchar_t *wpath)
{
    const size_t wpath_len = wcslen(wpath);
    wchar_t *copy = (wchar_t *)cplat_malloc((wpath_len + 2U) * sizeof(wchar_t));

    if (copy == NULL)
    {
        return NULL;
    }

    (void)memcpy(copy, wpath, (wpath_len + 1U) * sizeof(wchar_t));

    if (wpath_len > 0U && is_separator(wpath[0]) && !is_separator(wpath[wpath_len - 1U]))
    {
        copy[wpath_len] = L'\\';
        copy[wpath_len + 1U] = L'\0';
    }

    return copy;
}

/*
 * パスの区切りかを判定する。区切りなら 0 以外を返す。
 */
static int is_separator(const wchar_t character)
{
    return character == L'\\' || character == L'/';
}
#endif /* PLATFORM_ */
