/**
 *  @file           prompt.c
 *  @brief          プロンプト ヘルパーの共通処理を実装します。
 */

#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include "prompt_state.h"

#include <cplat/base/char_code.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/string.h>
#include <cplat/crt/unistd.h>
#include <cplat/prompt/prompt_edit.h>

#include <assert.h>
#include <stdarg.h>

/*
 * 履歴コンテキスト配列の初期容量 [個]。
 * 制約: 1 以上とすること。変更時は初回確保量と再確保の回数だけが変わる。
 */
#define PROMPT_HISTORY_CTX_INITIAL_CAPACITY 4U

/*
 * 履歴コンテキスト配列の拡張倍率。不足時は現在の容量にこの倍率を掛けて拡張する。
 * 制約: 2 以上とすること。変更時は拡張時の容量増加率と再確保回数だけが変わる。
 */
#define PROMPT_HISTORY_CTX_GROWTH_FACTOR 2U

/*
 * プロンプトの書式化バッファーの初期容量 [byte]。書式化後が (PROMPT_FMT_INITIAL_CAPACITY - 1) [byte] 以下なら再確保しない。
 * 制約: 1 以上とすること。変更時は初回の確保量と再確保のしきい値だけが変わる。
 */
#define PROMPT_FMT_INITIAL_CAPACITY 256U

static_assert(PROMPT_HISTORY_CTX_INITIAL_CAPACITY >= 1U, "initial context capacity must be at least 1");
static_assert(PROMPT_HISTORY_CTX_GROWTH_FACTOR >= 2U, "growth factor must be at least 2");
static_assert(PROMPT_FMT_INITIAL_CAPACITY >= 1U, "initial format buffer capacity must be at least 1");

/*
 * ================================================================
 * 内部キーコード列挙
 * ================================================================
 */

typedef enum prompt_key
{
    KEY_CHAR = 0,
    KEY_TAB,
    KEY_ENTER,
    KEY_BACKSPACE,
    KEY_DELETE,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_UP,
    KEY_DOWN,
    KEY_HOME,
    KEY_END,
    KEY_CTRL_C,
    KEY_CLEAR,
    KEY_RESIZE,
    KEY_UNKNOWN,
    KEY_EOF,
    KEY_ERROR,
} prompt_key;

/*
 * ================================================================
 * 履歴ヘルパー
 * ================================================================
 */

/* リング バッファーの論理インデックス (最古 = 0、最新 = count - 1) を実インデックスへ変換する。 */
#define HIST_IDX(p, ctx, i) (((ctx)->head + (i)) % (p)->history_max)

static void history_add(cplat_prompt *p, prompt_history_context *ctx, const char *line);
static void redisplay(cplat_prompt *p, const char *prompt_str, const char *buf, size_t len, size_t cursor);
static void prompt_complete(cplat_prompt *p);
static prompt_key read_key(cplat_prompt *p, int *ch_out);
static void history_browse_prev(cplat_prompt *p, prompt_history_context *ctx, const char *prompt_str);
static void history_browse_next(cplat_prompt *p, prompt_history_context *ctx, const char *prompt_str);
static prompt_history_context *find_or_create_ctx(cplat_prompt *p, const char *file, int line);

/**
 *  @brief          非 TTY または初期化失敗時に 1 行を読み取ります。
 *  @param[in,out]  p           プロンプト操作の状態です。
 *  @param[out]     buf         入力の格納先です。
 *  @param[in]      buf_size    @p buf のサイズです。
 *  @param[in]      prompt_str  表示するプロンプトです。NULL のときは表示しません。
 *  @return         共通の行入力の結果コードです。
 */
static int prompt_readline_fallback(cplat_prompt *p, char *buf, const size_t buf_size, const char *prompt_str);

