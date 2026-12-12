/**
 *******************************************************************************
 *  @file           utf8.c
 *  @brief          UTF-8 文字列の境界処理を行う内部 API を実装します。
 *
 *  切り詰め位置の直前に不完全な UTF-8 多バイト文字が残らない長さを算出し、
 *  バイト列が UTF-8 として正しい並びかを判定します。
 *
 *******************************************************************************
 */

#include <cplat/crt/utf8.h>

#include <cplat/base/char_code.h>

#include <assert.h>

/*
 * Unicode の Table 3-7 (Well-Formed UTF-8 Byte Sequences) が定める、先頭バイトごとの 2 バイト目の範囲。
 * 値は char_code.h の定数から求め、Table 3-7 の値と一致することを static_assert で確かめる。
 * see: https://www.unicode.org/versions/latest/core-spec/chapter-3/
 */

/* 後続バイトの下限 (80) */
#define UTF8_CONT_MIN CPLAT_UTF8_CONT_VALUE

/* 後続バイトの上限 (BF) */
#define UTF8_CONT_MAX (CPLAT_UTF8_CONT_VALUE | CPLAT_UTF8_CONT_DATA_MASK)

/* 先頭バイト E0 の後の 2 バイト目の下限 (A0)。U+0800 未満の過長な表現を除く。 */
#define UTF8_E0_SECOND_MIN \
    (CPLAT_UTF8_CONT_VALUE | (((CPLAT_UTF8_2BYTE_CP_MAX + 1U) >> CPLAT_UTF8_CONT_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK))

/* サロゲートの範囲 (U+D800-U+DFFF) を含む 3 バイト文字の先頭バイト (ED) */
#define UTF8_SURROGATE_LEAD (CPLAT_UTF8_LEAD3_VALUE | (CPLAT_UTF16_HIGH_SURROGATE_MIN >> CPLAT_UTF8_LEAD3_SHIFT))

/* 先頭バイト ED の後の 2 バイト目の上限 (9F)。U+D800 以上のサロゲートを除く。 */
#define UTF8_ED_SECOND_MAX \
    (CPLAT_UTF8_CONT_VALUE | \
     (((CPLAT_UTF16_HIGH_SURROGATE_MIN - 1U) >> CPLAT_UTF8_CONT_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK))

/* 先頭バイト F0 の後の 2 バイト目の下限 (90)。U+10000 未満の過長な表現を除く。 */
#define UTF8_F0_SECOND_MIN \
    (CPLAT_UTF8_CONT_VALUE | ((CPLAT_UTF16_SURROGATE_BASE >> CPLAT_UTF8_LEAD3_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK))

/* 先頭バイト F4 の後の 2 バイト目の上限 (8F)。U+10FFFF を超える値を除く。 */
#define UTF8_F4_SECOND_MAX \
    (CPLAT_UTF8_CONT_VALUE | ((CPLAT_UNICODE_CODE_POINT_MAX >> CPLAT_UTF8_LEAD3_SHIFT) & CPLAT_UTF8_CONT_DATA_MASK))

static_assert(UTF8_CONT_MIN == 0x80U, "cplat: UTF-8 continuation byte minimum must be 0x80");
static_assert(UTF8_CONT_MAX == 0xBFU, "cplat: UTF-8 continuation byte maximum must be 0xBF");
static_assert(UTF8_E0_SECOND_MIN == 0xA0U, "cplat: UTF-8 second byte minimum after E0 must be 0xA0");
static_assert(UTF8_SURROGATE_LEAD == 0xEDU, "cplat: UTF-8 surrogate lead byte must be 0xED");
static_assert(UTF8_ED_SECOND_MAX == 0x9FU, "cplat: UTF-8 second byte maximum after ED must be 0x9F");
static_assert(UTF8_F0_SECOND_MIN == 0x90U, "cplat: UTF-8 second byte minimum after F0 must be 0x90");
static_assert(UTF8_F4_SECOND_MAX == 0x8FU, "cplat: UTF-8 second byte maximum after F4 must be 0x8F");

/**
 *  @brief          UTF-8 の先頭バイトから、後続バイトの数と 2 バイト目の範囲を求めます。
 *  @param[in]      lead        判定する先頭バイトです。ASCII (`00`-`7F`) を渡してはなりません。
 *  @param[out]     second_min  2 バイト目の下限の格納先です。NULL を渡してはなりません。
 *  @param[out]     second_max  2 バイト目の上限の格納先です。NULL を渡してはなりません。
 *  @return         後続バイトの数 (1 から 3) を返します。@p lead が先頭バイトとして不正な場合は 0 を返します。
 *
 *  Table 3-7 に沿って、`C2`-`DF`、`E0`、`E1`-`EC`、`ED`、`EE`-`EF`、`F0`、`F1`-`F3`、`F4` を先頭バイトとします。\n
 *  後続バイト (`80`-`BF`)、`C0`、`C1`、`F5`-`FF` の場合は 0 を返し、@p second_min と @p second_max を変更しません。
 */
static size_t utf8_lead_rule(unsigned char lead, unsigned char *second_min, unsigned char *second_max);

/* Doxygen コメントは、宣言に記載 */

size_t cplat_internal_utf8_trimmed_length(const char *text, const size_t len)
{
    size_t pos;
    size_t cont_count;
    size_t expected_len;
    unsigned char lead;

    if (text == NULL || len == 0U)
    {
        return 0U;
    }

    pos = len - 1U;
    cont_count = 0U;

    /* 末尾の連続する後続バイト (10xxxxxx) を、最大 3 [byte] までさかのぼって先頭バイトの位置を探す。 */
    while (pos > 0U && cont_count < CPLAT_UTF8_MAX_CONT_BYTES &&
           (((unsigned char)text[pos] & CPLAT_UTF8_CONT_MASK) == CPLAT_UTF8_CONT_VALUE))
    {
        pos--;
        cont_count++;
    }

    lead = (unsigned char)text[pos];

    if ((lead & CPLAT_UTF8_LEAD2_MASK) == CPLAT_UTF8_LEAD2_VALUE)
    {
        expected_len = CPLAT_UTF8_BYTES_2;
    }
    else if ((lead & CPLAT_UTF8_LEAD3_MASK) == CPLAT_UTF8_LEAD3_VALUE)
    {
        expected_len = CPLAT_UTF8_BYTES_3;
    }
    else if ((lead & CPLAT_UTF8_LEAD4_MASK) == CPLAT_UTF8_LEAD4_VALUE)
    {
        expected_len = CPLAT_UTF8_BYTES_4;
    }
    else
    {
        /* ASCII 文字、または先頭バイトのない不正な後続バイトの並びは変更しない。 */
        return len;
    }

    if ((len - pos) < expected_len)
    {
        return pos;
    }

    return len;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_utf8_is_valid(const char *text, const size_t len)
{
    size_t pos;

    if (text == NULL)
    {
        return 0;
    }

    pos = 0U;

    while (pos < len)
    {
        const unsigned char lead = (unsigned char)text[pos];
        unsigned char second_min;
        unsigned char second_max;
        unsigned char second;
        size_t cont_count;
        size_t index;

        if (lead < CPLAT_ASCII_BOUND_U8)
        {
            pos++;
            continue;
        }

        cont_count = utf8_lead_rule(lead, &second_min, &second_max);
        if (cont_count == 0U)
        {
            return 0;
        }

        /* 末尾で途切れた並びは、後続バイトが足りないため不正とする。 */
        if ((len - pos) <= cont_count)
        {
            return 0;
        }

        second = (unsigned char)text[pos + 1U];
        if (second < second_min || second > second_max)
        {
            return 0;
        }

        for (index = 2U; index <= cont_count; index++)
        {
            const unsigned char cont = (unsigned char)text[pos + index];

            if (cont < UTF8_CONT_MIN || cont > UTF8_CONT_MAX)
            {
                return 0;
            }
        }

        pos += cont_count + 1U;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static size_t utf8_lead_rule(const unsigned char lead, unsigned char *second_min, unsigned char *second_max)
{
    size_t cont_count;
    unsigned char min_value = (unsigned char)UTF8_CONT_MIN;
    unsigned char max_value = (unsigned char)UTF8_CONT_MAX;

    if (lead >= CPLAT_UTF8_LEAD2_MIN && lead <= CPLAT_UTF8_LEAD2_MAX)
    {
        cont_count = CPLAT_UTF8_BYTES_2 - 1U;
    }
    else if (lead >= CPLAT_UTF8_LEAD3_MIN && lead <= CPLAT_UTF8_LEAD3_MAX)
    {
        cont_count = CPLAT_UTF8_BYTES_3 - 1U;

        if (lead == CPLAT_UTF8_LEAD3_MIN)
        {
            min_value = (unsigned char)UTF8_E0_SECOND_MIN;
        }
        else if (lead == UTF8_SURROGATE_LEAD)
        {
            max_value = (unsigned char)UTF8_ED_SECOND_MAX;
        }
    }
    else if (lead >= CPLAT_UTF8_LEAD4_MIN && lead <= CPLAT_UTF8_LEAD4_MAX)
    {
        cont_count = CPLAT_UTF8_BYTES_4 - 1U;

        if (lead == CPLAT_UTF8_LEAD4_MIN)
        {
            min_value = (unsigned char)UTF8_F0_SECOND_MIN;
        }
        else if (lead == CPLAT_UTF8_LEAD4_MAX)
        {
            max_value = (unsigned char)UTF8_F4_SECOND_MAX;
        }
    }
    else
    {
        /* 単独の後続バイト (80-BF)、過長な表現の C0 と C1、U+10FFFF を超える F5-FF は先頭バイトにならない。 */
        return 0U;
    }

    *second_min = min_value;
    *second_max = max_value;

    return cont_count;
}
