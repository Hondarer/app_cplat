/**
 *******************************************************************************
 *  @file           process.c
 *  @brief          プロセス情報の取得と子プロセスの起動を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/06/07
 *  @version        1.2.0
 *
 *  現在のプロセスの実行ファイル本体の絶対パス取得と、Linux/Windows での子プロセス起動を
 *  提供します。管理者権限確認や昇格起動の責務は持たず、コンソール コンポーネントにも
 *  依存しません。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/runtime/process.h>
#include <cplat/account/account_internal.h>
#include <cplat/base/error_internal.h>
#include <cplat/crt/stdlib.h>
#include <cplat/runtime/process_internal.h>
#include <cplat/base/result_internal.h>
#include <cplat/base/wait_deadline.h>
#include <cplat/crt/path.h>
#include <cplat/crt/wchar_conv.h>

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(PLATFORM_LINUX)
    #include <fcntl.h>
    #include <grp.h>
    #include <poll.h>
    #include <signal.h>
    #include <sys/syscall.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <time.h>
    #include <unistd.h>

    /*
     * glibc 2.28 などの古いヘッダーには __NR_pidfd_open / SYS_pidfd_open が未定義なため補う。
     * Linux 5.3 未満のカーネルでは ENOSYS で失敗し、呼び出し元の WNOHANG ポーリングへ切り替わる。
     * see: https://man7.org/linux/man-pages/man2/pidfd_open.2.html
     */
    #ifndef SYS_pidfd_open
        #define SYS_pidfd_open 434L
    #endif

    #ifndef NAME_MAX
        #define NAME_MAX 255
    #endif /* NAME_MAX */

extern char **environ;
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/runtime/memory_lock.h>
    #include <cplat/win32/win32.h>
    #include <userenv.h>
    #include <wchar.h>

    /*
     * LoadUserProfileW、UnloadUserProfile、CreateEnvironmentBlock、DestroyEnvironmentBlock の取り込みライブラリ。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-loaduserprofilew
     */
    #pragma comment(lib, "Userenv.lib")

/* Windows の拡張パス最大長 (32767 文字と終端 NUL) に合わせた中間 wchar_t 配列の要素数 [wchar_t]。 */
    #define CPLAT_PROCESS_LONG_PATH_WCHAR_CAP 32768U

static_assert(CPLAT_PROCESS_LONG_PATH_WCHAR_CAP > PLATFORM_PATH_MAX, "long path buffer must exceed PLATFORM_PATH_MAX");

/*
 * CreateProcessWithTokenW と CreateProcessWithLogonW が受け付けるコマンド ラインの最大文字数 (終端を除く)。
 * see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithtokenw
 * see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw
 */
    #define PROCESS_LOGON_COMMAND_LINE_MAX    1024U

/* アカウント名とドメイン名を受ける配列の要素数 [wchar_t]。各 256 文字と終端を収める。 */
    #define PROCESS_ACCOUNT_NAME_WCHAR_CAP    257U
#endif /* PLATFORM_ */

/** unsigned int 最大 10 桁を収める作業配列 [byte] です。 */
#define CHILD_UINT_TEXT_SIZE 16U

/** exec 失敗通知文の作業配列 [byte] です。 */
#define CHILD_EXEC_FAILURE_MESSAGE_SIZE 512U

/** exec 失敗時の終了コード (shutdown.h も参照) です。 */
#define CHILD_EXIT_CODE_EXEC_FAILED 127

/** ワイド文字バッファーの初期要素数です。 */
#define WIDE_BUFFER_INITIAL_CAPACITY 64U

/** ワイド文字バッファーの容量を拡張する倍率です。 */
#define WIDE_BUFFER_GROWTH_FACTOR 2U

/** 標準入力・出力・エラーの数です。 */
#define PROCESS_STDIO_COUNT 3U

/** 回収待機の間隔 [us] です。 */
#define PROCESS_WAIT_POLL_INTERVAL_US 1000U

/** ユーザーの環境変数 (HOME、USER、LOGNAME、SHELL) の数です。 */
#define PROCESS_USER_ENV_COUNT 4U

/** 子プロセスの ID 切り替えの失敗通知文の作業配列 [byte] です。 */
#define CHILD_IDENTITY_FAILURE_MESSAGE_SIZE 256U

/** 標準入出力ハンドルの添字です。 */
enum process_stdio_index
{
    PROCESS_STDIO_INDEX_STDIN = 0,
    PROCESS_STDIO_INDEX_STDOUT = 1,
    PROCESS_STDIO_INDEX_STDERR = 2
};

/* Doxygen コメントは、宣言に記載 */

struct cplat_process
{
#if defined(PLATFORM_LINUX)
    pid_t pid;
#elif defined(PLATFORM_WINDOWS)
    HANDLE process;
    DWORD process_id;
    HANDLE profile_token; /* 読み込んだプロファイルの解放に使う、複製したトークン。読み込まない場合は NULL */
    HANDLE profile;       /* 読み込んだユーザーのプロファイル。読み込まない場合は NULL */
#endif /* PLATFORM_ */
    int exited;
    int exit_code_available;
    int exit_code;
};

#if defined(PLATFORM_WINDOWS)
/** @brief 読み込んだユーザーのプロファイルと、その解放に使うトークンです。 */
struct process_user_profile
{
    HANDLE token;   /* 複製したトークン。読み込んでいない場合は NULL */
    HANDLE profile; /* LoadUserProfileW が返したプロファイル。読み込んでいない場合は NULL */
};

/** @brief TokenUser の問い合わせ結果を受ける領域です。SID の実体を同じ領域の後ろに収めます。 */
union process_token_user_buffer
{
    TOKEN_USER user;
    BYTE bytes[sizeof(TOKEN_USER) + sizeof(void *) + SECURITY_MAX_SID_SIZE];
};

/** @brief 資格情報の名前を分解し、UTF-16 へ変換した結果です。文字列は cplat_free() で解放します。 */
struct process_credential_name
{
    wchar_t *user;   /* ユーザー名 */
    wchar_t *domain; /* ドメイン名。NULL は指定なし */
};
#endif /* PLATFORM_WINDOWS */

/**
 *  @brief          argv が NULL でなく、先頭の要素を持つかを判定します。
 *  @param[in]      argv 実行ファイルと引数の配列 (NULL 終端)。
 *  @return         有効なら 1、そうでなければ 0 を返します。
 */
static int has_valid_argv(char *const *argv);

/**
 *  @brief          起動ユーザーの指定が、指定方法に対応する項目だけを持つかを検証します。
 *  @param[in]      identity 検証する起動ユーザーの指定。
 *  @return         有効なら `CPLAT_OK`、そうでなければ `CPLAT_ERR_INVALID_ARGUMENT` を返します。
 *
 *  `kind` が未定義、`flags` に未定義のビットがある、TOKEN で `token` が NULL、
 *  CREDENTIAL で `name` が NULL または空、`password` が NULL、
 *  指定方法に対応しない項目が 0 または NULL でない場合を不正とします。
 */
static int validate_identity(const cplat_process_identity *identity);

/**
 *  @brief          終了済みとして、終了コードを記録します。
 *  @param[in,out]  process   対象のプロセス ハンドル。
 *  @param[in]      exit_code 終了コード。
 */
static void process_set_exit_code(cplat_process *process, const int exit_code);
#if defined(PLATFORM_LINUX)
/**
 *  @brief          終了コードを取得できないまま、終了済みとして記録します。
 *  @param[in,out]  process 対象のプロセス ハンドル。
 */
static void process_set_exited_without_code(cplat_process *process);

/**
 *  @brief          文字列を複製します。
 *  @param[in]      text 複製する文字列。
 *  @return         複製した文字列を返します。確保に失敗した場合は NULL を返します。
 */
static char *string_duplicate(const char *text);

/**
 *  @brief          `KEY=VALUE` 形式の環境変数の、キーの長さを返します。
 *  @param[in]      entry `KEY=VALUE` 形式の項目。
 *  @return         キーの長さ [文字] を返します。`=` がない場合は 0 を返します。
 */
static size_t env_key_len(const char *entry);

/**
 *  @brief          環境変数のキーが、指定したキーと一致するかを判定します。
 *  @param[in]      entry   `KEY=VALUE` 形式の項目。
 *  @param[in]      key     比較するキー。
 *  @param[in]      key_len キーの長さ [文字]。
 *  @return         一致する場合は 1、一致しない場合は 0 を返します。
 */
static int env_key_matches(const char *entry, const char *key, const size_t key_len);

/**
 *  @brief          環境変数の配列とその要素を解放します。
 *  @param[in,out]  envp 環境変数の配列。
 */
static void free_envp(char **envp);

/**
 *  @brief          環境変数の配列へ、同じキーを置き換えて項目を設定します。
 *  @param[in,out]  envp     環境変数の配列。
 *  @param[in]      capacity 配列の要素数。
 *  @param[in]      entry    設定する `KEY=VALUE` 形式の項目。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int set_env_entry(char **envp, const size_t capacity, const char *entry);

/**
 *  @brief          環境変数の配列の項目数を数え、各項目の書式を検証します。
 *  @param[in]      entries   `KEY=VALUE` 形式の項目の配列 (NULL 終端、NULL 可)。
 *  @param[out]     count_out 項目数の格納先。NULL の配列は 0 になります。
 *  @return         すべての項目が `KEY=VALUE` 形式なら 0、そうでなければ -1 を返します。
 */
static int count_env_entries(char *const *entries, size_t *count_out);

/**
 *  @brief          環境変数の配列へ、項目の配列を順に適用します。
 *  @param[in,out]  envp     環境変数の配列。
 *  @param[in]      capacity 配列の要素数。
 *  @param[in]      entries  適用する `KEY=VALUE` 形式の項目の配列 (NULL 終端、NULL 可)。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int apply_env_entries(char **envp, const size_t capacity, char *const *entries);

/**
 *  @brief          現在の環境変数へ、ユーザーの環境、セッションの環境、上書きを順に適用した、
 *                  子プロセス用の環境変数の配列を作ります。
 *  @param[in]      user_env    起動先のユーザーの環境変数の配列 (NULL 可)。
 *  @param[in]      session_env セッションの環境変数の配列 (NULL 可)。
 *  @param[in]      overrides   上書きする環境変数の配列 (NULL 可)。
 *  @return         作成した配列を返します。失敗した場合は NULL を返します。
 *
 *  同じキーは、後に適用するものが勝ちます。
 */
static char **build_environment(char *const *user_env, char *const *session_env, char *const *overrides);

/**
 *  @brief          `KEY=VALUE` 形式の項目を作ります。
 *  @param[in]      key   キー。
 *  @param[in]      value 値。
 *  @return         確保した項目を返します。失敗した場合は NULL を返します。
 */
static char *make_env_entry(const char *key, const char *value);

/**
 *  @brief          トークンのユーザーの環境変数 (HOME、USER、LOGNAME、SHELL) の配列を作ります。
 *  @param[in]      token       起動先のユーザーのトークン。
 *  @param[out]     entries_out 作成した配列の格納先。free_envp() で解放します。
 *  @return         `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_OUT_OF_MEMORY` のいずれかを返します。
 *
 *  `fork()` の後の子プロセスでは非同期シグナル安全な関数だけを呼べるため、親で組み立てます。
 */
static int build_user_environment(const cplat_account_token *token, char ***entries_out);

/**
 *  @brief          起動の指定に従って、子プロセス用の環境変数の配列を作ります。
 *  @param[in]      launch      内部の起動指定。
 *  @param[in]      overrides   上書きする環境変数の配列 (NULL 可)。
 *  @param[out]     envp_out    作成した配列の格納先。free_envp() で解放します。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int build_launch_environment(const cplat_internal_process_launch *launch, char *const *overrides,
                                    char ***envp_out);

/**
 *  @brief          環境変数の配列から、キーの値を探します。
 *  @param[in]      envp 環境変数の配列。
 *  @param[in]      key  探すキー。
 *  @return         値の先頭を返します。見つからない場合は NULL を返します。
 */
static const char *find_env_value(char *const *envp, const char *key);

