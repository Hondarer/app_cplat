/**
 *******************************************************************************
 *  @file           temp_file_windows.c
 *  @brief          Windows の一時ファイルの作成を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/26
 *  @version        1.0.0
 *
 *  乱数の名前と CreateFileW の CREATE_NEW による一時ファイルの作成を実装します。\n
 *  Linux では空の翻訳単位になります。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/macro.h>
#include <cplat/crt/temp_file_internal.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/char_code.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/base/windows_sdk.h>
    #include <cplat/crt/native_path.h>
    #include <cplat/crt/temp_dir_internal.h>
    #include <cplat/crypto/random.h>

    #include <errno.h>
    #include <stdint.h>
    #include <string.h>
    #include <wchar.h>

    /* 名前に用いる乱数の大きさ [byte]。16 進表記で 2 倍の文字数になる。 */
    #define TEMP_FILE_RANDOM_SIZE 8U

    /* 名前の乱数部の長さ [wchar_t] (終端 NUL を含まない)。 */
    #define TEMP_FILE_RANDOM_WCHAR_LEN (TEMP_FILE_RANDOM_SIZE * 2U)

    /* 拡張パスの接頭辞の長さの上限 [wchar_t] (終端 NUL を含まない。`\\?\UNC\` の 8 文字)。 */
    #define TEMP_FILE_EXTENDED_PREFIX_MAX_WCHAR_LEN 8U

    /* 拡張パスの接頭辞を格納する容量の上限 [wchar_t] (終端 NUL を含む)。 */
    #define TEMP_FILE_EXTENDED_PREFIX_MAX_WCHAR_COUNT (TEMP_FILE_EXTENDED_PREFIX_MAX_WCHAR_LEN + 1U)

/**
 *  @brief          接頭辞のうち、名前に採用する長さを数えます。
 *  @param[in]      prefix 接頭辞。NULL 可。
 *  @return         先頭から最大 `CPLAT_INTERNAL_TEMP_FILE_PREFIX_MAX_CHAR_COUNT` 文字の長さ [wchar_t] を返します。
 *                  @p prefix が NULL の場合は 0 を返します。
 *
 *  上位と下位のサロゲートの組は 1 文字として数え、組の途中で切りません。
 *  戻り値は `CPLAT_INTERNAL_TEMP_FILE_PREFIX_MAX_CHAR_COUNT * 2` 以下です。
 */
static size_t count_prefix_chars(const wchar_t *prefix);

/**
 *  @brief          パスの区切りの '/' を '\\' へそろえます。
 *  @param[in,out]  path 対象のパス (NUL 終端)。
 *
 *  @details        拡張パスの接頭辞を付けたパスは OS が区切りを変換しないため、接頭辞を付ける前にそろえます。
 */
static void normalize_separators(wchar_t *path);

/**
 *  @brief          完全なパスの長さから、前置する拡張パスの接頭辞を選びます。
 *  @param[in]      dir            区切りを '\\' へそろえた一時ディレクトリ。
 *  @param[in]      full_wchar_len 接頭辞を付けない場合の完全なパスの長さ (NUL を含まない) [wchar_t]。
 *  @param[out]     skip_out       @p dir の先頭から読み飛ばす文字数の格納先。
 *  @return         前置する接頭辞を返します。付けない場合は空文字列を返します。
 *
 *  @details        UNC のパス (`\\server\...`) は先頭の `\\` を除いて `\\?\UNC\server\...` の形にするため、@p skip_out に 2 を格納します。
 */
static const wchar_t *select_extended_prefix(const wchar_t *dir, size_t full_wchar_len, size_t *skip_out);

/**
 *  @brief          乱数のバイト列を、小文字の 16 進表記で書き込みます。
 *  @param[out]     dest         書き込み先。`TEMP_FILE_RANDOM_WCHAR_LEN` 文字の領域が必要です (NUL は書き込まない)。
 *  @param[in]      random_data  `TEMP_FILE_RANDOM_SIZE` バイトの乱数。
 */
static void write_random_name(wchar_t *dest, const uint8_t *random_data);

