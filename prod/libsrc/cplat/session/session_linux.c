/**
 *******************************************************************************
 *  @file           session_linux.c
 *  @brief          ログイン セッションの Linux 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  systemd-logind のセッションを、sd-login の関数で列挙します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include <errno.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <stdio.h>
    #include <stdlib.h>
    #include <string.h>
    #include <sys/types.h>

    #include <systemd/sd-login.h>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/string.h>
    #include <cplat/runtime/process_internal.h>
    #include <cplat/session/session.h>
    #include <cplat/session/session_id.h>

    /** アクティブなコンソールのセッションを問い合わせる seat の名前。 */
    #define SESSION_LINUX_SEAT_NAME "seat0"

    /** sd_session_get_class() が返す、ユーザーのセッションのクラス。 */
    #define SESSION_LINUX_CLASS_USER "user"

    /** sd_session_get_class() が返す、ログオン前の画面のセッションのクラス。 */
    #define SESSION_LINUX_CLASS_GREETER "greeter"

    /** sd_session_get_state() が返す、前面のセッションの状態。 */
    #define SESSION_LINUX_STATE_ACTIVE "active"

    /** sd_session_get_state() が返す、前面でないセッションの状態。 */
    #define SESSION_LINUX_STATE_ONLINE "online"

    /** セッションの環境変数の最大の個数 (XDG_SESSION_ID、XDG_RUNTIME_DIR、DBUS_SESSION_BUS_ADDRESS、DISPLAY)。 */
    #define SESSION_LINUX_ENV_MAX_COUNT 4U

    /** `/run/user/<uid>` を組み立てる配列の大きさ [byte] (uid は 10 桁以内)。 */
    #define SESSION_LINUX_RUNTIME_DIR_SIZE 32U

    /** バスのパスのうち、実行時ディレクトリ以外の分 ("unix:path=" を除く "/bus" の余裕) の大きさ [byte]。 */
    #define SESSION_LINUX_BUS_SUFFIX_SIZE 16U

    /** バスのパスの容量 [byte] (終端 NUL を含む)。 */
    #define SESSION_LINUX_BUS_PATH_SIZE (SESSION_LINUX_RUNTIME_DIR_SIZE + SESSION_LINUX_BUS_SUFFIX_SIZE)

/**
 *  @brief          sd-login の関数の失敗を詳細へ記録し、結果コードを返します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @param[in]      sd_result  sd-login の関数の戻り値 (負の値。符号を反転した値が errno)。
 *  @return         失敗に対応する結果コードを返します。
 *
 *  `-ENXIO` と `-ENODATA` は @ref CPLAT_ERR_NOT_FOUND にします。
 *  see: https://www.freedesktop.org/software/systemd/man/latest/sd-login.html
 */
static int session_linux_report_sd_error(cplat_error *detail_out, int sd_result);

/**
 *  @brief          1 件のセッションの情報を組み立てます。
 *  @param[in]      id        logind のセッション ID。
 *  @param[in]      is_greeter クラスが `greeter` なら 0 以外。
 *  @param[out]     info_out  情報の格納先。
 *
 *  ユーザー、状態、リモートのいずれかを得られない場合は、ユーザーを未設定または状態を OTHER にして
 *  情報を作ります。
 */
static void session_linux_build_info(const char *id, int is_greeter, cplat_session_info *info_out);

/**
 *  @brief          セッションの状態の文字列を、cplat の状態へ変換します。
 *  @param[in]      state_text sd_session_get_state() が返した文字列。
 *  @return         @ref cplat_session_state の値を返します。
 */
static cplat_session_state session_linux_convert_state(const char *state_text);

/**
 *  @brief          sd_get_sessions() が確保した文字列の配列を解放します。
 *  @param[in]      ids 文字列の配列 (NULL 終端)。NULL 可。
 */
static void session_linux_free_ids(char **ids);