/**
 *  @brief          子プロセスの標準入出力の 1 つを、指定に従って設定します。
 *  @param[in]      spec       標準入出力の指定。
 *  @param[in]      target_fd  設定先のファイル記述子。
 *  @param[in]      null_flags NUL デバイスを開くときのフラグ。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int setup_child_stdio_one(const cplat_process_stdio *spec, const int target_fd, const int null_flags);

/**
 *  @brief          子プロセスの標準入力、標準出力、標準エラー出力を設定します。
 *  @param[in]      options 起動オプション。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int setup_child_stdio(const cplat_process_options *options);

/**
 *  @brief          PATH を探索して、子プロセスの実行ファイルを実行します。
 *  @param[in]      argv 実行ファイルと引数の配列 (NULL 終端)。
 *  @param[in]      envp 環境変数の配列。
 *
 *  PATH 環境変数から実行ファイルを探索して execve を試行する (Linux 子プロセス専用)。
 *  async-signal-safe な関数のみで実装するため、ヒープ確保は行わない。
 *
 *  探索規則は glibc の execvp (execvpe.c) に準拠するが、次の 3 点を意図的に異ならせる。
 *  - PATH は呼び出し元の環境ではなく子プロセス用の環境 (envp) から取得する
 *    (起動する環境と探索する環境を一致させるため)。
 *  - PATH が未設定の場合だけでなく空文字列の場合も既定値 "/bin:/usr/bin" を使う
 *    (空の PATH でカレント ディレクトリから予期せず実行しないため)。
 *  - ENOEXEC の場合に "/bin/sh" で再実行せず、そのまま ENOEXEC を報告する
 *    (シェルの解釈を意図せず起こさないため)。
 *
 *  see: https://raw.githubusercontent.com/bminor/glibc/master/posix/execvpe.c
 *  see: https://man7.org/linux/man-pages/man3/exec.3.html
 */
static void exec_with_path(char *const *argv, char *const *envp);

/**
 *  @brief          子プロセスの中で、固定長のバッファーへ文字列を追記します。
 *  @param[in,out]  buf      追記先のバッファー。
 *  @param[in]      buf_size バッファーのサイズ [byte]。
 *  @param[in]      len      追記前の文字列の長さ [byte]。
 *  @param[in]      text     追記する文字列。
 *  @return         追記後の文字列の長さ [byte] を返します。
 *
 *  fork 後の子プロセスでは、親の他スレッドが保持していたロックが解放されないまま複製される。
 *  stdio や strerror は内部でロックやロケールを使うため、非同期シグナル安全な関数だけで組み立てる。
 *  see: https://pubs.opengroup.org/onlinepubs/9799919799/functions/fork.html
 */
static size_t child_append_text(char *buf, const size_t buf_size, size_t len, const char *text);

/**
 *  @brief          子プロセスの中で、固定長のバッファーへ符号なし整数を追記します。
 *  @param[in,out]  buf       追記先のバッファー。
 *  @param[in]      buf_size  バッファーのサイズ [byte]。
 *  @param[in]      len       追記前の文字列の長さ [byte]。
 *  @param[in]      magnitude 追記する値。
 *  @return         追記後の文字列の長さ [byte] を返します。
 */
static size_t child_append_uint(char *buf, const size_t buf_size, size_t len, unsigned int magnitude);

/**
 *  @brief          子プロセスの中で、実行の失敗を標準エラー出力へ報告します。
 *  @param[in]      program      実行するプログラム。
 *  @param[in]      error_number `errno` の値。
 */
static void child_report_exec_failure(const char *program, const int error_number);

/**
 *  @brief          子プロセスの中で、ID の切り替えの失敗を標準エラー出力へ報告します。
 *  @param[in]      function_name 失敗した関数の名前。
 *  @param[in]      error_number  `errno` の値。
 */
static void child_report_identity_failure(const char *function_name, const int error_number);

/**
 *  @brief          子プロセスの中で、補助グループ、グループ、ユーザーの順に ID を切り替えます。
 *  @param[in]      token 切り替え先のユーザーのトークン。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 *
 *  `setgroups()`、`setresgid()`、`setresuid()` の順に 1 回ずつ呼びます。
 *  uid を先に切り替えると、補助グループとグループを変更する権限を失うためです。
 *  失敗した場合は、後続の関数を呼ばず、errno を含む診断を標準エラー出力へ書きます。
 *  see: https://man7.org/linux/man-pages/man2/setresuid.2.html
 */
static int switch_child_identity(const cplat_account_token *token);

/**
 *  @brief          子プロセスの中で、ID、標準入出力、作業ディレクトリを設定して実行ファイルを実行します。
 *  @param[in]      options 起動オプション。
 *  @param[in]      envp    環境変数の配列。
 *  @param[in]      token   切り替え先のユーザーのトークン。NULL は ID を切り替えません。
 *  @return         実行に失敗した場合の終了コード (`CHILD_EXIT_CODE_EXEC_FAILED`) を返します。成功した場合は戻りません。
 */
static int run_child_process(const cplat_process_options *options, char *const *envp, const cplat_account_token *token);
#elif defined(PLATFORM_WINDOWS)
typedef struct wide_buffer
{
    wchar_t *data;
    size_t len;
    size_t cap;
} wide_buffer;

/**
 *  @brief  cplat_process_start (Windows) が確保する一時リソースの集合です。
 *
 *  ゼロ初期化した状態から任意の時点で release_process_start_resources() へ
 *  渡せるため、確保段階ごとに解放シーケンスを書き分ける必要がありません。
 */
struct process_start_resources
{
    wchar_t *command_line;
    wchar_t *environment_block;
    wchar_t *working_directory;
    wchar_t *desktop;
    HANDLE stdio_handles[PROCESS_STDIO_COUNT];
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_list;
    int attribute_list_initialized;
};

/**
 *  @brief          ワイド文字列のバッファーの容量を確保します。
 *  @param[in,out]  buf  追記先のバッファー。
 *  @param[in]      need 必要な容量 [文字]。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int wide_buffer_reserve(wide_buffer *buf, const size_t need);

/**
 *  @brief          ワイド文字列のバッファーへ 1 文字を追記します。
 *  @param[in,out]  buf 追記先のバッファー。
 *  @param[in]      ch  追記する文字。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int wide_buffer_append_char(wide_buffer *buf, const wchar_t ch);

/**
 *  @brief          ワイド文字列のバッファーへ文字列を追記します。
 *  @param[in,out]  buf  追記先のバッファー。
 *  @param[in]      text 追記する文字列。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int wide_buffer_append_text(wide_buffer *buf, const wchar_t *text);

/**
 *  @brief          Windows のコマンド ラインの規則で、引数を引用して追記します。
 *  @param[in,out]  buf 追記先のバッファー。
 *  @param[in]      arg 引用する引数。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 *
 *  Windows のコマンド ライン解析規則に従い、引数をエスケープして引用符で囲む。
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-commandlinetoargvw
 */
static int append_windows_quoted_arg(wide_buffer *buf, const wchar_t *arg);

/**
 *  @brief          argv から Windows のコマンド ラインを組み立てます。
 *  @param[out]     command_line_out 組み立てたコマンド ラインの格納先。
 *  @param[in]      argv             実行ファイルと引数の配列 (NULL 終端)。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int build_command_line(wchar_t **command_line_out, char *const *argv);

/**
 *  @brief          ワイド文字列の環境変数の、キーの長さを返します。
 *  @param[in]      entry `KEY=VALUE` 形式の項目。
 *  @return         キーの長さ [文字] を返します。`=` がない場合は 0 を返します。
 */
static size_t wide_env_key_len(const wchar_t *entry);

/**
 *  @brief          ワイド文字列の環境変数のキーが、指定したキーと一致するかを判定します。
 *  @param[in]      entry   `KEY=VALUE` 形式の項目。
 *  @param[in]      key     比較するキー。
 *  @param[in]      key_len キーの長さ [文字]。
 *  @return         一致する場合は 1、一致しない場合は 0 を返します。
 */
static int wide_env_key_matches(const wchar_t *entry, const wchar_t *key, const size_t key_len);

/**
 *  @brief          ワイド文字列の環境変数の配列とその要素を解放します。
 *  @param[in]      list 解放する配列。
 */
static void free_wide_env_list(wchar_t **list);

/**
 *  @brief          ワイド文字列を複製します。
 *  @param[in]      text 複製する文字列。
 *  @return         複製した文字列を返します。確保に失敗した場合は NULL を返します。
 */
static wchar_t *wide_string_duplicate(const wchar_t *text);

/**
 *  @brief          ワイド文字列の環境変数の配列へ、同じキーを置き換えて項目を設定します。
 *  @param[in]      list     解放する配列。
 *  @param[in]      capacity バッファーの容量 [byte]。
 *  @param[in]      entry    設定する `KEY=VALUE` 形式の項目。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int set_wide_env_entry(wchar_t **list, const size_t capacity, const wchar_t *entry);

/**
 *  @brief          基になる環境変数ブロックの解放が必要な場合に、解放します。
 *  @param[in]      current    基になる環境変数ブロック。
 *  @param[in]      base_block 呼び出し側が指定した基になるブロック。NULL の場合は、現在の環境変数ブロックを解放します。
 */
static void release_base_environment(LPWCH current, const wchar_t *base_block);

/**
 *  @brief          基になる環境変数へ上書きを適用した、Windows の環境変数ブロックを作ります。
 *  @param[out]     block_out  作成した環境変数ブロックの格納先。cplat_free() で解放します。
 *  @param[in]      base_block 基になる環境変数ブロック (二重 NULL 終端)。NULL の場合は、現在の環境変数を使います。
 *  @param[in]      overrides  上書きする環境変数の配列 (NULL 可。`base_block` が NULL の場合は NULL を渡せません)。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int build_environment_block(wchar_t **block_out, const wchar_t *base_block, char *const *overrides);

/**
 *  @brief          ユーザーの環境変数ブロックへ上書きを適用した、Windows の環境変数ブロックを作ります。
 *  @param[in]      token      起動先のユーザーのトークン。
 *  @param[in]      overrides  上書きする環境変数の配列 (NULL 可)。
 *  @param[out]     block_out  作成した環境変数ブロックの格納先。cplat_free() で解放します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  `CreateEnvironmentBlock` でユーザーの環境変数を作り、`overrides` を重ねてから `DestroyEnvironmentBlock` で解放します。
 */
static int build_user_environment_block(const cplat_account_token *token, char *const *overrides, wchar_t **block_out,
                                        cplat_error *detail_out);

/**
 *  @brief          ユーザーのプロファイルを読み込みます。
 *  @param[in]      token       起動先のユーザーのトークン。
 *  @param[out]     profile_out 読み込んだプロファイルと、解放に使うトークンの格納先。
 *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  `GetTokenInformation(TokenUser)` と `LookupAccountSidW` で得たユーザー名を指定して `LoadUserProfileW` を呼び、
 *  `DuplicateHandle` で複製したトークンとプロファイルを保持します。失敗した場合は、読み込んだプロファイルを解放します。
 */
static int load_user_profile(const cplat_account_token *token, struct process_user_profile *profile_out,
                             cplat_error *detail_out);

/**
 *  @brief          読み込んだユーザーのプロファイルを解放します。
 *  @param[in,out]  profile 解放するプロファイル。読み込んでいない場合は何もしません。解放後は 0 にします。
 */
static void unload_user_profile(struct process_user_profile *profile);

/**
 *  @brief          起動の指定に従って、環境変数ブロックと、必要ならユーザーのプロファイルを用意します。
 *  @param[in]      options     起動オプション。
 *  @param[in]      launch      内部の起動指定。
 *  @param[in,out]  res         起動のために確保する資源。環境変数ブロックを設定します。
 *  @param[out]     profile_out 読み込んだプロファイルの格納先。
 *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。失敗した場合は、読み込んだプロファイルを解放済みです。
 */
static int prepare_launch_environment(const cplat_process_options *options, const cplat_internal_process_launch *launch,
                                      struct process_start_resources *res, struct process_user_profile *profile_out,
                                      cplat_error *detail_out);

/**
 *  @brief          NUL デバイスを、子プロセスへ継承可能なハンドルとして開きます。
 *  @param[in]      access 開くときのアクセス権。
 *  @return         開いたハンドルを返します。失敗した場合は `INVALID_HANDLE_VALUE` を返します。
 */
static HANDLE open_windows_null_device(const DWORD access);

