/**
 *******************************************************************************
 *  @file           string.c
 *  @brief          string 系の CRT 関数を抽象化する API を実装します。
 *
 *  境界検証付き文字列操作と書式入力のプラットフォーム差異を吸収します。
 *
 *******************************************************************************
 */

#include <cplat/crt/string.h>

#include <stdio.h>
#include <string.h>

/**
 *  @brief          ASCII の大文字を小文字へ畳みます。
 *  @param[in]      c  対象のバイト。
 *  @return         `A` から `Z` なら対応する小文字、それ以外は元の値です。
 */
static int ascii_tolower(const unsigned char c);

/**
 *  @brief          非 0 の差分を -1 / 1 へ正規化します。
 *  @param[in]      diff  減算による差分。0 以外であること。
 *  @return         負なら -1、正なら 1 です。
 */
static int cmp_sign(const int diff);

/**
 *  @brief          1 [byte] を ASCII 大小無視で比較し、比較を終えるかどうかを判定します。
 *  @param[in]      lhs_char  1 つ目の文字列のバイト。
 *  @param[in]      rhs_char  2 つ目の文字列のバイト。
 *  @param[out]     result    比較を終える場合の結果。@p lhs_char 側が小さいとき -1、一致するとき 0、大きいとき 1 です。
 *  @return         差分があるか終端に達したため比較を終える場合は 1、次のバイトへ進む場合は 0 です。
 */
static int ascii_casecmp_byte(const char lhs_char, const char rhs_char, int *result);

/**
 *  @brief          非 NULL の 2 文字列を、終端まで ASCII 大小無視で比較します。
 *  @param[in]      lhs  比較する 1 つ目の文字列。
 *  @param[in]      rhs  比較する 2 つ目の文字列。
 *  @return         @p lhs が小さいとき -1、一致するとき 0、@p lhs が大きいとき 1 です。
 */
static int ascii_casecmp(const char *lhs, const char *rhs);

/**
 *  @brief          非 NULL の 2 文字列を、最大 count バイトまで ASCII 大小無視で比較します。
 *  @param[in]      lhs    比較する 1 つ目の文字列。
 *  @param[in]      rhs    比較する 2 つ目の文字列。
 *  @param[in]      count  比較する最大バイト数。
 *  @return         @p lhs が小さいとき -1、一致するとき 0、@p lhs が大きいとき 1 です。
 */
static int ascii_casecmp_bounded(const char *lhs, const char *rhs, const size_t count);

/**
 *  @brief          項目を区切る空白かどうかを判定します。
 *
 *  半角空白、タブ、垂直タブ、改ページ、復帰の 5 文字を空白とします。\n
 *  ロケールに依存する `isspace` を使わず、固定の集合で判定します。LF は空白に含めません。
 *
 *  @param[in]      c  対象のバイト。
 *  @return         空白の場合は 1、それ以外は 0 です。
 */
static int line_char_is_space(const char c);

/**
 *  @brief          文字列が LF を含むかどうかを判定します。
 *  @param[in]      text  対象の文字列 (NUL 終端)。
 *  @return         LF を含む場合は 1、含まない場合は 0 です。
 */
static int line_contains_lf(const char *text);

/**
 *  @brief          空白を読み飛ばします。
 *  @param[in]      cursor  読み飛ばしを始める位置。
 *  @return         空白ではない最初の位置です。空白だけが続く場合は終端の NUL の位置です。
 */
static char *line_skip_spaces(char *cursor);

/**
 *  @brief          項目を読み飛ばします。
 *  @param[in]      cursor  項目の先頭。
 *  @return         項目の直後の位置 (空白、または終端の NUL) です。
 */
static char *line_skip_field(char *cursor);

/**
 *  @brief          行に含まれる項目の個数を数えます。行は書き換えません。
 *  @param[in]      line  対象の行 (NUL 終端)。
 *  @return         項目の個数です。
 */
static size_t line_count_fields(char *line);

