/**
 *******************************************************************************
 *  @file           stdio_temp.c
 *  @brief          一時ファイルを生成する API を実装します。
 *
 *  競合しない一時ファイルを生成し、ファイル ストリームと絶対パスを返します。
 *
 *******************************************************************************
 */

#include <cplat/crt/stdio.h>
#include <cplat/base/char_code.h>
#include <cplat/crt/path.h>

#include <cplat/crt/wchar_conv.h>
#include <cplat/win32/wchar_conv_internal.h>
#include <cplat/crt/stdlib.h>
#include <cplat/base/error_internal.h>

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#if defined(PLATFORM_LINUX)
    #include <cplat/crt/utf8.h>
    #include <fcntl.h>
    #include <stdlib.h>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include "crt.h"
    #include <cplat/crt/native_path.h>
    #include <cplat/crt/temp_file_internal.h>
    #include <share.h>
    #include <stdlib.h>
    #include <wchar.h>
#endif /* PLATFORM_ */

/*
 * prefix の有効文字数の上限 [文字] (終端 NUL を含まない)。一時ファイルの名前は、Linux では prefix と mkostemp() の 6 文字、
 * Windows では prefix と乱数の 16 進表記の 16 文字と ".tmp" であり、両方で prefix の先頭 3 文字までを採用する。
 */
#define CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT 3u

/* UTF-8 へ変換した prefix の容量 [byte] (終端 NUL を含む)。 */
#define CPLAT_TEMP_PREFIX_SIZE ((CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT * CPLAT_UTF8_MAX_BYTES) + 1U)
#if defined(PLATFORM_WINDOWS)
static_assert(CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT == CPLAT_INTERNAL_TEMP_FILE_PREFIX_MAX_CHAR_COUNT,
              "cplat: CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT must match the internal temp file prefix limit");
#endif /* PLATFORM_WINDOWS */

/* prefix が NULL または空文字列の場合に用いる既定の接頭辞 */
static const char s_default_temp_prefix[] = "cu_";
static_assert((sizeof(s_default_temp_prefix) - 1U) <= CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT,
              "cplat: default temp prefix exceeds CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT");

#if defined(PLATFORM_LINUX)
/**
 *  @brief          prefix の先頭から `CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT` 文字分のバイト数を、UTF-8 の文字の境界で求めます。
 *  @param[in]      prefix 接頭辞 (UTF-8、NUL 終端)。NULL を渡してはなりません。
 *                         cplat_internal_utf8_is_valid() で検査済みの、正しい UTF-8 であることを前提とします。
 *  @return         採用するバイト数を返します。`CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT * CPLAT_UTF8_MAX_BYTES` 以下です。
 *
 *  先頭バイトが示す長さ (1 から 4 [byte]) を 1 文字とします。\n
 *  検査済みの入力では先頭バイトが示す数の後続バイト (`10xxxxxx`) が続くため、後続バイトを確かめずに進めても
 *  文字の途中で切らず、終端 NUL を越えて読みません。
 */
static size_t stdio_temp_prefix_length(const char *prefix);
#endif /* PLATFORM_LINUX */

/* Doxygen コメントは、宣言に記載 */

