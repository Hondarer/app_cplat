/**
 *******************************************************************************
 *  @file           pinned_prompt.h
 *  @brief          コマンド操作向けの固定プロンプト API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/05/08
 *  @version        0.1.0
 *
 *  端末の最下部に 1 行の入力プロンプトを固定し、アプリケーションの出力をその上へ表示します。
 *  本 API は実験段階であり、コマンド ライン操作モデルの改良に伴って変更される場合があります。
 *  TTY でない場合、または raw モードへの移行に失敗し変更済みの端末設定とシグナル ハンドラーを
 *  復元できた場合は、画面制御を行わない共通の行入力へフォールバックします。\n
 *  標準入力の端末設定・Linux の SIGWINCH ハンドラー・標準入力からの読み取りはプロセス全体で共有し、
 *  プロンプト API が標準入力を専有します。`scanf`、`fgets`、`read` などを同じ標準入力へ混用せず、
 *  通常プロンプトと固定プロンプトの入力関数をプロセス全体で直列化してください。\n
 *  入力待ちの中止は、標準入力を閉じずに cplat_pinned_prompt_stop_input() から要求できます。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_PINNED_PROMPT_H
#define CPLAT_PINNED_PROMPT_H

#include <assert.h>
#include <stddef.h>

#include <cplat/base/attribute.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/prompt/prompt.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_PROMPT
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief  固定プロンプトを操作する不透明ハンドルです。
     */
    typedef struct cplat_pinned_prompt cplat_pinned_prompt;

    /**
     *  @brief          固定プロンプトの補完関数を登録します。
     *  @param[in]      screen ハンドルです。
     *  @param[in]      fn 補完関数です。NULL で解除します。
     *  @param[in]      user_data 補完関数へ渡す値です。所有権は移りません。
     *  @retval         CPLAT_OK 登録または解除しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ハンドルが NULL です。
     *  @par            スレッド セーフ
     *  mutex を取得して登録を変更します。別スレッドの入力待ち中でも呼べます。
     *  補完関数は mutex の保持中に呼ばれるため、補完関数から pinned_prompt の API を呼ばないでください。
     *  呼び出し条件は @ref cplat_prompt_completion_fn と同じです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_completion_set(cplat_pinned_prompt *screen,
                                                                  cplat_prompt_completion_fn fn, void *user_data);

    /**
     *  @brief  固定プロンプトの上へ出力するときに使用する出力先です。
     */
    typedef enum cplat_pinned_prompt_channel
    {
        CPLAT_PINNED_PROMPT_CHANNEL_STDOUT = 0, /**< 標準出力。 */
        CPLAT_PINNED_PROMPT_CHANNEL_STDERR = 1  /**< 標準エラー出力。 */
    } cplat_pinned_prompt_channel;
    static_assert(sizeof(cplat_pinned_prompt_channel) == sizeof(int), "cplat_pinned_prompt_channel must be int-sized");

    /**
     *  @brief  ステータス領域の表示位置です。
     */
    typedef enum cplat_pinned_prompt_status_position
    {
        CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP = 0,   /**< 画面上部のステータス領域。 */
        CPLAT_PINNED_PROMPT_STATUS_POSITION_BOTTOM = 1 /**< 画面下部のステータス領域。 */
    } cplat_pinned_prompt_status_position;
    static_assert(sizeof(cplat_pinned_prompt_status_position) == sizeof(int),
                  "cplat_pinned_prompt_status_position must be int-sized");

    /**
     *  @brief  ステータス領域内の文字列配置です。
     */
    typedef enum cplat_pinned_prompt_status_align
    {
        CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT = 0, /**< 左寄せ。 */
        CPLAT_PINNED_PROMPT_STATUS_ALIGN_RIGHT = 1 /**< 右寄せ。 */
    } cplat_pinned_prompt_status_align;
    static_assert(sizeof(cplat_pinned_prompt_status_align) == sizeof(int),
                  "cplat_pinned_prompt_status_align must be int-sized");

    /**
     *  @brief  固定プロンプトの生成オプションです。
     */
    typedef struct cplat_pinned_prompt_options
    {
        /**
         *  @brief  将来拡張用のフラグです。0 を指定してください。
         */
        unsigned int flags;

        /**
         *  @brief  構造体配置用の予約領域です。0 を指定してください。
         */
        unsigned int reserved;

        /**
         *  @brief  入力編集と履歴に関するオプションです。
         */
        cplat_prompt_options input;
    } cplat_pinned_prompt_options;

    /**
     *  @brief          固定プロンプト ハンドルを生成します。
     *  @param[in]      options  生成オプションです。NULL の場合は既定値を使用します。
     *  @return         成功時は生成したハンドルを返します。メモリ、同期オブジェクト、または入力中止通知資源を
     *                  確保できない場合は NULL を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  本関数は内部で cplat_console_init() を呼び出します。\n
     *  cplat_console_init() を呼び出し済みの場合は、同時に実行できます。\n
     *  呼び出していない場合は、プロセス起動直後のシングルスレッド フェーズで、
     *  先に cplat_console_init() を呼び出してください。
     */
    CPLAT_EXPORT cplat_pinned_prompt *CPLAT_API cplat_pinned_prompt_create(const cplat_pinned_prompt_options *options);

    /**
     *  @brief          固定プロンプト ハンドルを解放します。
     *  @param[in]      screen  cplat_pinned_prompt_create() が返したハンドルです。NULL も指定できます。
     *
     *  端末の固定表示領域を解除し、未復元の端末設定または Linux の SIGWINCH ハンドラーが
     *  残っている場合は、最善努力で再度復元を試みてから資源を解放します。\n
     *  本関数の戻り値は void であり、OS が復元を拒み続けた場合の復元成功は保証せず、
     *  失敗も通知できません。
     *  内部ロックの取得または解放に失敗した場合は、状態破損を防ぐためプロセスを異常終了します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  解放対象の @p screen に対する読み取りと cplat_pinned_prompt_stop_input() を含むすべての操作が
     *  完了した後に呼び出し、他スレッドが同時に使用していないことを呼び出し側で保証してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_pinned_prompt_dispose(cplat_pinned_prompt *screen);

/**
 *  @brief          端末下部に固定したプロンプトで 1 行のコマンド入力を受け取ります。
 *  @param[in]      screen      固定プロンプト ハンドルです。
 *  @param[in,out]  line        初期化済みの行の領域です。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
 *  @param[in]      prompt_str  表示するプロンプト文字列です。NULL の場合は空文字列として扱います。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_EOF 、@ref CPLAT_ERR_CANCELED 、
 *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、
 *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
 *
 *  端末サイズの取得に成功した場合は幅と高さを独立に判定し、0 以下の幅は 80 列、
 *  0 以下の高さは 24 行を既定値とします。サイズ取得自体に失敗した場合は 80 列・24 行とします。\n
 *  非 TTY の場合、または raw モードへの移行に失敗し変更済みの端末設定と Linux の SIGWINCH
 *  ハンドラーを復元できた場合は、画面制御を行わない共通の行入力へフォールバックします。\n
 *  Linux では非 TTY の行入力も端末待機と同じ入力経路で 1 バイトずつ読み取るため、CRT の先読みバッファーと競合しません。\n
 *  プロンプト文字列または入力履歴を保持するメモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。\n
 *  入力の上限は作成時の input_max_size (終端の NUL を含み、0 の場合は @ref CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE ) です。\n
 *  確定した入力を改行を除いて切り詰めずに格納します。BOM は取り除かず、lines_read は変更しません。\n
 *  非端末の入力が上限を超えると行末まで読み捨てて @ref CPLAT_ERR_LIMIT_EXCEEDED を返し、次回は次の行から読みます。\n
 *  領域を広げられない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。失敗時は len を 0 にし、確保済みの data を空文字列にします。\n
 *  OS の入力エラーは @ref CPLAT_ERR_EOF と区別して @ref CPLAT_ERR_UNKNOWN を返します。\n
 *  端末設定または SIGWINCH ハンドラーの復元に失敗した場合は、行入力へフォールバックせず、
 *  入力結果より優先して @ref CPLAT_ERR_UNKNOWN を返します。\n
 *  復元できなかった項目は保持し、次回の入力開始前または cplat_pinned_prompt_dispose() 時に再試行します。\n
 *  cplat_pinned_prompt_stop_input() により入力が中止されている場合は、入力結果を空にし、
 *  編集内容を履歴へ登録せずに @ref CPLAT_ERR_CANCELED を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。
 *
 *  @par            スレッド セーフ
 *  本マクロはスレッド セーフではありません。\n
 *  標準入力はプロンプト API が専有します。端末設定・Linux の SIGWINCH のハンドラー・標準入力の読み取りは
 *  プロセス全体で共有するため、同じ標準入力へ `scanf`・`fgets`・`read` などを混用しないでください。\n
 *  同一プロセス内で通常プロンプトと固定プロンプトは同時に有効になりません。\n
 *  そのため、異なるハンドルへの呼び出しも含め、入力を受け付ける関数 (cplat_prompt の入力関数を含む) の呼び出しを、
 *  プロセス全体で直列化してください。\n
 *  ただし同じ @p screen への cplat_pinned_prompt_stop_input() は、入力中の別スレッドから呼び出せます。
 */
