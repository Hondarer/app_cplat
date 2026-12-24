/**
 *******************************************************************************
 *  @file           account_id.c
 *  @brief          アカウント識別子の変換と比較を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  本ファイルは OS の関数を呼びません。\n
 *  Windows の SID の形の検査も、OS の関数 (`IsValidSid`) を使わず、版、副権限の数、長さで行います。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/account/account.h>
#include <cplat/account/account_internal.h>

#include <cplat/base/platform.h>
#include <cplat/base/result.h>

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static_assert(sizeof(cplat_account_id) == 76U, "cplat: cplat_account_id must be 76 bytes");
static_assert(CPLAT_ACCOUNT_ID_VALUE_SIZE == 68U, "cplat: account id value size must match SECURITY_MAX_SID_SIZE");

/** SID の版。 */
#define ACCOUNT_SID_REVISION 1U

/** SID の先頭 (版、副権限の数、識別子権限) の長さ [byte]。 */
#define ACCOUNT_SID_HEADER_SIZE 8U

/** SID の副権限 1 個の長さ [byte]。 */
#define ACCOUNT_SID_SUB_AUTHORITY_SIZE 4U

/** SID の副権限の最大数。 */
#define ACCOUNT_SID_SUB_AUTHORITY_MAX 15U

/** Linux の識別子の長さ [byte]。 */
#define ACCOUNT_NUMBER_SIZE 4U

/** 識別子権限 (6 [byte]) を 16 進で表す場合の最大の桁数。 */
#define ACCOUNT_SID_AUTHORITY_HEX_DIGITS_MAX 12U

/** 10 進の数値の解析結果。 */
typedef enum account_id_decimal_status
{
    ACCOUNT_DECIMAL_OK = 0,       /**< 数値を得た。 */
    ACCOUNT_DECIMAL_NO_DIGIT = 1, /**< 桁がない。 */
    ACCOUNT_DECIMAL_OVERFLOW = 2  /**< UINT32_MAX を超える。 */
} account_id_decimal_status;

/**
 *  @brief          種別が USER または GROUP かを判定します。
 *  @param[in]      kind 種別の値。
 *  @return         USER または GROUP の場合は 1、それ以外は 0 を返します。
 *
 *  @ref cplat_account_kind の型の引数とメンバーにも、利用者が範囲外の値を入れられるため、
 *  公開の境界で受けた種別は、本関数で検証します。
 */
static int account_id_is_kind_valid(uint32_t kind);

/**
 *  @brief          識別子が、この OS で有効な形かを判定します。
 *  @param[in]      id 識別子。NULL を渡してはなりません。
 *  @return         有効な場合は 1、それ以外は 0 を返します。
 *
 *  `value` の `size` より後ろは検査しません。
 */
static int account_id_is_valid(const cplat_account_id *id);

/**
 *  @brief          SID のバイト列の形を判定します。
 *  @param[in]      sid  SID のバイト列。
 *  @param[in]      size @p sid の長さ [byte]。
 *  @return         有効な形の場合は 1、それ以外は 0 を返します。
 */
static int account_id_is_sid_shape_valid(const uint8_t *sid, size_t size);

/**
 *  @brief          識別子を、この OS の文字列表現へ組み立てます。
 *  @param[in]      id   有効な識別子。
 *  @param[out]     text 格納先。@ref CPLAT_ACCOUNT_ID_TEXT_SIZE [byte] 以上。
 *  @return         終端を除く文字数を返します。
 */
static size_t account_id_format(const cplat_account_id *id, char *text);

/**
 *  @brief          この OS の文字列表現から識別子を作ります。
 *  @param[in]      text   文字列表現。
 *  @param[in]      kind   識別子の種別。
 *  @param[out]     id_out 識別子の格納先。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE のいずれかを返します。
 */
static int account_id_parse(const char *text, cplat_account_kind kind, cplat_account_id *id_out);

/**
 *  @brief          10 進の数値を読み、読み取り位置を進めます。
 *  @param[in,out]  cursor    読み取り位置。桁の最後の次の位置へ進みます。
 *  @param[out]     value_out 数値の格納先。@ref ACCOUNT_DECIMAL_OK の場合だけ有効です。
 *  @return         解析結果を返します。
 *
 *  UINT32_MAX を超える場合も、桁はすべて読み進めます。
 */
static account_id_decimal_status account_id_read_decimal(const char **cursor, uint32_t *value_out);

