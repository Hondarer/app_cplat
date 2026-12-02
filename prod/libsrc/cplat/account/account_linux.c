/**
 *******************************************************************************
 *  @file           account_linux.c
 *  @brief          アカウントの識別の Linux 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include <errno.h>
    #include <grp.h>
    #include <pwd.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>
    #include <unistd.h>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/stdlib.h>

    /** 名前の問い合わせで使う作業用の領域の最初の大きさ [byte]。 */
    #define ACCOUNT_LINUX_BUFFER_INITIAL_SIZE 1024U

    /** 名前の問い合わせで使う作業用の領域の最大の大きさ [byte]。 */
    #define ACCOUNT_LINUX_BUFFER_MAX_SIZE 65536U

/** 名前の問い合わせの種類。 */
typedef enum account_linux_query_type
{
    ACCOUNT_LINUX_QUERY_USER_BY_NAME = 0, /**< ユーザーを名前から求める。 */
    ACCOUNT_LINUX_QUERY_GROUP_BY_NAME,    /**< グループを名前から求める。 */
    ACCOUNT_LINUX_QUERY_USER_BY_ID,       /**< ユーザーを uid から求める。 */
    ACCOUNT_LINUX_QUERY_GROUP_BY_ID       /**< グループを gid から求める。 */
} account_linux_query_type;

/** 名前の問い合わせの条件。 */
typedef struct account_linux_query
{
    const char *name;              /**< 名前。BY_NAME の場合だけ使う。 */
    account_linux_query_type type; /**< 問い合わせの種類。 */
    uint32_t number;               /**< uid または gid。BY_ID の場合だけ使う。 */
} account_linux_query;

/** 名前の問い合わせの結果。名前の文字列は、問い合わせに使った作業用の領域を指す。 */
typedef struct account_linux_entry
{
    struct passwd passwd_storage; /**< getpwnam_r() と getpwuid_r() の格納先。 */
    struct group group_storage;   /**< getgrnam_r() と getgrgid_r() の格納先。 */
    const char *name;             /**< 見つかった名前。 */
    uint32_t number;              /**< 見つかった uid または gid。 */
    uint32_t pad;                 /**< アラインメントを明示するパディング。未使用。 */
} account_linux_entry;

/**
 *  @brief          作業用の領域を広げながら、名前の問い合わせを行います。
 *  @param[in]      query      問い合わせの条件。
 *  @param[out]     entry_out  結果の格納先。成功時、名前は @p buffer_out の領域を指します。
 *  @param[out]     buffer_out 作業用の領域の格納先。成功時は @ref cplat_free で解放してください。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_NOT_FOUND 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
 *                  @ref CPLAT_ERR_LIMIT_EXCEEDED 、errno に対応する結果コードのいずれかを返します。
 *
 *  領域は 1024 [byte] から始め、`ERANGE` のたびに 2 倍にして 65536 [byte] まで試します。
 *  成功時と失敗時のどちらも、詳細を記録します。
 */
static int account_linux_find(const account_linux_query *query, account_linux_entry *entry_out, char **buffer_out,
                              cplat_error *detail_out);

/**
 *  @brief          名前の問い合わせを 1 回行います。
 *  @param[in]      query       問い合わせの条件。
 *  @param[out]     entry       結果の格納先。
 *  @param[out]     buffer      作業用の領域。
 *  @param[in]      buffer_size @p buffer の大きさ [byte]。
 *  @param[out]     found_out   該当があれば 1、なければ 0 の格納先。
 *  @return         OS の関数が返した errno の値 (成功は 0) を返します。
 */
