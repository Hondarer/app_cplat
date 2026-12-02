/**
 *******************************************************************************
 *  @file           account_token_linux.c
 *  @brief          起動用のトークンの Linux 向け処理を実装します。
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
    #include <sys/types.h>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/account/account_token.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/string.h>

    /** getpwuid_r() で使う作業用の領域の最初の大きさ [byte]。 */
    #define ACCOUNT_TOKEN_LINUX_BUFFER_INITIAL_SIZE 1024U

    /** getpwuid_r() で使う作業用の領域の最大の大きさ [byte]。 */
    #define ACCOUNT_TOKEN_LINUX_BUFFER_MAX_SIZE 65536U

    /** getgrouplist() に渡す配列の最初の要素数。 */
    #define ACCOUNT_TOKEN_LINUX_GROUPS_INITIAL_COUNT 32

    /** getgrouplist() が返した要素数として受け付ける上限 (NGROUPS_MAX)。 */
    #define ACCOUNT_TOKEN_LINUX_GROUPS_MAX_COUNT 65536

/**
 *  @brief          uid からユーザーの情報を求め、作業用の領域を広げながら getpwuid_r() を呼びます。
 *  @param[in]      uid        ユーザーの uid。
 *  @param[out]     passwd_out 結果の格納先。文字列は @p buffer_out の領域を指します。
 *  @param[out]     buffer_out 作業用の領域の格納先。成功時は @ref cplat_free で解放してください。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_NOT_FOUND 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
 *                  @ref CPLAT_ERR_LIMIT_EXCEEDED 、errno に対応する結果コードのいずれかを返します。
 *
 *  領域は 1024 [byte] から始め、`ERANGE` のたびに 2 倍にして 65536 [byte] まで試します。
 */
static int account_token_linux_find_user(uid_t uid, struct passwd *passwd_out, char **buffer_out,
                                         cplat_error *detail_out);

/**
 *  @brief          補助グループを getgrouplist() で得て、トークンへ設定します。
 *  @param[in,out]  token      設定先のトークン。name と gid を設定済みであること。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_LIMIT_EXCEEDED の
 *                  いずれかを返します。
 *
 *  配列は要素数 32 から始めます。-1 が返った場合は、返された要素数で確保し直して 1 回だけ再試行します。
 */
static int account_token_linux_load_groups(cplat_account_token *token, cplat_error *detail_out);

/**
 *  @brief          文字列を複製します。NULL は空文字列として扱います。
 *  @param[in]      text 複製元。NULL 可。
 *  @return         複製した文字列を返します。確保に失敗した場合は NULL を返します。
 */
static char *account_token_linux_duplicate(const char *text);

/* Doxygen コメントは、宣言に記載 */