#define cplat_pinned_prompt_readline(screen, line, prompt_str) \
    cplat_pinned_prompt_readline_at((screen), (line), (prompt_str), __FILE__, __LINE__)

/**
 *  @brief          書式指定した固定プロンプトで 1 行のコマンド入力を受け取ります。
 *  @param[in]      screen    固定プロンプト ハンドルです。
 *  @param[in,out]  line        初期化済みの行の領域です。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
 *  @param[in]      fmt       printf 形式の書式文字列です。NULL の場合は空文字列として扱います。
 *  @param[in]      ...       @p fmt に対応する書式引数です。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_EOF 、@ref CPLAT_ERR_CANCELED 、
 *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、
 *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
 *
 *  端末サイズの取得に成功した場合は幅と高さを独立に判定し、0 以下の幅は 80 列、
 *  0 以下の高さは 24 行を既定値とします。サイズ取得自体に失敗した場合は 80 列・24 行とします。\n
 *  非 TTY の場合、または raw モードへの移行に失敗し変更済みの端末設定と Linux の SIGWINCH
 *  ハンドラーを復元できた場合は、画面制御を行わない共通の行入力へフォールバックします。\n
 *  Linux では非 TTY の行入力も端末待機と同じ入力経路で 1 バイトずつ読み取るため、CRT の先読みバッファーと競合しません。\n
 *  プロンプト文字列または入力履歴を保持するメモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。\n
 *  書式化に失敗した場合、または書式化のためのメモリを確保できない場合は、空のプロンプトで入力を続けます。\n
 *  入力の上限は作成時の input_max_size (終端の NUL を含み、0 の場合は @ref CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE ) です。\n
 *  確定した入力を改行を除いて切り詰めずに格納します。BOM は取り除かず、lines_read は変更しません。\n
 *  非端末の入力が上限を超えると行末まで読み捨てて @ref CPLAT_ERR_LIMIT_EXCEEDED を返し、次回は次の行から読みます。\n
 *  領域を広げられない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。失敗時は len を 0 にし、確保済みの data を空文字列にします。\n
 *  OS の入力エラーは @ref CPLAT_ERR_EOF と区別して @ref CPLAT_ERR_UNKNOWN を返します。\n
 *  端末設定または SIGWINCH ハンドラーの復元に失敗した場合は、行入力へフォールバックせず、
 *  入力結果より優先して @ref CPLAT_ERR_UNKNOWN を返します。\n
 *  復元できなかった項目は保持し、次回の入力開始前または cplat_pinned_prompt_dispose() 時に再試行します。\n
 *  cplat_pinned_prompt_stop_input() により入力が中止されている場合は、入力結果を空にし、
 *  編集内容を履歴へ登録せずに @ref CPLAT_ERR_CANCELED を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。
 *
 *  @par            スレッド セーフ
 *  本マクロはスレッド セーフではありません。\n
 *  標準入力はプロンプト API が専有します。端末設定・Linux の SIGWINCH のハンドラー・標準入力の読み取りは
 *  プロセス全体で共有するため、同じ標準入力へ `scanf`・`fgets`・`read` などを混用しないでください。\n
 *  同一プロセス内で通常プロンプトと固定プロンプトは同時に有効になりません。\n
 *  そのため、異なるハンドルへの呼び出しも含め、入力を受け付ける関数 (cplat_prompt の入力関数を含む) の呼び出しを、
 *  プロセス全体で直列化してください。\n
 *  ただし同じ @p screen への cplat_pinned_prompt_stop_input() は、入力中の別スレッドから呼び出せます。
 */
