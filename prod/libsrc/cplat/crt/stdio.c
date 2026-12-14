/**
 *******************************************************************************
 *  @file           stdio.c
 *  @brief          stdio 系の C 標準入出力関数を抽象化する API を実装します。
 *
 *  UTF-8 パスと 64 bit ファイル位置に対応した標準 I/O ラッパーを提供します。
 *
 *  本ファイルの stdio ラッパーは、EINTR の再試行を行いません。
 *  中断時に FILE * の内部状態と読み書き位置が確定しないためです。
 *  適用対象を通常ファイルに限定することで中断を回避しており、端末、パイプ、
 *  ソケットを扱う場合は記述子を扱う API (cplat_read()、cplat_write()) を使用します。
 *
 *******************************************************************************
 */

#include <cplat/crt/stdio.h>
#include <cplat/crt/stdio_internal.h>
#include <cplat/crt/path.h>

#include <cplat/crt/native_path.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/wchar_conv.h>
#include <cplat/win32/wchar_conv_internal.h>
#include <cplat/base/error_internal.h>

#include <errno.h>
#include <limits.h>
#include <string.h>

#if defined(PLATFORM_LINUX)
    #include <sys/types.h>
#elif defined(PLATFORM_WINDOWS)
    #include "crt.h"
    #include <io.h>
    #include <share.h>
    #include <stdlib.h>
    #include <wchar.h>
#endif /* PLATFORM_ */

/**
 *  @brief          1 バイトを読み取り、入力の終端と読み取りエラーを区別します。
 *
 *  @param[in,out]  stream     入力ストリーム。
 *  @param[out]     value      読み取ったバイトまたは入力の終端を示す EOF。
 *  @param[out]     detail_out 失敗時の詳細。NULL を指定できます。
 *  @return         入力の終端を含む成功時は CPLAT_OK、失敗時は errno に対応する結果コードを返します。
 */
static int read_line_byte(FILE *stream, int *value, cplat_error *detail_out);

/**
 *  @brief          確保済みの領域と行数を保ち、行の内容を空にします。
 *
 *  @param[in,out]  buffer     初期化済みの行の領域。
 */
static void clear_line(cplat_line_buffer *buffer);

/**
 *  @brief          終端用の 1 バイトを残して行の末尾に 1 バイトを追加します。
 *
 *  @param[in,out]  buffer     読み取り中の行の領域。
 *  @param[in]      value      追加するバイト。
 *  @param[in]      limit      終端を含む容量の上限。
 *  @return         成功時は CPLAT_OK、上限超過時は CPLAT_ERR_LIMIT_EXCEEDED を返します。
 *  @return         確保に失敗した場合は CPLAT_ERR_OUT_OF_MEMORY を返します。
 */
static int append_line_byte(cplat_line_buffer *buffer, int value, size_t limit);

/**
 *  @brief          行の領域が不足する場合に、上限までの範囲で容量を増やします。
 *
 *  @param[in,out]  buffer     初期化済みの行の領域。
 *  @param[in]      needed     終端を含む必要なバイト数。limit 以下を指定します。
 *  @param[in]      limit      終端を含む容量の上限。
 *  @return         成功時は CPLAT_OK、確保に失敗した場合は CPLAT_ERR_OUT_OF_MEMORY を返します。
 */
static int reserve_line(cplat_line_buffer *buffer, size_t needed, size_t limit);

/* Doxygen コメントは、宣言に記載 */

