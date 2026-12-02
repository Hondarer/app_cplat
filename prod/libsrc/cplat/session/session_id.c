/**
 *******************************************************************************
 *  @file           session_id.c
 *  @brief          セッション識別子の生成と比較を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  OS の関数を呼ばない処理だけを置きます。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <stddef.h>
#include <string.h>

#include <cplat/base/result.h>
#include <cplat/session/session_id.h>

/**
 *  @brief          文字が英数字 (`0-9A-Za-z`) かを返します。
 *  @param[in]      ch 検査する文字。
 *  @return         英数字なら 1、それ以外は 0 を返します。
 */
static int session_id_is_alnum(char ch);

/* Doxygen コメントは、宣言に記載 */

int cplat_session_id_from_string(cplat_session_id *id_out, const char *text)
{
    size_t length = 0U;

    if (id_out == NULL || text == NULL || text[0] == '\0')
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 長さの超過より、文字の不正を優先して報告する。 */
    while (text[length] != '\0')
    {
        if (session_id_is_alnum(text[length]) == 0)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        length++;
    }

    if (length >= CPLAT_SESSION_ID_TEXT_SIZE)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    memset(id_out, 0, sizeof(*id_out));
    memcpy(id_out->text, text, length);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_id_equals(const cplat_session_id *left, const cplat_session_id *right)
{
    if (left == NULL || right == NULL)
    {
        return 0;
    }

    if (strncmp(left->text, right->text, CPLAT_SESSION_ID_TEXT_SIZE) == 0)
    {
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int session_id_is_alnum(const char ch)
{
    if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'))
    {
        return 1;
    }

    return 0;
}