#if defined(PLATFORM_WINDOWS)
/**
 *  @brief          文字列の末尾へ 10 進の数値を追加します。
 *  @param[in,out]  text   追加先。
 *  @param[in]      len    追加前の文字数。
 *  @param[in]      value  数値。
 *  @return         追加後の文字数を返します。
 */
static size_t account_id_append_decimal(char *text, size_t len, uint64_t value);

/**
 *  @brief          文字列の末尾へ、先頭の 0 を付けない大文字の 16 進の数値を追加します。
 *  @param[in,out]  text   追加先。
 *  @param[in]      len    追加前の文字数。
 *  @param[in]      value  数値。
 *  @return         追加後の文字数を返します。
 */
static size_t account_id_append_hex(char *text, size_t len, uint64_t value);

/**
 *  @brief          SID の識別子権限を読み、読み取り位置を進めます。
 *  @param[in,out]  cursor        読み取り位置。
 *  @param[out]     authority_out 識別子権限の格納先。
 *  @return         読み取れた場合は 1、書式が不正な場合は 0 を返します。
 *
 *  16 進は 1 から 12 桁を読み取ります。13 桁目以降は読み取り位置に残るため、呼び出し元が不正な書式として扱います。
 */
static int account_id_read_authority(const char **cursor, uint64_t *authority_out);
#endif /* PLATFORM_WINDOWS */

/* Doxygen コメントは、宣言に記載 */