FILE *cplat_fopen_temp(const char *prefix, const char *modes, char *path_out, const size_t path_size,
                       cplat_error *detail_out)
{
    if (modes == NULL || path_out == NULL || path_size == 0u)
    {
        cplat_internal_error_record_errno(detail_out, EINVAL);
        return NULL;
    }

#if defined(PLATFORM_LINUX)
    {
        char tmpdir_buf[PLATFORM_PATH_MAX];
        const char *tmpdir;
        char pfx_buf[CPLAT_TEMP_PREFIX_SIZE];
        const char *pfx;
        int fd;
        FILE *fp;

        /* Windows と同じく、空文字列は NULL と同じく既定の接頭辞を使う。 */
        if (prefix != NULL && prefix[0] != '\0')
        {
            size_t pfx_length;

            /*
             * Windows の UTF-16 への変換 (MB_ERR_INVALID_CHARS) と同じ基準で、切り詰める前の prefix 全体を検査し、
             * 不正な UTF-8 は EILSEQ (CPLAT_ERR_INVALID_ENCODING) で失敗とする。
             */
            if (cplat_internal_utf8_is_valid(prefix, strlen(prefix)) == 0)
            {
                cplat_internal_error_record_errno(detail_out, EILSEQ);
                return NULL;
            }

            /* マルチバイト文字の途中で切らないよう、UTF-8 の文字の境界で先頭 3 文字に切り詰める。 */
            pfx_length = stdio_temp_prefix_length(prefix);

            memcpy(pfx_buf, prefix, pfx_length);
            pfx_buf[pfx_length] = '\0';
            pfx = pfx_buf;
        }
        else
        {
            pfx = s_default_temp_prefix;
        }

        /*
         * TMPDIR が本バッファーに収まらない場合、切り詰めた値では誤ったディレクトリに
         * 一時ファイルを作成するため、失敗として扱う。
         */
        if (cplat_getenv("TMPDIR", tmpdir_buf, sizeof(tmpdir_buf), NULL, NULL) == CPLAT_ERR_BUFFER_TOO_SMALL)
        {
            cplat_internal_error_record_errno(detail_out, ENAMETOOLONG);
            return NULL;
        }

        if (tmpdir_buf[0] == '\0')
        {
            tmpdir = "/tmp";
        }
        else
        {
            tmpdir = tmpdir_buf;
        }

        if (cplat_snprintf(path_out, path_size, "%s" PLATFORM_PATH_SEP "%sXXXXXX", tmpdir, pfx) != CPLAT_OK)
        {
            cplat_internal_error_record_errno(detail_out, ENAMETOOLONG);
            return NULL;
        }

        errno = 0;
        fd = mkostemp(path_out, O_CLOEXEC);
        if (fd == -1)
        {
            const int errno_value = errno;

            cplat_internal_error_record_errno(detail_out, errno_value);
            return NULL;
        }

        fp = fdopen(fd, modes);
        if (fp == NULL)
        {
            int saved = errno;

            /* fdopen の失敗を返す経路の後始末であり、失敗しても返す結果が変わらないため、戻り値は明示的に破棄する。 */
            (void)close(fd);
            (void)unlink(path_out);
            cplat_internal_error_record_errno(detail_out, saved);
            return NULL;
        }

        cplat_internal_error_record_success(detail_out);
        return fp;
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wfile = NULL;
        wchar_t *wprefix = NULL;
        wchar_t wmodes[CRT_WMODES_WCHAR_COUNT];
        FILE *fp = NULL;
        errno_t err;
        size_t converted;
        int rc;

        {
            const char *pfx;

            if (prefix != NULL && prefix[0] != '\0')
            {
                pfx = prefix;
            }
            else
            {
                pfx = s_default_temp_prefix;
            }

            /*
             * mbstowcs_s() は C ロケールに依存し UTF-8 を正しく変換できないため、UTF-8 から UTF-16 へ変換する。
             * 不正な UTF-8 は置換せず EILSEQ (CPLAT_ERR_INVALID_ENCODING) で失敗とする。
             * 先頭 3 文字への切り詰めは、サロゲート ペアを 1 文字として内部の共通関数が行う。
             * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbstowcs-s-mbstowcs-s-l
             */
            rc = cplat_utf8_to_wstr_alloc(&wprefix, pfx);
            if (rc != CPLAT_OK)
            {
                cplat_internal_error_record_errno(detail_out, cplat_internal_errno_from_conv_result(rc, 0));
                return NULL;
            }
        }

        /*
         * 一時ディレクトリの取得 (GetTempPath2W / GetTempPathW の実行時選択) と、一意な名前の空ファイルの作成を
         * 内部の共通関数へ集約する。一時ディレクトリが長い場合は、拡張パスの接頭辞 (\\?\) 付きのパスが返る。
         * 利用者へ返すパスは、接頭辞のない通常の形へ戻す。OS へ渡すパス (_wfsopen と DeleteFileW) は接頭辞付きのまま使う。
         */
        rc = cplat_internal_create_temp_file_w(wprefix, &wfile, detail_out);
        cplat_free(wprefix);

        if (rc != CPLAT_OK)
        {
            return NULL;
        }

        /*
         * 作成した一時ファイルの削除は、失敗を返す経路の後始末であり、削除できなくても返す結果が変わらないため、
         * この分岐の DeleteFileW の戻り値は明示的に破棄する。
         */
        rc = cplat_internal_native_path_to_utf8(path_out, path_size, NULL, wfile);
        if (rc != CPLAT_OK)
        {
            (void)DeleteFileW(wfile);
            cplat_free(wfile);
            cplat_internal_error_record_errno(detail_out, cplat_internal_errno_from_conv_result(rc, 1));
            return NULL;
        }

        err = mbstowcs_s(&converted, wmodes, sizeof(wmodes) / sizeof(wmodes[0]), modes, _TRUNCATE);
        if (err != 0)
        {
            (void)DeleteFileW(wfile);
            cplat_free(wfile);
            cplat_internal_error_record_errno(detail_out, EINVAL);
            return NULL;
        }

        /*
         * Linux 側 (fdopen() 経由) と挙動を揃えるため _wfsopen() と _SH_DENYNO を採用する。
         * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fsopen-wfsopen
         */
        errno = 0;
        fp = _wfsopen(wfile, wmodes, _SH_DENYNO);
        if (fp == NULL)
        {
            int saved = errno;
            (void)DeleteFileW(wfile);
            cplat_free(wfile);
            cplat_internal_error_record_errno(detail_out, saved);
            return NULL;
        }

        cplat_free(wfile);
        cplat_internal_error_record_success(detail_out);
        return fp;
    }
#endif /* PLATFORM_ */
}

#if defined(PLATFORM_LINUX)
/* Doxygen コメントは、宣言に記載 */

static size_t stdio_temp_prefix_length(const char *prefix)
{
    size_t length = 0u;
    size_t chars = 0u;

    while (chars < CPLAT_TEMP_PREFIX_MAX_CHAR_COUNT && prefix[length] != '\0')
    {
        const unsigned char lead = (unsigned char)prefix[length];
        size_t char_bytes;

        if ((lead & CPLAT_UTF8_LEAD2_MASK) == CPLAT_UTF8_LEAD2_VALUE)
        {
            char_bytes = 2u;
        }
        else if ((lead & CPLAT_UTF8_LEAD3_MASK) == CPLAT_UTF8_LEAD3_VALUE)
        {
            char_bytes = 3u;
        }
        else if ((lead & CPLAT_UTF8_LEAD4_MASK) == CPLAT_UTF8_LEAD4_VALUE)
        {
            char_bytes = CPLAT_UTF8_MAX_BYTES;
        }
        else
        {
            char_bytes = 1u;
        }

        /* 検査済みの prefix では、先頭バイトが示す数の後続バイトが続き、終端 NUL を越えない。 */
        length += char_bytes;
        ++chars;
    }

    return length;
}
#endif /* PLATFORM_LINUX */