#define cplat_pinned_prompt_readline_fmt(screen, line, fmt, ...) \
    cplat_pinned_prompt_readline_fmt_at((screen), (line), __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

/**
 *  @brief          入力欄に初期値を入れた状態で 1 行入力を受け取ります。
 *  @param[in]      screen        固定プロンプト ハンドルです。
 *  @param[in,out]  line        初期化済みの行の領域です。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
 *  @param[in]      prompt_str    表示するプロンプト文字列です。NULL の場合は空文字列として扱います。
 *  @param[in]      initial_text  入力欄の初期値です。NULL と空文字列は、初期値なしとして扱います。
 *  @return         cplat_pinned_prompt_readline() と同じ結果コードに加え、
 *                  初期値が不正な場合は @ref CPLAT_ERR_INVALID_ARGUMENT 、
 *                  初期値が入力欄の上限を超える場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL 、
 *                  プロンプト文字列、入力履歴、または初期値のためのメモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。
 *
 *  非 TTY の場合、または raw モードへの移行に失敗し変更済みの端末設定と Linux の SIGWINCH
 *  ハンドラーを復元できた場合は、初期値を適用せず画面制御を行わない共通の行入力へフォールバックします。\n
 *  入力の上限は作成時の input_max_size (終端の NUL を含み、0 の場合は @ref CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE ) です。\n
 *  確定した入力を改行を除いて切り詰めずに格納します。BOM は取り除かず、lines_read は変更しません。\n
 *  非端末の入力が上限を超えると行末まで読み捨てて @ref CPLAT_ERR_LIMIT_EXCEEDED を返し、次回は次の行から読みます。\n
 *  領域を広げられない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。失敗時は len を 0 にし、確保済みの data を空文字列にします。\n
 *  OS の入力エラーは @ref CPLAT_ERR_EOF と区別して @ref CPLAT_ERR_UNKNOWN を返します。\n
 *  端末設定または SIGWINCH ハンドラーの復元に失敗した場合は、行入力へフォールバックせず、
 *  入力結果より優先して @ref CPLAT_ERR_UNKNOWN を返します。\n
 *  復元できなかった項目は保持し、次回の入力開始前または cplat_pinned_prompt_dispose() 時に再試行します。\n
 *  詳細は cplat_pinned_prompt_readline_with_initial_at() を参照してください。
 *
 *  @par            スレッド セーフ
 *  本マクロはスレッド セーフではありません。\n
 *  標準入力はプロンプト API が専有します。端末設定・Linux の SIGWINCH のハンドラー・標準入力の読み取りは
 *  プロセス全体で共有するため、同じ標準入力へ `scanf`・`fgets`・`read` などを混用しないでください。\n
 *  同一プロセス内で通常プロンプトと固定プロンプトは同時に有効になりません。\n
 *  そのため、異なるハンドルへの呼び出しも含め、入力を受け付ける関数 (cplat_prompt の入力関数を含む) の呼び出しを、
 *  プロセス全体で直列化してください。\n
 *  ただし同じ @p screen への cplat_pinned_prompt_stop_input() は、入力中の別スレッドから呼び出せます。
 */
#define cplat_pinned_prompt_readline_with_initial(screen, line, prompt_str, initial_text) \
    cplat_pinned_prompt_readline_with_initial_at((screen), (line), (prompt_str), (initial_text), __FILE__, \
                                                 __LINE__)

    /**
     *  @brief          呼び出し元の位置を明示して 1 行のコマンド入力を受け取ります。
     *
     *  通常は cplat_pinned_prompt_readline() を使用してください。
     *
     *  @param[in]      screen      固定プロンプト ハンドルです。
     *  @param[in,out]  line        初期化済みの行の領域です。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
     *  @param[in]      prompt_str  表示するプロンプト文字列です。NULL の場合は空文字列として扱います。
     *  @param[in]      file        履歴を識別する呼び出し元ファイル名です。
     *  @param[in]      source_line 履歴を識別する呼び出し元行番号です。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_EOF 、@ref CPLAT_ERR_CANCELED 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  端末サイズの取得に成功した場合は幅と高さを独立に判定し、0 以下の幅は 80 列、
     *  0 以下の高さは 24 行を既定値とします。サイズ取得自体に失敗した場合は 80 列・24 行とします。\n
     *  非 TTY の場合、または raw モードへの移行に失敗し変更済みの端末設定と Linux の SIGWINCH
     *  ハンドラーを復元できた場合は、画面制御を行わない共通の行入力へフォールバックします。\n
     *  Linux では非 TTY の行入力も端末待機と同じ入力経路で 1 バイトずつ読み取るため、CRT の先読みバッファーと競合しません。\n
     *  プロンプト文字列または入力履歴を保持するメモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。\n
     *  入力の上限は作成時の input_max_size (終端の NUL を含み、0 の場合は @ref CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE ) です。\n
     *  確定した入力を改行を除いて切り詰めずに格納します。BOM は取り除かず、lines_read は変更しません。\n
     *  非端末の入力が上限を超えると行末まで読み捨てて @ref CPLAT_ERR_LIMIT_EXCEEDED を返し、次回は次の行から読みます。\n
     *  領域を広げられない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。失敗時は len を 0 にし、確保済みの data を空文字列にします。\n
     *  OS の入力エラーは @ref CPLAT_ERR_EOF と区別して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  端末設定または SIGWINCH ハンドラーの復元に失敗した場合は、行入力へフォールバックせず、
     *  入力結果より優先して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  復元できなかった項目は保持し、次回の入力開始前または cplat_pinned_prompt_dispose() 時に再試行します。\n
     *  cplat_pinned_prompt_stop_input() により入力が中止されている場合は、入力結果を空にし、
     *  編集内容を履歴へ登録せずに @ref CPLAT_ERR_CANCELED を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  標準入力はプロンプト API が専有します。端末設定・Linux の SIGWINCH のハンドラー・標準入力の読み取りは
     *  プロセス全体で共有するため、同じ標準入力へ `scanf`・`fgets`・`read` などを混用しないでください。\n
     *  同一プロセス内で通常プロンプトと固定プロンプトは同時に有効になりません。\n
     *  そのため、異なるハンドルへの呼び出しも含め、
     *  入力を受け付ける関数 (cplat_prompt の入力関数を含む) の呼び出しを、プロセス全体で直列化してください。\n
     *  ただし同じ @p screen への cplat_pinned_prompt_stop_input() は、入力中の別スレッドから呼び出せます。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_readline_at(cplat_pinned_prompt *screen, cplat_line_buffer *line,
                                                               const char *prompt_str, const char *file, int source_line);

    /**
     *  @brief          呼び出し元を明示し、入力欄に初期値を入れた状態で 1 行入力を受け取ります。
     *
     *  通常は cplat_pinned_prompt_readline_with_initial() を使用してください。
     *
     *  @param[in]      screen        固定プロンプト ハンドルです。
     *  @param[in,out]  line        初期化済みの行の領域です。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
     *  @param[in]      prompt_str    表示するプロンプト文字列です。NULL の場合は空文字列として扱います。
     *  @param[in]      initial_text  入力欄の初期値です。NULL と空文字列は、初期値なしとして扱います。
     *  @param[in]      file          履歴を識別する呼び出し元ファイル名です。
     *  @param[in]      source_line 履歴を識別する呼び出し元行番号です。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_EOF 、@ref CPLAT_ERR_CANCELED 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  入力欄に @p initial_text を入れ、カーソルを末尾に置いてから入力を受け付けます。\n
     *  利用者は初期値を編集して確定するか、そのまま確定できます。\n
     *  履歴をさかのぼったあとに最新の側へ戻ると、初期値 (編集した場合はその内容) へ戻ります。
     *
     *  初期値は、端末かどうかによらず次の規則で検証し、受け入れられない場合は入力を受け付けずに戻ります。
     *  - 改行などの制御文字 (0x01 から 0x1F、および 0x7F) を含む場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *    入力欄は 1 行のためです。
     *  - NUL 終端を含めて入力欄の上限 (@ref cplat_prompt_options::input_max_size) を超える場合は
     *    @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *    途中で切り詰めると、UTF-8 の文字の途中で切れた値を編集させることになるためです。
     *
     *  端末サイズの取得に成功した場合は幅と高さを独立に判定し、0 以下の幅は 80 列、
     *  0 以下の高さは 24 行を既定値とします。サイズ取得自体に失敗した場合は 80 列・24 行とします。\n
     *  非 TTY の場合、または raw モードへの移行に失敗し変更済みの端末設定と Linux の SIGWINCH
     *  ハンドラーを復元できた場合は、cplat_pinned_prompt_readline_at() と同じく共通の行入力へ
     *  フォールバックし、初期値を使用しません。入力側が行全体を与えるためです。\n
     *  プロンプト文字列、入力履歴、または初期値のためのメモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。\n
     *  入力の上限は作成時の input_max_size (終端の NUL を含み、0 の場合は @ref CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE ) です。\n
     *  確定した入力を改行を除いて切り詰めずに格納します。BOM は取り除かず、lines_read は変更しません。\n
     *  非端末の入力が上限を超えると行末まで読み捨てて @ref CPLAT_ERR_LIMIT_EXCEEDED を返し、次回は次の行から読みます。\n
     *  領域を広げられない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。失敗時は len を 0 にし、確保済みの data を空文字列にします。\n
     *  OS の入力エラーは @ref CPLAT_ERR_EOF と区別して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  端末設定または SIGWINCH ハンドラーの復元に失敗した場合は、行入力へフォールバックせず、
     *  入力結果より優先して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  復元できなかった項目は保持し、次回の入力開始前または cplat_pinned_prompt_dispose() 時に再試行します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  標準入力はプロンプト API が専有します。端末設定・Linux の SIGWINCH のハンドラー・標準入力の読み取りは
     *  プロセス全体で共有するため、同じ標準入力へ `scanf`・`fgets`・`read` などを混用しないでください。\n
     *  同一プロセス内で通常プロンプトと固定プロンプトは同時に有効になりません。\n
     *  そのため、異なるハンドルへの呼び出しも含め、
     *  入力を受け付ける関数 (cplat_prompt の入力関数を含む) の呼び出しを、プロセス全体で直列化してください。\n
     *  ただし同じ @p screen への cplat_pinned_prompt_stop_input() は、入力中の別スレッドから呼び出せます。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_readline_with_initial_at(cplat_pinned_prompt *screen, cplat_line_buffer *line, const char *prompt_str,
                                                                            const char *initial_text, const char *file,
                                                                            int source_line);

    /**
     *  @brief          呼び出し元の位置とプロンプト書式を明示してコマンド入力を受け取ります。
     *
     *  通常は cplat_pinned_prompt_readline_fmt() を使用してください。
     *
     *  @param[in]      screen    固定プロンプト ハンドルです。
     *  @param[in,out]  line        初期化済みの行の領域です。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
     *  @param[in]      file      履歴を識別する呼び出し元ファイル名です。
     *  @param[in]      source_line 履歴を識別する呼び出し元行番号です。
     *  @param[in]      fmt       printf 形式の書式文字列です。NULL の場合は空文字列として扱います。
     *  @param[in]      ...       @p fmt に対応する書式引数です。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_EOF 、@ref CPLAT_ERR_CANCELED 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  端末サイズの取得に成功した場合は幅と高さを独立に判定し、0 以下の幅は 80 列、
     *  0 以下の高さは 24 行を既定値とします。サイズ取得自体に失敗した場合は 80 列・24 行とします。\n
     *  非 TTY の場合、または raw モードへの移行に失敗し変更済みの端末設定と Linux の SIGWINCH
     *  ハンドラーを復元できた場合は、画面制御を行わない共通の行入力へフォールバックします。\n
     *  Linux では非 TTY の行入力も端末待機と同じ入力経路で 1 バイトずつ読み取るため、CRT の先読みバッファーと競合しません。\n
     *  プロンプト文字列または入力履歴を保持するメモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。\n
     *  書式化に失敗した場合、または書式化のためのメモリを確保できない場合は、空のプロンプトで入力を続けます。\n
     *  入力の上限は作成時の input_max_size (終端の NUL を含み、0 の場合は @ref CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE ) です。\n
     *  確定した入力を改行を除いて切り詰めずに格納します。BOM は取り除かず、lines_read は変更しません。\n
     *  非端末の入力が上限を超えると行末まで読み捨てて @ref CPLAT_ERR_LIMIT_EXCEEDED を返し、次回は次の行から読みます。\n
     *  領域を広げられない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。失敗時は len を 0 にし、確保済みの data を空文字列にします。\n
     *  OS の入力エラーは @ref CPLAT_ERR_EOF と区別して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  端末設定または SIGWINCH ハンドラーの復元に失敗した場合は、行入力へフォールバックせず、
     *  入力結果より優先して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  復元できなかった項目は保持し、次回の入力開始前または cplat_pinned_prompt_dispose() 時に再試行します。\n
     *  cplat_pinned_prompt_stop_input() により入力が中止されている場合は、入力結果を空にし、
     *  編集内容を履歴へ登録せずに @ref CPLAT_ERR_CANCELED を返します (端末復元失敗時は @ref CPLAT_ERR_UNKNOWN を優先)。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  標準入力はプロンプト API が専有します。端末設定・Linux の SIGWINCH のハンドラー・標準入力の読み取りは
     *  プロセス全体で共有するため、同じ標準入力へ `scanf`・`fgets`・`read` などを混用しないでください。\n
     *  同一プロセス内で通常プロンプトと固定プロンプトは同時に有効になりません。\n
     *  そのため、異なるハンドルへの呼び出しも含め、
     *  入力を受け付ける関数 (cplat_prompt の入力関数を含む) の呼び出しを、プロセス全体で直列化してください。\n
     *  ただし同じ @p screen への cplat_pinned_prompt_stop_input() は、入力中の別スレッドから呼び出せます。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_readline_fmt_at(cplat_pinned_prompt *screen, cplat_line_buffer *line,
                                                                   const char *file, int source_line,
                                                                   CPLAT_PRINTF_FORMAT_STRING const char *fmt, ...)
        CPLAT_PRINTF_FORMAT(5, 6);

    /**
     *  @brief          端末下部の固定プロンプトより上へデータを書き込みます。
     *  @param[in]      screen   固定プロンプト ハンドルです。
     *  @param[in]      channel  書き込み先の標準ストリームです。
     *  @param[in]      data         書き込むデータです。@p size が 0 の場合に限り NULL も指定できます。
     *  @param[in]      size         @p data から書き込むバイト数です。
     *  @param[out]     written_out  対象ストリームが受け付けたバイト数 (fwrite の戻り値) を格納します。
     *                               出力先へ届いたバイト数は保証しません。NULL も指定できます。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。\n
     *                  書き込みが @p size バイトに満たない場合は @ref CPLAT_ERR_UNKNOWN を返します。\n
     *                  出力のフラッシュに失敗した場合も @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  指定されたデータだけを書き込み、改行は付加しません。
     *  ANSI CSI SGR エスケープ シーケンスは、色指定としてそのまま出力します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_write(cplat_pinned_prompt *screen,
                                                         cplat_pinned_prompt_channel channel, const void *data,
                                                         size_t size, size_t *written_out);

    /**
     *  @brief          端末下部の固定プロンプトより上へ書式付き文字列を書き込みます。
     *  @param[in]      screen   固定プロンプト ハンドルです。
     *  @param[in]      channel  書き込み先の標準ストリームです。
     *  @param[in]      fmt      printf 形式の書式文字列です。NULL の場合は空文字列として扱います。
     *  @param[in]      ...      @p fmt に対応する書式引数です。
     *  @return         成功時は対象ストリームへ書き込んだバイト数を返します。引数不正、書式処理失敗、
     *                  メモリ確保失敗、または書き込み失敗の場合は -1 を返します。
     *  @note           ANSI CSI SGR エスケープ シーケンスは、色指定としてそのまま出力します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_printf(cplat_pinned_prompt *screen,
                                                          cplat_pinned_prompt_channel channel,
                                                          CPLAT_PRINTF_FORMAT_STRING const char *fmt, ...)
        CPLAT_PRINTF_FORMAT(3, 4);

    /**
     *  @brief          指定位置のステータス領域を有効または無効にします。
     *  @param[in]      screen    固定プロンプト ハンドルです。
     *  @param[in]      position  上部または下部のステータス領域を指定します。
     *  @param[in]      enable    0 以外の場合は有効にし、0 の場合は無効にします。
     *  @retval         CPLAT_OK                    ステータス領域の有効状態を変更しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p screen が NULL、または @p position が不正です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_status_enable(cplat_pinned_prompt *screen,
                                                                 cplat_pinned_prompt_status_position position,
                                                                 int enable);

    /**
     *  @brief          指定位置のステータス領域へ表示内容を設定します。
     *  @param[in]      screen    固定プロンプト ハンドルです。
     *  @param[in]      position  上部または下部のステータス領域を指定します。
     *  @param[in]      align     左寄せまたは右寄せを指定します。
     *  @param[in]      content   表示する文字列です。NULL の場合は指定位置の内容を消去します。
     *  @retval         CPLAT_OK                    表示内容を設定しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p screen が NULL、または位置や配置の指定が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_MEMORY     表示内容を保持するメモリを確保できません。
     *  @note           ANSI CSI SGR エスケープ シーケンスは色指定としてそのまま出力し、表示幅を
     *                  0 として配置を計算します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_status_set(cplat_pinned_prompt *screen,
                                                              cplat_pinned_prompt_status_position position,
                                                              cplat_pinned_prompt_status_align align,
                                                              const char *content);

    /**
     *  @brief          固定プロンプトの入力待機を中止し、ハンドル破棄まで入力中止状態を維持します。
     *  @param[in]      screen  固定プロンプト ハンドルです。
     *  @retval         CPLAT_OK                    中止要求を受け付けました。すでに中止済みの場合も返します。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p screen が NULL です。
     *  @retval         CPLAT_ERR_UNKNOWN           OS の中止通知操作に失敗しました。
     *
     *  標準入力のファイル記述子やハンドルを閉じずに入力待機を終了させます。\n
     *  入力中止状態は cplat_pinned_prompt_dispose() でハンドルを破棄するまで持続し、最初の読み取り前に
     *  呼び出された場合や、繰り返し呼び出された場合、さらに後続の有効な引数の読み取り呼び出しに対しても
     *  同じ中止状態を維持して @ref CPLAT_ERR_CANCELED を返します。\n
     *  その回の入力だけを中断してハンドルを再利用できる利用者の Ctrl+C 操作とは異なり、再び入力を
     *  受け付けるには新しいハンドルを作成する必要があります。
     *
     *  @par            スレッド セーフ
     *  本関数は cplat_pinned_prompt_readline() 等の入力関数を実行中の別スレッドから呼び出せます。\n
     *  内部で描画用ミューテックスを取得しないため、cplat_pinned_prompt_write() 等の出力操作や再描画中でも
     *  出力側とデッドロックしません。\n
     *  非同期シグナル セーフではないため、シグナル ハンドラーから直接呼び出さないでください。\n
     *  cplat_pinned_prompt_dispose() との同時呼び出しには対応しません。
     */
    CPLAT_EXPORT int CPLAT_API cplat_pinned_prompt_stop_input(cplat_pinned_prompt *screen);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_PINNED_PROMPT_H */