int cplat_account_id_to_string(char *text_out, const size_t text_size, const cplat_account_id *id)
{
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE];
    size_t len;

    if (text_out == NULL || text_size == 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 失敗した場合も出力先を空文字列にする契約のため、ほかの引数の検証より先に空にする。 */
    text_out[0] = '\0';

    if (id == NULL || account_id_is_valid(id) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    len = account_id_format(id, text);
    if (len >= text_size)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(text_out, text, len + 1U);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_id_from_string(cplat_account_id *id_out, const char *text, const cplat_account_kind kind)
{
    if (id_out == NULL || text == NULL || text[0] == '\0' || account_id_is_kind_valid((uint32_t)kind) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return account_id_parse(text, kind, id_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_id_equals(const cplat_account_id *left, const cplat_account_id *right)
{
    if (left == NULL || right == NULL)
    {
        return 0;
    }

    if (left->kind != right->kind || left->size != right->size)
    {
        return 0;
    }

    if (left->size > CPLAT_ACCOUNT_ID_VALUE_SIZE)
    {
        return 0;
    }

    if (memcmp(left->value, right->value, left->size) != 0)
    {
        return 0;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_id_from_number(const uint32_t number, const cplat_account_kind kind,
                                          cplat_account_id *id_out)
{
    cplat_account_id id;

    if (id_out == NULL || account_id_is_kind_valid((uint32_t)kind) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(&id, 0, sizeof(id));
    id.kind = kind;
    id.size = ACCOUNT_NUMBER_SIZE;
    memcpy(id.value, &number, ACCOUNT_NUMBER_SIZE);

    *id_out = id;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_id_to_number(const cplat_account_id *id, uint32_t *number_out)
{
    uint32_t number;

    if (id == NULL || number_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (account_id_is_kind_valid((uint32_t)id->kind) == 0 || id->size != ACCOUNT_NUMBER_SIZE)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memcpy(&number, id->value, ACCOUNT_NUMBER_SIZE);

    *number_out = number;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_id_from_sid_bytes(const void *sid, const size_t sid_size, const cplat_account_kind kind,
                                             cplat_account_id *id_out)
{
    cplat_account_id id;

    if (sid == NULL || id_out == NULL || account_id_is_kind_valid((uint32_t)kind) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (account_id_is_sid_shape_valid((const uint8_t *)sid, sid_size) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(&id, 0, sizeof(id));
    id.kind = kind;
    id.size = (uint32_t)sid_size;
    memcpy(id.value, sid, sid_size);

    *id_out = id;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int account_id_is_kind_valid(const uint32_t kind)
{
    if (kind == (uint32_t)CPLAT_ACCOUNT_KIND_USER || kind == (uint32_t)CPLAT_ACCOUNT_KIND_GROUP)
    {
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int account_id_is_valid(const cplat_account_id *id)
{
    if (account_id_is_kind_valid((uint32_t)id->kind) == 0)
    {
        return 0;
    }

#if defined(PLATFORM_WINDOWS)
    if (id->size > CPLAT_ACCOUNT_ID_VALUE_SIZE)
    {
        return 0;
    }

    return account_id_is_sid_shape_valid(id->value, id->size);
#else
    if (id->size != ACCOUNT_NUMBER_SIZE)
    {
        return 0;
    }

    return 1;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

static int account_id_is_sid_shape_valid(const uint8_t *sid, const size_t size)
{
    size_t count;

    if (size < (ACCOUNT_SID_HEADER_SIZE + ACCOUNT_SID_SUB_AUTHORITY_SIZE) || size > CPLAT_ACCOUNT_ID_VALUE_SIZE)
    {
        return 0;
    }

    if (sid[0] != ACCOUNT_SID_REVISION)
    {
        return 0;
    }

    count = sid[1];
    if (count < 1U || count > ACCOUNT_SID_SUB_AUTHORITY_MAX)
    {
        return 0;
    }

    if (size != (ACCOUNT_SID_HEADER_SIZE + (ACCOUNT_SID_SUB_AUTHORITY_SIZE * count)))
    {
        return 0;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static size_t account_id_format(const cplat_account_id *id, char *text)
{
#if defined(PLATFORM_WINDOWS)
    uint64_t authority = 0U;
    size_t length = 0U;
    size_t count = id->value[1];

    text[length] = 'S';
    length++;
    text[length] = '-';
    length++;
    length = account_id_append_decimal(text, length, id->value[0]);
    text[length] = '-';
    length++;

    for (size_t i = 2U; i < ACCOUNT_SID_HEADER_SIZE; i++)
    {
        authority = ((authority << 8) | id->value[i]);
    }

    if (authority <= UINT32_MAX)
    {
        length = account_id_append_decimal(text, length, authority);
    }
    else
    {
        /*
         * Windows の ConvertSidToStringSidW() の出力に合わせ、先頭の 0 を付けない大文字の 16 進にする。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertsidtostringsidw
         */
        text[length] = '0';
        length++;
        text[length] = 'x';
        length++;

        length = account_id_append_hex(text, length, authority);
    }

    for (size_t i = 0U; i < count; i++)
    {
        const uint8_t *sub = &id->value[ACCOUNT_SID_HEADER_SIZE + (ACCOUNT_SID_SUB_AUTHORITY_SIZE * i)];
        const uint32_t value =
            ((uint32_t)sub[0] | ((uint32_t)sub[1] << 8) | ((uint32_t)sub[2] << 16) | ((uint32_t)sub[3] << 24));

        text[length] = '-';
        length++;
        length = account_id_append_decimal(text, length, value);
    }

    text[length] = '\0';

    return length;
#else
    uint32_t number;
    char digits[10];
    size_t digit_count = 0U;
    size_t length = 0U;

    memcpy(&number, id->value, ACCOUNT_NUMBER_SIZE);

    do
    {
        digits[digit_count] = (char)('0' + (number % 10U));
        digit_count++;
        number /= 10U;
    } while (number != 0U);

    while (digit_count > 0U)
    {
        digit_count--;
        text[length] = digits[digit_count];
        length++;
    }

    text[length] = '\0';

    return length;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

static int account_id_parse(const char *text, const cplat_account_kind kind, cplat_account_id *id_out)
{
#if defined(PLATFORM_WINDOWS)
    const char *cursor = text;
    uint8_t sid[CPLAT_ACCOUNT_ID_VALUE_SIZE];
    uint64_t authority;
    size_t count = 0U;
    int ret;

    if (strncmp(text, "S-1-", 4U) != 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    cursor += 4;

    if (account_id_read_authority(&cursor, &authority) == 0 || *cursor != '-')
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(sid, 0, sizeof(sid));
    sid[0] = (uint8_t)ACCOUNT_SID_REVISION;

    for (size_t i = 0U; i < 6U; i++)
    {
        sid[2U + i] = (uint8_t)((authority >> (8U * (5U - i))) & 0xFFU);
    }

    while (*cursor == '-')
    {
        uint32_t value;
        uint8_t *sub;

        cursor++;

        if (count >= ACCOUNT_SID_SUB_AUTHORITY_MAX)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        if (account_id_read_decimal(&cursor, &value) != ACCOUNT_DECIMAL_OK)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        sub = &sid[ACCOUNT_SID_HEADER_SIZE + (ACCOUNT_SID_SUB_AUTHORITY_SIZE * count)];
        sub[0] = (uint8_t)(value & 0xFFU);
        sub[1] = (uint8_t)((value >> 8) & 0xFFU);
        sub[2] = (uint8_t)((value >> 16) & 0xFFU);
        sub[3] = (uint8_t)((value >> 24) & 0xFFU);
        count++;
    }

    if (*cursor != '\0' || count == 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    sid[1] = (uint8_t)count;

    ret = cplat_internal_account_id_from_sid_bytes(
        sid, ACCOUNT_SID_HEADER_SIZE + (ACCOUNT_SID_SUB_AUTHORITY_SIZE * count), kind, id_out);

    return ret;
#else
    const char *cursor = text;
    account_id_decimal_status status;
    uint32_t number = 0U;

    status = account_id_read_decimal(&cursor, &number);
    if (status == ACCOUNT_DECIMAL_NO_DIGIT || *cursor != '\0')
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (status == ACCOUNT_DECIMAL_OVERFLOW)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    return cplat_internal_account_id_from_number(number, kind, id_out);
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

static account_id_decimal_status account_id_read_decimal(const char **cursor, uint32_t *value_out)
{
    const char *position = *cursor;
    uint64_t value = 0U;
    int overflow = 0;

    if (*position < '0' || *position > '9')
    {
        return ACCOUNT_DECIMAL_NO_DIGIT;
    }

    while (*position >= '0' && *position <= '9')
    {
        if (overflow == 0)
        {
            value = ((value * 10U) + (uint64_t)(*position - '0'));
            if (value > UINT32_MAX)
            {
                overflow = 1;
            }
        }

        position++;
    }

    *cursor = position;

    if (overflow != 0)
    {
        return ACCOUNT_DECIMAL_OVERFLOW;
    }

    *value_out = (uint32_t)value;

    return ACCOUNT_DECIMAL_OK;
}

#if defined(PLATFORM_WINDOWS)
/* Doxygen コメントは、宣言に記載 */

static size_t account_id_append_decimal(char *text, size_t len, uint64_t value)
{
    char digits[20];
    size_t digit_count = 0U;

    do
    {
        digits[digit_count] = (char)('0' + (value % 10U));
        digit_count++;
        value /= 10U;
    } while (value != 0U);

    while (digit_count > 0U)
    {
        digit_count--;
        text[len] = digits[digit_count];
        len++;
    }

    return len;
}

/* Doxygen コメントは、宣言に記載 */

static size_t account_id_append_hex(char *text, size_t len, uint64_t value)
{
    static const char hex_digits[] = "0123456789ABCDEF";
    char digits[16];
    size_t digit_count = 0U;

    do
    {
        digits[digit_count] = hex_digits[value & 0xFU];
        digit_count++;
        value >>= 4;
    } while (value != 0U);

    while (digit_count > 0U)
    {
        digit_count--;
        text[len] = digits[digit_count];
        len++;
    }

    return len;
}

/* Doxygen コメントは、宣言に記載 */

static int account_id_read_authority(const char **cursor, uint64_t *authority_out)
{
    const char *position = *cursor;
    uint64_t authority = 0U;

    if (position[0] == '0' && (position[1] == 'x' || position[1] == 'X'))
    {
        size_t digit_count = 0U;

        position += 2;

        while (digit_count < ACCOUNT_SID_AUTHORITY_HEX_DIGITS_MAX)
        {
            const char ch = *position;
            uint64_t nibble;

            if (ch >= '0' && ch <= '9')
            {
                nibble = (uint64_t)(ch - '0');
            }
            else if (ch >= 'a' && ch <= 'f')
            {
                nibble = (uint64_t)(ch - 'a') + 10U;
            }
            else if (ch >= 'A' && ch <= 'F')
            {
                nibble = (uint64_t)(ch - 'A') + 10U;
            }
            else
            {
                break;
            }

            authority = ((authority << 4) | nibble);
            digit_count++;
            position++;
        }

        if (digit_count == 0U)
        {
            return 0;
        }

        *cursor = position;
        *authority_out = authority;

        return 1;
    }

    {
        uint32_t value = 0U;

        if (account_id_read_decimal(&position, &value) != ACCOUNT_DECIMAL_OK)
        {
            return 0;
        }

        *cursor = position;
        *authority_out = value;
    }

    return 1;
}
#endif /* PLATFORM_WINDOWS */
