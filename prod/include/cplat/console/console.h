/**
 *******************************************************************************
 *  @file           console.h
 *  @brief          Windows コンソールを設定するヘルパー API を提供します。
 *
 *  Windows 環境で接続先コンソールの入出力コード ページを UTF-8 に設定し、
 *  stdout / stderr の Virtual Terminal Processing を有効化します。\n
 *  Linux 環境では `cplat_console_init` は何もしません。\n
 *  呼び出し側は `#ifdef _WIN32` ガード不要でクロスプラットフォームに
 *  使用できます。
 *
 *  @par            使用例
    @code{.c}
    #include <cplat/console/console.h>
    #include <cplat/crt/stdio.h>
    #include <stdio.h>

    int main(void) {
        cplat_console_init();     // Windows コンソール設定を初期化
        printf("こんにちは\n");
        cplat_fprintf(stderr, "警告\n");
        cplat_console_dispose();
        return 0;
    }
    @endcode
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_CONSOLE_H
#define CPLAT_CONSOLE_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <cplat/crt/unistd.h>

/**
 *  @ingroup        CPLAT_CONSOLE
 *  @{
 */

/* ===== API 関数 ===== */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          コンソール ヘルパーを初期化します。
     *
     *  Windows 環境では stdout または stderr がコンソール (TTY) の場合に、
     *  コンソール入出力コード ページを UTF-8 に設定し、
     *  stdout / stderr のうちコンソールであるものの Virtual Terminal Processing を有効化します。\n
     *  Linux 環境では何もしません。\n
     *  本関数はプログラム開始時に一度だけ呼び出すことを想定しています。\n
     *  stdout と stderr のいずれもコンソールでない場合は何もせずに返ります。\n
     *  コンソールのコード ページやモードの設定に失敗しても、失敗は通知しません。
     *  失敗を知っても、呼び出し側に取れる手段がないためです。診断が有効な場合に限り、診断のログへ記録します。
     *
     *  @attention      コード ページは接続先コンソール全体で共有する設定です。\n
     *                  stdout だけをリダイレクトした場合も、stderr がコンソールであれば
     *                  コード ページを UTF-8 へ変更します。\n
     *                  このため、同じコンソールを共有する子プロセスの出力も
     *                  UTF-8 のコード ページに従います。
     *
     *  @note           shutdown コールバックが自動登録されるため、一般的な利用では
     *                  `cplat_console_dispose` を呼び出す必要はありません。\n
     *                  プロセス終了前にコンソール設定を明示的に元に戻す必要がある
     *                  場合にのみ呼び出してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス起動直後のシングルスレッド フェーズで 1 度だけ呼び出してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_console_init(void);

    /**
     *  @brief          コンソール ヘルパーを終了し、リソースを解放します。
     *
     *  一般的な利用では呼び出す必要はありません。\n
     *  `cplat_console_init` の shutdown コールバックがプロセス終了時に自動で復元します。\n
     *  Windows 環境では `cplat_console_init` で変更した
     *  コンソール入出力コード ページとコンソール モードを元に戻します。\n
     *  Linux 環境では何もしません。\n
     *  `cplat_console_init` を呼び出していない場合も安全に呼び出せます。\n
     *  コンソールのコード ページやモードの復元に失敗しても、失敗は通知しません。
     *  失敗を知っても、呼び出し側に取れる手段がないためです。診断が有効な場合に限り、診断のログへ記録します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス終了直前のシングルスレッド フェーズで呼び出してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_console_dispose(void);

    /**
     *  @brief          昇格起動時に親プロセスのコンソールへ再接続します。
     *  @param[in,out]  argc          引数の数へのポインター。NULL 可。
     *  @param[in,out]  argv          引数配列。NULL 可。
     *  @param[out]     attached_out  親コンソールへ接続した場合は 1、接続していない場合は 0 の格納先。
     *                                NULL 可。戻り値によらず有効です。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  Windows 環境では、cplat_elevated_process_run_if_needed() が UAC 昇格で
     *  自プロセスを再起動した際に付与する引き継ぎフラグを検出し、親プロセスの
     *  コンソールへ `AttachConsole` で再接続します。\n
     *  再接続後、stdin / stdout / stderr を親コンソール (CONIN$ / CONOUT$) へ
     *  再割り当てするため、昇格プロセスの出力が元のコンソールにそのまま表示されます。\n
     *  `AttachConsole` 自体に失敗した場合は、@p attached_out に 0 を格納して @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  標準入力、標準出力、標準エラー出力のいずれかを親コンソールへ接続できなかった場合は、
     *  3 つとも接続を試みた上で @ref CPLAT_ERR_UNKNOWN を返します。このとき @p attached_out には 1 を格納します。\n
     *  引き継ぎフラグおよび診断用内部フラグ (`--cplat-attach-console-diag`) を検出した場合は、
     *  それぞれ @p argv から取り除き、取り除いた数だけ @p argc を減らします
     *  (引き継ぎフラグの値が不正な場合も @p argv から取り除き、@p attached_out に 0 を格納して @ref CPLAT_OK を返します)。\n
     *  Linux 環境では何もせず @p attached_out に 0 を設定して @ref CPLAT_OK を返します。
     *
     *  @note           本関数はプログラム開始直後、引数解析および
     *                  `cplat_console_init` より前に 1 度だけ呼び出してください。\n
     *                  親プロセスにコンソールが無い場合 (GUI 起動など) は引き継ぎ
     *                  フラグが付与されないため、@p attached_out には 0 が設定されます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス起動直後のシングルスレッド フェーズで呼び出してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_console_attach_parent(int *argc, char **argv, int *attached_out);

    /**
     *  @brief          stdout / stderr の CRT ストリーム (printf / fprintf) を経由せず、
     *                  端末へ文字列をそのまま書き込みます。
     *  @param[in]      stream  書き込み先 (@ref CPLAT_STREAM_STDOUT または
     *                  @ref CPLAT_STREAM_STDERR)。それ以外は失敗します。
     *  @param[in]      text    書き込む文字列 (UTF-8)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_INVALID_ENCODING 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  Windows 環境では、以前の実機調査で cplat_console_attach_parent() による親コンソール
     *  再接続後に書き込みが `ERROR_INVALID_HANDLE` で間欠的に失敗し、本関数でも発生する現象と、
     *  CRT のストリーム (`printf`、`fprintf`) を経由した書き込みが失敗する現象を確認していました。\n
     *  このうち `ERROR_INVALID_HANDLE` の原因は、`FreeConsole()` で閉じられた一時コンソールの
     *  標準ハンドルの値を CRT の fd 0〜2 が持ち続け、`AttachConsole()` 後の `CreateFileW()` が
     *  同じ値を再利用した結果、開き直しの `_close()` が新しいハンドルやコンソール接続のハンドルを
     *  2 重に閉じていたことと特定されました。対策として、cplat_console_attach_parent() は
     *  `FreeConsole()` の前に fd 0〜2 を `NUL` へ付け替えて古いハンドルを 1 回だけ閉じるようにしています。
     *  `NUL` は古いハンドルを開いたまま別に開き、元の標準ハンドルの値と重ならないようにしています。
     *  昇格したプロセスの `FreeConsole()` は、プロセスの開始時の標準ハンドルの値を、その時点で何を指しているかに
     *  関係なく閉じることを実測で確認しており、同じ値を再利用する `_dup2()` による付け替えでは防げなかったためです。\n
     *  本関数は `GetStdHandle` で取得した Win32 のハンドルへ直接書き込むため、CRT のストリームを経由する失敗の影響を受けません。
     *  修正後は、検証機 (Windows 11 24H2) での反復 300 回のすべてで、`printf` と本関数の標準出力への
     *  書き込みが表示されました。ただし、ほかの版の Windows では確認していないため、
     *  確実に結果を表示する必要がある場合は、cplat_elevated_process_run_piped() または
     *  cplat_elevated_process_run_with_result() を使用してください。\n
     *  Windows 環境では不正な UTF-8 に対して @ref CPLAT_ERR_INVALID_ENCODING を返します。\n
     *  Linux 環境では文字コード検証を行わず対象 fd へ直接書き込むため、@ref CPLAT_ERR_INVALID_ENCODING は返しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_console_write(cplat_stream stream, const char *text);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CONSOLE_H */
