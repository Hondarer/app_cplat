/**
 *******************************************************************************
 *  @file           fcntl_format.c
 *  @brief          書式指定パスに対応したファイル記述子オープン API を実装します。
 *
 *  共通のパス書式処理を使用して cplat_open() を呼び出します。
 *
 *******************************************************************************
 */

#include <cplat/crt/fcntl.h>
#include <cplat/crt/path.h>

#include <cplat/crt/path_format.h>
#include <cplat/crt/stdlib.h>
#include <cplat/base/error_internal.h>

#include <errno.h>

/* Doxygen コメントは、宣言に記載 */

int cplat_vopen_fmt(const int flags, const int mode, cplat_error *detail_out,
                    CPLAT_PRINTF_FORMAT_STRING const char *format, va_list args)
{
    char *filename;
    int format_error;
    int result;

    filename = (char *)cplat_malloc((size_t)PLATFORM_LONG_PATH_UTF8_SIZE);
    if (filename == NULL)
    {
        cplat_internal_error_record_errno(detail_out, ENOMEM);
        return -1;
    }

    if (cplat_internal_vformat_path(filename, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, format, args, &format_error) != 0)
    {
        cplat_free(filename);
        cplat_internal_error_record_errno(detail_out, format_error);
        return -1;
    }

    result = cplat_open(filename, flags, mode, detail_out);
    cplat_free(filename);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_open_fmt(const int flags, const int mode, cplat_error *detail_out,
                   CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
    int result;
    va_list args;

    va_start(args, format);
    result = cplat_vopen_fmt(flags, mode, detail_out, format, args);
    va_end(args);

    return result;
}
