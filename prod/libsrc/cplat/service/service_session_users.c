/**
 *******************************************************************************
 *  @file           service_session_users.c
 *  @brief          サービスのセッションのユーザーの記録を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  OS に依存しません。排他は設けません (呼び出すスレッドはヘッダーを参照)。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <stddef.h>
#include <string.h>

#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include <cplat/service/service_session_users.h>

/** 要素の配列の初期の件数。 */
#define SESSION_USERS_INITIAL_CAPACITY 16U

/** 1 件の記録。 */
typedef struct session_users_entry
{
    cplat_session_id session_id; /**< キーのセッション識別子。 */
    cplat_account_id user;       /**< 記録したユーザー。 */
    unsigned int flags;          /**< 記録したフラグ。 */
} session_users_entry;

/**
 *  @brief          セッション識別子の記録を線形に探します。
 *  @param[in]      session_id  セッション識別子。NULL 不可。
 *  @return         見つかった場合は要素の添字、見つからない場合は記録の件数を返します。
 */
static size_t session_users_find(const cplat_session_id *session_id);

static session_users_entry *s_entries = NULL;
static size_t s_count = 0U;
static size_t s_capacity = 0U;

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_session_users_put(const cplat_session_id *session_id, const cplat_account_id *user,
                                             const unsigned int flags)
{
    session_users_entry *grown;
    size_t new_capacity;
    size_t index;

    if (session_id == NULL || session_id->text[0] == '\0' || user == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    index = session_users_find(session_id);
    if (index == s_count)
    {
        if (s_count == s_capacity)
        {
            new_capacity = (s_capacity == 0U) ? SESSION_USERS_INITIAL_CAPACITY : (s_capacity * 2U);

            /* 失敗した場合も、cplat_realloc は既存の領域を保つ。 */
            grown = (session_users_entry *)cplat_realloc(s_entries, new_capacity, sizeof(*grown));
            if (grown == NULL)
            {
                return CPLAT_ERR_OUT_OF_MEMORY;
            }

            s_entries = grown;
            s_capacity = new_capacity;
        }

        s_count++;
    }

    s_entries[index].session_id = *session_id;
    s_entries[index].user = *user;
    s_entries[index].flags = flags;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_session_users_get(const cplat_session_id *session_id, cplat_account_id *user_out,
                                             unsigned int *flags_out)
{
    size_t index;

    if (session_id == NULL || user_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    index = session_users_find(session_id);
    if (index == s_count)
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    *user_out = s_entries[index].user;

    if (flags_out != NULL)
    {
        *flags_out = s_entries[index].flags;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_session_users_remove(const cplat_session_id *session_id)
{
    size_t index;

    if (session_id == NULL)
    {
        return;
    }

    index = session_users_find(session_id);
    if (index == s_count)
    {
        return;
    }

    /* 順序は意味を持たないため、最後の要素で埋める。 */
    s_count--;
    s_entries[index] = s_entries[s_count];
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_session_users_clear(void)
{
    cplat_free(s_entries);
    s_entries = NULL;
    s_count = 0U;
    s_capacity = 0U;
}

/* Doxygen コメントは、宣言に記載 */

static size_t session_users_find(const cplat_session_id *session_id)
{
    size_t index;

    for (index = 0U; index < s_count; index++)
    {
        if (strncmp(s_entries[index].session_id.text, session_id->text, CPLAT_SESSION_ID_TEXT_SIZE) == 0)
        {
            return index;
        }
    }

    return s_count;
}