/**
 *  @brief          項目を 1 個切り出し、項目の直後の空白 1 文字を NUL に書き換えます。
 *  @param[in]      field  項目の先頭。
 *  @return         続く空白を読み飛ばした位置 (次の項目の先頭、または終端の NUL) です。
 */
static char *line_terminate_field(char *field);

/**
 *  @brief          行のコメントを始める `#` を探します。
 *
 *  行頭にある `#` と、空白の直後にある `#` だけがコメントの開始です。
 *  項目の途中にある `#` は項目の一部です。引用符とエスケープは解釈しません。
 *
 *  @param[in]      line  対象の行 (NUL 終端)。
 *  @return         コメントを始める最初の `#` の位置です。コメントがない場合は NULL です。
 */
static char *line_find_comment(char *line);

/**
 *  @brief          scanf 形式の書式が、拒否する変換指定を含むかどうかを判定します。
 *
 *  次の変換指定を拒否します。代入を抑止する `*` が付いた `%s`、`%[`、`%S` は拒否しません。\n
 *  - 幅のない `%s`、`%[`、`%S` (長さ修飾子が付いたものを含む)\n
 *  - 割り当て修飾子 `m` を含む変換指定
 *
 *  @param[in]      format  scanf 形式の書式文字列 (NUL 終端)。
 *  @return         拒否する変換指定を含む場合は 1、含まない場合は 0 です。
 */
static int scanf_format_is_rejected(const char *format);

/**
 *  @brief          変換指定 1 個を調べ、拒否するかどうかを判定します。
 *  @param[in]      spec      変換指定の `%` の次の位置。`%%` の 2 文字目ではないこと。
 *  @param[out]     next_out  変換指定の直後の位置の格納先。
 *  @return         拒否する変換指定の場合は 1、それ以外は 0 です。
 */
static int scanf_spec_is_rejected(const char *spec, const char **next_out);

/**
 *  @brief          変換指定子の前に置ける文字かどうかを判定します。
 *
 *  代入の抑止 (`*`)、幅の数字、割り当て修飾子 (`m`)、長さ修飾子を対象とします。\n
 *  長さ修飾子には、標準の `h`、`l`、`L`、`j`、`z`、`t` に加えて、
 *  glibc の `q` と、MSVC の `I` (`I32`、`I64`)、`w` を含めます。
 *
 *  @param[in]      c  対象の文字。
 *  @return         変換指定子の前に置ける文字の場合は 1、それ以外は 0 です。
 */
static int scanf_char_is_prefix(const char c);

/**
 *  @brief          `%[` の文字の集合を、閉じる `]` まで読み飛ばします。
 *  @param[in]      set  `[` の次の位置。
 *  @return         閉じる `]` の次の位置です。閉じる `]` がない場合は終端の NUL の位置です。
 */
static const char *scanf_skip_scanset(const char *set);

/* Doxygen コメントは、宣言に記載 */

