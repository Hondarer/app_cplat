/**
 *******************************************************************************
 *  @file           file_api.c
 *  @brief          ファイルとパイプに関する Win32 API の UTF-8 ラッパーを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/06/09
 *  @version        1.0.0
 *
 *  CreateFileU / CreateNamedPipeU / GetModuleFileNameU を実装します。\n
 *  Linux では空の翻訳単位になります。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/macro.h>
#include <cplat/win32/win32.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/crt/path.h>
    #include <cplat/crt/utf8.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/win32/wchar_conv_internal.h>
    #include <limits.h>
    #include <string.h>
    #include <wchar.h>

static_assert(PLATFORM_LONG_PATH_WCHAR_COUNT > PLATFORM_PATH_WCHAR_COUNT,
              "long path buffer must exceed PLATFORM_PATH_WCHAR_COUNT");

/** ボリューム名を受ける配列の要素数 [wchar_t] (終端 NUL を含む)。 */
    #define FILE_API_VOLUME_NAME_WCHAR_COUNT (MAX_PATH + 1U)

/** ファイル システム名を受ける配列の要素数 [wchar_t] (終端 NUL を含む)。 */
    #define FILE_API_FILE_SYSTEM_NAME_WCHAR_COUNT (MAX_PATH + 1U)

static int copy_wstr_as_utf8(char *utf8_buf, const DWORD size, const wchar_t *wtext);

/* Doxygen コメントは、宣言に記載 */

HANDLE CreateFileU(const char *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                   LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes,
                   HANDLE hTemplateFile)
{
    HANDLE result;
    wchar_t *wpath = NULL;
    int rc;

    rc = cplat_utf8_to_wstr_alloc(&wpath, lpFileName);
    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return INVALID_HANDLE_VALUE;
    }

    result = CreateFileW(wpath, dwDesiredAccess, dwShareMode, lpSecurityAttributes, dwCreationDisposition,
                         dwFlagsAndAttributes, hTemplateFile);
    cplat_internal_win32_free_keep_last_error(wpath);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

HANDLE CreateNamedPipeU(const char *lpName, DWORD dwOpenMode, DWORD dwPipeMode, DWORD nMaxInstances,
                        DWORD nOutBufferSize, DWORD nInBufferSize, DWORD nDefaultTimeOut,
                        LPSECURITY_ATTRIBUTES lpSecurityAttributes)
{
    HANDLE result;
    wchar_t *wname = NULL;
    int rc;

    rc = cplat_utf8_to_wstr_alloc(&wname, lpName);
    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return INVALID_HANDLE_VALUE;
    }

    result = CreateNamedPipeW(wname, dwOpenMode, dwPipeMode, nMaxInstances, nOutBufferSize, nInBufferSize,
                              nDefaultTimeOut, lpSecurityAttributes);
    cplat_internal_win32_free_keep_last_error(wname);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

DWORD GetModuleFileNameU(HMODULE hModule, char *lpFilename, DWORD nSize)
{
    wchar_t *wbuf;
    DWORD wlen;
    char *utf8 = NULL;
    size_t utf8_len;
    DWORD written;
    int rc;

    if (lpFilename == NULL || nSize == 0U)
    {
        cplat_internal_win32_set_last_error_from_result(CPLAT_ERR_INVALID_ARGUMENT);
        return 0U;
    }

    wbuf = (wchar_t *)cplat_malloc((size_t)PLATFORM_LONG_PATH_WCHAR_COUNT * sizeof(wchar_t));
    if (wbuf == NULL)
    {
        cplat_internal_win32_set_last_error_from_result(CPLAT_ERR_OUT_OF_MEMORY);
        return 0U;
    }

    wlen = GetModuleFileNameW(hModule, wbuf, (DWORD)PLATFORM_LONG_PATH_WCHAR_COUNT);
    if (wlen == 0U || wlen >= (DWORD)PLATFORM_LONG_PATH_WCHAR_COUNT)
    {
        /* 解放が最終エラーを変えても、GetModuleFileNameW() の最終エラーを呼び出し元へ伝えます。 */
        cplat_internal_win32_free_keep_last_error(wbuf);
        return 0U;
    }

    wbuf[wlen] = L'\0';

    /* パス区切り文字は正規化せず、UTF-16 の最終エラーを厳密に分類します。 */
    rc = cplat_wstr_to_utf8_alloc(&utf8, wbuf);
    cplat_internal_win32_free_keep_last_error(wbuf);

    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return 0U;
    }

    utf8_len = strlen(utf8);
    if (utf8_len >= (size_t)nSize)
    {
        size_t keep = cplat_internal_utf8_trimmed_length(utf8, (size_t)nSize - 1U);

        memcpy(lpFilename, utf8, keep);
        lpFilename[keep] = '\0';
        cplat_internal_win32_free_keep_last_error(utf8);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return nSize;
    }

    memcpy(lpFilename, utf8, utf8_len + 1U);
    written = (DWORD)utf8_len;
    cplat_internal_win32_free_keep_last_error(utf8);

    return written;
}