/**
 *  @brief          ハンドルを、子プロセスへ継承可能なハンドルとして複製します。
 *  @param[in]      source         複製元のハンドル。
 *  @param[out]     duplicated_out 複製したハンドルの格納先。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int duplicate_inheritable_handle(const HANDLE source, HANDLE *duplicated_out);

/**
 *  @brief          子プロセスへ渡す標準入出力のハンドルを、指定に従って用意します。
 *  @param[in]      spec         標準入出力の指定。
 *  @param[in]      std_id       標準入出力の種類 (`STD_INPUT_HANDLE` など)。
 *  @param[in]      null_access  NUL デバイスを開くときのアクセス権。
 *  @param[out]     prepared_out 用意したハンドルの格納先。
 *  @return         成功した場合は 0、失敗した場合は -1 を返します。
 */
static int prepare_stdio_handle(const cplat_process_stdio *spec, const DWORD std_id, const DWORD null_access,
                                HANDLE *prepared_out);

/**
 *  @brief          作業ディレクトリ、デスクトップ、標準入出力のハンドルを用意します。
 *  @param[in]      options 起動オプション。
 *  @param[in]      desktop STARTUPINFO の lpDesktop に指定する名前 (UTF-8)。NULL は指定しない。
 *  @param[in,out]  res     起動のために確保する資源。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。標準入出力の失敗は `CPLAT_ERR_UNKNOWN` です。
 */
static int prepare_working_directory_and_stdio(const cplat_process_options *options, const char *desktop,
                                               struct process_start_resources *res);

/**
 *  @brief          用意した標準入出力のハンドルを閉じます。
 *  @param[in,out]  handles 閉じるハンドルの配列。
 */
static void close_stdio_handles(HANDLE handles[PROCESS_STDIO_COUNT]);

/**
 *  @brief          子プロセスの起動のために確保した資源を解放します。
 *  @param[in,out]  res 起動のために確保した資源。未確保メンバーは 0/NULL であること。
 *
 *  cplat_process_start (Windows) の一時リソースをすべて解放します。
 */
static void release_process_start_resources(struct process_start_resources *res);

/**
 *  @brief          Windows で、起動の指定に従って子プロセスを起動します。
 *  @param[in]      options     起動オプション。
 *  @param[in]      launch      内部の起動指定。
 *  @param[out]     process_out 起動したプロセス ハンドルの格納先。
 *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int start_windows_process(const cplat_process_options *options, const cplat_internal_process_launch *launch,
                                 cplat_process **process_out, cplat_error *detail_out);

/**
 *  @brief          現在のユーザーまたはトークンのユーザーで、プロセスを作成します。
 *  @param[in]      launch       内部の起動指定。
 *  @param[in]      res          起動のために確保した資源。
 *  @param[in]      startup      拡張した STARTUPINFO。
 *  @param[in,out]  profile      読み込んだプロファイル。`CreateProcessWithTokenW` へ切り替える場合に解放します。
 *  @param[out]     info_out     作成したプロセスの情報の格納先。
 *  @param[out]     detail_out   エラー詳細の格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  トークンがなければ `CreateProcessW`、あれば `CreateProcessAsUserW` を呼びます。
 *  `CreateProcessAsUserW` が `ERROR_PRIVILEGE_NOT_HELD` で失敗し、`allow_token_fallback` が 0 以外の場合だけ、
 *  `CreateProcessWithTokenW` で起動し直します。
 */
static int create_launch_process(const cplat_internal_process_launch *launch, struct process_start_resources *res,
                                 STARTUPINFOEXW *startup, struct process_user_profile *profile,
                                 PROCESS_INFORMATION *info_out, cplat_error *detail_out);

/**
 *  @brief          `CreateProcessWithTokenW` で、プロセスを作成します。
 *  @param[in]      launch       内部の起動指定。
 *  @param[in]      res          起動のために確保した資源。
 *  @param[in,out]  profile      読み込んだプロファイル。呼び出しの前に解放します。
 *  @param[out]     info_out     作成したプロセスの情報の格納先。
 *  @param[out]     detail_out   エラー詳細の格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  コマンド ラインが 1024 文字 (終端を除く) を超える場合は、`CPLAT_ERR_LIMIT_EXCEEDED` を返します。
 *  継承するハンドルの一覧を受け取らないため、`STARTUPINFOW` と `STARTF_USESTDHANDLES` だけを渡します。
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithtokenw
 */
static int create_process_with_token(const cplat_internal_process_launch *launch, struct process_start_resources *res,
                                     struct process_user_profile *profile, PROCESS_INFORMATION *info_out,
                                     cplat_error *detail_out);

/**
 *  @brief          資格情報の名前をユーザー名とドメイン名に分け、UTF-16 へ変換します。
 *  @param[in]      name      名前 (UTF-8)。
 *  @param[out]     parts_out 結果の格納先。成功時は free_credential_name() で解放します。
 *  @return         `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_INVALID_ENCODING`、
 *                  `CPLAT_ERR_OUT_OF_MEMORY` のいずれかを返します。
 *
 *  `\` を含む場合は、最初の `\` より前をドメイン名、後ろをユーザー名にします。どちらかが空なら
 *  `CPLAT_ERR_INVALID_ARGUMENT` です。`@` を含む場合は、全体をユーザー名 (UPN) とし、ドメイン名は NULL にします。
 *  どちらも含まない場合は、ユーザー名とし、ドメイン名を `.` (ローカルのアカウント データベース) にします。
 *  account_token_windows.c の同名の規則と同じです (static 関数のため複製しています)。
 */
static int split_credential_name(const char *name, struct process_credential_name *parts_out);

/**
 *  @brief          UTF-8 の文字列の一部を UTF-16 へ変換します。
 *  @param[in]      text     先頭の文字。
 *  @param[in]      length   変換する長さ [byte]。
 *  @param[out]     wide_out 結果の格納先。成功時は cplat_free() で解放します。
 *  @return         `CPLAT_OK`、`CPLAT_ERR_INVALID_ENCODING`、`CPLAT_ERR_OUT_OF_MEMORY` のいずれかを返します。
 */
static int convert_credential_part(const char *text, const size_t length, wchar_t **wide_out);

/**
 *  @brief          split_credential_name() の結果を解放します。
 *  @param[in,out]  parts 解放する結果。解放後は両方を NULL にします。
 */
static void free_credential_name(struct process_credential_name *parts);

/**
 *  @brief          `CreateProcessWithLogonW` で、資格情報で指定したユーザーの子プロセスを起動します。
 *  @param[in]      options     起動オプション。`identity` が CREDENTIAL であること。
 *  @param[out]     process_out 起動したプロセス ハンドルの格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  コマンド ラインが 1024 文字 (終端を除く) を超える場合は、`CPLAT_ERR_LIMIT_EXCEEDED` を返します。
 *  継承するハンドルの一覧を受け取らないため、`STARTUPINFOW` と `STARTF_USESTDHANDLES` だけを渡します。
 *  パスワードを含む領域は、解放の前に `cplat_secure_zero()` で消去します。
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw
 */
static int start_with_credential(const cplat_process_options *options, cplat_process **process_out);
#endif /* PLATFORM_ */
#if defined(PLATFORM_LINUX)
/**
 *  @brief          待たずに子プロセスの終了を確かめ、終了していれば回収します。
 *  @param[in,out]  process 対象のプロセス ハンドル。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  WNOHANG で対象子プロセスの終了状態を回収する。
 *  回収できた場合および ECHILD (SIGCHLD = SIG_IGN などで自動回収済み) の場合は CPLAT_OK、
 *  まだ実行中の場合は CPLAT_ERR_BUSY、その他の失敗時は CPLAT_ERR_UNKNOWN を返す。
 *  WNOHANG を付けない waitpid() は SIGCHLD = SIG_IGN の場合に他の子プロセス終了まで戻らないため使わない。
 *  see: https://man7.org/linux/man-pages/man2/waitpid.2.html
 */
static int reap_child_nowait(cplat_process *process);

/**
 *  @brief          pidfd を使って、子プロセスの終了を期限まで待ちます。
 *  @param[in,out]  process    対象のプロセス ハンドル。
 *  @param[in]      pidfd      子プロセスの pidfd。
 *  @param[in]      deadline   単調期限。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int process_wait_with_pidfd(cplat_process *process, const int pidfd,
                                   const cplat_internal_wait_deadline *deadline);

/**
 *  @brief          一定間隔の確認で、子プロセスの終了を期限まで待ちます。
 *  @param[in,out]  process    対象のプロセス ハンドル。
 *  @param[in]      deadline   単調期限。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int process_wait_polling(cplat_process *process, const cplat_internal_wait_deadline *deadline);
#elif defined(PLATFORM_WINDOWS)
/**
 *  @brief          Windows の子プロセスの終了を期限まで待ち、終了コードを読み取ります。
 *  @param[in,out]  process 対象のプロセス ハンドル。
 *  @param[in]      wait_ms 待機時間 [ms]。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int wait_and_read_windows_exit_code(cplat_process *process, const DWORD wait_ms);
#endif /* PLATFORM_ */
/**
 *  @brief          子プロセスの終了を期限まで待ち、終了コードを記録します。
 *  @param[in,out]  process    対象のプロセス ハンドル。
 *  @param[in]      timeout  0 以上の有限待機時間または無期限。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int process_wait_internal(cplat_process *process, const cplat_timespan timeout);

/* Doxygen コメントは、宣言に記載 */

