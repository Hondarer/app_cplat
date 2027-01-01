/**
 *******************************************************************************
 *  @file           temp_dir_windows.c
 *  @brief          Windows の一時ディレクトリ取得を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/24
 *  @version        1.0.0
 *
 *  GetTempPath2W / GetTempPathW による一時ディレクトリの取得を実装します。\n
 *  長いパスを宣言したプロセスでは、OS の関数が 262 文字以上の結果を返せずに戻らなくなるため、
 *  TMP (なければ TEMP) が長い場合は OS の関数を呼ばずに環境変数の値を使います。\n
 *  Linux では空の翻訳単位になります。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/crt/temp_dir_internal.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/base/windows_sdk.h>
    #include <cplat/sync/atomic.h>
    #include <cplat/sync/sync.h>

    #include <errno.h>
    #include <string.h>

/* OS の一時ディレクトリの関数が返せる長さの上限 [wchar_t] (終端 NUL を含まない)。MAX_PATH + 1。 */
    #define TEMP_DIR_OS_RESULT_MAX_WCHAR_LEN ((size_t)MAX_PATH + 1U)

/* GetFullPathNameW の長さの照会と取得の間に結果が伸びた場合に、取得をやり直す最大の回数。 */
    #define TEMP_DIR_FULL_ATTEMPT_MAX 3

/*
 * 環境変数の値と完全なパスを、ヒープを確保せずに受ける領域の要素数 [wchar_t] (終端 NUL を含む)。
 * 終端と末尾の区切りを含めて、OS の関数の返せる長さ (MAX_PATH + 1) を判定できる大きさとする。
 */
    #define TEMP_DIR_STACK_WCHAR_COUNT ((size_t)MAX_PATH + 3U)

static void resolve_temp_path_fn(void);
static DWORD call_temp_path_api(DWORD capacity, LPWSTR buffer);
static int read_env(const wchar_t *name, wchar_t *stack_buffer, DWORD stack_capacity, const wchar_t **value_out,
                    wchar_t **heap_out, cplat_error *detail_out);
static int get_full_path_alloc(const wchar_t *path, wchar_t **full_out, size_t *wchar_len_out, cplat_error *detail_out);
static int get_long_env_temp_dir(wchar_t **dir_out, size_t *wchar_len_out, cplat_error *detail_out);

/*
 * 一時ディレクトリ取得 API の解決状態。s_resolved_fn は関数ポインターであり、ヒープ確保ではない。
 * プロセス終了時に OS が回収するため、内部の後始末の段で解放しない。
 */