/* Doxygen コメントは、宣言に記載 */

BOOL WriteConsoleU(HANDLE hConsoleOutput, const char *lpBuffer, DWORD nNumberOfCharsToWrite,
                   LPDWORD lpNumberOfCharsWritten, LPVOID lpReserved)
{
    BOOL result;
    int wcount = 0;
    wchar_t *wtext = NULL;
    DWORD wwritten = 0U;
    int rc;

    if (lpNumberOfCharsWritten != NULL)
    {
        *lpNumberOfCharsWritten = 0U;
    }

    if (lpBuffer == NULL || nNumberOfCharsToWrite > (DWORD)INT_MAX)
    {
        cplat_internal_win32_set_last_error_from_result(CPLAT_ERR_INVALID_ARGUMENT);
        return FALSE;
    }

    if (nNumberOfCharsToWrite == 0U)
    {
        return WriteConsoleW(hConsoleOutput, L"", 0U, &wwritten, lpReserved);
    }

    /*
     * 入力は NUL 終端とは限らず、途中に NUL を含み得るため、バイト数を直接指定して変換する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar
     */
    rc = cplat_internal_utf8_to_wide_n(&wtext, &wcount, lpBuffer, (int)nNumberOfCharsToWrite);
    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return FALSE;
    }

    result = WriteConsoleW(hConsoleOutput, wtext, (DWORD)wcount, &wwritten, lpReserved);

    /*
     * WriteConsoleW() は、書き込んだ UTF-16 の単位数を返す。
     * UTF-16 の単位数と UTF-8 のバイト数は比例しないため、書き込んだ単位数からバイト数を換算せず、
     * 部分書き込みでは 0 を格納する。
     * see: https://learn.microsoft.com/en-us/windows/console/writeconsole
     */
    if (result && lpNumberOfCharsWritten != NULL && wwritten == (DWORD)wcount)
    {
        *lpNumberOfCharsWritten = nNumberOfCharsToWrite;
    }

    cplat_internal_win32_free_keep_last_error(wtext);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

