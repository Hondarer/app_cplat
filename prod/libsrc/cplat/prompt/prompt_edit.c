/**
 *  @file           prompt_edit.c
 *  @brief          プロンプトの UTF-8 編集バッファーを管理する内部 API を実装します。
 */

#include <cplat/prompt/prompt_edit.h>
#include "prompt_platform.h"

#include <cplat/base/char_code.h>
#include <cplat/base/result.h>

#include <cplat/prompt/prompt.h>
#include <cplat/crt/stdlib.h>

#include <assert.h>
#include <stdlib.h>
#include <string.h>

/* 編集バッファー拡張時の容量倍率 */
#define PROMPT_EDIT_CAPACITY_GROWTH_FACTOR 2U
static_assert(PROMPT_EDIT_CAPACITY_GROWTH_FACTOR >= 2U, "cplat: growth factor must expand capacity");

/* 全角文字の表示幅 [桁] */
#define PROMPT_EDIT_WIDE_CHAR_COLUMNS 2U

/* 複数補完候補があることを示す飽和カウント値 [個] */
#define PROMPT_EDIT_COMPLETIONS_MULTIPLE 2U

/* Unicode Blocks.txt の結合ダイアクリティカル記号範囲 (表示幅 0 [桁]) */
#define PROMPT_EDIT_COMBINING_MARK_MIN 0x0300U
#define PROMPT_EDIT_COMBINING_MARK_MAX 0x036FU

/* Unicode Blocks.txt の平仮名範囲 */
#define PROMPT_EDIT_HIRAGANA_MIN 0x3040U
#define PROMPT_EDIT_HIRAGANA_MAX 0x309FU

/* Unicode Blocks.txt の片仮名範囲 */
#define PROMPT_EDIT_KATAKANA_MIN 0x30A0U
#define PROMPT_EDIT_KATAKANA_MAX 0x30FFU

/* Unicode Blocks.txt の CJK 統合漢字拡張 A 範囲 */
#define PROMPT_EDIT_CJK_EXT_A_MIN 0x3400U
#define PROMPT_EDIT_CJK_EXT_A_MAX 0x4DBFU

/* Unicode Blocks.txt の CJK 統合漢字基本面範囲 */
#define PROMPT_EDIT_CJK_UNIFIED_MIN 0x4E00U
#define PROMPT_EDIT_CJK_UNIFIED_MAX 0x9FFFU

/* Unicode EastAsianWidth.txt の第 2 漢字面 (SIP) 全角範囲 */
#define PROMPT_EDIT_SIP_MIN 0x20000U
#define PROMPT_EDIT_SIP_MAX 0x2FFFFU

/* ECMA-48 CSI シーケンス接頭辞 (ESC + '[') の長さ [byte] */
#define PROMPT_EDIT_CSI_PREFIX_LEN 2U

/* ECMA-48 CSI シーケンスのパラメーター バイト範囲 (0x30..0x3F) */
#define PROMPT_EDIT_CSI_PARAM_MIN 0x30U
#define PROMPT_EDIT_CSI_PARAM_MAX 0x3FU

/* ECMA-48 CSI シーケンスの中間バイト範囲 (0x20..0x2F) */
#define PROMPT_EDIT_CSI_INTER_MIN 0x20U
#define PROMPT_EDIT_CSI_INTER_MAX 0x2FU

static int utf8_is_continuation(unsigned char c);

/* Doxygen コメントは、宣言に記載 */