/* ファイル名の末尾に付ける拡張子。 */
static const wchar_t s_temp_file_suffix[] = L".tmp";

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_create_temp_file_w(const wchar_t *prefix, wchar_t **path_out, cplat_error *detail_out)
{
    const size_t suffix_chars = (CPLAT_COUNTOF(s_temp_file_suffix)) - 1U;
    wchar_t *dir = NULL;
    wchar_t *path;
    const wchar_t *extended_prefix;
    size_t dir_wchar_len = 0U;
    size_t prefix_chars;
    size_t separator_chars;
    size_t extended_chars;
    size_t skip_chars = 0U;
    size_t full_wchar_len;
    size_t capacity;
    size_t name_offset;
    DWORD last_error = ERROR_FILE_EXISTS;
    int attempt;
    int rc;

    if (path_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    *path_out = NULL;

    /*
     * GetTempPath2W / GetTempPathW の実行時選択と十分な領域の確保を内部の共通関数へ集約する。
     * GetTempFileNameW はディレクトリ部が MAX_PATH - 14 文字を超えると失敗し、出力先も MAX_PATH 文字に
     * 限られるため使わず、名前を乱数で作って CREATE_NEW で作成する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettempfilenamew
     */
    rc = cplat_internal_get_temp_dir_w(&dir, &dir_wchar_len, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    normalize_separators(dir);

    prefix_chars = count_prefix_chars(prefix);
    separator_chars = (dir_wchar_len > 0U && dir[dir_wchar_len - 1U] != L'\\') ? 1U : 0U;

    /* 一時ディレクトリの長さは OS の拡張パスの上限 (32767 文字) で抑えられるが、加算の桁あふれを念のため防ぐ。 */
    if (dir_wchar_len > ((SIZE_MAX / sizeof(wchar_t)) - (TEMP_FILE_EXTENDED_PREFIX_MAX_WCHAR_COUNT +
                                                         (CPLAT_INTERNAL_TEMP_FILE_PREFIX_MAX_CHAR_COUNT * 2U) +
                                                         TEMP_FILE_RANDOM_WCHAR_LEN + suffix_chars + 1U)))
    {
        cplat_free(dir);
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    full_wchar_len = dir_wchar_len + separator_chars + prefix_chars + TEMP_FILE_RANDOM_WCHAR_LEN + suffix_chars;

    /*
     * Win32 のファイル API は、拡張パスの接頭辞 (\\?\) のないパスを MAX_PATH 文字 (終端 NUL を含む) に制限する。
     * 共通の変換 (native_path.h) と同じしきい値 (248 文字) で、一時ディレクトリが長い場合だけ接頭辞を付ける。
     * see: https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation
     */
    extended_prefix = select_extended_prefix(dir, full_wchar_len, &skip_chars);
    extended_chars = wcslen(extended_prefix);

    capacity = extended_chars + (full_wchar_len - skip_chars) + 1U;
    path = (wchar_t *)cplat_malloc(capacity * sizeof(wchar_t));
    if (path == NULL)
    {
        cplat_free(dir);
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    name_offset = 0U;
    memcpy(path + name_offset, extended_prefix, extended_chars * sizeof(wchar_t));
    name_offset += extended_chars;
    memcpy(path + name_offset, dir + skip_chars, (dir_wchar_len - skip_chars) * sizeof(wchar_t));
    name_offset += dir_wchar_len - skip_chars;

    if (separator_chars != 0U)
    {
        path[name_offset] = L'\\';
        name_offset += 1U;
    }

    if (prefix_chars != 0U)
    {
        memcpy(path + name_offset, prefix, prefix_chars * sizeof(wchar_t));
        name_offset += prefix_chars;
    }

    cplat_free(dir);

    for (attempt = 0; attempt < CPLAT_INTERNAL_TEMP_FILE_ATTEMPT_MAX; ++attempt)
    {
        uint8_t random_data[TEMP_FILE_RANDOM_SIZE];
        HANDLE handle;

        rc = cplat_random_bytes(random_data, sizeof(random_data));
        if (rc != CPLAT_OK)
        {
            cplat_free(path);
            return cplat_internal_error_report_errno_as(detail_out, EIO, rc);
        }

        write_random_name(path + name_offset, random_data);
        memcpy(path + name_offset + TEMP_FILE_RANDOM_WCHAR_LEN, s_temp_file_suffix, sizeof(s_temp_file_suffix));

        /*
         * CREATE_NEW は同じ名前のファイルがある場合に失敗するため、ほかのプロセスが作ったファイルを開いたり
         * 切り詰めたりしない。呼び出し元が後で開き直せるよう、共有のモードはすべて許す。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew
         */
        handle = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                             CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (handle != INVALID_HANDLE_VALUE)
        {
            /* 空のファイルの作成は済んでおり、閉じる処理が失敗しても作成の結果は変わらないため、戻り値は明示的に破棄する。 */
            (void)CloseHandle(handle);
            *path_out = path;
            return cplat_internal_error_report_success(detail_out);
        }

        last_error = GetLastError();
        if (last_error != ERROR_FILE_EXISTS && last_error != ERROR_ALREADY_EXISTS)
        {
            cplat_free(path);
            return cplat_internal_error_report_windows_error(detail_out, last_error);
        }
    }

    cplat_free(path);

    return cplat_internal_error_report_windows_error(detail_out, last_error);
}

/* Doxygen コメントは、宣言に記載 */

static size_t count_prefix_chars(const wchar_t *prefix)
{
    size_t wchar_len = 0U;
    size_t chars = 0U;

    if (prefix == NULL)
    {
        return 0U;
    }

    while (chars < CPLAT_INTERNAL_TEMP_FILE_PREFIX_MAX_CHAR_COUNT && prefix[wchar_len] != L'\0')
    {
        const unsigned int unit = (unsigned int)prefix[wchar_len];
        const unsigned int next = (unsigned int)prefix[wchar_len + 1U];

        /* 上位サロゲートに下位サロゲートが続く場合は、組を 1 文字として扱う。 */
        if (unit >= CPLAT_UTF16_HIGH_SURROGATE_MIN && unit <= CPLAT_UTF16_HIGH_SURROGATE_MAX &&
            next >= CPLAT_UTF16_LOW_SURROGATE_MIN && next <= CPLAT_UTF16_LOW_SURROGATE_MAX)
        {
            wchar_len += 2U;
        }
        else
        {
            ++wchar_len;
        }

        ++chars;
    }

    return wchar_len;
}

/* Doxygen コメントは、宣言に記載 */

static void normalize_separators(wchar_t *path)
{
    for (wchar_t *p = path; *p != L'\0'; ++p)
    {
        if (*p == L'/')
        {
            *p = L'\\';
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static const wchar_t *select_extended_prefix(const wchar_t *dir, const size_t full_wchar_len, size_t *skip_out)
{
    *skip_out = 0U;

    if (full_wchar_len < (size_t)CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD)
    {
        return L"";
    }

    if (dir[0] == L'\\' && dir[1] == L'\\')
    {
        /* すでに拡張パス (\\?\) またはデバイスのパス (\\.\) であれば、そのまま使う。 */
        if ((dir[2] == L'?' || dir[2] == L'.') && dir[3] == L'\\')
        {
            return L"";
        }

        *skip_out = 2U;
        return L"\\\\?\\UNC\\";
    }

    return L"\\\\?\\";
}

/* Doxygen コメントは、宣言に記載 */

static void write_random_name(wchar_t *dest, const uint8_t *random_data)
{
    static const wchar_t hex_digits[] = L"0123456789abcdef";
    size_t i;

    for (i = 0U; i < TEMP_FILE_RANDOM_SIZE; ++i)
    {
        dest[i * 2U] = hex_digits[(random_data[i] >> 4U) & 0x0FU];
        dest[(i * 2U) + 1U] = hex_digits[random_data[i] & 0x0FU];
    }
}

#endif /* PLATFORM_WINDOWS */