int cplat_account_token_logon(const char *name, const char *password, cplat_account_token **token_out,
                              cplat_error *detail_out)
{
    if (name == NULL || name[0] == '\0' || password == NULL || token_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;
    cplat_internal_error_record_success(detail_out);

    return CPLAT_ERR_UNSUPPORTED;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_token_from_id(const cplat_account_id *id, cplat_account_token **token_out, cplat_error *detail_out)
{
    uint32_t number = 0U;
    int ret;

    if (id == NULL || token_out == NULL || id->kind != (uint32_t)CPLAT_ACCOUNT_KIND_USER)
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

    *token_out = NULL;

    return cplat_internal_account_token_create_from_uid((uid_t)number, token_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_token_get_id(const cplat_account_token *token, cplat_account_id *id_out, cplat_error *detail_out)
{
    cplat_account_id id;
    int ret;

    if (token == NULL || id_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = cplat_internal_account_id_from_number((uint32_t)token->uid, CPLAT_ACCOUNT_KIND_USER, &id);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    *id_out = id;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_account_token_dispose(cplat_account_token *token)
{
    if (token == NULL)
    {
        return;
    }

    if (token->session_env != NULL)
    {
        char **entry;

        for (entry = token->session_env; *entry != NULL; entry++)
        {
            cplat_free(*entry);
        }

        cplat_free(token->session_env);
    }

    cplat_free(token->groups);
    cplat_free(token->name);
    cplat_free(token->home);
    cplat_free(token->shell);
    cplat_free(token);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_token_create_from_uid(const uid_t uid, cplat_account_token **token_out,
                                                 cplat_error *detail_out)
{
    struct passwd passwd_entry;
    char *buffer = NULL;
    cplat_account_token *token;
    int ret;

    ret = account_token_linux_find_user(uid, &passwd_entry, &buffer, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    token = (cplat_account_token *)cplat_calloc(1U, sizeof(*token));
    if (token == NULL)
    {
        cplat_free(buffer);
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    token->uid = passwd_entry.pw_uid;
    token->gid = passwd_entry.pw_gid;
    token->name = account_token_linux_duplicate(passwd_entry.pw_name);
    token->home = account_token_linux_duplicate(passwd_entry.pw_dir);
    token->shell = account_token_linux_duplicate(passwd_entry.pw_shell);
    cplat_free(buffer);

    if (token->name == NULL || token->home == NULL || token->shell == NULL)
    {
        cplat_account_token_dispose(token);
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    ret = account_token_linux_load_groups(token, detail_out);
    if (ret != CPLAT_OK)
    {
        cplat_account_token_dispose(token);

        return ret;
    }

    *token_out = token;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int account_token_linux_find_user(const uid_t uid, struct passwd *passwd_out, char **buffer_out,
                                         cplat_error *detail_out)
{
    size_t buffer_size = ACCOUNT_TOKEN_LINUX_BUFFER_INITIAL_SIZE;

    for (;;)
    {
        struct passwd *result = NULL;
        char *buffer;
        int error_number;

        buffer = (char *)cplat_calloc(buffer_size, sizeof(*buffer));
        if (buffer == NULL)
        {
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        memset(passwd_out, 0, sizeof(*passwd_out));

        /*
         * 該当なしは、戻り値が 0 で結果のポインターが NULL になる。
         * see: https://man7.org/linux/man-pages/man3/getpwnam.3.html
         */
        error_number = getpwuid_r(uid, passwd_out, buffer, buffer_size, &result);
        if (error_number == 0 && result != NULL)
        {
            *buffer_out = buffer;

            return CPLAT_OK;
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

        if (buffer_size >= ACCOUNT_TOKEN_LINUX_BUFFER_MAX_SIZE)
        {
            return cplat_internal_error_report_errno_as(detail_out, error_number, CPLAT_ERR_LIMIT_EXCEEDED);
        }

        buffer_size *= 2U;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int account_token_linux_load_groups(cplat_account_token *token, cplat_error *detail_out)
{
    int count = ACCOUNT_TOKEN_LINUX_GROUPS_INITIAL_COUNT;
    gid_t *groups;
    int ret;

    groups = (gid_t *)cplat_calloc((size_t)count, sizeof(*groups));
    if (groups == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    /*
     * 配列が足りない場合は -1 が返り、count に必要な要素数が入る。
     * see: https://man7.org/linux/man-pages/man3/getgrouplist.3.html
     */
    ret = getgrouplist(token->name, token->gid, groups, &count);
    if (ret == -1)
    {
        cplat_free(groups);

        if (count <= 0 || count > ACCOUNT_TOKEN_LINUX_GROUPS_MAX_COUNT)
        {
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_LIMIT_EXCEEDED;
        }

        groups = (gid_t *)cplat_calloc((size_t)count, sizeof(*groups));
        if (groups == NULL)
        {
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        ret = getgrouplist(token->name, token->gid, groups, &count);
        if (ret == -1)
        {
            cplat_free(groups);
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_LIMIT_EXCEEDED;
        }
    }

    token->groups = groups;
    token->group_count = (size_t)ret;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static char *account_token_linux_duplicate(const char *text)
{
    if (text == NULL)
    {
        return cplat_strdup("");
    }

    return cplat_strdup(text);
}

#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