int cplat_process_get_executable_path(char *path_out, const size_t path_size)
{
    if (path_out == NULL || path_size == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

#if defined(PLATFORM_LINUX)
    {
        ssize_t len;

        /*
         * readlink は終端の NUL を付けず、容量が足りない場合は bufsize で黙って切り詰める。
         * 戻り値が bufsize (path_size) と等しい場合は切り詰めの可能性があり、
         * 終端 NUL を置く余地もないため不足として扱う。
         * see: https://man7.org/linux/man-pages/man2/readlink.2.html
         */
        len = readlink("/proc/self/exe", path_out, path_size);
        if (len < 0)
        {
            path_out[0] = '\0';
            return cplat_internal_result_from_errno(errno);
        }

        if (len == 0)
        {
            path_out[0] = '\0';
            return CPLAT_ERR_UNKNOWN;
        }

        if ((size_t)len >= path_size)
        {
            path_out[0] = '\0';
            return CPLAT_ERR_BUFFER_TOO_SMALL;
        }

        path_out[len] = '\0';
        return CPLAT_OK;
    }
#elif defined(PLATFORM_WINDOWS)
    {
        wchar_t *wbuf;
        DWORD n;
        int result;

        wbuf = (wchar_t *)cplat_malloc((size_t)CPLAT_PROCESS_LONG_PATH_WCHAR_CAP * sizeof(wchar_t));
        if (wbuf == NULL)
        {
            path_out[0] = '\0';
            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        /*
         * GetModuleFileNameU はパス区切り文字を正規化しない。
         * '\\' を '/' へ正規化する cplat_wpath_to_utf8 を使うため、ここでは W 版を直接使う。
         */
        n = GetModuleFileNameW(NULL, wbuf, (DWORD)CPLAT_PROCESS_LONG_PATH_WCHAR_CAP);
        if (n == 0)
        {
            DWORD err_code = GetLastError();
            cplat_free(wbuf);
            path_out[0] = '\0';
            return cplat_internal_result_from_windows_error(err_code);
        }

        if (n >= (DWORD)CPLAT_PROCESS_LONG_PATH_WCHAR_CAP)
        {
            cplat_free(wbuf);
            path_out[0] = '\0';
            return CPLAT_ERR_BUFFER_TOO_SMALL;
        }

        wbuf[n] = L'\0';

        result = cplat_wpath_to_utf8(path_out, path_size, NULL, wbuf);
        if (result != CPLAT_OK)
        {
            cplat_free(wbuf);
            path_out[0] = '\0';
            return result;
        }

        cplat_free(wbuf);
        return CPLAT_OK;
    }
#else
    path_out[0] = '\0';

    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

uint32_t cplat_process_get_pid(void)
{
#if defined(PLATFORM_LINUX)
    return (uint32_t)getpid();
#elif defined(PLATFORM_WINDOWS)
    return (uint32_t)GetCurrentProcessId();
#else
    return 0;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

uint32_t cplat_process_get_tid(void)
{
#if defined(PLATFORM_LINUX)
    /*
     * glibc がラッパー関数 gettid() を提供するのは 2.30 以降であり、本リポジトリが対象とする
     * glibc 2.28 では宣言されない。移植先の glibc の版に依存しないよう、システム コールを直接呼ぶ。
     * see: https://man7.org/linux/man-pages/man2/gettid.2.html
     */
    return (uint32_t)syscall(SYS_gettid);
#elif defined(PLATFORM_WINDOWS)
    return (uint32_t)GetCurrentThreadId();
#else
    return 0;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_start(const cplat_process_options *options, cplat_process **process_out)
{
    cplat_internal_process_launch launch = {0};
    int ret;

    if (options == NULL || process_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (has_valid_argv(options->argv) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = validate_identity(&options->identity);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    *process_out = NULL;

    if (options->identity.kind == CPLAT_PROCESS_IDENTITY_CREDENTIAL)
    {
#if defined(PLATFORM_WINDOWS)
        return start_with_credential(options, process_out);
#else
        return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
    }

    launch.token = options->identity.token;
    launch.load_user_environment = (options->identity.flags & CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT) != 0U;
    launch.allow_token_fallback = 1;

    return cplat_internal_process_start_launch(options, &launch, process_out, NULL);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_process_start_launch(const cplat_process_options *options,
                                        const cplat_internal_process_launch *launch, cplat_process **process_out,
                                        cplat_error *detail_out)
{
    cplat_internal_error_record_success(detail_out);

    if (options == NULL || launch == NULL || process_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (has_valid_argv(options->argv) == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *process_out = NULL;

#if defined(PLATFORM_LINUX)
    {
        cplat_process *new_process;
        char **envp;
        pid_t pid;
        int ret;

        ret = build_launch_environment(launch, options->env_overrides, &envp);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        new_process = (cplat_process *)cplat_calloc(1, sizeof(*new_process));
        if (new_process == NULL)
        {
            free_envp(envp);
            return CPLAT_ERR_UNKNOWN;
        }

        pid = fork();
        if (pid < 0)
        {
            const int fork_errno = errno;

            free_envp(envp);
            cplat_free(new_process);
            return cplat_internal_error_report_errno_as(detail_out, fork_errno, CPLAT_ERR_UNKNOWN);
        }

        /* GCOVR_EXCL_START: 子プロセスの _exit() 前に gcda を安全に保存できない。 */
        if (pid == 0)
        {
            _exit(run_child_process(options, envp, launch->token));
        }

        /* GCOVR_EXCL_STOP */

        free_envp(envp);
        new_process->pid = pid;
        *process_out = new_process;
        return CPLAT_OK;
    }
#elif defined(PLATFORM_WINDOWS)
    return start_windows_process(options, launch, process_out, detail_out);
#else
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_wait(cplat_process *process, const cplat_timespan timeout)
{
    return process_wait_internal(process, timeout);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_get_exit_code(cplat_process *process, int *exit_code_out)
{
    if (process == NULL || exit_code_out == NULL || process->exited == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (process->exit_code_available == 0)
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    *exit_code_out = process->exit_code;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_get_child_pid(cplat_process *process, uint32_t *pid_out)
{
    if (process == NULL || pid_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

#if defined(PLATFORM_LINUX)
    if (process->pid <= 0)
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    *pid_out = (uint32_t)process->pid;

    return CPLAT_OK;
#elif defined(PLATFORM_WINDOWS)
    if (process->process_id == 0U)
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    *pid_out = (uint32_t)process->process_id;

    return CPLAT_OK;
#else
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_terminate(cplat_process *process)
{
    if (process == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (process->exited != 0)
    {
        return CPLAT_OK;
    }

#if defined(PLATFORM_LINUX)
    /*
     * SIGKILL は捕捉も無視もできないため、呼び出し時点で生存している子プロセスを確実に終了させる。
     * see: https://man7.org/linux/man-pages/man7/signal.7.html
     */
    if (kill(process->pid, SIGKILL) != 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
#elif defined(PLATFORM_WINDOWS)
    if (!TerminateProcess(process->process, EXIT_FAILURE))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
#else
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

void cplat_process_dispose(cplat_process *process)
{
    if (process == NULL)
    {
        return;
    }

#if defined(PLATFORM_WINDOWS)
    if (process->process != NULL)
    {
        (void)CloseHandle(process->process); /* 破棄の関数であり、失敗を伝える先がないため、戻り値は明示的に破棄する */
    }

    /* 読み込んだユーザーのプロファイルは、複製したトークンで解放する。 */
    if (process->profile != NULL)
    {
        (void)UnloadUserProfile(process->profile_token, process->profile); /* 破棄の関数であり、失敗を伝える先がない */
        (void)CloseHandle(process->profile_token);                         /* 同上 */
    }
#endif /* PLATFORM_WINDOWS */
    cplat_free(process);
}

/* Doxygen コメントは、宣言に記載 */

cplat_process *cplat_internal_process_adopt_native(const intptr_t native_handle)
{
    cplat_process *new_process;

    new_process = (cplat_process *)cplat_calloc(1, sizeof(*new_process));
    if (new_process == NULL)
    {
        return NULL;
    }

#if defined(PLATFORM_LINUX)
    new_process->pid = (pid_t)native_handle;
#elif defined(PLATFORM_WINDOWS)
    new_process->process = (HANDLE)native_handle;
    new_process->process_id = GetProcessId((HANDLE)native_handle);
#else
    cplat_free(new_process);
    return NULL;
#endif /* PLATFORM_ */
    return new_process;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_run_sync(const cplat_process_options *options, const cplat_timespan timeout, int *exit_code_out)
{
    cplat_process *process;
    int result;

    if (exit_code_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *exit_code_out = EXIT_FAILURE;

    if (cplat_internal_wait_timeout_validate(timeout) != CPLAT_OK)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    process = NULL;
    result = cplat_process_start(options, &process);
    if (result != CPLAT_OK)
    {
        return result;
    }

    result = cplat_process_wait(process, timeout);
    if (result != CPLAT_OK)
    {
        const int wait_result = result;
        result = cplat_process_terminate(process);
        if (result != CPLAT_OK)
        {
            cplat_process_dispose(process);
            return result;
        }

        /*
         * 待機に失敗した子プロセスを強制終了し、上限付きで回収を試みます。
         * Linux の割り込み不可の待ち (D 状態) や Windows の実行中 I/O が完了・取り消しされるまでは
         * 終了しないことがあるため、元の待機結果を返し、この回収待ちの戻り値は明示的に破棄します。
         * see: https://lwn.net/Articles/288056/
         * see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-terminateprocess
         */
        cplat_timespan cleanup_timeout;

        if (cplat_timespan_from_milliseconds(CPLAT_PROCESS_TERMINATE_WAIT_MS, &cleanup_timeout) == CPLAT_OK)
        {
            (void)cplat_process_wait(process, cleanup_timeout);
        }

        cplat_process_dispose(process);
        return wait_result;
    }

    if (result == CPLAT_OK)
    {
        result = cplat_process_get_exit_code(process, exit_code_out);
    }

    cplat_process_dispose(process);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int has_valid_argv(char *const *argv)
{
    if (argv == NULL)
    {
        return 0;
    }

    if (argv[0] == NULL)
    {
        return 0;
    }

    if (argv[0][0] == '\0')
    {
        return 0;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static int validate_identity(const cplat_process_identity *identity)
{
    const int kind = (int)identity->kind;

    if ((identity->flags & ~CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT) != 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (kind == (int)CPLAT_PROCESS_IDENTITY_CURRENT)
    {
        if (identity->flags != 0U || identity->token != NULL || identity->name != NULL || identity->password != NULL)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        return CPLAT_OK;
    }

    if (kind == (int)CPLAT_PROCESS_IDENTITY_TOKEN)
    {
        if (identity->token == NULL || identity->name != NULL || identity->password != NULL)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        return CPLAT_OK;
    }

    if (kind == (int)CPLAT_PROCESS_IDENTITY_CREDENTIAL)
    {
        if (identity->token != NULL || identity->name == NULL || identity->name[0] == '\0' ||
            identity->password == NULL)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        return CPLAT_OK;
    }

    return CPLAT_ERR_INVALID_ARGUMENT;
}

/* Doxygen コメントは、宣言に記載 */

static void process_set_exit_code(cplat_process *process, const int exit_code)
{
    process->exited = 1;
    process->exit_code_available = 1;
    process->exit_code = exit_code;
}

#if defined(PLATFORM_LINUX)
/* Doxygen コメントは、宣言に記載 */

static void process_set_exited_without_code(cplat_process *process)
{
    process->exited = 1;
    process->exit_code_available = 0;
}

/* Doxygen コメントは、宣言に記載 */

static char *string_duplicate(const char *text)
{
    char *copy;
    size_t len;

    if (text == NULL)
    {
        return NULL;
    }

    len = strlen(text) + 1;
    copy = (char *)cplat_malloc(len);
    if (copy != NULL)
    {
        memcpy(copy, text, len);
    }

    return copy;
}

/* Doxygen コメントは、宣言に記載 */

static size_t env_key_len(const char *entry)
{
    const char *sep;

    sep = strchr(entry, '=');
    if (sep == NULL)
    {
        return 0;
    }

    return (size_t)(sep - entry);
}

/* Doxygen コメントは、宣言に記載 */

static int env_key_matches(const char *entry, const char *key, const size_t key_len)
{
    if (strncmp(entry, key, key_len) != 0)
    {
        return 0;
    }

    if (entry[key_len] != '=')
    {
        return 0;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static void free_envp(char **envp)
{
    size_t i;

    if (envp == NULL)
    {
        return;
    }

    i = 0;
    while (envp[i] != NULL)
    {
        cplat_free(envp[i]);
        i++;
    }

    cplat_free(envp);
}

/* Doxygen コメントは、宣言に記載 */

static int set_env_entry(char **envp, const size_t capacity, const char *entry)
{
    size_t key_len;
    size_t i;
    char *copy;

    key_len = env_key_len(entry);
    if (key_len == 0)
    {
        return -1;
    }

    copy = string_duplicate(entry);
    if (copy == NULL)
    {
        return -1;
    }

    i = 0;
    while (envp[i] != NULL)
    {
        if (env_key_matches(envp[i], entry, key_len) != 0)
        {
            cplat_free(envp[i]);
            envp[i] = copy;
            return 0;
        }

        i++;
    }

    if (i + 1 >= capacity)
    {
        cplat_free(copy);
        return -1;
    }

    envp[i] = copy;
    envp[i + 1] = NULL;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int count_env_entries(char *const *entries, size_t *count_out)
{
    size_t count;

    count = 0;

    if (entries != NULL)
    {
        while (entries[count] != NULL)
        {
            if (env_key_len(entries[count]) == 0)
            {
                return -1;
            }

            count++;
        }
    }

    *count_out = count;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int apply_env_entries(char **envp, const size_t capacity, char *const *entries)
{
    size_t i;

    i = 0;
    while (entries != NULL && entries[i] != NULL)
    {
        if (set_env_entry(envp, capacity, entries[i]) != 0)
        {
            return -1;
        }

        i++;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static char **build_environment(char *const *user_env, char *const *session_env, char *const *overrides)
{
    size_t env_count;
    size_t user_count;
    size_t session_count;
    size_t override_count;
    size_t capacity;
    size_t i;
    char **envp;

    /* 現在の環境変数の件数を計測する。 */
    env_count = 0;
    while (environ[env_count] != NULL)
    {
        env_count++;
    }

    /* 適用する項目の件数を計測し、各エントリの書式を検証する。 */
    if (count_env_entries(user_env, &user_count) != 0 || count_env_entries(session_env, &session_count) != 0 ||
        count_env_entries(overrides, &override_count) != 0)
    {
        return NULL;
    }

    capacity = env_count + user_count + session_count + override_count + 1;
    envp = (char **)cplat_calloc(capacity, sizeof(*envp));
    if (envp == NULL)
    {
        return NULL;
    }

    /* 現在の環境変数を複製して格納する。 */
    i = 0;
    while (i < env_count)
    {
        envp[i] = string_duplicate(environ[i]);
        if (envp[i] == NULL)
        {
            free_envp(envp);
            return NULL;
        }

        i++;
    }

    envp[i] = NULL;

    /* ユーザーの環境、セッションの環境、上書き指定の順に反映する。後に反映するものが勝つ。 */
    if (apply_env_entries(envp, capacity, user_env) != 0 || apply_env_entries(envp, capacity, session_env) != 0 ||
        apply_env_entries(envp, capacity, overrides) != 0)
    {
        free_envp(envp);
        return NULL;
    }

    return envp;
}

/* Doxygen コメントは、宣言に記載 */

static char *make_env_entry(const char *key, const char *value)
{
    char *entry;
    size_t key_len;
    size_t value_len;

    key_len = strlen(key);
    value_len = strlen(value);

    entry = (char *)cplat_malloc(key_len + 1U + value_len + 1U);
    if (entry == NULL)
    {
        return NULL;
    }

    memcpy(entry, key, key_len);
    entry[key_len] = '=';
    memcpy(entry + key_len + 1U, value, value_len + 1U);

    return entry;
}

/* Doxygen コメントは、宣言に記載 */

static int build_user_environment(const cplat_account_token *token, char ***entries_out)
{
    char **entries;

    *entries_out = NULL;

    if (token->name == NULL || token->home == NULL || token->shell == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    entries = (char **)cplat_calloc(PROCESS_USER_ENV_COUNT + 1U, sizeof(*entries));
    if (entries == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    entries[0] = make_env_entry("HOME", token->home);
    entries[1] = make_env_entry("USER", token->name);
    entries[2] = make_env_entry("LOGNAME", token->name);
    entries[3] = make_env_entry("SHELL", token->shell);
    if (entries[0] == NULL || entries[1] == NULL || entries[2] == NULL || entries[3] == NULL)
    {
        free_envp(entries);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    *entries_out = entries;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int build_launch_environment(const cplat_internal_process_launch *launch, char *const *overrides,
                                    char ***envp_out)
{
    char **user_env;
    int ret;

    user_env = NULL;
    *envp_out = NULL;

    if (launch->token != NULL && launch->load_user_environment != 0)
    {
        ret = build_user_environment(launch->token, &user_env);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    *envp_out = build_environment(user_env, launch->session_env, overrides);
    free_envp(user_env);

    if (*envp_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static const char *find_env_value(char *const *envp, const char *key)
{
    size_t key_len;
    size_t i;

    key_len = strlen(key);
    i = 0;
    while (envp != NULL && envp[i] != NULL)
    {
        if (env_key_matches(envp[i], key, key_len) != 0)
        {
            return envp[i] + key_len + 1;
        }

        i++;
    }

    return NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int setup_child_stdio_one(const cplat_process_stdio *spec, const int target_fd, const int null_flags)
{
    int source_fd;

    if (spec->mode == CPLAT_PROCESS_STDIO_INHERIT)
    {
        return 0;
    }

    if (spec->mode == CPLAT_PROCESS_STDIO_NULL_DEVICE)
    {
        /*
         * mode は O_CREAT を指定しないため使用されないが、testfw の open mock と
         * Linux/Windows の可変引数差異を避けるため明示的に渡す。
         */
        source_fd = open(PLATFORM_NULL_DEVICE_PATH, null_flags, 0);
        if (source_fd < 0)
        {
            return -1;
        }
    }
    else if (spec->mode == CPLAT_PROCESS_STDIO_NATIVE_HANDLE)
    {
        if (spec->native_handle < 0)
        {
            return -1;
        }

        source_fd = (int)spec->native_handle;
    }
    else
    {
        return -1;
    }

    if (dup2(source_fd, target_fd) < 0)
    {
        if (spec->mode == CPLAT_PROCESS_STDIO_NULL_DEVICE)
        {
            (void)close(source_fd); /* dup2 の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        }

        return -1;
    }

    if (spec->mode == CPLAT_PROCESS_STDIO_NULL_DEVICE)
    {
        /* 複製は成立しており、失敗しても余分な fd が 1 つ残るだけのため、戻り値は明示的に破棄する。 */
        (void)close(source_fd);
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int setup_child_stdio(const cplat_process_options *options)
{
    if (setup_child_stdio_one(&options->stdin_spec, STDIN_FILENO, O_RDONLY) != 0)
    {
        return -1;
    }

    if (setup_child_stdio_one(&options->stdout_spec, STDOUT_FILENO, O_WRONLY) != 0)
    {
        return -1;
    }

    if (setup_child_stdio_one(&options->stderr_spec, STDERR_FILENO, O_WRONLY) != 0)
    {
        return -1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static void exec_with_path(char *const *argv, char *const *envp)
{
    const char *path_value;
    const char *segment;
    const char *segment_end;
    size_t name_len;
    int seen_eacces;
    int executed_any;
    int last_errno;

    if (argv == NULL || argv[0] == NULL || argv[0][0] == '\0')
    {
        errno = ENOENT;
        return;
    }

    /* 実行ファイル名にパス区切り文字が含まれる場合は、PATH を走査せず直接実行する。 */
    if (strchr(argv[0], '/') != NULL)
    {
        /* execve は失敗した場合だけ戻り、errno を呼び出し元が報告するため、戻り値は明示的に破棄する。 */
        (void)execve(argv[0], argv, envp);
        return;
    }

    name_len = strlen(argv[0]);
    if (name_len > (size_t)NAME_MAX)
    {
        errno = ENAMETOOLONG;
        return;
    }

    /* PATH 環境変数が未設定または空の場合は、標準の既定パスを使用する。 */
    path_value = find_env_value(envp, "PATH");
    if (path_value == NULL || path_value[0] == '\0')
    {
        path_value = "/bin:/usr/bin";
    }

    seen_eacces = 0;
    executed_any = 0;
    last_errno = ENOENT;
    segment = path_value;

    /* PATH の各区間を先頭から走査し、実行ファイルを探索して起動を試行する。 */
    for (;;)
    {
        char candidate[PLATFORM_PATH_MAX];
        const char *dir_ptr;
        size_t dir_len;
        int reached_end;

        segment_end = strchr(segment, ':');
        if (segment_end == NULL)
        {
            segment_end = segment + strlen(segment);
            reached_end = 1;
        }
        else
        {
            reached_end = 0;
        }

        dir_ptr = segment;
        dir_len = (size_t)(segment_end - segment);

        /* 先頭、途中、末尾の空の区間はカレント ディレクトリを表す。 */
        if (dir_len == 0u)
        {
            dir_ptr = ".";
            dir_len = 1u;
        }

        if (dir_len + 1u + name_len + 1u <= sizeof(candidate))
        {
            memcpy(candidate, dir_ptr, dir_len);
            candidate[dir_len] = '/';
            memcpy(candidate + dir_len + 1u, argv[0], name_len + 1u);

            executed_any = 1;

            /*
             * 失敗時は errno で探索の継続・打ち切り・最終結果を決めるため、
             * execve() の戻り値は明示的に破棄する。
             */
            (void)execve(candidate, argv, envp);
            last_errno = errno;

            if (last_errno == EACCES)
            {
                seen_eacces = 1;
            }
            else if (last_errno != ENOENT && last_errno != ESTALE && last_errno != ENOTDIR && last_errno != ENODEV &&
                     last_errno != ETIMEDOUT)
            {
                return;
            }
        }

        if (reached_end != 0)
        {
            break;
        }

        segment = segment_end + 1;
    }

    if (seen_eacces != 0)
    {
        errno = EACCES;
    }
    else if (executed_any == 0)
    {
        errno = ENAMETOOLONG;
    }
    else
    {
        errno = last_errno;
    }
}

/* Doxygen コメントは、宣言に記載 */

static size_t child_append_text(char *buf, const size_t buf_size, size_t len, const char *text)
{
    while (*text != '\0' && len + 1 < buf_size)
    {
        buf[len] = *text;
        len++;
        text++;
    }

    return len;
}

/* Doxygen コメントは、宣言に記載 */

static size_t child_append_uint(char *buf, const size_t buf_size, size_t len, unsigned int magnitude)
{
    char digits[CHILD_UINT_TEXT_SIZE];
    size_t count = 0;

    do
    {
        digits[count] = (char)('0' + (int)(magnitude % 10U));
        count++;
        magnitude /= 10U;
    } while (magnitude != 0U && count < sizeof(digits));
    while (count > 0 && len + 1 < buf_size)
    {
        count--;
        buf[len] = digits[count];
        len++;
    }

    return len;
}

/* Doxygen コメントは、宣言に記載 */

static void child_report_exec_failure(const char *program, const int error_number)
{
    char message[CHILD_EXEC_FAILURE_MESSAGE_SIZE];
    size_t len = 0;
    ssize_t written;

    len = child_append_text(message, sizeof(message), len, "エラー: exec(\"");
    len = child_append_text(message, sizeof(message), len, program);
    len = child_append_text(message, sizeof(message), len, "\") が失敗しました: errno=");

    /* errno は正の値のため、符号なしで出力する。 */
    len = child_append_uint(message, sizeof(message), len, (unsigned int)error_number);
    len = child_append_text(message, sizeof(message), len, "\n");

    /* 書き込みの失敗は報告先がないため無視する。glibc の warn_unused_result は (void) で抑止できない。 */
    written = write(STDERR_FILENO, message, len);
    (void)written;
}

/* Doxygen コメントは、宣言に記載 */

static void child_report_identity_failure(const char *function_name, const int error_number)
{
    char message[CHILD_IDENTITY_FAILURE_MESSAGE_SIZE];
    size_t len = 0;
    ssize_t written;

    len = child_append_text(message, sizeof(message), len, "エラー: ");
    len = child_append_text(message, sizeof(message), len, function_name);
    len = child_append_text(message, sizeof(message), len, "() が失敗しました: errno=");

    /* errno は正の値のため、符号なしで出力する。 */
    len = child_append_uint(message, sizeof(message), len, (unsigned int)error_number);
    len = child_append_text(message, sizeof(message), len, "\n");

    /* 書き込みの失敗は報告先がないため無視する。glibc の warn_unused_result は (void) で抑止できない。 */
    written = write(STDERR_FILENO, message, len);
    (void)written;
}

/* Doxygen コメントは、宣言に記載 */

static int switch_child_identity(const cplat_account_token *token)
{
    /*
     * 補助グループ、グループ、ユーザーの順に切り替える。uid を先に切り替えると、
     * 補助グループとグループを変更する権限を失う。
     * see: https://man7.org/linux/man-pages/man2/setresuid.2.html
     */
    if (setgroups(token->group_count, token->groups) != 0)
    {
        child_report_identity_failure("setgroups", errno);
        return -1;
    }

    if (setresgid(token->gid, token->gid, token->gid) != 0)
    {
        child_report_identity_failure("setresgid", errno);
        return -1;
    }

    if (setresuid(token->uid, token->uid, token->uid) != 0)
    {
        child_report_identity_failure("setresuid", errno);
        return -1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int run_child_process(const cplat_process_options *options, char *const *envp, const cplat_account_token *token)
{
    if (token != NULL && switch_child_identity(token) != 0)
    {
        return CHILD_EXIT_CODE_EXEC_FAILED;
    }

    if (options->working_directory != NULL)
    {
        if (chdir(options->working_directory) != 0)
        {
            return CHILD_EXIT_CODE_EXEC_FAILED;
        }
    }

    if (setup_child_stdio(options) != 0)
    {
        return CHILD_EXIT_CODE_EXEC_FAILED;
    }

    exec_with_path(options->argv, envp);
    child_report_exec_failure(options->argv[0], errno);

    /*
     * execve() が成功した場合は復帰しない。
     * ここへ到達した場合は起動に失敗しているため、シェルの慣例に従い終了コード 127 を返す。
     */
    return CHILD_EXIT_CODE_EXEC_FAILED;
}

#elif defined(PLATFORM_WINDOWS)
/* Doxygen コメントは、宣言に記載 */

static int wide_buffer_reserve(wide_buffer *buf, const size_t need)
{
    wchar_t *new_data;
    size_t new_cap;

    if (need <= buf->cap)
    {
        return 0;
    }

    new_cap = buf->cap;
    if (new_cap == 0)
    {
        new_cap = WIDE_BUFFER_INITIAL_CAPACITY;
    }
    while (new_cap < need)
    {
        new_cap *= WIDE_BUFFER_GROWTH_FACTOR;
    }

    new_data = (wchar_t *)cplat_realloc(buf->data, new_cap, sizeof(*new_data));
    if (new_data == NULL)
    {
        return -1;
    }

    buf->data = new_data;
    buf->cap = new_cap;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int wide_buffer_append_char(wide_buffer *buf, const wchar_t ch)
{
    if (wide_buffer_reserve(buf, buf->len + 1U + 1U) != 0)
    {
        return -1;
    }

    buf->data[buf->len] = ch;
    buf->len++;
    buf->data[buf->len] = L'\0';

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int wide_buffer_append_text(wide_buffer *buf, const wchar_t *text)
{
    size_t len;

    len = wcslen(text);
    if (wide_buffer_reserve(buf, buf->len + len + 1) != 0)
    {
        return -1;
    }

    memcpy(buf->data + buf->len, text, (len + 1) * sizeof(*text));
    buf->len += len;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int append_windows_quoted_arg(wide_buffer *buf, const wchar_t *arg)
{
    size_t i;
    int need_quote;

    need_quote = 0;

    /* 空文字列、または空白文字や二重引用符を含む場合は引用符で囲む必要がある。 */
    if (arg[0] == L'\0')
    {
        need_quote = 1;
    }

    i = 0;
    while (arg[i] != L'\0')
    {
        if (arg[i] == L' ' || arg[i] == L'\t' || arg[i] == L'"')
        {
            need_quote = 1;
        }

        i++;
    }

    if (need_quote == 0)
    {
        return wide_buffer_append_text(buf, arg);
    }

    if (wide_buffer_append_char(buf, L'"') != 0)
    {
        return -1;
    }

    /* 連続するバックスラッシュを数え、二重引用符の直前であれば 2 倍にエスケープする。 */
    i = 0;
    while (arg[i] != L'\0')
    {
        size_t slash_count;

        slash_count = 0;

        while (arg[i] == L'\\')
        {
            slash_count++;
            i++;
        }

        if (arg[i] == L'"')
        {
            while (slash_count > 0)
            {
                if (wide_buffer_append_char(buf, L'\\') != 0)
                {
                    return -1;
                }

                slash_count--;
            }

            if (wide_buffer_append_char(buf, L'\\') != 0 || wide_buffer_append_char(buf, L'"') != 0)
            {
                return -1;
            }

            i++;
        }
        else
        {
            while (slash_count > 0)
            {
                if (wide_buffer_append_char(buf, L'\\') != 0)
                {
                    return -1;
                }

                slash_count--;
            }

            if (arg[i] != L'\0')
            {
                if (wide_buffer_append_char(buf, arg[i]) != 0)
                {
                    return -1;
                }

                i++;
            }
        }
    }

    /* 引数末尾のバックスラッシュは、閉じる二重引用符をエスケープしないよう 2 倍にする。 */
    i = wcslen(arg);
    while (i > 0 && arg[i - 1] == L'\\')
    {
        if (wide_buffer_append_char(buf, L'\\') != 0)
        {
            return -1;
        }

        i--;
    }

    return wide_buffer_append_char(buf, L'"');
}

/* Doxygen コメントは、宣言に記載 */

static int build_command_line(wchar_t **command_line_out, char *const *argv)
{
    wide_buffer buf = {0};
    size_t i;

    if (command_line_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *command_line_out = NULL;

    i = 0;
    while (argv[i] != NULL)
    {
        wchar_t *wide_arg;
        int rc;

        rc = cplat_utf8_to_wstr_alloc(&wide_arg, argv[i]);
        if (rc != CPLAT_OK)
        {
            cplat_free(buf.data);
            return rc;
        }

        if (i > 0)
        {
            if (wide_buffer_append_char(&buf, L' ') != 0)
            {
                cplat_free(wide_arg);
                cplat_free(buf.data);
                return CPLAT_ERR_OUT_OF_MEMORY;
            }
        }

        rc = append_windows_quoted_arg(&buf, wide_arg);
        cplat_free(wide_arg);

        if (rc != 0)
        {
            cplat_free(buf.data);
            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        i++;
    }

    *command_line_out = buf.data;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static size_t wide_env_key_len(const wchar_t *entry)
{
    const wchar_t *sep;

    sep = wcschr(entry, L'=');
    if (sep == NULL)
    {
        return 0;
    }

    /* 先頭の '=' はドライブごとのカレント ディレクトリを保持する特殊環境変数のため、キーとして扱わない。 */
    if (sep == entry)
    {
        return 0;
    }

    return (size_t)(sep - entry);
}

/* Doxygen コメントは、宣言に記載 */

static int wide_env_key_matches(const wchar_t *entry, const wchar_t *key, const size_t key_len)
{
    /* Windows の環境変数名は大文字と小文字を区別しない。 */
    if (_wcsnicmp(entry, key, key_len) != 0)
    {
        return 0;
    }

    if (entry[key_len] != L'=')
    {
        return 0;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static void free_wide_env_list(wchar_t **list)
{
    size_t i;

    if (list == NULL)
    {
        return;
    }

    i = 0;
    while (list[i] != NULL)
    {
        cplat_free(list[i]);
        i++;
    }

    cplat_free(list);
}

/* Doxygen コメントは、宣言に記載 */

static wchar_t *wide_string_duplicate(const wchar_t *text)
{
    wchar_t *copy;
    size_t len;

    len = wcslen(text) + 1;
    copy = (wchar_t *)cplat_calloc(len, sizeof(*copy));
    if (copy != NULL)
    {
        memcpy(copy, text, len * sizeof(*copy));
    }

    return copy;
}

/* Doxygen コメントは、宣言に記載 */

static int set_wide_env_entry(wchar_t **list, const size_t capacity, const wchar_t *entry)
{
    size_t key_len;
    size_t i;
    wchar_t *copy;

    key_len = wide_env_key_len(entry);
    if (key_len == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    copy = wide_string_duplicate(entry);
    if (copy == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    i = 0;
    while (list[i] != NULL)
    {
        if (wide_env_key_matches(list[i], entry, key_len) != 0)
        {
            cplat_free(list[i]);
            list[i] = copy;
            return 0;
        }

        i++;
    }

    if (i + 1 >= capacity)
    {
        cplat_free(copy);
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    list[i] = copy;
    list[i + 1] = NULL;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void release_base_environment(LPWCH current, const wchar_t *base_block)
{
    /* 呼び出し側が指定した基になるブロックは、呼び出し側が解放する。 */
    if (base_block == NULL)
    {
        (void)FreeEnvironmentStringsW(
            current); /* 内容を複製した後の解放であり、失敗しても結果が変わらないため、戻り値は破棄する */
    }
}

/* Doxygen コメントは、宣言に記載 */

static int build_environment_block(wchar_t **block_out, const wchar_t *base_block, char *const *overrides)
{
    LPWCH current;
    LPWCH cursor;
    size_t env_count;
    size_t override_count;
    size_t capacity;
    wchar_t **list;
    size_t i;
    size_t block_len;
    wchar_t *block;
    wchar_t *out;
    int rc;

    if (block_out == NULL || (base_block == NULL && overrides == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *block_out = NULL;

    /*
     * 環境ブロックの解放は、内容を使い終えた後か NULL を返す経路で行い、失敗しても返す結果が変わらないため、
     * release_base_environment の FreeEnvironmentStringsW の戻り値は明示的に破棄する。
     */
    current = (LPWCH)base_block;

    if (base_block == NULL)
    {
        current = GetEnvironmentStringsW();
    }

    if (current == NULL)
    {
        return cplat_internal_result_from_windows_error(GetLastError());
    }

    /* 現在の環境変数ブロックからエントリ数を計測する。 */
    env_count = 0;
    cursor = current;
    while (*cursor != L'\0')
    {
        env_count++;
        cursor += wcslen(cursor) + 1;
    }

    /* 上書き指定のエントリ数を計測し、書式を検証する。 */
    override_count = 0;
    while (overrides != NULL && overrides[override_count] != NULL)
    {
        if (strchr(overrides[override_count], '=') == NULL)
        {
            release_base_environment(current, base_block);
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        override_count++;
    }

    capacity = env_count + override_count + 1;
    list = (wchar_t **)cplat_calloc(capacity, sizeof(*list));
    if (list == NULL)
    {
        release_base_environment(current, base_block);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    /* 現在の環境変数エントリを複製して配列へ格納する。 */
    i = 0;
    cursor = current;
    while (*cursor != L'\0')
    {
        list[i] = wide_string_duplicate(cursor);
        if (list[i] == NULL)
        {
            free_wide_env_list(list);
            release_base_environment(current, base_block);
            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        i++;
        cursor += wcslen(cursor) + 1;
    }

    list[i] = NULL;
    release_base_environment(current, base_block);

    /* 上書き指定のエントリを反映する。 */
    i = 0;
    while (overrides != NULL && overrides[i] != NULL)
    {
        wchar_t *wide_entry;

        rc = cplat_utf8_to_wstr_alloc(&wide_entry, overrides[i]);
        if (rc != CPLAT_OK)
        {
            free_wide_env_list(list);
            return rc;
        }

        rc = set_wide_env_entry(list, capacity, wide_entry);
        if (rc != CPLAT_OK)
        {
            cplat_free(wide_entry);
            free_wide_env_list(list);
            return rc;
        }

        cplat_free(wide_entry);
        i++;
    }

    /* 二重 NULL 終端の環境変数ブロックに必要な全体の長さを計算する。 */
    block_len = 1;
    i = 0;
    while (list[i] != NULL)
    {
        block_len += wcslen(list[i]) + 1;
        i++;
    }

    block = (wchar_t *)cplat_calloc(block_len, sizeof(*block));
    if (block == NULL)
    {
        free_wide_env_list(list);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    /* 各環境変数文字列を単一のブロックへ連続して複写する。 */
    out = block;
    i = 0;
    while (list[i] != NULL)
    {
        size_t len;

        len = wcslen(list[i]) + 1;
        memcpy(out, list[i], len * sizeof(*out));
        out += len;
        i++;
    }

    *out = L'\0';
    free_wide_env_list(list);

    *block_out = block;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int build_user_environment_block(const cplat_account_token *token, char *const *overrides, wchar_t **block_out,
                                        cplat_error *detail_out)
{
    LPVOID user_block;
    int ret;

    user_block = NULL;
    if (!CreateEnvironmentBlock(&user_block, token->handle, FALSE))
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    ret = build_environment_block(block_out, (const wchar_t *)user_block, overrides);

    /* 内容を複製した後の解放であり、失敗しても返す結果が変わらないため、戻り値は明示的に破棄する。 */
    (void)DestroyEnvironmentBlock(user_block);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int load_user_profile(const cplat_account_token *token, struct process_user_profile *profile_out,
                             cplat_error *detail_out)
{
    union process_token_user_buffer buffer;
    wchar_t user_name[PROCESS_ACCOUNT_NAME_WCHAR_CAP];
    wchar_t domain_name[PROCESS_ACCOUNT_NAME_WCHAR_CAP];
    DWORD returned_size = 0U;
    DWORD user_name_size = PROCESS_ACCOUNT_NAME_WCHAR_CAP;
    DWORD domain_name_size = PROCESS_ACCOUNT_NAME_WCHAR_CAP;
    DWORD error_code;
    SID_NAME_USE name_use;
    PROFILEINFOW info = {0};
    HANDLE current;
    HANDLE duplicated = NULL;

    profile_out->token = NULL;
    profile_out->profile = NULL;

    if (!GetTokenInformation(token->handle, TokenUser, &buffer, (DWORD)sizeof(buffer), &returned_size))
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    if (!LookupAccountSidW(NULL, buffer.user.User.Sid, user_name, &user_name_size, domain_name, &domain_name_size,
                           &name_use))
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    /*
     * プロファイルの読み込みは、ユーザー名を指定して行う。UI を出さないため PI_NOUI を指定する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-loaduserprofilew
     */
    info.dwSize = (DWORD)sizeof(info);
    info.dwFlags = PI_NOUI;
    info.lpUserName = user_name;

    if (!LoadUserProfileW(token->handle, &info))
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    current = GetCurrentProcess();
    if (!DuplicateHandle(current, token->handle, current, &duplicated, 0, FALSE, DUPLICATE_SAME_ACCESS))
    {
        error_code = GetLastError();

        /* 複製の失敗を返す経路の後始末のため、戻り値は明示的に破棄する。 */
        (void)UnloadUserProfile(token->handle, info.hProfile);
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    profile_out->token = duplicated;
    profile_out->profile = info.hProfile;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unload_user_profile(struct process_user_profile *profile)
{
    if (profile->profile != NULL)
    {
        /* 後始末の関数であり、失敗を伝える先がないため、戻り値は明示的に破棄する。 */
        (void)UnloadUserProfile(profile->token, profile->profile);
        (void)CloseHandle(profile->token);
    }

    profile->token = NULL;
    profile->profile = NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int prepare_launch_environment(const cplat_process_options *options, const cplat_internal_process_launch *launch,
                                      struct process_start_resources *res, struct process_user_profile *profile_out,
                                      cplat_error *detail_out)
{
    int ret;

    if (launch->token != NULL && launch->load_user_environment != 0)
    {
        ret = load_user_profile(launch->token, profile_out, detail_out);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = build_user_environment_block(launch->token, options->env_overrides, &res->environment_block, detail_out);
        if (ret != CPLAT_OK)
        {
            unload_user_profile(profile_out);
        }

        return ret;
    }

    if (options->env_overrides != NULL)
    {
        return build_environment_block(&res->environment_block, NULL, options->env_overrides);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static HANDLE open_windows_null_device(const DWORD access)
{
    SECURITY_ATTRIBUTES attributes;

    /*
     * PROC_THREAD_ATTRIBUTE_HANDLE_LIST に渡すハンドルは継承可能である必要があるため、
     * NUL デバイスも継承可能なハンドルとして開く。継承不可のままだと CreateProcessW が失敗する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute
     */
    attributes.nLength = (DWORD)sizeof(attributes);
    attributes.lpSecurityDescriptor = NULL;
    attributes.bInheritHandle = TRUE;

    return CreateFileU(PLATFORM_NULL_DEVICE_PATH, access, FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}

/* Doxygen コメントは、宣言に記載 */

static int duplicate_inheritable_handle(const HANDLE source, HANDLE *duplicated_out)
{
    HANDLE current;

    current = GetCurrentProcess();

    /* 子プロセスへ継承可能なハンドルとして複製する。 */
    if (!DuplicateHandle(current, source, current, duplicated_out, 0, TRUE, DUPLICATE_SAME_ACCESS))
    {
        return -1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int prepare_stdio_handle(const cplat_process_stdio *spec, const DWORD std_id, const DWORD null_access,
                                HANDLE *prepared_out)
{
    HANDLE source;

    *prepared_out = NULL;

    if (spec->mode == CPLAT_PROCESS_STDIO_INHERIT)
    {
        source = GetStdHandle(std_id);
        if (source == NULL || source == INVALID_HANDLE_VALUE)
        {
            source = open_windows_null_device(null_access);
            if (source == INVALID_HANDLE_VALUE)
            {
                return -1;
            }

            *prepared_out = source;
            return 0;
        }

        return duplicate_inheritable_handle(source, prepared_out);
    }

    if (spec->mode == CPLAT_PROCESS_STDIO_NULL_DEVICE)
    {
        source = open_windows_null_device(null_access);
        if (source == INVALID_HANDLE_VALUE)
        {
            return -1;
        }

        *prepared_out = source;
        return 0;
    }

    if (spec->mode == CPLAT_PROCESS_STDIO_NATIVE_HANDLE)
    {
        source = (HANDLE)spec->native_handle;
        if (source == NULL || source == INVALID_HANDLE_VALUE)
        {
            return -1;
        }

        return duplicate_inheritable_handle(source, prepared_out);
    }

    return -1;
}

/* Doxygen コメントは、宣言に記載 */

static int prepare_working_directory_and_stdio(const cplat_process_options *options, const char *desktop,
                                               struct process_start_resources *res)
{
    int ret;

    if (options->working_directory != NULL)
    {
        ret = cplat_utf8_to_wstr_alloc(&res->working_directory, options->working_directory);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    if (desktop != NULL)
    {
        ret = cplat_utf8_to_wstr_alloc(&res->desktop, desktop);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    if (prepare_stdio_handle(&options->stdin_spec, STD_INPUT_HANDLE, GENERIC_READ,
                             &res->stdio_handles[PROCESS_STDIO_INDEX_STDIN]) != 0 ||
        prepare_stdio_handle(&options->stdout_spec, STD_OUTPUT_HANDLE, GENERIC_WRITE,
                             &res->stdio_handles[PROCESS_STDIO_INDEX_STDOUT]) != 0 ||
        prepare_stdio_handle(&options->stderr_spec, STD_ERROR_HANDLE, GENERIC_WRITE,
                             &res->stdio_handles[PROCESS_STDIO_INDEX_STDERR]) != 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void close_stdio_handles(HANDLE handles[PROCESS_STDIO_COUNT])
{
    size_t i;

    i = 0;
    while (i < PROCESS_STDIO_COUNT)
    {
        if (handles[i] != NULL && handles[i] != INVALID_HANDLE_VALUE)
        {
            (void)CloseHandle(handles[i]); /* 後始末の関数であり、失敗を伝える先がないため、戻り値は明示的に破棄する */
        }

        i++;
    }
}

/* Doxygen コメントは、宣言に記載 */

static void release_process_start_resources(struct process_start_resources *res)
{
    if (res->attribute_list_initialized)
    {
        DeleteProcThreadAttributeList(res->attribute_list);
    }

    cplat_free(res->attribute_list);
    close_stdio_handles(res->stdio_handles);
    cplat_free(res->desktop);
    cplat_free(res->working_directory);
    cplat_free(res->environment_block);
    cplat_free(res->command_line);
}

/* Doxygen コメントは、宣言に記載 */

static int start_windows_process(const cplat_process_options *options, const cplat_internal_process_launch *launch,
                                 cplat_process **process_out, cplat_error *detail_out)
{
    STARTUPINFOEXW startup = {0};
    PROCESS_INFORMATION process_info = {0};
    SIZE_T attr_size;
    HANDLE inherit_handles[PROCESS_STDIO_COUNT] = {0};
    struct process_start_resources res = {0};
    struct process_user_profile profile = {0};
    cplat_process *new_process;
    int ret;

    ret = build_command_line(&res.command_line, options->argv);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = prepare_launch_environment(options, launch, &res, &profile, detail_out);
    if (ret != CPLAT_OK)
    {
        release_process_start_resources(&res);
        return ret;
    }

    ret = prepare_working_directory_and_stdio(options, launch->desktop, &res);
    if (ret != CPLAT_OK)
    {
        goto out_release_resources;
    }

    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.lpDesktop = res.desktop;
    startup.StartupInfo.hStdInput = res.stdio_handles[PROCESS_STDIO_INDEX_STDIN];
    startup.StartupInfo.hStdOutput = res.stdio_handles[PROCESS_STDIO_INDEX_STDOUT];
    startup.StartupInfo.hStdError = res.stdio_handles[PROCESS_STDIO_INDEX_STDERR];

    attr_size = 0;

    /*
     * 必要サイズの取得のための呼び出しであり、仕様上 FALSE を返し、成否は後続の確保と初期化で検査するため、
     * 戻り値は明示的に破棄する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-initializeprocthreadattributelist
     */
    (void)InitializeProcThreadAttributeList(NULL, 1, 0, &attr_size);
    res.attribute_list = (LPPROC_THREAD_ATTRIBUTE_LIST)cplat_calloc(1, attr_size);
    if (res.attribute_list == NULL)
    {
        ret = CPLAT_ERR_UNKNOWN;
        goto out_release_resources;
    }

    if (!InitializeProcThreadAttributeList(res.attribute_list, 1, 0, &attr_size))
    {
        ret = CPLAT_ERR_UNKNOWN;
        goto out_release_resources;
    }

    res.attribute_list_initialized = 1;
    startup.lpAttributeList = res.attribute_list;

    inherit_handles[PROCESS_STDIO_INDEX_STDIN] = res.stdio_handles[PROCESS_STDIO_INDEX_STDIN];
    inherit_handles[PROCESS_STDIO_INDEX_STDOUT] = res.stdio_handles[PROCESS_STDIO_INDEX_STDOUT];
    inherit_handles[PROCESS_STDIO_INDEX_STDERR] = res.stdio_handles[PROCESS_STDIO_INDEX_STDERR];

    /*
     * 指定した標準入出力ハンドルだけを子プロセスへ明示的に継承させるため、
     * PROC_THREAD_ATTRIBUTE_HANDLE_LIST を設定する。
     */
    if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit_handles,
                                   sizeof(inherit_handles), NULL, NULL))
    {
        ret = CPLAT_ERR_UNKNOWN;
        goto out_release_resources;
    }

    ret = create_launch_process(launch, &res, &startup, &profile, &process_info, detail_out);
    if (ret != CPLAT_OK)
    {
        goto out_release_resources;
    }

    release_process_start_resources(&res);

    /* スレッド ハンドルは使わず、閉じられなくても起動は成立しているため、戻り値は明示的に破棄する。 */
    (void)CloseHandle(process_info.hThread);
    new_process = (cplat_process *)cplat_calloc(1, sizeof(*new_process));
    if (new_process == NULL)
    {
        (void)CloseHandle(process_info.hProcess); /* 確保の失敗を返す後始末のため、戻り値は明示的に破棄する */
        unload_user_profile(&profile);
        return CPLAT_ERR_UNKNOWN;
    }

    new_process->process = process_info.hProcess;
    new_process->process_id = process_info.dwProcessId;
    new_process->profile_token = profile.token;
    new_process->profile = profile.profile;
    *process_out = new_process;

    return CPLAT_OK;

out_release_resources:
    release_process_start_resources(&res);
    unload_user_profile(&profile);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int create_launch_process(const cplat_internal_process_launch *launch, struct process_start_resources *res,
                                 STARTUPINFOEXW *startup, struct process_user_profile *profile,
                                 PROCESS_INFORMATION *info_out, cplat_error *detail_out)
{
    const DWORD create_flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT;
    DWORD error_code;

    /*
     * res->command_line と res->environment_block は組み立て済みのワイド文字列であり、
     * CreateProcessU を経由すると UTF-8 への往復変換が増えるだけになる。
     */
    if (launch->token == NULL)
    {
        if (CreateProcessW(NULL, res->command_line, NULL, NULL, TRUE, create_flags, res->environment_block,
                           res->working_directory, &startup->StartupInfo, info_out))
        {
            return CPLAT_OK;
        }

        return cplat_internal_error_report_windows_error_as(detail_out, GetLastError(), CPLAT_ERR_UNKNOWN);
    }

    if (CreateProcessAsUserW(launch->token->handle, NULL, res->command_line, NULL, NULL, TRUE, create_flags,
                             res->environment_block, res->working_directory, &startup->StartupInfo, info_out))
    {
        return CPLAT_OK;
    }

    error_code = GetLastError();

    /* 特権が足りない場合だけ、CreateProcessWithTokenW へ切り替える。 */
    if (error_code != ERROR_PRIVILEGE_NOT_HELD || launch->allow_token_fallback == 0)
    {
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    return create_process_with_token(launch, res, profile, info_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int create_process_with_token(const cplat_internal_process_launch *launch, struct process_start_resources *res,
                                     struct process_user_profile *profile, PROCESS_INFORMATION *info_out,
                                     cplat_error *detail_out)
{
    STARTUPINFOW startup = {0};
    DWORD logon_flags = 0U;

    if (wcslen(res->command_line) > PROCESS_LOGON_COMMAND_LINE_MAX)
    {
        cplat_internal_error_record_success(detail_out);
        return CPLAT_ERR_LIMIT_EXCEEDED;
    }

    /* プロファイルは LOGON_WITH_PROFILE に任せるため、読み込み済みの場合は先に解放する。 */
    unload_user_profile(profile);

    if (launch->load_user_environment != 0)
    {
        logon_flags = LOGON_WITH_PROFILE;
    }

    startup.cb = (DWORD)sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.lpDesktop = res->desktop;
    startup.hStdInput = res->stdio_handles[PROCESS_STDIO_INDEX_STDIN];
    startup.hStdOutput = res->stdio_handles[PROCESS_STDIO_INDEX_STDOUT];
    startup.hStdError = res->stdio_handles[PROCESS_STDIO_INDEX_STDERR];

    if (!CreateProcessWithTokenW(launch->token->handle, logon_flags, NULL, res->command_line,
                                 CREATE_UNICODE_ENVIRONMENT, res->environment_block, res->working_directory, &startup,
                                 info_out))
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int split_credential_name(const char *name, struct process_credential_name *parts_out)
{
    const char *backslash = strchr(name, '\\');
    int ret;

    parts_out->user = NULL;
    parts_out->domain = NULL;

    if (backslash != NULL)
    {
        const char *user_start = backslash + 1;
        const size_t domain_length = (size_t)(backslash - name);

        if (domain_length == 0U || user_start[0] == '\0')
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        ret = convert_credential_part(name, domain_length, &parts_out->domain);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = convert_credential_part(user_start, strlen(user_start), &parts_out->user);
        if (ret != CPLAT_OK)
        {
            free_credential_name(parts_out);
        }

        return ret;
    }

    ret = convert_credential_part(name, strlen(name), &parts_out->user);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (strchr(name, '@') == NULL)
    {
        /* ドメイン名の `.` は、ローカルのアカウント データベースを表す。 */
        ret = convert_credential_part(".", 1U, &parts_out->domain);
        if (ret != CPLAT_OK)
        {
            free_credential_name(parts_out);
        }
    }

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int convert_credential_part(const char *text, const size_t length, wchar_t **wide_out)
{
    char *copy;
    int ret;

    copy = (char *)cplat_calloc(length + 1U, sizeof(*copy));
    if (copy == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    memcpy(copy, text, length);
    ret = cplat_utf8_to_wstr_alloc(wide_out, copy);
    cplat_free(copy);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static void free_credential_name(struct process_credential_name *parts)
{
    cplat_free(parts->user);
    cplat_free(parts->domain);
    parts->user = NULL;
    parts->domain = NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int start_with_credential(const cplat_process_options *options, cplat_process **process_out)
{
    struct process_credential_name name_parts = {NULL, NULL};
    struct process_start_resources res = {0};
    wchar_t *password = NULL;
    STARTUPINFOW startup = {0};
    PROCESS_INFORMATION process_info = {0};
    cplat_process *new_process;
    DWORD logon_flags = 0U;
    DWORD error_code;
    int ret;

    ret = split_credential_name(options->identity.name, &name_parts);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = cplat_utf8_to_wstr_alloc(&password, options->identity.password);
    if (ret != CPLAT_OK)
    {
        free_credential_name(&name_parts);
        return ret;
    }

    ret = build_command_line(&res.command_line, options->argv);
    if (ret != CPLAT_OK)
    {
        goto out_release_resources;
    }

    if (wcslen(res.command_line) > PROCESS_LOGON_COMMAND_LINE_MAX)
    {
        ret = CPLAT_ERR_LIMIT_EXCEEDED;
        goto out_release_resources;
    }

    /* 環境変数の上書きがない場合は、環境に NULL を渡して親の環境を継承する。 */
    if (options->env_overrides != NULL)
    {
        ret = build_environment_block(&res.environment_block, NULL, options->env_overrides);
        if (ret != CPLAT_OK)
        {
            goto out_release_resources;
        }
    }

    ret = prepare_working_directory_and_stdio(options, NULL, &res);
    if (ret != CPLAT_OK)
    {
        goto out_release_resources;
    }

    if ((options->identity.flags & CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT) != 0U)
    {
        logon_flags = LOGON_WITH_PROFILE;
    }

    startup.cb = (DWORD)sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = res.stdio_handles[PROCESS_STDIO_INDEX_STDIN];
    startup.hStdOutput = res.stdio_handles[PROCESS_STDIO_INDEX_STDOUT];
    startup.hStdError = res.stdio_handles[PROCESS_STDIO_INDEX_STDERR];

    if (!CreateProcessWithLogonW(name_parts.user, name_parts.domain, password, logon_flags, NULL, res.command_line,
                                 CREATE_UNICODE_ENVIRONMENT, res.environment_block, res.working_directory, &startup,
                                 &process_info))
    {
        error_code = GetLastError();

        /* 資格情報の誤りは ERROR_LOGON_FAILURE で返る。cplat では PERMISSION_DENIED として扱う。 */
        if (error_code == ERROR_LOGON_FAILURE)
        {
            ret = cplat_internal_error_report_windows_error_as(NULL, error_code, CPLAT_ERR_PERMISSION_DENIED);
        }
        else
        {
            ret = cplat_internal_error_report_windows_error(NULL, error_code);
        }

        goto out_release_resources;
    }

    /* スレッド ハンドルは使わず、閉じられなくても起動は成立しているため、戻り値は明示的に破棄する。 */
    (void)CloseHandle(process_info.hThread);
    new_process = (cplat_process *)cplat_calloc(1, sizeof(*new_process));
    if (new_process == NULL)
    {
        (void)CloseHandle(process_info.hProcess); /* 確保の失敗を返す後始末のため、戻り値は明示的に破棄する */
        ret = CPLAT_ERR_UNKNOWN;
        goto out_release_resources;
    }

    new_process->process = process_info.hProcess;
    new_process->process_id = process_info.dwProcessId;
    *process_out = new_process;
    ret = CPLAT_OK;

out_release_resources:
    /* パスワードを含む領域は、解放の前に消去する。 */
    cplat_secure_zero(password, (wcslen(password) + 1U) * sizeof(wchar_t));
    cplat_free(password);
    free_credential_name(&name_parts);
    release_process_start_resources(&res);

    return ret;
}
#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

#if defined(PLATFORM_LINUX)
/* Doxygen コメントは、宣言に記載 */

static int reap_child_nowait(cplat_process *process)
{
    int status;
    pid_t rc;

    do
    {
        rc = waitpid(process->pid, &status, WNOHANG);
    } while (rc < 0 && errno == EINTR);

    if (rc == process->pid)
    {
        if (WIFEXITED(status))
        {
            process_set_exit_code(process, WEXITSTATUS(status));
        }
        else
        {
            process_set_exit_code(process, -1);
        }

        return CPLAT_OK;
    }

    if (rc < 0)
    {
        if (errno == ECHILD)
        {
            process_set_exited_without_code(process);
            return CPLAT_OK;
        }

        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_ERR_BUSY;
}

/* Doxygen コメントは、宣言に記載 */

static int process_wait_with_pidfd(cplat_process *process, const int pidfd,
                                   const cplat_internal_wait_deadline *deadline)
{
    /* pidfd は待機結果の確定後に閉じます。close の失敗で返す結果は変わらないため、戻り値を破棄します。 */
    while (1)
    {
        struct pollfd pfd;
        int poll_timeout;
        int poll_rc;

        pfd.fd = pidfd;
        pfd.events = POLLIN;
        pfd.revents = 0;

        if (deadline->infinite != 0)
        {
            poll_timeout = -1;
        }
        else
        {
            uint32_t remaining_ms;
            int expired;
            const int result =
                cplat_internal_wait_deadline_remaining_ms(deadline, (uint32_t)INT_MAX, &remaining_ms, &expired);
            if (result != CPLAT_OK)
            {
                (void)close(pidfd);
                return result;
            }

            poll_timeout = (int)remaining_ms;
        }

        poll_rc = poll(&pfd, 1, poll_timeout);
        if (poll_rc > 0)
        {
            const int reap_rc = reap_child_nowait(process);
            (void)close(pidfd);
            return (reap_rc == CPLAT_ERR_BUSY) ? CPLAT_ERR_UNKNOWN : reap_rc;
        }

        if (poll_rc == 0)
        {
            uint32_t remaining_ms;
            int expired;
            const int result =
                cplat_internal_wait_deadline_remaining_ms(deadline, (uint32_t)INT_MAX, &remaining_ms, &expired);
            if (result != CPLAT_OK)
            {
                (void)close(pidfd);
                return result;
            }

            if (expired != 0)
            {
                (void)close(pidfd);
                return CPLAT_ERR_TIMEOUT;
            }

            continue;
        }

        if (errno == EINTR)
        {
            continue;
        }

        (void)close(pidfd);
        return CPLAT_ERR_UNKNOWN;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int process_wait_polling(cplat_process *process, const cplat_internal_wait_deadline *deadline)
{
    while (1)
    {
        const int reap_rc = reap_child_nowait(process);
        if (reap_rc != CPLAT_ERR_BUSY)
        {
            return reap_rc;
        }

        if (deadline->infinite == 0)
        {
            uint32_t remaining_ms;
            int expired;
            const int result = cplat_internal_wait_deadline_remaining_ms(deadline, 1U, &remaining_ms, &expired);
            if (result != CPLAT_OK)
            {
                return result;
            }

            if (expired != 0)
            {
                return CPLAT_ERR_TIMEOUT;
            }
        }

        /* 1 [ms] 待ち、中断された場合は回収と同じ期限の確認をやり直します。 */
        (void)usleep(PROCESS_WAIT_POLL_INTERVAL_US);
    }
}
#elif defined(PLATFORM_WINDOWS)
/* Doxygen コメントは、宣言に記載 */

static int wait_and_read_windows_exit_code(cplat_process *process, const DWORD wait_ms)
{
    DWORD wait_result;
    DWORD child_exit_code;

    wait_result = WaitForSingleObject(process->process, wait_ms);
    if (wait_result == WAIT_TIMEOUT)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    if (wait_result != WAIT_OBJECT_0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    child_exit_code = EXIT_FAILURE;
    if (!GetExitCodeProcess(process->process, &child_exit_code))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    /* GetExitCodeProcess() の終了コードが INT_MAX を超える場合は EXIT_FAILURE へ丸める。 */
    if (child_exit_code > INT_MAX)
    {
        process_set_exit_code(process, EXIT_FAILURE);
    }
    else
    {
        process_set_exit_code(process, (int)child_exit_code);
    }

    return CPLAT_OK;
}
#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

static int process_wait_internal(cplat_process *process, const cplat_timespan timeout)
{
    cplat_internal_wait_deadline deadline;
    int result;

    if (process == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_internal_wait_deadline_initialize(timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    if (process->exited != 0)
    {
        return CPLAT_OK;
    }

#if defined(PLATFORM_LINUX)
    if (deadline.no_wait != 0)
    {
        const int reap_rc = reap_child_nowait(process);
        return (reap_rc == CPLAT_ERR_BUSY) ? CPLAT_ERR_TIMEOUT : reap_rc;
    }

    /*
     * glibc 2.28 には pidfd_open() ラッパーがないため syscall() で呼び出し、
     * 取得した fd を poll() で待機する。ENOSYS や EMFILE などで失敗した場合は
     * WNOHANG の waitpid() ポーリングへ切り替えて待機を継続する。
     * see: https://man7.org/linux/man-pages/man2/pidfd_open.2.html
     */
    {
        const int pidfd = (int)syscall(SYS_pidfd_open, process->pid, 0);
        if (pidfd >= 0)
        {
            return process_wait_with_pidfd(process, pidfd, &deadline);
        }

        return process_wait_polling(process, &deadline);
    }
#elif defined(PLATFORM_WINDOWS)
    while (1)
    {
        DWORD wait_ms;
        int wait_result;

        if (deadline.infinite != 0)
        {
            wait_ms = INFINITE;
        }
        else
        {
            uint32_t remaining_ms;
            int expired;
            result = cplat_internal_wait_deadline_remaining_ms(&deadline, (uint32_t)(INFINITE - 1U), &remaining_ms,
                                                               &expired);
            if (result != CPLAT_OK)
            {
                return result;
            }

            wait_ms = (DWORD)remaining_ms;
        }

        wait_result = wait_and_read_windows_exit_code(process, wait_ms);
        if (wait_result != CPLAT_ERR_TIMEOUT || deadline.infinite != 0)
        {
            return wait_result;
        }

        {
            uint32_t remaining_ms;
            int expired;
            result = cplat_internal_wait_deadline_remaining_ms(&deadline, (uint32_t)(INFINITE - 1U), &remaining_ms,
                                                               &expired);
            if (result != CPLAT_OK)
            {
                return result;
            }

            if (expired != 0)
            {
                return CPLAT_ERR_TIMEOUT;
            }
        }
    }
#else
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}