/**
 *  @brief          入力欄の初期値を指定して 1 行を読み取ります。
 *  @param[in,out]  p               プロンプト操作の状態。
 *  @param[out]     buf             入力結果の格納先。
 *  @param[in]      buf_size        @p buf のバイト数。
 *  @param[in]      prompt_str      プロンプト。NULL の場合は表示しません。
 *  @param[in]      initial_text    入力欄の初期値。検証済みであること。NULL は空文字列として扱います。
 *  @param[in]      initial_length  @p initial_text のバイト数 (NUL を除く) です。
 *  @param[in]      file            呼び出し元のファイル名。
 *  @param[in]      line            呼び出し元の行番号。
 *  @return         共通結果コードを返します。
 *
 *  cplat_prompt_readline_at() と cplat_prompt_readline_with_initial_at() が共有する本体です。\n
 *  TTY でない場合は初期値を使用しません。入力側が行全体を与えるためです。
 */
static int prompt_readline_core(cplat_prompt *p, char *buf, const size_t buf_size, const char *prompt_str,
                                const char *initial_text, const size_t initial_length, const char *file, int line);

/*
 * ================================================================
 * 公開 API
 * ================================================================
 */

/* Doxygen コメントは、宣言に記載 */

cplat_prompt *cplat_prompt_create(const cplat_prompt_options *options)
{
    cplat_prompt *p = (cplat_prompt *)cplat_calloc(1, sizeof(*p));
    size_t history_max;
    size_t input_initial_capacity;
    size_t input_max_bytes;
    size_t opt_history_max;
    size_t opt_input_initial_capacity;
    size_t opt_input_max_bytes;

    if (p == NULL)
    {
        return NULL;
    }

    if (options != NULL)
    {
        opt_history_max = options->history_max;
        opt_input_initial_capacity = options->input_initial_capacity;
        opt_input_max_bytes = options->input_max_bytes;
    }
    else
    {
        opt_history_max = 0U;
        opt_input_initial_capacity = 0U;
        opt_input_max_bytes = 0U;
    }

    cplat_internal_prompt_edit_resolve_options(opt_history_max, opt_input_initial_capacity, opt_input_max_bytes,
                                               CPLAT_INTERNAL_PROMPT_INPUT_INITIAL_DEFAULT, &history_max,
                                               &input_initial_capacity, &input_max_bytes);

    p->history_max = history_max;
    p->input_max_bytes = input_max_bytes;
    p->edit_cap = input_initial_capacity;
    p->edit_buf = (char *)cplat_malloc(p->edit_cap);
    if (p->edit_buf == NULL)
    {
        cplat_free(p);
        return NULL;
    }

    p->edit_buf[0] = '\0';
    p->is_tty = prompt_platform_is_tty();

    return p;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_prompt_dispose(cplat_prompt *prompt)
{
    size_t i;

    if (prompt == NULL)
    {
        return;
    }

    /*
     * raw モード中であれば端末設定を復元する。
     * 後処理時の復元は最善努力で行い、成否を通知する手段がないため、戻り値は明示的に破棄する。
     */
    (void)prompt_platform_leave_raw(&prompt->platform);

    /* 全コンテキストのリソースを解放する。 */
    for (i = 0; i < prompt->ctx_count; i++)
    {
        size_t j;
        prompt_history_context *ctx = &prompt->contexts[i];

        for (j = 0; j < prompt->history_max; j++)
        {
            cplat_free(ctx->entries[j]);
        }

        cplat_free(ctx->entries);
        cplat_free(ctx->saved_line);
    }

    cplat_internal_prompt_edit_completions_dispose(&prompt->completions);
    cplat_free(prompt->contexts);
    cplat_free(prompt->edit_buf);
    cplat_free(prompt->prompt_fmt_buf);
    cplat_free(prompt);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_prompt_readline_at(cplat_prompt *p, char *buf, const size_t buf_size, const char *prompt_str,
                             const char *file, int line)
{
    if (p == NULL || buf == NULL || buf_size == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return prompt_readline_core(p, buf, buf_size, prompt_str, NULL, 0U, file, line);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_prompt_readline_with_initial_at(cplat_prompt *p, char *buf, const size_t buf_size, const char *prompt_str,
                                          const char *initial_text, const char *file, int line)
{
    size_t initial_length;
    int ret;

    if (p == NULL || buf == NULL || buf_size == 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    buf[0] = '\0';

    /* TTY かどうかによらず同じ規則で検証し、契約を経路に依存させない。 */
    ret = cplat_internal_prompt_edit_validate_initial_text(initial_text, p->input_max_bytes, &initial_length);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return prompt_readline_core(p, buf, buf_size, prompt_str, initial_text, initial_length, file, line);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_prompt_readline_fmt_at(cplat_prompt *p, char *buf, size_t buf_size, const char *file, int line,
                                 const char *fmt, ...)
{
    va_list ap;
    int needed;
    const char *fmt_str;

    if (p == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 初回呼び出し時に書式付きプロンプト用のバッファーを確保する。 */
    if (p->prompt_fmt_buf == NULL)
    {
        p->prompt_fmt_cap = PROMPT_FMT_INITIAL_CAPACITY;
        p->prompt_fmt_buf = (char *)cplat_malloc(p->prompt_fmt_cap);
        if (p->prompt_fmt_buf == NULL)
        {
            return cplat_prompt_readline_at(p, buf, buf_size, "", file, line);
        }
    }

    if (fmt != NULL)
    {
        fmt_str = fmt;
    }
    else
    {
        fmt_str = "";
    }

    for (;;)
    {
        va_start(ap, fmt);
        needed = vsnprintf(p->prompt_fmt_buf, p->prompt_fmt_cap, fmt_str, ap); /* 置換対象外: 必要長の照会 */
        va_end(ap);

        if (needed < 0)
        {
            p->prompt_fmt_buf[0] = '\0'; /* 書式化の失敗: 空のプロンプトで続行 */
            break;
        }

        if ((size_t)needed < p->prompt_fmt_cap)
        {
            break; /* 成功 */
        }

        /* バッファー不足時は必要サイズへ拡張して再試行する。 */
        {
            size_t new_cap = (size_t)needed + 1U;
            char *new_buf = (char *)cplat_realloc(p->prompt_fmt_buf, new_cap, 1U);
            if (new_buf == NULL)
            {
                /* 書式化後の全体を保持できない。切り詰めた文字列は UTF-8 の文字の途中で切れ得るため、空にして続行する。 */
                p->prompt_fmt_buf[0] = '\0';
                break;
            }

            p->prompt_fmt_buf = new_buf;
            p->prompt_fmt_cap = new_cap;
        }
    }

    return cplat_prompt_readline_at(p, buf, buf_size, p->prompt_fmt_buf, file, line);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_prompt_completion_set(cplat_prompt *prompt, cplat_prompt_completion_fn fn, void *user_data)
{
    if (prompt == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    prompt->completion_fn = fn;
    prompt->completion_user_data = user_data;
    prompt->completions.count = 0U;

    return CPLAT_OK;
}

/*
 * 確定した入力行を履歴コンテキストへ追加する。
 * 空行または直前の履歴と同一内容の場合は追加しない。
 */
static void history_add(cplat_prompt *p, prompt_history_context *ctx, const char *line)
{
    size_t line_size;
    size_t slot;

    if (p->history_max == 0U || line[0] == '\0')
    {
        return;
    }

    /* 直前と同じ行は追加しない。 */
    if (ctx->count > 0)
    {
        size_t newest_idx = HIST_IDX(p, ctx, ctx->count - 1);
        if (ctx->entries[newest_idx] != NULL && strcmp(ctx->entries[newest_idx], line) == 0)
        {
            return;
        }
    }

    /* 上限に達している場合は最古エントリを破棄して上書きする。 */
    if (ctx->count == p->history_max)
    {
        cplat_free(ctx->entries[ctx->head]);
        ctx->entries[ctx->head] = NULL;
        ctx->head = (ctx->head + 1) % p->history_max;
    }
    else
    {
        ctx->count++;
    }

    slot = HIST_IDX(p, ctx, ctx->count - 1);
    line_size = strlen(line) + 1;
    ctx->entries[slot] = (char *)cplat_malloc(line_size);
    if (ctx->entries[slot] != NULL)
    {
        /* 直前に strlen(line) + 1 の大きさで確保しており、切り詰めと失敗は起きないため、戻り値は明示的に破棄する。 */
        (void)cplat_strcpy(ctx->entries[slot], line_size, line);
    }
}

/*
 * ================================================================
 * 画面再描画
 * ================================================================
 */

/*
 * プロンプト、入力中のテキスト、補完候補の続きを端末上に再描画する。
 * 描画は利用者が画面で確認する端末の表示であり、入力文字列は別の経路で返すため、
 * この関数の putchar、fputs、fwrite、printf、fflush の戻り値は明示的に破棄する。
 */
static void redisplay(cplat_prompt *p, const char *prompt_str, const char *buf, size_t len, size_t cursor)
{
    size_t prompt_cols = cplat_internal_prompt_edit_display_width(prompt_str);
    size_t input_cols;
    size_t visible;
    size_t cursor_cols;
    const char *suffix = cplat_internal_prompt_edit_completion_suffix(&p->completions);

    /* UTF-8 の文字が完成するまで、途中のバイト列を端末へ出力しない。 */
    if (!cplat_internal_prompt_edit_utf8_complete(buf, cursor))
    {
        return;
    }

    int cols;
    int rows;
    prompt_platform_get_size(&cols, &rows);
    p->cols = (size_t)cols;
    input_cols = 1U;

    if (p->cols > prompt_cols + 1U)
    {
        input_cols = p->cols - prompt_cols - 1U;
    }

    p->view_start = cplat_internal_prompt_edit_adjust_view_start(buf, len, cursor, p->view_start, input_cols);
    visible = cplat_internal_prompt_edit_visible_bytes_from(buf, len, p->view_start, input_cols);
    cursor_cols = cplat_internal_prompt_edit_display_width_between(buf, len, p->view_start, cursor);
    (void)putchar('\r');

    if (prompt_str != NULL)
    {
        (void)fputs(prompt_str, stdout);
    }

    (void)fwrite(buf + p->view_start, 1U, visible, stdout);

    /* 補完候補の続きが存在し、入力欄に表示余白がある場合は灰色で表示する。 */
    if (suffix != NULL && cursor_cols < input_cols)
    {
        size_t bytes =
            cplat_internal_prompt_edit_visible_bytes_from(suffix, strlen(suffix), 0U, input_cols - cursor_cols);
        (void)fputs("\033[90m", stdout);
        (void)fwrite(suffix, 1U, bytes, stdout);
        (void)fputs("\033[0m", stdout);
    }

    (void)fputs("\033[0K\r", stdout);

    if (prompt_cols + cursor_cols > 0U)
    {
        (void)printf("\033[%zuC", prompt_cols + cursor_cols);
    }

    (void)fflush(stdout);
}

/*
 * 現在の入力内容とカーソル位置に基づいて補完候補を更新する。
 */
static void prompt_complete(cplat_prompt *p)
{
    cplat_internal_prompt_edit_complete(&p->completions, p->completion_fn, p->completion_user_data, p->edit_buf,
                                        p->edit_len, p->cursor, p->input_max_bytes);
}

/*
 * ================================================================
 * エスケープ シーケンス解析
 * ================================================================
 */

/*
 * 端末から入力を読み取り、対応する内部キーコードを返す。
 * 通常文字の場合は ch_out に文字コードを格納する。
 */
static prompt_key read_key(cplat_prompt *p, int *ch_out)
{
    int c = prompt_platform_read_char(&p->platform);
    if (c == PROMPT_PLATFORM_CANCELED)
    {
        return KEY_CTRL_C;
    }

    if (c == PROMPT_PLATFORM_ERROR)
    {
        return KEY_ERROR;
    }

    if (c == PROMPT_PLATFORM_EOF)
    {
        return KEY_EOF;
    }

    if (c == PROMPT_PLATFORM_RESIZE)
    {
        return KEY_RESIZE;
    }

    if (c == '\r' || c == '\n')
    {
        return KEY_ENTER;
    }

    if (c == '\t')
    {
        return KEY_TAB;
    }

    if (c == (int)CPLAT_ASCII_ETX)
    {
        return KEY_CTRL_C;
    }

    if (c == (int)CPLAT_ASCII_DEL || c == (int)CPLAT_ASCII_BS)
    {
        return KEY_BACKSPACE;
    }

    if (c == (int)CPLAT_ASCII_ESC)
    {
        /* ESC シーケンスを解析する。 */
        int c2 = prompt_platform_read_char_nb(&p->platform);
        if (c2 == PROMPT_PLATFORM_ERROR)
        {
            return KEY_ERROR;
        }

        /* 単独の ESC (後続入力がタイムアウトまたは EOF) は行消去キーとする。 */
        if (c2 == PROMPT_PLATFORM_TIMEOUT || c2 == PROMPT_PLATFORM_EOF)
        {
            return KEY_CLEAR;
        }

        if (c2 == '[')
        {
            int c3 = prompt_platform_read_char_nb(&p->platform);
            if (c3 == PROMPT_PLATFORM_ERROR)
            {
                return KEY_ERROR;
            }

            switch (c3)
            {
            case 'A':
                return KEY_UP;
            case 'B':
                return KEY_DOWN;
            case 'C':
                return KEY_RIGHT;
            case 'D':
                return KEY_LEFT;
            case 'H':
                return KEY_HOME;
            case 'F':
                return KEY_END;

            case '1':
            {
                int c4 = prompt_platform_read_char_nb(&p->platform);
                if (c4 == PROMPT_PLATFORM_ERROR)
                {
                    return KEY_ERROR;
                }

                if (c4 == '~')
                {
                    return KEY_HOME;
                }
                else
                {
                    return KEY_UNKNOWN;
                }
            }
            case '3':
            {
                int c4 = prompt_platform_read_char_nb(&p->platform);
                if (c4 == PROMPT_PLATFORM_ERROR)
                {
                    return KEY_ERROR;
                }

                if (c4 == '~')
                {
                    return KEY_DELETE;
                }
                else
                {
                    return KEY_UNKNOWN;
                }
            }
            case '4':
            {
                int c4 = prompt_platform_read_char_nb(&p->platform);
                if (c4 == PROMPT_PLATFORM_ERROR)
                {
                    return KEY_ERROR;
                }

                if (c4 == '~')
                {
                    return KEY_END;
                }
                else
                {
                    return KEY_UNKNOWN;
                }
            }
            default:
                return KEY_UNKNOWN;
            }
        }

        return KEY_UNKNOWN;
    }

    /* 通常文字 (ASCII 印字可能文字および UTF-8 マルチバイト文字の構成バイト)。 */
    if (c >= (int)CPLAT_ASCII_PRINTABLE_MIN)
    {
        *ch_out = c;
        return KEY_CHAR;
    }

    return KEY_UNKNOWN;
}

/*
 * ================================================================
 * 履歴ブラウズ
 * ================================================================
 */

/*
 * 過去方向へ履歴を辿り、編集バッファーへ反映する。
 */
static void history_browse_prev(cplat_prompt *p, prompt_history_context *ctx, const char *prompt_str)
{
    const char *entry;
    size_t len;

    if (ctx->count == 0)
    {
        return;
    }

    if (ctx->browse_idx == -1)
    {
        /* 現在の編集内容を退避する。 */
        memcpy(ctx->saved_line, p->edit_buf, p->edit_len + 1);
        ctx->browse_idx = (int)ctx->count - 1; /* 最新エントリから */
    }
    else if (ctx->browse_idx > 0)
    {
        ctx->browse_idx--;
    }
    else
    {
        return; /* 最古まで到達済み */
    }

    entry = ctx->entries[HIST_IDX(p, ctx, (size_t)ctx->browse_idx)];
    if (entry == NULL)
    {
        return;
    }

    len = strlen(entry);
    if (cplat_internal_prompt_edit_ensure_capacity(&p->edit_buf, &p->edit_cap, p->input_max_bytes, len + 1U) != 0)
    {
        len = p->edit_cap - 1U;
    }

    memcpy(p->edit_buf, entry, len);
    p->edit_buf[len] = '\0';
    p->edit_len = len;
    p->cursor = len;
    p->view_start = 0U;
    redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
}

/*
 * 未来方向へ履歴を辿り、編集バッファーへ反映する。
 */
static void history_browse_next(cplat_prompt *p, prompt_history_context *ctx, const char *prompt_str)
{
    if (ctx->browse_idx == -1)
    {
        return;
    }

    if (ctx->browse_idx < (int)ctx->count - 1)
    {
        const char *entry;
        size_t len;
        ctx->browse_idx++;
        entry = ctx->entries[HIST_IDX(p, ctx, (size_t)ctx->browse_idx)];
        if (entry == NULL)
        {
            return;
        }

        len = strlen(entry);
        memcpy(p->edit_buf, entry, len);
        p->edit_buf[len] = '\0';
        p->edit_len = len;
        p->cursor = len;
        p->view_start = 0U;
    }
    else
    {
        /* 保存した現在行に戻る。 */
        size_t len = strlen(ctx->saved_line);
        if (cplat_internal_prompt_edit_ensure_capacity(&p->edit_buf, &p->edit_cap, p->input_max_bytes, len + 1U) != 0)
        {
            len = p->edit_cap - 1U;
        }

        memcpy(p->edit_buf, ctx->saved_line, len);
        p->edit_buf[len] = '\0';
        p->edit_len = len;
        p->cursor = len;
        p->view_start = 0U;
        ctx->browse_idx = -1;
    }

    redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
}

/*
 * ================================================================
 * コンテキスト管理
 * ================================================================
 */

/*
 * 指定されたファイルと行番号に対応する履歴コンテキストを検索し、存在しなければ新規作成する。
 * メモリ確保に失敗した場合は NULL を返す。
 */
static prompt_history_context *find_or_create_ctx(cplat_prompt *p, const char *file, int line)
{
    size_t i;
    prompt_history_context *ctx;

    /* 既存コンテキストを検索する。 */
    for (i = 0; i < p->ctx_count; i++)
    {
        if (p->contexts[i].line == line && p->contexts[i].file == file)
        {
            return &p->contexts[i];
        }
    }

    /* 既存がなければ配列を拡張して新規コンテキストを作成する。 */
    if (p->ctx_count == p->ctx_cap)
    {
        size_t new_cap;
        prompt_history_context *new_contexts;

        if (p->ctx_cap != 0U)
        {
            new_cap = p->ctx_cap * PROMPT_HISTORY_CTX_GROWTH_FACTOR;
        }
        else
        {
            new_cap = PROMPT_HISTORY_CTX_INITIAL_CAPACITY;
        }

        new_contexts = (prompt_history_context *)cplat_realloc(p->contexts, new_cap, sizeof(prompt_history_context));
        if (new_contexts == NULL)
        {
            return NULL;
        }

        p->contexts = new_contexts;
        p->ctx_cap = new_cap;
    }

    ctx = &p->contexts[p->ctx_count++];
    memset(ctx, 0, sizeof(*ctx));
    ctx->file = file;
    ctx->line = line;
    ctx->entries = (char **)cplat_calloc(p->history_max, sizeof(char *));
    ctx->saved_line = (char *)cplat_malloc(p->input_max_bytes);
    ctx->browse_idx = -1;

    if (ctx->entries == NULL || ctx->saved_line == NULL)
    {
        cplat_free(ctx->entries);
        cplat_free(ctx->saved_line);
        ctx->entries = NULL;
        ctx->saved_line = NULL;
        p->ctx_count--;
        return NULL;
    }

    ctx->saved_line[0] = '\0';

    return ctx;
}

/* Doxygen コメントは、宣言に記載 */

static int prompt_readline_fallback(cplat_prompt *p, char *buf, const size_t buf_size, const char *prompt_str)
{
    if (prompt_str != NULL)
    {
        /*
         * プロンプトの表示は利用者が画面で確認する表示であり、続く行入力の結果は変わらないため、
         * この 2 文の戻り値は明示的に破棄する。
         */
        (void)fputs(prompt_str, stdout);
        (void)fflush(stdout);
    }

    return prompt_platform_read_line(&p->platform, buf, buf_size);
}

/* Doxygen コメントは、宣言に記載 */

static int prompt_readline_core(cplat_prompt *p, char *buf, const size_t buf_size, const char *prompt_str,
                                const char *initial_text, const size_t initial_length, const char *file, int line)
{
    prompt_history_context *ctx;

    buf[0] = '\0';

    /* TTY でなければ画面制御を行わず共通の行入力へフォールバックする。 */
    if (!p->is_tty)
    {
        if (prompt_platform_leave_raw(&p->platform) != 0)
        {
            return CPLAT_ERR_UNKNOWN;
        }

        return prompt_readline_fallback(p, buf, buf_size, prompt_str);
    }

    /* 呼び出し元に対応する履歴コンテキストを取得する。 */
    ctx = find_or_create_ctx(p, file, line);
    if (ctx == NULL)
    {
        /* コンテキスト取得失敗時は共通の行入力へフォールバックする。 */
        if (prompt_platform_leave_raw(&p->platform) != 0)
        {
            return CPLAT_ERR_UNKNOWN;
        }

        return prompt_readline_fallback(p, buf, buf_size, prompt_str);
    }

    /* 文字単位入力のため raw モードへ移行する。 */
    int enter_result = prompt_platform_enter_raw(&p->platform);
    if (enter_result < 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    if (enter_result > 0)
    {
        return prompt_readline_fallback(p, buf, buf_size, prompt_str);
    }

    /* 編集バッファーを初期化する。初期値があれば入力欄へ格納し、カーソルを末尾に配置する。 */
    p->view_start = 0U;
    p->completions.count = 0U;
    p->edit_len = 0;
    p->edit_buf[0] = '\0';
    p->cursor = 0;
    ctx->browse_idx = -1;

    if (initial_length > 0U)
    {
        /* 検証済みの長さは上限以内のため、確保に失敗するのはメモリ不足のときだけである。 */
        if (cplat_internal_prompt_edit_ensure_capacity(&p->edit_buf, &p->edit_cap, p->input_max_bytes,
                                                       initial_length + 1U) != 0)
        {
            if (prompt_platform_leave_raw(&p->platform) != 0)
            {
                return CPLAT_ERR_UNKNOWN;
            }

            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        memcpy(p->edit_buf, initial_text, initial_length);
        p->edit_buf[initial_length] = '\0';
        p->edit_len = initial_length;
        p->cursor = initial_length;
    }

    redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);

    for (;;)
    {
        int ch = 0;
        prompt_key key = read_key(p, &ch);

        if (key == KEY_RIGHT && p->cursor == p->edit_len)
        {
            key = KEY_TAB;
        }

        if (key != KEY_TAB && key != KEY_RESIZE && key != KEY_UNKNOWN)
        {
            int had_completion = p->completions.count == 1U;
            p->completions.count = 0U;

            if (had_completion)
            {
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
        }

        switch (key)
        {
        case KEY_TAB:
            if (cplat_internal_prompt_edit_completion_accept(&p->completions, &p->edit_buf, &p->edit_cap,
                                                             p->input_max_bytes, &p->edit_len, &p->cursor))
            {
                prompt_complete(p);
            }
            else
            {
                p->completions.count = 0U;
            }

            redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            break;

        case KEY_ENTER:
            /* 入力欄を閉じる改行は画面で確認する表示であり、入力の結果は変わらないため、戻り値は明示的に破棄する。 */
            (void)putchar('\n');
            (void)fflush(stdout);

            {
                size_t copy;

                if (p->edit_len < buf_size - 1)
                {
                    copy = p->edit_len;
                }
                else
                {
                    copy = buf_size - 1;
                }

                memcpy(buf, p->edit_buf, copy);
                buf[copy] = '\0';
            }

            if (p->edit_len > 0)
            {
                history_add(p, ctx, p->edit_buf);
            }

            if (prompt_platform_leave_raw(&p->platform) != 0)
            {
                return CPLAT_ERR_UNKNOWN;
            }

            return CPLAT_OK;

        case KEY_ERROR:
            buf[0] = '\0';

            /*
             * 読み取りエラー時は端末設定の復元の成否にかかわらず CPLAT_ERR_UNKNOWN を返すため、
             * 戻り値は明示的に破棄する。
             */
            (void)prompt_platform_leave_raw(&p->platform);
            return CPLAT_ERR_UNKNOWN;

        case KEY_EOF:
            /* 入力欄を閉じる改行は画面で確認する表示であり、入力の結果は変わらないため、戻り値は明示的に破棄する。 */
            (void)putchar('\n');
            (void)fflush(stdout);
            buf[0] = '\0';

            if (prompt_platform_leave_raw(&p->platform) != 0)
            {
                return CPLAT_ERR_UNKNOWN;
            }

            return CPLAT_ERR_EOF;

        case KEY_CTRL_C:
            /* 入力欄を閉じる改行は画面で確認する表示であり、入力の結果は変わらないため、戻り値は明示的に破棄する。 */
            (void)putchar('\n');
            (void)fflush(stdout);
            buf[0] = '\0';

            if (prompt_platform_leave_raw(&p->platform) != 0)
            {
                return CPLAT_ERR_UNKNOWN;
            }

            return CPLAT_ERR_CANCELED;

        case KEY_BACKSPACE:
            if (p->cursor > 0)
            {
                size_t prev = cplat_internal_prompt_edit_utf8_prev_boundary(p->edit_buf, p->cursor);
                memmove(p->edit_buf + prev, p->edit_buf + p->cursor, p->edit_len - p->cursor + 1);
                p->edit_len -= p->cursor - prev;
                p->cursor = prev;
                prompt_complete(p);
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
            break;

        case KEY_DELETE:
            if (p->cursor < p->edit_len)
            {
                size_t next = cplat_internal_prompt_edit_utf8_next_boundary(p->edit_buf, p->edit_len, p->cursor);
                memmove(p->edit_buf + p->cursor, p->edit_buf + next, p->edit_len - next + 1);
                p->edit_len -= next - p->cursor;
                p->edit_buf[p->edit_len] = '\0';
                prompt_complete(p);
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
            break;

        case KEY_LEFT:
            if (p->cursor > 0)
            {
                p->cursor = cplat_internal_prompt_edit_utf8_prev_boundary(p->edit_buf, p->cursor);
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
            break;

        case KEY_RIGHT:
            p->cursor = cplat_internal_prompt_edit_utf8_next_boundary(p->edit_buf, p->edit_len, p->cursor);
            redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            break;

        case KEY_HOME:
            if (p->cursor != 0)
            {
                p->cursor = 0;
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
            break;

        case KEY_END:
            if (p->cursor != p->edit_len)
            {
                p->cursor = p->edit_len;
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
            break;

        case KEY_UP:
            history_browse_prev(p, ctx, prompt_str);
            break;

        case KEY_DOWN:
            history_browse_next(p, ctx, prompt_str);
            break;
        case KEY_CLEAR:
            /* 単独の ESC キー入力により、現在の入力行を消去する。 */
            p->edit_len = 0;
            p->edit_buf[0] = '\0';
            p->cursor = 0;
            ctx->browse_idx = -1;
            redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            break;

        case KEY_CHAR:
            /* 挿入する 1 [byte] と終端 NUL の 1 [byte] を確保する。 */
            if (cplat_internal_prompt_edit_ensure_capacity(&p->edit_buf, &p->edit_cap, p->input_max_bytes,
                                                           p->edit_len + 1U + 1U) == 0)
            {
                memmove(p->edit_buf + p->cursor + 1, p->edit_buf + p->cursor, p->edit_len - p->cursor + 1);
                p->edit_buf[p->cursor] = (char)ch;
                p->cursor++;
                p->edit_len++;
                prompt_complete(p);
                redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            }
            break;

        case KEY_RESIZE:
            redisplay(p, prompt_str, p->edit_buf, p->edit_len, p->cursor);
            break;

        case KEY_UNKNOWN:
        default:
            break;
        }
    }
}
