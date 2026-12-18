/**
 *******************************************************************************
 *  @file           stdio_format.c
 *  @brief          書式指定パスに対応した stdio API を実装します。
 *
 *  共通のパス書式処理を使用してファイルのオープンと削除を行います。
 *
 *******************************************************************************
 */

#include <cplat/crt/stdio.h>
#include <cplat/crt/path.h>

#include <cplat/crt/path_format.h>
#include <cplat/crt/stdlib.h>
#include <cplat/base/error_internal.h>

#include <errno.h>

/* Doxygen コメントは、宣言に記載 */

FILE *cplat_vfopen_fmt(const char *modes, cplat_error *detail_out, CPLAT_PRINTF_FORMAT_STRING const char *format,
                       va_list args)
{
    char *filename;
    int format_error;
    FILE *result;

    if (modes == NULL)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return NULL;
    }

    filename = (char *)cplat_malloc((size_t)PLATFORM_LONG_PATH_UTF8_SIZE);
    if (filename == NULL)
    {
        cplat_internal_error_record_errno(detail_out, ENOMEM);
        return NULL;
    }

    if (cplat_internal_vformat_path(filename, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, format, args, &format_error) != 0)
    {
        cplat_free(filename);
        cplat_internal_error_record_errno(detail_out, format_error);
        return NULL;
    }

    result = cplat_fopen(filename, modes, detail_out);
    cplat_free(filename);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

FILE *cplat_fopen_fmt(const char *modes, cplat_error *detail_out, CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
    FILE *result;
    va_list args;

    va_start(args, format);
    result = cplat_vfopen_fmt(modes, detail_out, format, args);
    va_end(args);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_vremove_fmt(cplat_error *detail_out, CPLAT_PRINTF_FORMAT_STRING const char *format, va_list args)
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

    result = cplat_remove(filename, detail_out);
    cplat_free(filename);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_remove_fmt(cplat_error *detail_out, CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
    int result;
    va_list args;

    va_start(args, format);
    result = cplat_vremove_fmt(detail_out, format, args);
    va_end(args);

    return result;
}