/**
 *  @brief          セッションの環境変数 (KEY=VALUE の配列) を組み立てます。
 *  @param[in]      session_id セッション識別子。
 *  @param[in]      uid        セッションのユーザーの uid。
 *  @param[out]     env_out    配列の格納先 (NULL 終端)。成功時は、各要素と配列を @ref cplat_free で解放してください。
 *  @return         @ref CPLAT_OK または @ref CPLAT_ERR_OUT_OF_MEMORY を返します。
 *
 *  `XDG_SESSION_ID`、`XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS` を加えます。
 *  `sd_session_get_display()` が成功した場合は `DISPLAY` も加えます。
 */
static int session_linux_build_session_env(const cplat_session_id *session_id, uid_t uid, char ***env_out);

/**
 *  @brief          `KEY=VALUE` の文字列を確保して組み立てます。
 *  @param[in]      key   変数名。
 *  @param[in]      value 値。
 *  @return         確保した文字列を返します。確保に失敗した場合は NULL を返します。
 */
static char *session_linux_make_env_entry(const char *key, const char *value);

/**
 *  @brief          引数の検証の後に UNSUPPORTED を返す関数の、セッション識別子の検査です。
 *  @param[in]      session_id 検査する識別子。
 *  @return         有効なら 1、そうでなければ 0 を返します。
 */
static int session_linux_is_valid_session_id(const cplat_session_id *session_id);

/* Doxygen コメントは、宣言に記載 */