BOOL GetVolumePathNameU(const char *lpszFileName, char *lpszVolumePathName, DWORD cchBufferLength)
{
    wchar_t *wpath = NULL;
    wchar_t *wroot = NULL;
    DWORD wroot_cap;
    int rc;

    /*
     * GetVolumePathNameW() と同じく、出力先は必須とする。GetVolumeInformationU() の省略できる出力向けの
     * copy_wstr_as_utf8() は NULL とサイズ 0 で何もせず成功するため、先に検査する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumepathnamew
     */
    if (lpszVolumePathName == NULL || cchBufferLength == 0U)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    rc = cplat_utf8_to_wstr_alloc(&wpath, lpszFileName);
    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return FALSE;
    }

    /* ボリューム ルートの長さは入力パスの長さを超えないため、入力の長さに基づいて確保する。 */
    wroot_cap = (DWORD)(wcslen(wpath) + 1U);
    if (wroot_cap < (DWORD)(MAX_PATH + 1U))
    {
        wroot_cap = (DWORD)(MAX_PATH + 1U);
    }

    wroot = (wchar_t *)cplat_malloc((size_t)wroot_cap * sizeof(wchar_t));
    if (wroot == NULL)
    {
        cplat_internal_win32_free_keep_last_error(wpath);
        cplat_internal_win32_set_last_error_from_result(CPLAT_ERR_OUT_OF_MEMORY);
        return FALSE;
    }

    if (!GetVolumePathNameW(wpath, wroot, wroot_cap))
    {
        cplat_internal_win32_free_keep_last_error(wroot);
        cplat_internal_win32_free_keep_last_error(wpath);
        return FALSE;
    }

    cplat_internal_win32_free_keep_last_error(wpath);

    rc = copy_wstr_as_utf8(lpszVolumePathName, cchBufferLength, wroot);
    cplat_internal_win32_free_keep_last_error(wroot);

    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return FALSE;
    }

    return TRUE;
}

/* Doxygen コメントは、宣言に記載 */

BOOL GetVolumeInformationU(const char *lpRootPathName, char *lpVolumeNameBuffer, DWORD nVolumeNameSize,
                           LPDWORD lpVolumeSerialNumber, LPDWORD lpMaximumComponentLength, LPDWORD lpFileSystemFlags,
                           char *lpFileSystemNameBuffer, DWORD nFileSystemNameSize)
{
    wchar_t *wroot = NULL;
    wchar_t wvolume[FILE_API_VOLUME_NAME_WCHAR_COUNT];
    wchar_t wfs[FILE_API_FILE_SYSTEM_NAME_WCHAR_COUNT];
    int rc = CPLAT_OK;

    if (lpRootPathName != NULL)
    {
        rc = cplat_utf8_to_wstr_alloc(&wroot, lpRootPathName);
        if (rc != CPLAT_OK)
        {
            cplat_internal_win32_set_last_error_from_result(rc);
            return FALSE;
        }
    }

    wvolume[0] = L'\0';
    wfs[0] = L'\0';

    if (!GetVolumeInformationW(wroot, wvolume, (DWORD)(CPLAT_COUNTOF(wvolume)), lpVolumeSerialNumber,
                               lpMaximumComponentLength, lpFileSystemFlags, wfs, (DWORD)(CPLAT_COUNTOF(wfs))))
    {
        cplat_internal_win32_free_keep_last_error(wroot);
        return FALSE;
    }

    cplat_internal_win32_free_keep_last_error(wroot);

    rc = copy_wstr_as_utf8(lpVolumeNameBuffer, nVolumeNameSize, wvolume);
    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return FALSE;
    }

    rc = copy_wstr_as_utf8(lpFileSystemNameBuffer, nFileSystemNameSize, wfs);
    if (rc != CPLAT_OK)
    {
        cplat_internal_win32_set_last_error_from_result(rc);
        return FALSE;
    }

    return TRUE;
}

/*
 * UTF-16 文字列を UTF-8 へ変換して固定長バッファーへ書き込みます。
 * utf8_buf が NULL、または size が 0 のときは CPLAT_OK を返します。
 * 変換に失敗したときは対応する結果コードを返し、収まらないときは CPLAT_ERR_BUFFER_TOO_SMALL を返します。
 */
static int copy_wstr_as_utf8(char *utf8_buf, const DWORD size, const wchar_t *wtext)
{
    char *utf8 = NULL;
    size_t utf8_len;
    int rc;

    if (utf8_buf == NULL || size == 0U)
    {
        return CPLAT_OK;
    }

    rc = cplat_wstr_to_utf8_alloc(&utf8, wtext);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    utf8_len = strlen(utf8);
    if (utf8_len + 1U > (size_t)size)
    {
        cplat_internal_win32_free_keep_last_error(utf8);
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(utf8_buf, utf8, utf8_len + 1U);
    cplat_internal_win32_free_keep_last_error(utf8);

    return CPLAT_OK;
}

#endif /* PLATFORM_WINDOWS */