static cplat_once_flag s_resolve_once = {CPLAT_ATOMIC_INIT(0)};
static cplat_internal_temp_path_w_fn s_resolved_fn = NULL;
static cplat_internal_temp_path_w_fn s_test_resolver = NULL;

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_temp_dir_set_resolver_for_test(cplat_internal_temp_path_w_fn resolver)
{
    s_test_resolver = resolver;
    s_resolved_fn = NULL;
    cplat_atomic_store_i32(&s_resolve_once.state, 0, CPLAT_MEMORY_ORDER_RELAXED);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_get_temp_dir_w(wchar_t **dir_out, size_t *wchar_len_out, cplat_error *detail_out)
{
    DWORD capacity;
    wchar_t *buffer;
    int attempt;

    if (dir_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    *dir_out = NULL;

    if (wchar_len_out != NULL)
    {
        *wchar_len_out = 0U;
    }

    /*
     * 長いパスを宣言したプロセスでは、TMP が長いと GetTempPath2W / GetTempPathW が戻らない
     * (Windows 10.0.26300 で確認)。OS の関数が返せる長さ (MAX_PATH + 1) を超える場合は、
     * OS の関数を呼ばずに環境変数の値を一時ディレクトリとする。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppath2w
     */
    {
        const int long_rc = get_long_env_temp_dir(dir_out, wchar_len_out, detail_out);

        if (long_rc != CPLAT_OK || *dir_out != NULL)
        {
            return long_rc;
        }
    }

    if (s_test_resolver == NULL)
    {
        cplat_call_once(&s_resolve_once, resolve_temp_path_fn);
    }

    /*
     * GetTempPathW / GetTempPath2W の戻り値は、成功時に NUL を含まない長さ、
     * 容量不足時に必要な長さ (最大 MAX_PATH + 1 = 261) となる。
     * Windows SDK (10.0.26100.0) の fileapi.h が成功を return > 0 && return < BufferLength と
     * 注釈しているため、戻り値が容量と等しい場合も切り詰め (不足) として再確保する。
     * 初回で 261 文字を 1 回で受けられるよう MAX_PATH + 2 要素から始める。
     */
    capacity = (DWORD)(MAX_PATH + 2U);
    buffer = (wchar_t *)cplat_malloc((size_t)capacity * sizeof(wchar_t));
    if (buffer == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    for (attempt = 0; attempt < 3; ++attempt)
    {
        DWORD written = call_temp_path_api(capacity, buffer);
        DWORD next_capacity;
        wchar_t *next_buffer;

        if (written == 0u)
        {
            const DWORD error_code = GetLastError();

            cplat_free(buffer);
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        if (written < capacity)
        {
            buffer[written] = L'\0';
            *dir_out = buffer;

            if (wchar_len_out != NULL)
            {
                *wchar_len_out = (size_t)written;
            }

            return cplat_internal_error_report_success(detail_out);
        }

        if (attempt == 2)
        {
            break;
        }

        next_capacity = written + 1u;
        if (next_capacity < written)
        {
            cplat_free(buffer);
            return cplat_internal_error_report_windows_error_as(detail_out, ERROR_INSUFFICIENT_BUFFER,
                                                                CPLAT_ERR_BUFFER_TOO_SMALL);
        }

        next_buffer = (wchar_t *)cplat_malloc((size_t)next_capacity * sizeof(wchar_t));
        if (next_buffer == NULL)
        {
            cplat_free(buffer);
            return cplat_internal_error_report_errno(detail_out, ENOMEM);
        }

        cplat_free(buffer);
        buffer = next_buffer;
        capacity = next_capacity;
    }

    cplat_free(buffer);

    return cplat_internal_error_report_windows_error_as(detail_out, ERROR_INSUFFICIENT_BUFFER,
                                                        CPLAT_ERR_BUFFER_TOO_SMALL);
}

static void resolve_temp_path_fn(void)
{
    HMODULE kernel32;
    void *symbol = NULL;

    /*
     * GetTempPath2W は Windows 11 / Server 2022 以降、および 2025 年 3 月以降の更新を適用した
     * Windows 10 version 1607 以降で利用できる。同一 OS 版でも更新の有無で関数の有無が変わるため、
     * 実行時に解決し、存在しない場合は GetTempPathW へフォールバックする。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppath2w
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppathw
     */
    kernel32 = GetModuleHandleW(L"kernel32.dll");
    if (kernel32 != NULL)
    {
        symbol = (void *)GetProcAddress(kernel32, "GetTempPath2W");
    }

    s_resolved_fn = (cplat_internal_temp_path_w_fn)symbol;
}

static DWORD call_temp_path_api(DWORD capacity, LPWSTR buffer)
{
    if (s_test_resolver != NULL)
    {
        return s_test_resolver(capacity, buffer);
    }

    if (s_resolved_fn != NULL)
    {
        return s_resolved_fn(capacity, buffer);
    }

    return GetTempPathW(capacity, buffer);
}

/*
 * 環境変数の値を読み出す。値が短い場合は呼び出し元の領域 (stack_buffer、stack_capacity 要素) へ、
 * 長い場合は確保した領域 (*heap_out) へ格納し、*value_out に格納先を設定する。
 * 定義がない場合と空の場合は、CPLAT_OK を返して *value_out を NULL のままにする。
 */
static int read_env(const wchar_t *name, wchar_t *stack_buffer, DWORD stack_capacity, const wchar_t **value_out,
                    wchar_t **heap_out, cplat_error *detail_out)
{
    DWORD capacity = stack_capacity;
    wchar_t *buffer = stack_buffer;
    int attempt;

    *value_out = NULL;
    *heap_out = NULL;

    for (attempt = 0; attempt < TEMP_DIR_FULL_ATTEMPT_MAX; ++attempt)
    {
        /* 成功時は終端を含まない長さ、容量が足りない場合は終端を含む必要な要素数、定義がなければ 0 が返る。 */
        const DWORD written = GetEnvironmentVariableW(name, buffer, capacity);

        if (written == 0U)
        {
            cplat_free(*heap_out);
            *heap_out = NULL;
            return CPLAT_OK;
        }

        if (written < capacity)
        {
            *value_out = buffer;
            return CPLAT_OK;
        }

        cplat_free(*heap_out);
        *heap_out = (wchar_t *)cplat_malloc((size_t)written * sizeof(wchar_t));
        if (*heap_out == NULL)
        {
            return cplat_internal_error_report_errno(detail_out, ENOMEM);
        }

        buffer = *heap_out;
        capacity = written;
    }

    cplat_free(*heap_out);
    *heap_out = NULL;

    return CPLAT_OK;
}

/*
 * GetFullPathNameW で絶対パスを、確保した領域へ求める。
 */
static int get_full_path_alloc(const wchar_t *path, wchar_t **full_out, size_t *wchar_len_out, cplat_error *detail_out)
{
    DWORD capacity;
    int attempt;

    *full_out = NULL;
    *wchar_len_out = 0U;

    /*
     * バッファーに NULL と 0 を渡すと、終端を含む必要な要素数が返る。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfullpathnamew
     */
    capacity = GetFullPathNameW(path, 0U, NULL, NULL);

    for (attempt = 0; attempt < TEMP_DIR_FULL_ATTEMPT_MAX; ++attempt)
    {
        wchar_t *buffer;
        DWORD written;

        if (capacity == 0U)
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        /* 末尾の区切りを付け足す 1 要素を含めて確保する。 */
        buffer = (wchar_t *)cplat_malloc(((size_t)capacity + 1U) * sizeof(wchar_t));
        if (buffer == NULL)
        {
            return cplat_internal_error_report_errno(detail_out, ENOMEM);
        }

        written = GetFullPathNameW(path, capacity, buffer, NULL);
        if (written == 0U)
        {
            const DWORD error_code = GetLastError();

            cplat_free(buffer);
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        if (written < capacity)
        {
            *full_out = buffer;
            *wchar_len_out = (size_t)written;
            return CPLAT_OK;
        }

        cplat_free(buffer);
        capacity = written;
    }

    return cplat_internal_error_report_errno(detail_out, ENAMETOOLONG);
}

/*
 * TMP (定義がなければ TEMP) を完全なパスにし、末尾の区切りを含めた長さが OS の関数の返せる長さを
 * 超える場合に、その値を一時ディレクトリとして返す。
 * 超えない場合と、環境変数の定義がない場合は、CPLAT_OK を返して *dir_out を NULL のままにする。
 * 短い場合はヒープを確保しない (OS の関数の経路の確保の回数を変えないため)。
 */
static int get_long_env_temp_dir(wchar_t **dir_out, size_t *wchar_len_out, cplat_error *detail_out)
{
    wchar_t value_stack[TEMP_DIR_STACK_WCHAR_COUNT];
    wchar_t full_stack[TEMP_DIR_STACK_WCHAR_COUNT];
    const wchar_t *value = NULL;
    wchar_t *value_heap = NULL;
    wchar_t *full = NULL;
    size_t full_wchar_len;
    size_t total;
    DWORD written;
    int rc;

    /* GetTempPath2W / GetTempPathW と同じく、TMP、TEMP の順に調べる。 */
    rc = read_env(L"TMP", value_stack, (DWORD)TEMP_DIR_STACK_WCHAR_COUNT, &value, &value_heap, detail_out);
    if (rc == CPLAT_OK && value == NULL)
    {
        rc = read_env(L"TEMP", value_stack, (DWORD)TEMP_DIR_STACK_WCHAR_COUNT, &value, &value_heap, detail_out);
    }

    if (rc != CPLAT_OK || value == NULL)
    {
        return rc;
    }

    written = GetFullPathNameW(value, (DWORD)TEMP_DIR_STACK_WCHAR_COUNT, full_stack, NULL);
    if (written == 0U)
    {
        /* 完全なパスにできない値は、OS の関数の扱いに任せる。 */
        cplat_free(value_heap);
        return CPLAT_OK;
    }

    if (written < (DWORD)TEMP_DIR_STACK_WCHAR_COUNT)
    {
        full_wchar_len = (size_t)written;
        total = full_wchar_len;

        if (full_stack[full_wchar_len - 1U] != L'\\' && full_stack[full_wchar_len - 1U] != L'/')
        {
            total += 1U;
        }

        if (total <= TEMP_DIR_OS_RESULT_MAX_WCHAR_LEN)
        {
            cplat_free(value_heap);
            return CPLAT_OK;
        }

        full = (wchar_t *)cplat_malloc((full_wchar_len + 2U) * sizeof(wchar_t));
        if (full == NULL)
        {
            cplat_free(value_heap);
            return cplat_internal_error_report_errno(detail_out, ENOMEM);
        }

        memcpy(full, full_stack, (full_wchar_len + 1U) * sizeof(wchar_t));
    }
    else
    {
        rc = get_full_path_alloc(value, &full, &full_wchar_len, detail_out);
        if (rc != CPLAT_OK)
        {
            cplat_free(value_heap);
            return rc;
        }
    }

    cplat_free(value_heap);

    total = full_wchar_len;

    if (full_wchar_len == 0U || (full[full_wchar_len - 1U] != L'\\' && full[full_wchar_len - 1U] != L'/'))
    {
        /* OS の関数の結果と同じく、末尾を区切りにする。領域は区切りの 1 要素を含めて確保済み。 */
        full[full_wchar_len] = L'\\';
        full[full_wchar_len + 1U] = L'\0';
        total += 1U;
    }

    *dir_out = full;

    if (wchar_len_out != NULL)
    {
        *wchar_len_out = total;
    }

    return cplat_internal_error_report_success(detail_out);
}

#endif /* PLATFORM_WINDOWS */