int cplat_strcpy(char *dest, const size_t dest_size, const char *src)
{
    size_t len;

    if (dest == NULL || dest_size == 0 || src == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    len = strlen(src);
    if (len + 1 > dest_size)
    {
        dest[0] = '\0';
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(dest, src, len + 1);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_strncpy(char *dest, const size_t dest_size, const char *src, const size_t count)
{
    size_t len;

    if (dest == NULL || dest_size == 0 || src == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    len = strlen(src);
    if (len > count)
    {
        len = count;
    }

    if (len >= dest_size)
    {
        len = dest_size - 1;
    }

    memcpy(dest, src, len);
    dest[len] = '\0';

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_strcat(char *dest, const size_t dest_size, const char *src)
{
    size_t dest_len;
    size_t src_len;

    if (dest == NULL || dest_size == 0 || src == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    dest_len = 0;
    while (dest_len < dest_size && dest[dest_len] != '\0')
    {
        dest_len++;
    }

    if (dest_len >= dest_size)
    {
        dest[0] = '\0';
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    src_len = strlen(src);
    if (dest_len + src_len + 1 > dest_size)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(dest + dest_len, src, src_len + 1);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_strncat(char *dest, const size_t dest_size, const char *src, const size_t count)
{
    size_t dest_len;
    size_t src_len;

    if (dest == NULL || dest_size == 0 || src == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    dest_len = 0;
    while (dest_len < dest_size && dest[dest_len] != '\0')
    {
        dest_len++;
    }

    if (dest_len >= dest_size)
    {
        dest[0] = '\0';
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    /* src が count 文字未満で終端している場合に備え、終端までの長さで頭打ちにする。 */
    src_len = 0;
    while (src_len < count && src[src_len] != '\0')
    {
        src_len++;
    }

    if (dest_len + src_len + 1 > dest_size)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(dest + dest_len, src, src_len);
    dest[dest_len + src_len] = '\0';

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

char *cplat_strtok_r(char *str, const char *delim, char **saveptr)
{
    if (delim == NULL || saveptr == NULL)
    {
        return NULL;
    }

#if defined(PLATFORM_LINUX)
    return strtok_r(str, delim, saveptr);
#elif defined(PLATFORM_WINDOWS)
    /*
     * Windows では再入可能版の名前が strtok_s() である。引数と意味は strtok_r() と同じである。
     * see: https://learn.microsoft.com/cpp/c-runtime-library/reference/strtok-s-strtok-s-l-wcstok-s-wcstok-s-l-mbstok-s-mbstok-s-l
     */
    return strtok_s(str, delim, saveptr);
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_line_split_fields(char *line, char **fields, const size_t fields_capacity, size_t *field_count_out)
{
    char *cursor;
    size_t count;

    if (line == NULL || fields == NULL || fields_capacity == 0U || field_count_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 失敗時に行を書き換えないため、書き換える前に行の全体を調べる。LF の判定は項目の超過の判定より先に行う。 */
    if (line_contains_lf(line) != 0)
    {
        return CPLAT_ERR_MULTIPLE_LINES;
    }

    if (line_count_fields(line) > fields_capacity)
    {
        return CPLAT_ERR_TOO_MANY_ARGUMENTS;
    }

    count = 0U;
    cursor = line_skip_spaces(line);
    while (*cursor != '\0')
    {
        fields[count] = cursor;
        count++;
        cursor = line_terminate_field(cursor);
    }

    *field_count_out = count;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_line_next_field(char **cursor, char **field_out)
{
    char *field;

    if (cursor == NULL || *cursor == NULL || field_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* LF の判定は、項目の有無の判定より先に行う。項目がなく LF だけを含む残りも 1 行ではない。 */
    if (line_contains_lf(*cursor) != 0)
    {
        return CPLAT_ERR_MULTIPLE_LINES;
    }

    field = line_skip_spaces(*cursor);
    if (*field == '\0')
    {
        *field_out = NULL;
        *cursor = field;
        return CPLAT_ERR_EOF;
    }

    *cursor = line_terminate_field(field);
    *field_out = field;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_line_strip_comment(char *line)
{
    char *comment;

    if (line == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 失敗時に行を書き換えないため、書き換える前に行の全体を調べる。コメントの中の LF も対象にする。 */
    if (line_contains_lf(line) != 0)
    {
        return CPLAT_ERR_MULTIPLE_LINES;
    }

    comment = line_find_comment(line);
    if (comment != NULL)
    {
        /* # の前の空白は残す。項目の分割が行末の空白を無視する。 */
        *comment = '\0';
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_line_is_blank(const char *line)
{
    const char *cursor;

    if (line == NULL)
    {
        return 0;
    }

    /* LF は空白に含めない。LF を含む行は空行ではないと判定し、後続の項目の分割に検出させる。 */
    for (cursor = line; *cursor != '\0'; cursor++)
    {
        if (line_char_is_space(*cursor) == 0)
        {
            return 0;
        }
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_wcscpy(wchar_t *dest, const size_t dest_size, const wchar_t *src)
{
    size_t len;

    if (dest == NULL || dest_size == 0 || src == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    len = wcslen(src);
    if (len + 1 > dest_size)
    {
        dest[0] = L'\0';
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    wmemcpy(dest, src, len + 1);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_vsscanf(const char *buffer, CPLAT_SCANF_FORMAT_STRING const char *format, va_list args)
{
    /* 境界外への書き込みに直結する書式は、標準の関数を呼ぶ前に拒否する。入力を読まず、格納先も変更しない。 */
    if (format != NULL && scanf_format_is_rejected(format) != 0)
    {
        return EOF;
    }

    return vsscanf(buffer, format, args);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_sscanf(const char *buffer, CPLAT_SCANF_FORMAT_STRING const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    result = cplat_vsscanf(buffer, format, args);
    va_end(args);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

char *cplat_strdup(const char *src)
{
    if (src == NULL)
    {
        return NULL;
    }

#if defined(PLATFORM_LINUX)
    return strdup(src);
#elif defined(PLATFORM_WINDOWS)
    /*
     * MSVC では strdup() が C4996 で非推奨のため _strdup() を使用する。
     * see: https://learn.microsoft.com/cpp/c-runtime-library/reference/strdup-wcsdup-mbsdup
     */
    return _strdup(src);
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_strcasecmp(const char *lhs, const char *rhs)
{
    if (lhs == NULL && rhs == NULL)
    {
        return 0;
    }

    if (lhs == NULL)
    {
        return -1;
    }

    if (rhs == NULL)
    {
        return 1;
    }

    return ascii_casecmp(lhs, rhs);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_strncasecmp(const char *lhs, const char *rhs, const size_t count)
{
    if (count == 0u)
    {
        return 0;
    }

    if (lhs == NULL && rhs == NULL)
    {
        return 0;
    }

    if (lhs == NULL)
    {
        return -1;
    }

    if (rhs == NULL)
    {
        return 1;
    }

    return ascii_casecmp_bounded(lhs, rhs, count);
}

/* Doxygen コメントは、宣言に記載 */

static int ascii_tolower(const unsigned char c)
{
    if ((c >= (unsigned char)'A') && (c <= (unsigned char)'Z'))
    {
        return (int)c + ((int)'a' - (int)'A');
    }

    return (int)c;
}

/* Doxygen コメントは、宣言に記載 */

static int cmp_sign(const int diff)
{
    if (diff < 0)
    {
        return -1;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static int ascii_casecmp_byte(const char lhs_char, const char rhs_char, int *result)
{
    const unsigned char left = (unsigned char)lhs_char;
    const unsigned char right = (unsigned char)rhs_char;
    const int diff = ascii_tolower(left) - ascii_tolower(right);

    if (diff != 0)
    {
        *result = cmp_sign(diff);
        return 1;
    }

    if (left == '\0')
    {
        *result = 0;
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int ascii_casecmp(const char *lhs, const char *rhs)
{
    size_t i;
    int result = 0;

    i = 0;
    while (ascii_casecmp_byte(lhs[i], rhs[i], &result) == 0)
    {
        i++;
    }

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int ascii_casecmp_bounded(const char *lhs, const char *rhs, const size_t count)
{
    size_t i;
    int result = 0;

    for (i = 0; i < count; i++)
    {
        if (ascii_casecmp_byte(lhs[i], rhs[i], &result) != 0)
        {
            return result;
        }
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int line_char_is_space(const char c)
{
    return (c == ' ' || c == '\t' || c == '\v' || c == '\f' || c == '\r') ? 1 : 0;
}

/* Doxygen コメントは、宣言に記載 */

static int line_contains_lf(const char *text)
{
    const char *cursor;

    for (cursor = text; *cursor != '\0'; cursor++)
    {
        if (*cursor == '\n')
        {
            return 1;
        }
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static char *line_skip_spaces(char *cursor)
{
    while (line_char_is_space(*cursor) != 0)
    {
        cursor++;
    }

    return cursor;
}

/* Doxygen コメントは、宣言に記載 */

static char *line_skip_field(char *cursor)
{
    while (*cursor != '\0' && line_char_is_space(*cursor) == 0)
    {
        cursor++;
    }

    return cursor;
}

/* Doxygen コメントは、宣言に記載 */

static size_t line_count_fields(char *line)
{
    char *cursor;
    size_t count;

    count = 0U;
    cursor = line_skip_spaces(line);
    while (*cursor != '\0')
    {
        count++;
        cursor = line_skip_spaces(line_skip_field(cursor));
    }

    return count;
}

/* Doxygen コメントは、宣言に記載 */

static char *line_terminate_field(char *field)
{
    char *end;

    end = line_skip_field(field);
    if (*end == '\0')
    {
        return end;
    }

    *end = '\0';

    return line_skip_spaces(end + 1);
}

/* Doxygen コメントは、宣言に記載 */

static char *line_find_comment(char *line)
{
    char *cursor;
    int after_space;

    /* 行頭は、空白の直後と同じに扱う。 */
    after_space = 1;

    for (cursor = line; *cursor != '\0'; cursor++)
    {
        if (*cursor == '#' && after_space != 0)
        {
            return cursor;
        }

        after_space = line_char_is_space(*cursor);
    }

    return NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int scanf_format_is_rejected(const char *format)
{
    const char *cursor;

    cursor = format;
    while (*cursor != '\0')
    {
        if (*cursor != '%')
        {
            cursor++;
            continue;
        }

        cursor++;

        if (*cursor == '%')
        {
            /* %% は変換指定として数えない。 */
            cursor++;
            continue;
        }

        if (scanf_spec_is_rejected(cursor, &cursor) != 0)
        {
            return 1;
        }
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int scanf_spec_is_rejected(const char *spec, const char **next_out)
{
    const char *cursor;
    int suppressed = 0;
    int has_width = 0;
    int allocates = 0;

    /*
     * 変換指定子の前に置ける要素 (代入の抑止、幅、割り当て修飾子、長さ修飾子) を、並びの順を問わずに読み進める。
     */
    cursor = spec;

    while (scanf_char_is_prefix(*cursor) != 0)
    {
        if (*cursor == '*')
        {
            suppressed = 1;
        }
        else if (*cursor >= '0' && *cursor <= '9')
        {
            has_width = 1;
        }
        else if (*cursor == 'm')
        {
            allocates = 1;
        }

        cursor++;
    }

    if (*cursor == '\0')
    {
        /* 変換指定子のない不完全な変換指定。何も格納しないため、判定は標準の関数に任せる。 */
        *next_out = cursor;
        return 0;
    }

    if (allocates != 0)
    {
        return 1;
    }

    if (*cursor == '[')
    {
        *next_out = scanf_skip_scanset(cursor + 1);
        return (suppressed == 0 && has_width == 0) ? 1 : 0;
    }

    *next_out = cursor + 1;

    if (*cursor == 's' || *cursor == 'S')
    {
        return (suppressed == 0 && has_width == 0) ? 1 : 0;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int scanf_char_is_prefix(const char c)
{
    /*
     * see: https://man7.org/linux/man-pages/man3/scanf.3.html
     * see: https://learn.microsoft.com/cpp/c-runtime-library/format-specification-fields-scanf-and-wscanf-functions
     */
    if (c == '*' || (c >= '0' && c <= '9') || c == 'm')
    {
        return 1;
    }

    if (c == 'h' || c == 'l' || c == 'L' || c == 'j' || c == 'z' || c == 't' || c == 'q' || c == 'I' || c == 'w')
    {
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static const char *scanf_skip_scanset(const char *set)
{
    const char *cursor;

    cursor = set;
    if (*cursor == '^')
    {
        cursor++;
    }

    /* 集合の先頭 (否定の ^ の直後を含む) の ] は、閉じる括弧ではなく集合の要素である。 */
    if (*cursor == ']')
    {
        cursor++;
    }

    while (*cursor != '\0' && *cursor != ']')
    {
        cursor++;
    }

    if (*cursor == ']')
    {
        cursor++;
    }

    return cursor;
}
