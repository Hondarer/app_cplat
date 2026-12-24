/**
 *******************************************************************************
 *  @file           native_path.c
 *  @brief          UTF-8 のパスを OS へ渡す形へ変える内部 API を実装します。
 *
 *  変換の規則は、内部ヘッダー native_path.h に記載します。\n
 *  Linux では空の翻訳単位になります。
 *
 *******************************************************************************
 */

#include <cplat/crt/native_path.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/path.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/win32/wchar_conv_internal.h>

    #include <errno.h>
    #include <string.h>
    #include <wchar.h>

    /* GetFullPathNameW の長さの照会と取得の間に結果が伸びた場合に、取得をやり直す最大の回数。 */
    #define NATIVE_PATH_FULL_ATTEMPT_MAX 3

    /* 拡張パスの接頭辞 (ドライブのパス)。 */
    #define NATIVE_PATH_DRIVE_PREFIX L"\\\\?\\"

    /* 拡張パスの接頭辞 (共有のパス)。先頭の `\\` をこの接頭辞で置き換える。 */
    #define NATIVE_PATH_UNC_PREFIX L"\\\\?\\UNC\\"

    /* NATIVE_PATH_DRIVE_PREFIX の文字数 [wchar_t]。 */
    #define NATIVE_PATH_DRIVE_PREFIX_LEN 4U

    /* NATIVE_PATH_UNC_PREFIX の文字数 [wchar_t]。 */
    #define NATIVE_PATH_UNC_PREFIX_LEN 8U

    /* 共有のパスの先頭 `\\` の文字数 [wchar_t]。 */
    #define NATIVE_PATH_UNC_LEAD_LEN 2U

/**
 *  @brief          区切り文字 (バックスラッシュまたは `/`) かを判定します。
 *  @param[in]      ch 判定する文字。
 *  @return         区切り文字であれば 1、そうでなければ 0 を返します。
 */
static int is_separator(const wchar_t ch);

/**
 *  @brief          先頭が拡張パスまたはデバイスのパスの接頭辞かを判定します。
 *  @param[in]      wpath 判定するパス (NUL 終端)。
 *  @return         `\\?\...`、`\\.\...`、`//?/...`、`//./...` の形 (区切りは混在してもよい) の場合は 1、
 *                  そうでなければ 0 を返します。
 */
static int is_extended_or_device_path(const wchar_t *wpath);

/**
 *  @brief          パスの区切りの `/` をバックスラッシュへそろえます。
 *  @param[in,out]  wpath 対象のパス (NUL 終端)。
 */
static void normalize_separators(wchar_t *wpath);

/**
 *  @brief          UTF-8 を UTF-16 へ変え、長さの上限を検査します。
 *  @param[in]      utf8_path  変換元のパス。
 *  @param[out]     wide_out   変換したパスの格納先。成功時は cplat_free で解放します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         成功時は CPLAT_OK、失敗時は結果コードを返します。
 */
static int convert_input(const char *utf8_path, wchar_t **wide_out, cplat_error *detail_out);

/**
 *  @brief          `GetFullPathNameW()` で絶対パスを、確保した領域へ求めます。
 *  @param[in]      wide       対象のパス。
 *  @param[out]     full_out   絶対パスの格納先。成功時は cplat_free で解放します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         成功時は CPLAT_OK、失敗時は結果コードを返します。
 */
static int get_full_path_alloc(const wchar_t *wide, wchar_t **full_out, cplat_error *detail_out);

/**
 *  @brief          絶対パスへ拡張パスの接頭辞を付けた領域を作ります。
 *  @param[in]      full       バックスラッシュ区切りの絶対パス。
 *  @param[out]     path_out   接頭辞付きのパスの格納先。成功時は cplat_free で解放します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         成功時は CPLAT_OK、失敗時は結果コードを返します。
 */