void prompt_line_clear(cplat_line_buffer *line)
{
    if (line != NULL)
    {
        line->length = 0U;

        if (line->data != NULL)
        {
            line->data[0] = '\0';
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

int prompt_line_store(cplat_line_buffer *line, const char *text, const size_t length)
{
    const size_t required = length + 1U;

    if (cplat_internal_prompt_edit_ensure_capacity(&line->data, &line->capacity, required, required) != 0)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    memcpy(line->data, text, length);
    line->data[length] = '\0';
    line->length = length;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_utf8_prev_boundary(const char *buf, size_t pos)
{
    if (pos == 0U)
    {
        return 0U;
    }

    pos--;

    while (pos > 0U && utf8_is_continuation((unsigned char)buf[pos]))
    {
        pos--;
    }

    return pos;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_utf8_next_boundary(const char *buf, size_t len, size_t pos)
{
    if (pos >= len)
    {
        return len;
    }

    pos++;

    while (pos < len && utf8_is_continuation((unsigned char)buf[pos]))
    {
        pos++;
    }

    return pos;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_utf8_sanitize_boundary(const char *buf, size_t len, size_t pos)
{
    if (pos > len)
    {
        pos = len;
    }
    while (pos > 0U && pos < len && utf8_is_continuation((unsigned char)buf[pos]))
    {
        pos--;
    }

    return pos;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_prompt_edit_ensure_capacity(char **buf, size_t *cap, size_t max_bytes, size_t required)
{
    size_t new_cap;
    char *new_buf;

    if (buf == NULL || cap == NULL)
    {
        return -1;
    }

    /* 要求容量が現在の容量以下の場合は無処理で成功とする。 */
    if (required <= *cap)
    {
        return 0;
    }

    /* 要求容量が最大容量を超える場合は失敗とする。 */
    if (required > max_bytes)
    {
        return -1;
    }

    new_cap = *cap;

    /* 要求容量を満たすまで容量を倍増させ、最大容量を超える場合は最大容量に合わせる。 */
    while (new_cap < required)
    {
        size_t next_cap = new_cap * PROMPT_EDIT_CAPACITY_GROWTH_FACTOR;
        if (next_cap <= new_cap || next_cap > max_bytes)
        {
            next_cap = max_bytes;
        }

        new_cap = next_cap;
    }

    new_buf = (char *)cplat_realloc(*buf, new_cap, 1U);
    if (new_buf == NULL)
    {
        return -1;
    }

    *buf = new_buf;
    *cap = new_cap;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_prompt_edit_resolve_options(size_t requested_history_max, size_t requested_initial_capacity,
                                                size_t requested_max_bytes, size_t initial_capacity_default,
                                                size_t *history_max, size_t *initial_capacity, size_t *max_bytes)
{
    size_t resolved_history_max = requested_history_max;
    size_t resolved_max_bytes = requested_max_bytes;
    size_t resolved_initial_capacity = requested_initial_capacity;

    /* 履歴の最大保持数が未指定の場合は既定値を補う。 */
    if (resolved_history_max == 0U)
    {
        resolved_history_max = CPLAT_PROMPT_HISTORY_DEFAULT;
    }

    /* 入力の最大バイト数が未指定の場合は既定値を補い、終端 NUL を含めるため最小 2 [byte] を保証する。 */
    if (resolved_max_bytes == 0U)
    {
        resolved_max_bytes = CPLAT_PROMPT_INPUT_BYTES_DEFAULT;
    }

    if (resolved_max_bytes < CPLAT_PROMPT_EDIT_CAPACITY_MIN_BYTES)
    {
        resolved_max_bytes = CPLAT_PROMPT_EDIT_CAPACITY_MIN_BYTES;
    }

    /* 初期容量が未指定の場合は既定値を補い、最小 2 [byte] から最大容量の範囲に収める。 */
    if (resolved_initial_capacity == 0U)
    {
        resolved_initial_capacity = initial_capacity_default;
    }

    if (resolved_initial_capacity < CPLAT_PROMPT_EDIT_CAPACITY_MIN_BYTES)
    {
        resolved_initial_capacity = CPLAT_PROMPT_EDIT_CAPACITY_MIN_BYTES;
    }

    if (resolved_initial_capacity > resolved_max_bytes)
    {
        resolved_initial_capacity = resolved_max_bytes;
    }

    if (history_max != NULL)
    {
        *history_max = resolved_history_max;
    }

    if (initial_capacity != NULL)
    {
        *initial_capacity = resolved_initial_capacity;
    }

    if (max_bytes != NULL)
    {
        *max_bytes = resolved_max_bytes;
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_prompt_edit_validate_initial_text(const char *initial_text, size_t max_bytes, size_t *length_out)
{
    size_t length = 0U;

    if (length_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *length_out = 0U;

    if (initial_text == NULL)
    {
        return CPLAT_OK;
    }

    /* 制御文字 (0x00〜0x1F、0x7F) が含まれていないか走査する。 */
    while (initial_text[length] != '\0')
    {
        const unsigned char byte = (unsigned char)initial_text[length];

        if ((byte < CPLAT_ASCII_PRINTABLE_MIN) || (byte == CPLAT_ASCII_DEL))
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        length++;
    }

    /* 文字列長が入力欄の最大容量 (終端 NUL を除く) を超えていないか検査する。 */
    if ((max_bytes == 0U) || (length > (max_bytes - 1U)))
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    *length_out = length;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_char_display_width(const char *buf, size_t len, size_t pos)
{
    unsigned char first_byte;
    unsigned int code_point;

    if (pos >= len)
    {
        return 0U;
    }

    first_byte = (unsigned char)buf[pos];

    if ((first_byte & CPLAT_UTF8_ASCII_MASK) == 0U)
    {
        return 1U;
    }

    if ((first_byte & CPLAT_UTF8_LEAD2_MASK) == CPLAT_UTF8_LEAD2_VALUE && pos + 1U < len)
    {
        code_point = ((unsigned int)(first_byte & CPLAT_UTF8_LEAD2_DATA_MASK) << CPLAT_UTF8_CONT_SHIFT) |
                     (unsigned int)((unsigned char)buf[pos + 1U] & CPLAT_UTF8_CONT_DATA_MASK);
        if (code_point >= PROMPT_EDIT_COMBINING_MARK_MIN && code_point <= PROMPT_EDIT_COMBINING_MARK_MAX)
        {
            return 0U;
        }

        return 1U;
    }

    if ((first_byte & CPLAT_UTF8_LEAD3_MASK) == CPLAT_UTF8_LEAD3_VALUE && pos + 2U < len)
    {
        code_point =
            ((unsigned int)(first_byte & CPLAT_UTF8_LEAD3_DATA_MASK) << CPLAT_UTF8_LEAD3_SHIFT) |
            ((unsigned int)((unsigned char)buf[pos + 1U] & CPLAT_UTF8_CONT_DATA_MASK) << CPLAT_UTF8_CONT_SHIFT) |
            (unsigned int)((unsigned char)buf[pos + 2U] & CPLAT_UTF8_CONT_DATA_MASK);

        if (code_point >= PROMPT_EDIT_CJK_UNIFIED_MIN && code_point <= PROMPT_EDIT_CJK_UNIFIED_MAX)
        {
            return PROMPT_EDIT_WIDE_CHAR_COLUMNS;
        }

        if (code_point >= PROMPT_EDIT_HIRAGANA_MIN && code_point <= PROMPT_EDIT_HIRAGANA_MAX)
        {
            return PROMPT_EDIT_WIDE_CHAR_COLUMNS;
        }

        if (code_point >= PROMPT_EDIT_KATAKANA_MIN && code_point <= PROMPT_EDIT_KATAKANA_MAX)
        {
            return PROMPT_EDIT_WIDE_CHAR_COLUMNS;
        }

        if (code_point >= PROMPT_EDIT_CJK_EXT_A_MIN && code_point <= PROMPT_EDIT_CJK_EXT_A_MAX)
        {
            return PROMPT_EDIT_WIDE_CHAR_COLUMNS;
        }

        return 1U;
    }

    if ((first_byte & CPLAT_UTF8_LEAD4_MASK) == CPLAT_UTF8_LEAD4_VALUE && pos + 3U < len)
    {
        code_point =
            ((unsigned int)(first_byte & CPLAT_UTF8_LEAD4_DATA_MASK) << CPLAT_UTF8_LEAD4_SHIFT) |
            ((unsigned int)((unsigned char)buf[pos + 1U] & CPLAT_UTF8_CONT_DATA_MASK) << CPLAT_UTF8_LEAD3_SHIFT) |
            ((unsigned int)((unsigned char)buf[pos + 2U] & CPLAT_UTF8_CONT_DATA_MASK) << CPLAT_UTF8_CONT_SHIFT) |
            (unsigned int)((unsigned char)buf[pos + 3U] & CPLAT_UTF8_CONT_DATA_MASK);

        /*
         * Unicode 17.0 の East_Asian_Width=W に含まれる補助平面の絵文字を 2 桁として扱う。
         * see: https://www.unicode.org/Public/17.0.0/ucd/EastAsianWidth.txt
         */
        static const unsigned int wide_symbols[][2] = {
            {0x1F004U, 0x1F004U}, {0x1F0CFU, 0x1F0CFU}, {0x1F18EU, 0x1F18EU}, {0x1F191U, 0x1F19AU},
            {0x1F200U, 0x1F202U}, {0x1F210U, 0x1F23BU}, {0x1F240U, 0x1F248U}, {0x1F250U, 0x1F251U},
            {0x1F260U, 0x1F265U}, {0x1F300U, 0x1F320U}, {0x1F32DU, 0x1F335U}, {0x1F337U, 0x1F37CU},
            {0x1F37EU, 0x1F393U}, {0x1F3A0U, 0x1F3CAU}, {0x1F3CFU, 0x1F3D3U}, {0x1F3E0U, 0x1F3F0U},
            {0x1F3F4U, 0x1F3F4U}, {0x1F3F8U, 0x1F43EU}, {0x1F440U, 0x1F440U}, {0x1F442U, 0x1F4FCU},
            {0x1F4FFU, 0x1F53DU}, {0x1F54BU, 0x1F54EU}, {0x1F550U, 0x1F567U}, {0x1F57AU, 0x1F57AU},
            {0x1F595U, 0x1F596U}, {0x1F5A4U, 0x1F5A4U}, {0x1F5FBU, 0x1F64FU}, {0x1F680U, 0x1F6C5U},
            {0x1F6CCU, 0x1F6CCU}, {0x1F6D0U, 0x1F6D2U}, {0x1F6D5U, 0x1F6D8U}, {0x1F6DCU, 0x1F6DFU},
            {0x1F6EBU, 0x1F6ECU}, {0x1F6F4U, 0x1F6FCU}, {0x1F7E0U, 0x1F7EBU}, {0x1F7F0U, 0x1F7F0U},
            {0x1F90CU, 0x1F93AU}, {0x1F93CU, 0x1F945U}, {0x1F947U, 0x1F9FFU}, {0x1FA70U, 0x1FA7CU},
            {0x1FA80U, 0x1FA8AU}, {0x1FA8EU, 0x1FAC6U}, {0x1FAC8U, 0x1FAC8U}, {0x1FACDU, 0x1FADCU},
            {0x1FADFU, 0x1FAEAU}, {0x1FAEFU, 0x1FAF8U},
        };
        size_t i;

        for (i = 0U; i < sizeof(wide_symbols) / sizeof(wide_symbols[0]); i++)
        {
            if (code_point >= wide_symbols[i][0] && code_point <= wide_symbols[i][1])
            {
                return PROMPT_EDIT_WIDE_CHAR_COLUMNS;
            }
        }

        if (code_point >= PROMPT_EDIT_SIP_MIN && code_point <= PROMPT_EDIT_SIP_MAX)
        {
            return PROMPT_EDIT_WIDE_CHAR_COLUMNS;
        }

        return 1U;
    }

    return 1U;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_sgr_sequence_len(const char *buf, size_t len, size_t pos)
{
    size_t i;

    if (pos + PROMPT_EDIT_CSI_PREFIX_LEN >= len || (unsigned char)buf[pos] != CPLAT_ASCII_ESC || buf[pos + 1U] != '[')
    {
        return 0U;
    }

    i = pos + PROMPT_EDIT_CSI_PREFIX_LEN;

    /* エスケープ シーケンスの終端文字 'm' を検索し、SGR シーケンス全体の長さを算出する。 */
    while (i < len)
    {
        unsigned char ch;

        ch = (unsigned char)buf[i];
        if (ch == 'm')
        {
            return i - pos + 1U;
        }

        if ((ch >= PROMPT_EDIT_CSI_PARAM_MIN && ch <= PROMPT_EDIT_CSI_PARAM_MAX) ||
            (ch >= PROMPT_EDIT_CSI_INTER_MIN && ch <= PROMPT_EDIT_CSI_INTER_MAX))
        {
            i++;
            continue;
        }

        return 0U;
    }

    return 0U;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_visible_bytes_from(const char *buf, size_t len, size_t start, size_t max_cols)
{
    size_t pos;
    size_t cols;
    size_t char_width;
    size_t sgr_len;

    pos = start;
    cols = 0U;

    /* 表示幅の上限に達するまで文字ごとの表示幅を加算し、収まるバイト数を算出する。 */
    while (pos < len)
    {
        sgr_len = cplat_internal_prompt_edit_sgr_sequence_len(buf, len, pos);
        if (sgr_len > 0U)
        {
            pos += sgr_len;
            continue;
        }

        if (cols >= max_cols)
        {
            break;
        }

        char_width = cplat_internal_prompt_edit_char_display_width(buf, len, pos);
        if ((cols + char_width) > max_cols)
        {
            break;
        }

        cols += char_width;
        pos = cplat_internal_prompt_edit_utf8_next_boundary(buf, len, pos);
    }

    return pos - start;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_display_width_between(const char *buf, size_t len, size_t start, size_t end)
{
    size_t pos;
    size_t width;
    size_t sgr_len;

    if (end > len)
    {
        end = len;
    }

    pos = start;
    width = 0U;

    /* 範囲内の各文字の表示幅を合算する。SGR シーケンスは表示幅に含めない。 */
    while (pos < end)
    {
        sgr_len = cplat_internal_prompt_edit_sgr_sequence_len(buf, end, pos);
        if (sgr_len > 0U)
        {
            pos += sgr_len;
            continue;
        }

        width += cplat_internal_prompt_edit_char_display_width(buf, len, pos);
        pos = cplat_internal_prompt_edit_utf8_next_boundary(buf, len, pos);
    }

    return width;
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_display_width(const char *text)
{
    size_t len = 0U;

    if (text != NULL)
    {
        len = strlen(text);
    }

    return cplat_internal_prompt_edit_display_width_between(text, len, 0U, len);
}

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_prompt_edit_adjust_view_start(const char *buf, size_t len, size_t cursor, size_t view_start,
                                                    size_t input_cols)
{
    view_start = cplat_internal_prompt_edit_utf8_sanitize_boundary(buf, len, view_start);

    /* カーソルが表示開始位置より左にある場合は表示開始位置をカーソル位置まで戻す。 */
    if (cursor < view_start)
    {
        view_start = cursor;
    }

    /* カーソルが表示幅に収まるまで表示開始位置を右へ進める。 */
    while (cplat_internal_prompt_edit_display_width_between(buf, len, view_start, cursor) > input_cols)
    {
        view_start = cplat_internal_prompt_edit_utf8_next_boundary(buf, len, view_start);
    }

    return view_start;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_prompt_edit_utf8_complete(const char *buf, size_t len)
{
    size_t pos;
    size_t required;
    unsigned char first;

    if (len == 0U)
    {
        return 1;
    }

    pos = cplat_internal_prompt_edit_utf8_prev_boundary(buf, len);
    first = (unsigned char)buf[pos];

    /* 先頭バイトの値から UTF-8 文字に必要なバイト数を判定し、末尾の文字が完成しているか検証する。 */
    if (first < CPLAT_ASCII_BOUND_U8)
    {
        required = CPLAT_UTF8_BYTES_1;
    }
    else if (first >= CPLAT_UTF8_LEAD2_MIN && first <= CPLAT_UTF8_LEAD2_MAX)
    {
        required = CPLAT_UTF8_BYTES_2;
    }
    else if (first >= CPLAT_UTF8_LEAD3_MIN && first <= CPLAT_UTF8_LEAD3_MAX)
    {
        required = CPLAT_UTF8_BYTES_3;
    }
    else if (first >= CPLAT_UTF8_LEAD4_MIN && first <= CPLAT_UTF8_LEAD4_MAX)
    {
        required = CPLAT_UTF8_BYTES_4;
    }
    else
    {
        return 0;
    }

    return len - pos == required;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_prompt_edit_completions_reset(cplat_prompt_completions *completions, const char *line,
                                                  size_t cursor, size_t max_bytes)
{
    completions->line = line;
    completions->cursor = cursor;
    completions->max_bytes = max_bytes;
    completions->count = 0U;
    completions->start = 0U;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_prompt_edit_completions_dispose(cplat_prompt_completions *completions)
{
    cplat_free(completions->candidate);
    completions->candidate = NULL;
    completions->capacity = 0U;
    completions->count = 0U;
}

/* Doxygen コメントは、宣言に記載 */

const char *cplat_internal_prompt_edit_completion_suffix(const cplat_prompt_completions *completions)
{
    const char *suffix;

    if (completions->count != 1U)
    {
        return NULL;
    }

    suffix = completions->candidate + completions->cursor - completions->start;
    if (*suffix == '\0')
    {
        return NULL;
    }

    return suffix;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_prompt_completions_add(cplat_prompt_completions *completions, size_t start, const char *candidate)
{
    size_t length;
    size_t prefix;
    int result;

    if (completions == NULL || candidate == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (start > completions->cursor ||
        cplat_internal_prompt_edit_utf8_sanitize_boundary(completions->line, completions->cursor, start) != start)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_internal_prompt_edit_validate_initial_text(candidate, completions->max_bytes, &length);
    if (result != CPLAT_OK)
    {
        return result;
    }

    prefix = completions->cursor - start;
    if (length < prefix || memcmp(candidate, completions->line + start, prefix) != 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (start >= completions->max_bytes || length >= completions->max_bytes - start)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    if (completions->count == 0U)
    {
        if (cplat_internal_prompt_edit_ensure_capacity(&completions->candidate, &completions->capacity,
                                                       completions->max_bytes, length + 1U) != 0)
        {
            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        memcpy(completions->candidate, candidate, length + 1U);
        completions->start = start;
        completions->count = 1U;
    }
    else if (completions->start != start || strcmp(completions->candidate, candidate) != 0)
    {
        /* 2 件以上かどうかだけを保持し、候補数のオーバーフローを避ける。 */
        completions->count = PROMPT_EDIT_COMPLETIONS_MULTIPLE;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_prompt_edit_complete(cplat_prompt_completions *completions, cplat_prompt_completion_fn fn,
                                         void *user_data, const char *line, size_t len, size_t cursor, size_t max_bytes)
{
    cplat_internal_prompt_edit_completions_reset(completions, line, cursor, max_bytes);

    if (fn != NULL && len > 0U && cursor == len && cplat_internal_prompt_edit_utf8_complete(line, len))
    {
        fn(line, cursor, completions, user_data);
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_prompt_edit_completion_accept(cplat_prompt_completions *completions, char **buf, size_t *cap,
                                                 size_t max_bytes, size_t *len, size_t *cursor)
{
    const char *suffix = cplat_internal_prompt_edit_completion_suffix(completions);
    size_t length;

    if (suffix == NULL)
    {
        return 0;
    }

    length = completions->start + strlen(completions->candidate);
    if (cplat_internal_prompt_edit_ensure_capacity(buf, cap, max_bytes, length + 1U) != 0)
    {
        return 0;
    }

    memcpy(*buf + completions->start, completions->candidate, length - completions->start + 1U);
    *len = length;
    *cursor = length;
    completions->count = 0U;

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_prompt_edit_utf16_feed(cplat_internal_prompt_utf16_input *input, unsigned int unit)
{
    unsigned int code_point = unit;

    /*
     * 保留中の上位サロゲートがある場合は、後続のコード単位と組み合わせてコード ポイントを合成する。
     * 上位サロゲートは後続の入力を待つため保留し、孤立した下位サロゲートは置換文字 U+FFFD とする。
     */
    if (input->high_surrogate != 0U)
    {
        unsigned int high = input->high_surrogate;
        input->high_surrogate = 0U;

        if (unit >= CPLAT_UTF16_LOW_SURROGATE_MIN && unit <= CPLAT_UTF16_LOW_SURROGATE_MAX)
        {
            code_point = CPLAT_UTF16_SURROGATE_BASE +
                         ((high - CPLAT_UTF16_HIGH_SURROGATE_MIN) << CPLAT_UTF16_SURROGATE_SHIFT) +
                         (unit - CPLAT_UTF16_LOW_SURROGATE_MIN);
        }
        else
        {
            input->pending_unit = unit;
            input->has_pending_unit = 1U;
            code_point = CPLAT_UNICODE_REPLACEMENT_CHAR;
        }
    }
    else if (unit >= CPLAT_UTF16_HIGH_SURROGATE_MIN && unit <= CPLAT_UTF16_HIGH_SURROGATE_MAX)
    {
        input->high_surrogate = unit;
        return;
    }
    else if (unit >= CPLAT_UTF16_LOW_SURROGATE_MIN && unit <= CPLAT_UTF16_LOW_SURROGATE_MAX)
    {
        code_point = CPLAT_UNICODE_REPLACEMENT_CHAR;
    }

    input->offset = 0U;

    /* コード ポイントの範囲に応じて UTF-8 バイト列へエンコードする。 */
    if (code_point <= CPLAT_UTF8_1BYTE_CP_MAX)
    {
        input->length = CPLAT_UTF8_BYTES_1;
        input->bytes[0] = (unsigned char)code_point;
    }
    else if (code_point <= CPLAT_UTF8_2BYTE_CP_MAX)
    {
        input->length = CPLAT_UTF8_BYTES_2;
        input->bytes[0] = (unsigned char)(CPLAT_UTF8_LEAD2_VALUE | (code_point >> CPLAT_UTF8_CONT_SHIFT));
        input->bytes[1] = (unsigned char)(CPLAT_UTF8_CONT_VALUE | (code_point & CPLAT_UTF8_CONT_DATA_MASK));
    }
    else if (code_point <= CPLAT_UTF8_3BYTE_CP_MAX)
    {
        input->length = CPLAT_UTF8_BYTES_3;
        input->bytes[0] = (unsigned char)(CPLAT_UTF8_LEAD3_VALUE | (code_point >> CPLAT_UTF8_LEAD3_SHIFT));
        input->bytes[1] = (unsigned char)(CPLAT_UTF8_CONT_VALUE |
                                          ((code_point >> CPLAT_UTF8_CONT_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK));
        input->bytes[2] = (unsigned char)(CPLAT_UTF8_CONT_VALUE | (code_point & CPLAT_UTF8_CONT_DATA_MASK));
    }
    else
    {
        input->length = CPLAT_UTF8_BYTES_4;
        input->bytes[0] = (unsigned char)(CPLAT_UTF8_LEAD4_VALUE | (code_point >> CPLAT_UTF8_LEAD4_SHIFT));
        input->bytes[1] = (unsigned char)(CPLAT_UTF8_CONT_VALUE |
                                          ((code_point >> CPLAT_UTF8_LEAD3_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK));
        input->bytes[2] = (unsigned char)(CPLAT_UTF8_CONT_VALUE |
                                          ((code_point >> CPLAT_UTF8_CONT_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK));
        input->bytes[3] = (unsigned char)(CPLAT_UTF8_CONT_VALUE | (code_point & CPLAT_UTF8_CONT_DATA_MASK));
    }
}

/*
 * UTF-8 の後続バイト (0x80〜0xBF) であるかを判定する。
 * 後続バイトであれば 1、それ以外であれば 0 を返す。
 */
static int utf8_is_continuation(unsigned char c)
{
    return (c & CPLAT_UTF8_CONT_MASK) == CPLAT_UTF8_CONT_VALUE;
}