static int account_linux_query_once(const account_linux_query *query, account_linux_entry *entry, char *buffer,
                                    size_t buffer_size, int *found_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_account_get_current(const cplat_account_kind kind, const cplat_account_current which,
                              cplat_account_id *id_out, cplat_error *detail_out)
{
    uint32_t number;
    int ret;

    if (id_out == NULL || (kind != CPLAT_ACCOUNT_KIND_USER && kind != CPLAT_ACCOUNT_KIND_GROUP) ||
        (which != CPLAT_ACCOUNT_CURRENT_REAL && which != CPLAT_ACCOUNT_CURRENT_EFFECTIVE))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (kind == CPLAT_ACCOUNT_KIND_USER)
    {
        if (which == CPLAT_ACCOUNT_CURRENT_REAL)
        {
            number = (uint32_t)getuid();
        }
        else
        {
            number = (uint32_t)geteuid();
        }
    }
    else
    {
        if (which == CPLAT_ACCOUNT_CURRENT_REAL)
        {
            number = (uint32_t)getgid();
        }
        else
        {
            number = (uint32_t)getegid();
        }
    }

    ret = cplat_internal_account_id_from_number(number, kind, id_out);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_lookup_name(const char *name, const cplat_account_kind kind, cplat_account_id *id_out,
                              cplat_error *detail_out)
{
    account_linux_query query;
    account_linux_entry entry;
    char *buffer = NULL;
    int ret;

    if (name == NULL || name[0] == '\0' || id_out == NULL ||
        (kind != CPLAT_ACCOUNT_KIND_USER && kind != CPLAT_ACCOUNT_KIND_GROUP))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(&query, 0, sizeof(query));

    if (kind == CPLAT_ACCOUNT_KIND_USER)
    {
        query.type = ACCOUNT_LINUX_QUERY_USER_BY_NAME;
    }
    else
    {
        query.type = ACCOUNT_LINUX_QUERY_GROUP_BY_NAME;
    }

    query.name = name;

    ret = account_linux_find(&query, &entry, &buffer, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = cplat_internal_account_id_from_number(entry.number, kind, id_out);
    cplat_free(buffer);

    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_get_name(char *name_out, const size_t name_size, cplat_error *detail_out, const cplat_account_id *id)
{
    account_linux_query query;
    account_linux_entry entry;
    char *buffer = NULL;
    uint32_t number;
    size_t length;
    int ret;

    if (name_out == NULL || name_size == 0U)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 失敗した場合も出力先を空文字列にする契約のため、ほかの引数の検証より先に空にする。 */
    name_out[0] = '\0';

    if (id == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = cplat_internal_account_id_to_number(id, &number);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    memset(&query, 0, sizeof(query));

    if (id->kind == (uint32_t)CPLAT_ACCOUNT_KIND_USER)
    {
        query.type = ACCOUNT_LINUX_QUERY_USER_BY_ID;
    }
    else
    {
        query.type = ACCOUNT_LINUX_QUERY_GROUP_BY_ID;
    }

    query.number = number;

    ret = account_linux_find(&query, &entry, &buffer, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    length = strlen(entry.name);
    if (length >= name_size)
    {
        cplat_free(buffer);
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(name_out, entry.name, length + 1U);
    cplat_free(buffer);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int account_linux_find(const account_linux_query *query, account_linux_entry *entry_out, char **buffer_out,
                              cplat_error *detail_out)
{
    size_t buffer_size = ACCOUNT_LINUX_BUFFER_INITIAL_SIZE;

    for (;;)
    {
        char *buffer;
        int found = 0;
        int error_number;

        buffer = (char *)cplat_calloc(buffer_size, sizeof(*buffer));
        if (buffer == NULL)
        {
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        memset(entry_out, 0, sizeof(*entry_out));
        error_number = account_linux_query_once(query, entry_out, buffer, buffer_size, &found);
        if (error_number == 0 && found != 0)
        {
            *buffer_out = buffer;

            return cplat_internal_error_report_success(detail_out);
        }

        cplat_free(buffer);

        if (error_number == 0)
        {
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_NOT_FOUND;
        }

        if (error_number != ERANGE)
        {
            return cplat_internal_error_report_errno(detail_out, error_number);
        }

        if (buffer_size >= ACCOUNT_LINUX_BUFFER_MAX_SIZE)
        {
            return cplat_internal_error_report_errno_as(detail_out, error_number, CPLAT_ERR_LIMIT_EXCEEDED);
        }

        buffer_size *= 2U;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int account_linux_query_once(const account_linux_query *query, account_linux_entry *entry, char *buffer,
                                    const size_t buffer_size, int *found_out)
{
    struct passwd *passwd_result = NULL;
    struct group *group_result = NULL;
    int error_number;

    /*
     * 該当なしは、戻り値が 0 で結果のポインターが NULL になる。
     * see: https://man7.org/linux/man-pages/man3/getpwnam.3.html
     * see: https://man7.org/linux/man-pages/man3/getgrnam.3.html
     */
    switch (query->type)
    {
    case ACCOUNT_LINUX_QUERY_USER_BY_NAME:
        error_number = getpwnam_r(query->name, &entry->passwd_storage, buffer, buffer_size, &passwd_result);
        break;
    case ACCOUNT_LINUX_QUERY_USER_BY_ID:
        error_number = getpwuid_r((uid_t)query->number, &entry->passwd_storage, buffer, buffer_size, &passwd_result);
        break;
    case ACCOUNT_LINUX_QUERY_GROUP_BY_NAME:
        error_number = getgrnam_r(query->name, &entry->group_storage, buffer, buffer_size, &group_result);
        break;
    case ACCOUNT_LINUX_QUERY_GROUP_BY_ID:
    default:
        error_number = getgrgid_r((gid_t)query->number, &entry->group_storage, buffer, buffer_size, &group_result);
        break;
    }

    *found_out = 0;

    if (error_number != 0)
    {
        return error_number;
    }

    if (passwd_result != NULL)
    {
        entry->number = (uint32_t)passwd_result->pw_uid;
        entry->name = passwd_result->pw_name;
        *found_out = 1;
    }
    else if (group_result != NULL)
    {
        entry->number = (uint32_t)group_result->gr_gid;
        entry->name = group_result->gr_name;
        *found_out = 1;
    }

    return 0;
}

#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