static int build_extended_path(const wchar_t *full, wchar_t **path_out, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_native_path_from_utf8(const char *utf8_path, wchar_t **wpath_out, cplat_error *detail_out)
{
    wchar_t *wide = NULL;
    wchar_t *full = NULL;
    wchar_t *extended = NULL;
    int rc;

    if (wpath_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    *wpath_out = NULL;

    if (utf8_path == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    rc = convert_input(utf8_path, &wide, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* 空文字列は絶対化せず、OS の判断に任せる。拡張パスとデバイスのパスは、区切りだけをそろえてそのまま使う。 */
    if (wide[0] == L'\0' || is_extended_or_device_path(wide))
    {
        normalize_separators(wide);
        *wpath_out = wide;
        return cplat_internal_error_report_success(detail_out);
    }

    rc = get_full_path_alloc(wide, &full, detail_out);
    if (rc != CPLAT_OK)
    {
        cplat_free(wide);
        return rc;
    }

    if (wcslen(full) < (size_t)CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD)
    {
        cplat_free(full);
        *wpath_out = wide;
        return cplat_internal_error_report_success(detail_out);
    }

    rc = build_extended_path(full, &extended, detail_out);
    cplat_free(full);
    cplat_free(wide);

    if (rc != CPLAT_OK)
    {
        return rc;
    }

    *wpath_out = extended;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_full_path_from_utf8(const char *utf8_path, wchar_t **wpath_out, cplat_error *detail_out)
{
    wchar_t *wide = NULL;
    wchar_t *full = NULL;
    int rc;

    if (wpath_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    *wpath_out = NULL;

    if (utf8_path == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    rc = convert_input(utf8_path, &wide, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if (is_extended_or_device_path(wide))
    {
        normalize_separators(wide);
        *wpath_out = wide;
        return cplat_internal_error_report_success(detail_out);
    }

    rc = get_full_path_alloc(wide, &full, detail_out);
    cplat_free(wide);

    if (rc != CPLAT_OK)
    {
        return rc;
    }

    *wpath_out = full;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_native_path_to_utf8(char *dest, const size_t dest_size, size_t *count_out, const wchar_t *wpath)
{
    int rc;

    if (dest == NULL || wpath == NULL)
    {
        return cplat_wpath_to_utf8(dest, dest_size, count_out, wpath);
    }

    /* 共有のパスは、`\\?\UNC\` を除いた残りの前に `//` を付けて戻す。`UNC` は大文字と小文字を区別しない。 */
    if (wcsncmp(wpath, NATIVE_PATH_DRIVE_PREFIX, NATIVE_PATH_DRIVE_PREFIX_LEN) == 0 &&
        _wcsnicmp(wpath + NATIVE_PATH_DRIVE_PREFIX_LEN, L"UNC\\", 4U) == 0)
    {
        if (dest_size < 3U)
        {
            if (dest_size > 0U)
            {
                dest[0] = '\0';
            }

            if (count_out != NULL)
            {
                *count_out = 0U;
            }

            return CPLAT_ERR_BUFFER_TOO_SMALL;
        }

        dest[0] = '/';
        dest[1] = '/';
        rc = cplat_wpath_to_utf8(dest + NATIVE_PATH_UNC_LEAD_LEN, dest_size - NATIVE_PATH_UNC_LEAD_LEN, count_out,
                                 wpath + NATIVE_PATH_UNC_PREFIX_LEN);
        if (rc != CPLAT_OK)
        {
            dest[0] = '\0';
            return rc;
        }

        if (count_out != NULL)
        {
            *count_out += NATIVE_PATH_UNC_LEAD_LEN;
        }

        return CPLAT_OK;
    }

    /* ドライブのパスは、接頭辞だけを除く。ドライブ以外の拡張パスは、通常の形で表せないため戻さない。 */
    if (wcsncmp(wpath, NATIVE_PATH_DRIVE_PREFIX, NATIVE_PATH_DRIVE_PREFIX_LEN) == 0 &&
        ((wpath[4] >= L'A' && wpath[4] <= L'Z') || (wpath[4] >= L'a' && wpath[4] <= L'z')) && wpath[5] == L':')
    {
        return cplat_wpath_to_utf8(dest, dest_size, count_out, wpath + NATIVE_PATH_DRIVE_PREFIX_LEN);
    }

    return cplat_wpath_to_utf8(dest, dest_size, count_out, wpath);
}

/* Doxygen コメントは、宣言に記載 */

static int is_separator(const wchar_t ch)
{
    return (ch == L'\\' || ch == L'/') ? 1 : 0;
}

/* Doxygen コメントは、宣言に記載 */

static int is_extended_or_device_path(const wchar_t *wpath)
{
    if (is_separator(wpath[0]) == 0 || is_separator(wpath[1]) == 0)
    {
        return 0;
    }

    if (wpath[2] != L'?' && wpath[2] != L'.')
    {
        return 0;
    }

    return is_separator(wpath[3]);
}

/* Doxygen コメントは、宣言に記載 */

static void normalize_separators(wchar_t *wpath)
{
    for (wchar_t *p = wpath; *p != L'\0'; ++p)
    {
        if (*p == L'/')
        {
            *p = L'\\';
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static int convert_input(const char *utf8_path, wchar_t **wide_out, cplat_error *detail_out)
{
    wchar_t *wide = NULL;
    int rc;

    *wide_out = NULL;

    rc = cplat_utf8_to_wstr_alloc(&wide, utf8_path);
    if (rc != CPLAT_OK)
    {
        return cplat_internal_error_report_errno(detail_out, cplat_internal_errno_from_conv_result(rc, 1));
    }

    /* 終端を含めて PLATFORM_LONG_PATH_WCHAR_COUNT 要素を超えるパスは、OS も扱えない。 */
    if (wcslen(wide) >= (size_t)PLATFORM_LONG_PATH_WCHAR_COUNT)
    {
        cplat_free(wide);
        return cplat_internal_error_report_errno(detail_out, ENAMETOOLONG);
    }

    *wide_out = wide;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int get_full_path_alloc(const wchar_t *wide, wchar_t **full_out, cplat_error *detail_out)
{
    DWORD capacity;
    int attempt;

    *full_out = NULL;

    /*
     * バッファーに NULL と 0 を渡すと、終端を含む必要な要素数が返る。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfullpathnamew
     */
    capacity = GetFullPathNameW(wide, 0U, NULL, NULL);

    for (attempt = 0; attempt < NATIVE_PATH_FULL_ATTEMPT_MAX; ++attempt)
    {
        wchar_t *buffer;
        DWORD written;

        if (capacity == 0U)
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        if (capacity > (DWORD)PLATFORM_LONG_PATH_WCHAR_COUNT)
        {
            return cplat_internal_error_report_errno(detail_out, ENAMETOOLONG);
        }

        buffer = (wchar_t *)cplat_malloc((size_t)capacity * sizeof(wchar_t));
        if (buffer == NULL)
        {
            return cplat_internal_error_report_errno(detail_out, ENOMEM);
        }

        written = GetFullPathNameW(wide, capacity, buffer, NULL);
        if (written == 0U)
        {
            const DWORD error_code = GetLastError();

            cplat_free(buffer);
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        /* 成功時は終端を含まない長さ、容量が足りない場合は終端を含む必要な要素数が返る。 */
        if (written < capacity)
        {
            *full_out = buffer;
            return CPLAT_OK;
        }

        cplat_free(buffer);
        capacity = written;
    }

    return cplat_internal_error_report_errno(detail_out, ENAMETOOLONG);
}

/* Doxygen コメントは、宣言に記載 */

static int build_extended_path(const wchar_t *full, wchar_t **path_out, cplat_error *detail_out)
{
    const wchar_t *prefix = NATIVE_PATH_DRIVE_PREFIX;
    size_t prefix_len = NATIVE_PATH_DRIVE_PREFIX_LEN;
    size_t skip = 0U;
    size_t body_len;
    wchar_t *path;

    *path_out = NULL;

    /* 共有のパスは、先頭の `\\` を `\\?\UNC\` へ置き換える。 */
    if (full[0] == L'\\' && full[1] == L'\\')
    {
        prefix = NATIVE_PATH_UNC_PREFIX;
        prefix_len = NATIVE_PATH_UNC_PREFIX_LEN;
        skip = NATIVE_PATH_UNC_LEAD_LEN;
    }

    body_len = wcslen(full + skip);

    path = (wchar_t *)cplat_malloc((prefix_len + body_len + 1U) * sizeof(wchar_t));
    if (path == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    memcpy(path, prefix, prefix_len * sizeof(wchar_t));
    memcpy(path + prefix_len, full + skip, (body_len + 1U) * sizeof(wchar_t));

    *path_out = path;

    return CPLAT_OK;
}

#endif /* PLATFORM_WINDOWS */