int cplat_session_enumerate(cplat_session_info *sessions_out, const size_t capacity, size_t *count_out,
                            cplat_error *detail_out)
{
    char **ids = NULL;
    size_t total = 0U;
    size_t index;
    int sd_result;

    if (count_out == NULL || (sessions_out == NULL && capacity != 0U))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    sd_result = sd_get_sessions(&ids);
    if (sd_result < 0)
    {
        return session_linux_report_sd_error(detail_out, sd_result);
    }

    for (index = 0U; ids != NULL && ids[index] != NULL; index++)
    {
        char *class_text = NULL;
        int is_greeter;

        /* ID が 64 [byte] に収まらないセッションは含めない。 */
        if (strlen(ids[index]) >= CPLAT_SESSION_ID_TEXT_SIZE)
        {
            continue;
        }

        /* クラスを得られないセッションは、消えたものとして含めない。 */
        if (sd_session_get_class(ids[index], &class_text) < 0)
        {
            continue;
        }

        if (strcmp(class_text, SESSION_LINUX_CLASS_USER) == 0)
        {
            is_greeter = 0;
        }
        else if (strcmp(class_text, SESSION_LINUX_CLASS_GREETER) == 0)
        {
            is_greeter = 1;
        }
        else
        {
            free(class_text);

            continue;
        }

        free(class_text);

        if (total < capacity)
        {
            session_linux_build_info(ids[index], is_greeter, &sessions_out[total]);
        }

        total++;
    }

    session_linux_free_ids(ids);

    *count_out = total;

    if (total > capacity)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_get_active_console(cplat_session_id *session_id_out, cplat_error *detail_out)
{
    char *session = NULL;
    int sd_result;
    int ret;

    if (session_id_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    sd_result = sd_seat_get_active(SESSION_LINUX_SEAT_NAME, &session, NULL);
    if (sd_result < 0)
    {
        return session_linux_report_sd_error(detail_out, sd_result);
    }

    if (session == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_NOT_FOUND;
    }

    ret = cplat_session_id_from_string(session_id_out, session);
    free(session);

    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_token_open_user(const cplat_session_id *session_id, const cplat_session_token_elevation elevation,
                                  cplat_account_token **token_out, cplat_error *detail_out)
{
    cplat_account_token *token = NULL;
    char **session_env = NULL;
    char *class_text = NULL;
    uid_t uid = 0;
    int is_greeter;
    int sd_result;
    int ret;

    if (token_out == NULL || session_linux_is_valid_session_id(session_id) == 0 ||
        (elevation != CPLAT_SESSION_TOKEN_ELEVATION_LIMITED && elevation != CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    /* Linux には昇格したトークンがない。 */
    if (elevation == CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_UNSUPPORTED;
    }

    sd_result = sd_session_get_uid(session_id->text, &uid);
    if (sd_result < 0)
    {
        return session_linux_report_sd_error(detail_out, sd_result);
    }

    /* ログオン前の画面のセッションにはユーザーがいないので、該当なしとして扱う。
       クラスを得られない場合は、enumerate と同じくセッションが消えたものとして報告する。 */
    sd_result = sd_session_get_class(session_id->text, &class_text);
    if (sd_result < 0)
    {
        return session_linux_report_sd_error(detail_out, sd_result);
    }

    is_greeter = (strcmp(class_text, SESSION_LINUX_CLASS_GREETER) == 0);
    free(class_text);

    if (is_greeter != 0)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_NOT_FOUND;
    }

    ret = cplat_internal_account_token_create_from_uid(uid, &token, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = session_linux_build_session_env(session_id, uid, &session_env);
    if (ret != CPLAT_OK)
    {
        cplat_account_token_dispose(token);
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    token->session_env = session_env;
    token->session_bound = 1;
    token->bound_session = *session_id;
    *token_out = token;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_token_logon(const cplat_session_id *session_id, const char *name, const char *password,
                              cplat_account_token **token_out, cplat_error *detail_out)
{
    if (token_out == NULL || session_linux_is_valid_session_id(session_id) == 0 || name == NULL || name[0] == '\0' ||
        password == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    /* Linux では提供しない。 */
    cplat_internal_error_record_success(detail_out);

    return CPLAT_ERR_UNSUPPORTED;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_token_from_id(const cplat_session_id *session_id, const cplat_account_id *id,
                                cplat_account_token **token_out, cplat_error *detail_out)
{
    /* Windows と同じく、ユーザー以外の識別子は引数の誤りとして、提供しない旨より先に返す。 */
    if (token_out == NULL || session_linux_is_valid_session_id(session_id) == 0 || id == NULL ||
        id->kind != CPLAT_ACCOUNT_KIND_USER)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    /* Linux では提供しない。 */
    cplat_internal_error_record_success(detail_out);

    return CPLAT_ERR_UNSUPPORTED;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_process_start(const cplat_session_process_options *options, cplat_process **process_out,
                                cplat_error *detail_out)
{
    static const cplat_process_identity zero_identity = {0};
    cplat_internal_process_launch launch = {NULL, 0, 0, NULL, NULL};

    if (options == NULL || process_out == NULL || session_linux_is_valid_session_id(&options->session_id) == 0 ||
        options->token == NULL || options->pad != 0U ||
        (options->flags & ~CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT) != 0U || options->desktop != NULL ||
        memcmp(&options->process.identity, &zero_identity, sizeof(zero_identity)) != 0)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *process_out = NULL;

    /* セッション向けでないトークンと、別のセッション向けのトークンは受け付けない。 */
    if (options->token->session_bound == 0 || strcmp(options->token->bound_session.text, options->session_id.text) != 0)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_PERMISSION_DENIED;
    }

    launch.token = options->token;
    launch.load_user_environment = ((options->flags & CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT) == 0U) ? 1 : 0;
    launch.allow_token_fallback = 0;
    launch.desktop = NULL;
    launch.session_env = (launch.load_user_environment != 0) ? options->token->session_env : NULL;

    return cplat_internal_process_start_launch(&options->process, &launch, process_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int session_linux_report_sd_error(cplat_error *detail_out, const int sd_result)
{
    const int error_number = -sd_result;

    if (error_number == ENXIO || error_number == ENODATA)
    {
        return cplat_internal_error_report_errno_as(detail_out, error_number, CPLAT_ERR_NOT_FOUND);
    }

    return cplat_internal_error_report_errno(detail_out, error_number);
}

/* Doxygen コメントは、宣言に記載 */

static void session_linux_build_info(const char *id, const int is_greeter, cplat_session_info *info_out)
{
    char *state_text = NULL;
    uid_t uid = 0;

    memset(info_out, 0, sizeof(*info_out));
    (void)cplat_session_id_from_string(&info_out->session_id, id);

    if (is_greeter != 0)
    {
        info_out->state = CPLAT_SESSION_STATE_NO_USER;
    }
    else
    {
        info_out->state = CPLAT_SESSION_STATE_OTHER;

        if (sd_session_get_state(id, &state_text) >= 0)
        {
            info_out->state = session_linux_convert_state(state_text);
            free(state_text);
        }

        /* ユーザーを得られない場合は、kind が NONE のままにする。 */
        if (sd_session_get_uid(id, &uid) >= 0)
        {
            (void)cplat_internal_account_id_from_number((uint32_t)uid, CPLAT_ACCOUNT_KIND_USER, &info_out->user);
        }
    }

    if (sd_session_is_remote(id) > 0)
    {
        info_out->flags |= CPLAT_SESSION_FLAG_REMOTE;
    }
}

/* Doxygen コメントは、宣言に記載 */

static cplat_session_state session_linux_convert_state(const char *state_text)
{
    if (strcmp(state_text, SESSION_LINUX_STATE_ACTIVE) == 0)
    {
        return CPLAT_SESSION_STATE_ACTIVE;
    }

    if (strcmp(state_text, SESSION_LINUX_STATE_ONLINE) == 0)
    {
        return CPLAT_SESSION_STATE_DISCONNECTED;
    }

    return CPLAT_SESSION_STATE_OTHER;
}

/* Doxygen コメントは、宣言に記載 */

static void session_linux_free_ids(char **ids)
{
    size_t index;

    if (ids == NULL)
    {
        return;
    }

    for (index = 0U; ids[index] != NULL; index++)
    {
        free(ids[index]);
    }

    free(ids);
}

/* Doxygen コメントは、宣言に記載 */

static int session_linux_build_session_env(const cplat_session_id *session_id, const uid_t uid, char ***env_out)
{
    char runtime_dir[SESSION_LINUX_RUNTIME_DIR_SIZE];
    char bus_path[SESSION_LINUX_BUS_PATH_SIZE];
    char *display = NULL;
    char **env;
    size_t count = 0U;
    size_t index;

    env = (char **)cplat_calloc(SESSION_LINUX_ENV_MAX_COUNT + 1U, sizeof(*env));
    if (env == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    (void)snprintf(runtime_dir, sizeof(runtime_dir), "/run/user/%lu", (unsigned long)uid);
    (void)snprintf(bus_path, sizeof(bus_path), "unix:path=%s/bus", runtime_dir);

    env[count++] = session_linux_make_env_entry("XDG_SESSION_ID", session_id->text);
    env[count++] = session_linux_make_env_entry("XDG_RUNTIME_DIR", runtime_dir);
    env[count++] = session_linux_make_env_entry("DBUS_SESSION_BUS_ADDRESS", bus_path);

    /* DISPLAY は、得られない場合 (Wayland のみのセッションなど) は加えない。 */
    if (sd_session_get_display(session_id->text, &display) >= 0 && display != NULL)
    {
        env[count++] = session_linux_make_env_entry("DISPLAY", display);
    }

    free(display);

    for (index = 0U; index < count; index++)
    {
        if (env[index] == NULL)
        {
            for (index = 0U; index < count; index++)
            {
                cplat_free(env[index]);
            }

            cplat_free(env);

            return CPLAT_ERR_OUT_OF_MEMORY;
        }
    }

    *env_out = env;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static char *session_linux_make_env_entry(const char *key, const char *value)
{
    const size_t key_length = strlen(key);
    const size_t value_length = strlen(value);
    char *entry = (char *)cplat_calloc(key_length + value_length + 2U, sizeof(*entry));

    if (entry == NULL)
    {
        return NULL;
    }

    memcpy(entry, key, key_length);
    entry[key_length] = '=';
    memcpy(&entry[key_length + 1U], value, value_length);

    return entry;
}

/* Doxygen コメントは、宣言に記載 */

static int session_linux_is_valid_session_id(const cplat_session_id *session_id)
{
    if (session_id == NULL || session_id->text[0] == '\0')
    {
        return 0;
    }

    if (memchr(session_id->text, '\0', CPLAT_SESSION_ID_TEXT_SIZE) == NULL)
    {
        return 0;
    }

    return 1;
}
#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