FILE *cplat_fopen(const char *path, const char *modes, cplat_error *detail_out)
{
    if (path == NULL || modes == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return NULL;
    }

#if defined(PLATFORM_LINUX)
    {
        FILE *fp;
        errno = 0;
        fp = fopen(path, modes);
        if (fp == NULL)
        {
            const int errno_value = errno;

            cplat_internal_error_record_errno(detail_out, errno_value);
        }
        else
        {
            cplat_internal_error_record_success(detail_out);
        }

        return fp;
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wpath = NULL;
        wchar_t wmodes[CRT_WMODES_CAPACITY];
        FILE *fp = NULL;
        errno_t err;
        size_t converted;
        int rc;

        err = mbstowcs_s(&converted, wmodes, sizeof(wmodes) / sizeof(wmodes[0]), modes, _TRUNCATE);
        if (err != 0)
        {
            cplat_internal_error_record_errno(detail_out, EINVAL);
            return NULL;
        }

        rc = cplat_internal_native_path_from_utf8(path, &wpath, detail_out);
        if (rc != CPLAT_OK)
        {
            return NULL;
        }

        /*
         * Linux の fopen() は強制ロックを持たず常に共有可能である。_wfopen_s() は排他オープンとなるため、
         * 挙動を揃えるために _wfsopen() と _SH_DENYNO を採用する。
         * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fsopen-wfsopen
         */
        errno = 0;
        fp = _wfsopen(wpath, wmodes, _SH_DENYNO);
        if (fp == NULL)
        {
            const int errno_value = errno;

            cplat_free(wpath);
            cplat_internal_error_record_errno(detail_out, errno_value);
            return NULL;
        }

        cplat_free(wpath);

        cplat_internal_error_record_success(detail_out);
        return fp;
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

FILE *cplat_freopen(const char *path, const char *modes, FILE *stream, cplat_error *detail_out)
{
    if (path == NULL || modes == NULL || stream == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return NULL;
    }

#if defined(PLATFORM_LINUX)
    {
        FILE *fp;
        errno = 0;
        fp = freopen(path, modes, stream);
        if (fp == NULL)
        {
            const int errno_value = errno;

            cplat_internal_error_record_errno(detail_out, errno_value);
        }
        else
        {
            cplat_internal_error_record_success(detail_out);
        }

        return fp;
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wpath = NULL;
        wchar_t wmodes[CRT_WMODES_CAPACITY];
        FILE *new_fp = NULL;
        errno_t err;
        size_t converted;
        int new_fd;
        int old_fd;
        int rc;

        err = mbstowcs_s(&converted, wmodes, sizeof(wmodes) / sizeof(wmodes[0]), modes, _TRUNCATE);
        if (err != 0)
        {
            cplat_internal_error_record_errno(detail_out, EINVAL);
            return NULL;
        }

        rc = cplat_internal_native_path_from_utf8(path, &wpath, detail_out);
        if (rc != CPLAT_OK)
        {
            return NULL;
        }

        /*
         * Windows CRT には _fsopen() 相当の freopen() 版がないため、共有モードで開いた
         * 新規 FILE * の fd を _dup2() で既存 stream に複製して FILE * を維持する。
         * これにより Linux の freopen() と同じく共有可能なオープン挙動になる。
         * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fsopen-wfsopen
         */
        errno = 0;
        new_fp = _wfsopen(wpath, wmodes, _SH_DENYNO);
        if (new_fp == NULL)
        {
            const int errno_value = errno;

            cplat_free(wpath);
            cplat_internal_error_record_errno(detail_out, errno_value);
            return NULL;
        }

        cplat_free(wpath);

        /*
         * Linux の分岐が使う freopen() は、POSIX でフラッシュの失敗を無視すると定められており、
         * Windows の分岐もその動作にそろえるため、戻り値は明示的に破棄する。
         * see: https://pubs.opengroup.org/onlinepubs/9799919799/functions/freopen.html
         */
        (void)fflush(stream);
        new_fd = _fileno(new_fp);
        old_fd = _fileno(stream);
        if (_dup2(new_fd, old_fd) != 0)
        {
            int saved = errno;
            (void)fclose(new_fp); /* _dup2 の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
            cplat_internal_error_record_errno(detail_out, saved);
            return NULL;
        }

        /*
         * new_fd を解放し、stream は old_fd を介して新ファイルを保持する。
         * new_fp には何も書き込んでおらず、失敗しても余分な fd が残るだけで付け替えの結果は変わらないため、
         * 戻り値は明示的に破棄する。
         */
        (void)fclose(new_fp);
        clearerr(stream);
        cplat_internal_error_record_success(detail_out);
        return stream;
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_fclose(FILE *stream, cplat_error *detail_out)
{
    int result;

    if (stream == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return EOF;
    }

    errno = 0;
    result = fclose(stream);
    if (result != 0)
    {
        int errno_value = errno;

        /* 詳細エラーの共通処理は errno が 0 の場合に成功として扱うため、
         * 失敗を検出した後も errno が 0 なら EIO に補完してから渡す。 */
        if (errno_value == 0)
        {
            errno_value = EIO;
        }

        cplat_internal_error_record_errno(detail_out, errno_value);
        return result;
    }

    cplat_internal_error_record_success(detail_out);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_fflush(FILE *stream, cplat_error *detail_out)
{
    int result;

    errno = 0;
    result = fflush(stream);
    if (result != 0)
    {
        int errno_value = errno;

        /* 詳細エラーの共通処理は errno が 0 の場合に成功として扱うため、
         * 失敗を検出した後も errno が 0 なら EIO に補完してから渡す。 */
        if (errno_value == 0)
        {
            errno_value = EIO;
        }

        cplat_internal_error_record_errno(detail_out, errno_value);
        return result;
    }

    cplat_internal_error_record_success(detail_out);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_fread(void *buffer, const size_t size, const size_t count, FILE *stream, cplat_error *detail_out)
{
    size_t read_count;

    if ((buffer == NULL && size > 0u && count > 0u) || stream == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return 0u;
    }

    if (size == 0u || count == 0u)
    {
        /*
         * C 標準では、size または count が 0 の fread() は 0 を返し、ストリームの状態を変えない。
         * 一方で、ライブラリ関数へ渡すポインターは長さ 0 でも有効である必要があるため、
         * NULL の buffer を fread() へ渡さないよう、fread() を呼ばずに同じ結果を返す。
         * see: https://en.cppreference.com/w/c/io/fread
         */
        cplat_internal_error_record_success(detail_out);
        return 0u;
    }

    errno = 0;
    read_count = fread(buffer, size, count, stream);
    if (read_count < count && ferror(stream) != 0)
    {
        /*
         * Windows UCRT では NUL の書き込み専用ストリームを fread() で読み取ると、
         * ストリームのエラー指示は ferror() に反映されても errno が 0 の場合がある。
         * ferror() はストリームのエラー指示を返すが、errno はシステム呼び出しのエラー値と
         * 常に一致するとは限らないため、errno == 0 のストリーム エラーを EIO で表す。
         * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/ferror?view=msvc-170
         * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/errno-doserrno-sys-errlist-and-sys-nerr?view=msvc-170
         */
        int errno_value = errno;

        if (errno_value == 0)
        {
            errno_value = EIO;
        }

        cplat_internal_error_record_errno(detail_out, errno_value);
    }
    else
    {
        cplat_internal_error_record_success(detail_out);
    }

    return read_count;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_fwrite(const void *buffer, const size_t size, const size_t count, FILE *stream, cplat_error *detail_out)
{
    size_t written_count;

    if ((buffer == NULL && size > 0u && count > 0u) || stream == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return 0u;
    }

    if (size == 0u || count == 0u)
    {
        /*
         * C 標準では、size または count が 0 の fwrite() は 0 を返し、ストリームの状態を変えない。
         * 一方で、ライブラリ関数へ渡すポインターは長さ 0 でも有効である必要があるため、
         * NULL の buffer を fwrite() へ渡さないよう、fwrite() を呼ばずに同じ結果を返す。
         * see: https://en.cppreference.com/w/c/io/fwrite
         */
        cplat_internal_error_record_success(detail_out);
        return 0u;
    }

    errno = 0;
    written_count = fwrite(buffer, size, count, stream);
    if (written_count < count)
    {
        int errno_value = errno;

        /* 詳細エラーの共通処理は errno が 0 の場合に成功として扱うため、
         * 失敗を検出した後も errno が 0 なら EIO に補完してから渡す。 */
        if (errno_value == 0)
        {
            errno_value = EIO;
        }

        cplat_internal_error_record_errno(detail_out, errno_value);
    }
    else
    {
        cplat_internal_error_record_success(detail_out);
    }

    return written_count;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_remove(const char *path, cplat_error *detail_out)
{
    int result;

    if (path == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return -1;
    }

#if defined(PLATFORM_LINUX)
    errno = 0;
    result = remove(path);
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wpath = NULL;
        int rc;

        rc = cplat_internal_native_path_from_utf8(path, &wpath, detail_out);
        if (rc != CPLAT_OK)
        {
            return -1;
        }

        errno = 0;
        result = _wremove(wpath);
        if (result != 0)
        {
            const int errno_value = errno;

            cplat_free(wpath);
            errno = errno_value;
        }
        else
        {
            cplat_free(wpath);
        }
    }
#endif /* PLATFORM_ */

    if (result != 0)
    {
        const int errno_value = errno;

        cplat_internal_error_record_errno(detail_out, errno_value);
        return result;
    }

    cplat_internal_error_record_success(detail_out);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_rename(const char *oldpath, const char *newpath, cplat_error *detail_out)
{
    if (oldpath == NULL || newpath == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return -1;
    }

#if defined(PLATFORM_LINUX)
    {
        int result;

        errno = 0;
        result = rename(oldpath, newpath);
        if (result != 0)
        {
            const int errno_value = errno;

            cplat_internal_error_record_errno(detail_out, errno_value);
            return result;
        }

        cplat_internal_error_record_success(detail_out);
        return result;
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *woldpath = NULL;
        wchar_t *wnewpath = NULL;
        BOOL moved;
        int rc;

        rc = cplat_internal_native_path_from_utf8(oldpath, &woldpath, detail_out);
        if (rc != CPLAT_OK)
        {
            return -1;
        }

        rc = cplat_internal_native_path_from_utf8(newpath, &wnewpath, detail_out);
        if (rc != CPLAT_OK)
        {
            cplat_free(woldpath);
            return -1;
        }

        moved = MoveFileExW(woldpath, wnewpath, MOVEFILE_REPLACE_EXISTING);
        if (!moved)
        {
            const DWORD error_code = GetLastError();

            cplat_free(woldpath);
            cplat_free(wnewpath);
            cplat_internal_error_record_windows_error(detail_out, error_code);
            return -1;
        }

        cplat_free(woldpath);
        cplat_free(wnewpath);
        cplat_internal_error_record_success(detail_out);
        return 0;
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_scanf(const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    result = cplat_vscanf(format, args);
    va_end(args);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_vscanf(const char *format, va_list args)
{
#if defined(COMPILER_MSVC)
    #pragma warning(suppress : 4996)
#endif /* COMPILER_MSVC */
    return vscanf(format, args);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_fscanf(FILE *stream, const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    result = cplat_vfscanf(stream, format, args);
    va_end(args);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_vfscanf(FILE *stream, const char *format, va_list args)
{
#if defined(COMPILER_MSVC)
    #pragma warning(suppress : 4996)
#endif /* COMPILER_MSVC */
    return vfscanf(stream, format, args);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_fprintf(FILE *stream, const char *format, ...)
{
    int result;
    va_list args;

    va_start(args, format);
    result = cplat_vfprintf(stream, format, args);
    va_end(args);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_vfprintf(FILE *stream, const char *format, va_list args)
{
#if defined(PLATFORM_WINDOWS)
    return vfprintf_s(stream, format, args);
#else
    return vfprintf(stream, format, args);
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_fseek(FILE *stream, const int64_t offset, const int whence)
{
#if defined(PLATFORM_LINUX)
    return fseeko(stream, (off_t)offset, whence);
#elif defined(PLATFORM_WINDOWS)
    return _fseeki64(stream, (__int64)offset, whence);
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int64_t cplat_ftell(FILE *stream)
{
#if defined(PLATFORM_LINUX)
    return (int64_t)ftello(stream);
#elif defined(PLATFORM_WINDOWS)
    return (int64_t)_ftelli64(stream);
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_snprintf(char *dest, const size_t dest_size, const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    result = cplat_vsnprintf(dest, dest_size, format, args);
    va_end(args);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_vsnprintf(char *dest, const size_t dest_size, const char *format, va_list args)
{
    int needed;

    if (dest == NULL || dest_size == 0 || format == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /*
     * MSVC の UCRT では vsnprintf() が C99 準拠であり、切り詰め時も必要文字数を返す。
     * see: https://learn.microsoft.com/cpp/c-runtime-library/reference/vsnprintf-vsnprintf-vsnprintf-l-vsnwprintf-vsnwprintf-l
     */
    needed = vsnprintf(dest, dest_size, format, args); /* 置換対象外: ラッパーの実体 */

    if (needed < 0)
    {
        dest[0] = '\0';
        return CPLAT_ERR_UNKNOWN;
    }

    /*
     * vsnprintf() の戻り値は終端を除いて必要だった文字数であり、書き込んだ文字数ではない。
     * 宛先の容量以上であれば切り詰めが起きている。
     */
    if ((size_t)needed >= dest_size)
    {
        dest[0] = '\0';
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_line_buffer_init(cplat_line_buffer *buffer)
{
    buffer->data = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
    buffer->lines_read = 0;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_line_buffer_read(cplat_line_buffer *buffer, FILE *stream, const size_t max_bytes, cplat_error *detail_out)
{
    return cplat_internal_line_buffer_read(buffer, stream, max_bytes, 1, 1, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_line_buffer_dispose(cplat_line_buffer *buffer)
{
    if (buffer != NULL)
    {
        cplat_free(buffer->data);
        cplat_line_buffer_init(buffer);
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_fgets(char *dest, const size_t dest_size, FILE *stream, cplat_error *detail_out)
{
    size_t length = 0;

    if (dest == NULL || dest_size == 0 || stream == NULL || dest_size > (size_t)INT_MAX)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    dest[0] = '\0';
    cplat_internal_error_record_success(detail_out);

    for (;;)
    {
        int value;
        int rc = read_line_byte(stream, &value, detail_out);
        if (rc != CPLAT_OK)
        {
            dest[0] = '\0';
            return rc;
        }

        if (value == EOF)
        {
            if (length == 0)
            {
                return CPLAT_ERR_EOF;
            }

            break;
        }

        if (value == '\n')
        {
            if (length > 0 && dest[length - 1U] == '\r')
            {
                --length;
            }

            break;
        }

        if (length == dest_size - 1U)
        {
            if (value == '\r')
            {
                rc = read_line_byte(stream, &value, detail_out);
                if (rc != CPLAT_OK)
                {
                    dest[0] = '\0';
                    return rc;
                }

                if (value == '\n')
                {
                    break;
                }
            }

            dest[0] = '\0';

            while (value != EOF && value != '\n')
            {
                rc = read_line_byte(stream, &value, detail_out);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }
            }

            return CPLAT_ERR_BUFFER_TOO_SMALL;
        }

        dest[length++] = (char)value;
    }

    dest[length] = '\0';

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_line_buffer_read(cplat_line_buffer *buffer, FILE *stream, const size_t max_bytes,
                                    const int strip_bom, const int count_line, cplat_error *detail_out)
{
    static const unsigned char bom[] = {0xef, 0xbb, 0xbf};
    const size_t limit = max_bytes == 0 ? CPLAT_LINE_BUFFER_MAX_BYTES_DEFAULT : max_bytes;
    size_t matched = 0;
    int check_bom;
    int pending_cr = 0;
    int started = 0;
    int result = CPLAT_OK;

    if (buffer == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    clear_line(buffer);

    if (stream == NULL || limit == 1U)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    check_bom = strip_bom && buffer->lines_read == 0;

    for (;;)
    {
        int value;
        int rc = read_line_byte(stream, &value, detail_out);
        if (rc != CPLAT_OK)
        {
            clear_line(buffer);
            return rc;
        }

        if (value == EOF && !started)
        {
            cplat_internal_error_record_success(detail_out);
            return CPLAT_ERR_EOF;
        }

        started = 1;

        /* BOM と確定するまで上限に算入せず、不一致なら保留したバイトを本文へ戻す。 */
        if (check_bom)
        {
            if (value == bom[matched])
            {
                if (++matched == sizeof(bom))
                {
                    check_bom = 0;
                }

                continue;
            }

            check_bom = 0;

            for (size_t i = 0; i < matched && result == CPLAT_OK; ++i)
            {
                result = append_line_byte(buffer, bom[i], limit);
            }
        }

        if (result == CPLAT_OK && pending_cr && value != '\n')
        {
            result = append_line_byte(buffer, '\r', limit);
        }

        if (value == EOF || value == '\n')
        {
            break;
        }

        pending_cr = value == '\r';
        if (result == CPLAT_OK && !pending_cr)
        {
            result = append_line_byte(buffer, value, limit);
        }

        /* 上限超過時だけ、格納せずに行末まで読み進める。 */
        if (result == CPLAT_ERR_OUT_OF_MEMORY)
        {
            break;
        }
    }

    if (result == CPLAT_OK)
    {
        result = reserve_line(buffer, buffer->length + 1U, limit);
    }

    if (result != CPLAT_OK)
    {
        clear_line(buffer);

        if (result == CPLAT_ERR_OUT_OF_MEMORY)
        {
            return cplat_internal_error_report_errno(detail_out, ENOMEM);
        }
    }
    else
    {
        buffer->data[buffer->length] = '\0';
    }

    if (count_line && (result == CPLAT_OK || result == CPLAT_ERR_LIMIT_EXCEEDED))
    {
        ++buffer->lines_read;
    }

    cplat_internal_error_record_success(detail_out);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int read_line_byte(FILE *stream, int *value, cplat_error *detail_out)
{
    errno = 0;
    *value = getc(stream);
    if (*value == EOF)
    {
        const int saved_errno = errno;

        if (ferror(stream) != 0)
        {
            /* UCRT ではエラー指示があっても errno が 0 の場合がある。
             * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/ferror?view=msvc-170
             */
            return cplat_internal_error_report_errno(detail_out, saved_errno == 0 ? EIO : saved_errno);
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void clear_line(cplat_line_buffer *buffer)
{
    buffer->length = 0;

    if (buffer->data != NULL)
    {
        buffer->data[0] = '\0';
    }
}

/* Doxygen コメントは、宣言に記載 */

static int append_line_byte(cplat_line_buffer *buffer, const int value, const size_t limit)
{
    if (buffer->length >= limit - 1U)
    {
        return CPLAT_ERR_LIMIT_EXCEEDED;
    }

    if (reserve_line(buffer, buffer->length + 2U, limit) != CPLAT_OK)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    buffer->data[buffer->length++] = (char)value;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int reserve_line(cplat_line_buffer *buffer, const size_t needed, const size_t limit)
{
    size_t capacity;
    char *data;

    if (needed <= buffer->capacity)
    {
        return CPLAT_OK;
    }

    capacity = buffer->capacity;
    if (capacity == 0)
    {
        capacity = limit < 128U ? limit : 128U;
    }
    while (capacity < needed)
    {
        capacity = capacity > limit / 2U ? limit : capacity * 2U;
    }

    data = buffer->data == NULL ? cplat_malloc(capacity) : cplat_realloc(buffer->data, capacity, 1U);
    if (data == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    buffer->data = data;
    buffer->capacity = capacity;

    return CPLAT_OK;
}
