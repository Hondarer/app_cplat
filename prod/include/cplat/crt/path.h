/**
 *******************************************************************************
 *  @file           path.h
 *  @brief          CRT 抽象層で使用するパス関連の型と定数を定義します。
 *  @author         Tetsuo Honda
 *  @date           2026/04/22
 *
 *  プラットフォームに依存せず使用できるパス関連の定数と API を提供します。
 *
 *  **パスセパレータ方針**\n
 *  本ライブラリはパスセパレータを全プラットフォームで @ref PLATFORM_PATH_SEP (`"/"`) に統一します。
 *
 *  - **入力パス** (呼び出し元が渡す): `"/"` 区切りを推奨します。
 *    Windows では `'\\'` 区切りも受け付け、必要に応じて内部で `'/'` へ正規化します。
 *    Linux では `'\\'` を通常文字として扱います。
 *  - **出力パス** (`path_out` など): Windows API が返す `'\\'` は内部で `'/'` に正規化して
 *    呼び出し元に返します。常に `'/'` 区切りのパスを受け取れます。
 *  - **パス構築**: ライブラリ内部でセパレータが必要な場合は @ref PLATFORM_PATH_SEP を使用します。
 *  - **外部由来パス**: 環境変数や設定ファイルから取得したパスは
 *    cplat_path_normalize_sep() で正規化できます。
 *
 *  **basename / dirname / extension 系の例外**\n
 *  cplat_path_basename() / cplat_path_dirname() / cplat_path_extension() /
 *  cplat_path_strip_extension() は、コンパイラが生成する `__FILE__` など
 *  Windows 由来のパス文字列を全プラットフォームで解析できるよう、上記の方針に対する
 *  例外として `'\\'` も `'/'` と同様にセパレータとして扱います。\n
 *  Linux でファイル名自体に `'\\'` を含むケースでは、この 4 関数のみ通常の
 *  パス関数と異なる切り出し結果になる点に注意してください。\n
 *  cplat_path_join_n() (パス構築系) はこの例外に含まれません。断片の境界で区切りとみなす文字は、
 *  Linux では `'/'` だけ、Windows では `'/'` と `'\\'` の両方です。どちらの OS でも `'\\'` を `'/'` へ
 *  正規化しません。
 *
 *  本ヘッダーの `detail_out` はプラットフォーム別の詳細エラーを格納します。\n
 *  Linux では errno ドメイン、Windows では実装が使用した API に応じて errno ドメインまたは
 *  Win32 ドメインの値が入り、ドメインは @ref cplat_error の `domain` で識別できます。\n
 *  値の取り出しは cplat_error_get_errno() / cplat_error_get_windows_error()、
 *  文字列化は cplat_error_message()、要因判定は cplat_error_is() を使用してください。\n
 *  同じ詳細は cplat_error_get_last() でも取得できます。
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

#ifndef CPLAT_CRT_PATH_H
#define CPLAT_CRT_PATH_H

#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef DOXYGEN
    /**
     *  @brief          OS 固有の短いパスの容量 [byte] (終端 NUL を含む) です。char 配列の要素数に使います。
     *                  Linux では PATH_MAX、Windows では MAX_PATH です。
     *                  UTF-8 のパスを受け取るバッファーの大きさには @ref PLATFORM_PATH_UTF8_SIZE を使用してください。
     *                  wchar_t 配列の要素数には @ref PLATFORM_PATH_WCHAR_COUNT を使用してください。
     *
     *  Windows では、従来の短いパスの上限を表します。長いパスを受け取る領域には使用せず、
     *  @ref PLATFORM_LONG_PATH_WCHAR_COUNT と @ref PLATFORM_LONG_PATH_UTF8_SIZE を使用してください。
     */
    #define PLATFORM_PATH_SIZE 4096

    /**
     *  @brief          OS 固有の短いパスの要素数 [wchar_t] (終端 NUL を含む) です。wchar_t 配列の要素数に使います。
     *                  値は @ref PLATFORM_PATH_SIZE と同じです。
     *
     *  Windows では、従来の短いパスの上限を表します。長いパスを受け取る領域には使用せず、
     *  @ref PLATFORM_LONG_PATH_WCHAR_COUNT を使用してください。
     */
    #define PLATFORM_PATH_WCHAR_COUNT 4096

    /**
     *  @brief          PLATFORM_PATH_SIZE の長さのパスを UTF-8 で格納できるバッファーの容量 [byte] (終端 NUL を含む) です。
     *                  Linux では PATH_MAX、Windows では MAX_PATH の 3 倍です。
     *
     *  Windows では、従来の短いパスの上限を表します。長いパスを受け取る領域には使用せず、
     *  @ref PLATFORM_LONG_PATH_UTF8_SIZE を使用してください。
     */
    #define PLATFORM_PATH_UTF8_SIZE 4096U

    /**
     *  @brief          拡張パスの要素数 [wchar_t] (終端 NUL を含む) です。wchar_t 配列の要素数に使います。
     *                  Linux では PATH_MAX、Windows では 32768 (UTF-16 の要素数) です。
     *
     *  Windows の拡張パス (`\\?\C:\...` のように、先頭に `\\?` の付くパス) が扱える長さの上限です。
     *  cplat のパスを受け取る API は、Windows でもこの長さまでのパスを扱います。
     *  UTF-8 のパスを受け取る領域の大きさには @ref PLATFORM_LONG_PATH_UTF8_SIZE を使用してください。\n
     *  この大きさの領域はヒープに確保し、スタックには置かないでください。
     */
    #define PLATFORM_LONG_PATH_WCHAR_COUNT 32768

    /**
     *  @brief          長いパスを UTF-8 で格納できるバッファーの容量 [byte] (終端 NUL を含む) です。
     *                  Linux では PATH_MAX、Windows では @ref PLATFORM_LONG_PATH_WCHAR_COUNT の 3 倍 (98304) です。
     *
     *  公開 API はパスを UTF-8 で受け渡すため、長いパスを受け取る領域の大きさには本マクロを使用します。
     *  既存の @ref PLATFORM_PATH_SIZE と @ref PLATFORM_PATH_UTF8_SIZE の組と同じ使い分けです。\n
     *  この大きさの領域はヒープに確保し、スタックには置かないでください。
     *  領域が足りない場合、パスを返す API は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。\n
     *  返すパスは、長さによらず、拡張パスの接頭辞 (`\\?\C:\...` の先頭の部分) を付けない `/` 区切りの形です。
     */
    #define PLATFORM_LONG_PATH_UTF8_SIZE 4096U
#else /* !DOXYGEN */
    #if defined(PLATFORM_LINUX)
        #include <limits.h>
        #define PLATFORM_PATH_SIZE             PATH_MAX
        #define PLATFORM_PATH_WCHAR_COUNT      PATH_MAX
        #define PLATFORM_PATH_UTF8_SIZE        (PATH_MAX * 1U)
        #define PLATFORM_LONG_PATH_WCHAR_COUNT PATH_MAX
        #define PLATFORM_LONG_PATH_UTF8_SIZE   (PATH_MAX * 1U)
    #elif defined(PLATFORM_WINDOWS)
        #include <cplat/base/windows_sdk.h>
        #define PLATFORM_PATH_SIZE             MAX_PATH
        #define PLATFORM_PATH_WCHAR_COUNT      MAX_PATH
        #define PLATFORM_PATH_UTF8_SIZE        (MAX_PATH * 3U)
        #define PLATFORM_LONG_PATH_WCHAR_COUNT 32768
        #define PLATFORM_LONG_PATH_UTF8_SIZE   (PLATFORM_LONG_PATH_WCHAR_COUNT * 3U)
    #endif /* PLATFORM_ */
#endif     /* DOXYGEN */

/**
 *  @ingroup        CPLAT_CRT
 *  @{
 */

/**
 *  @brief          ファイル パス区切り文字列。全プラットフォームで `"/"` に統一します。
 */
#define PLATFORM_PATH_SEP "/"
/**
 *  @brief          ファイル パス区切り文字 (char 型)。全プラットフォームで `'/'` に統一します。
 */
#define PLATFORM_PATH_SEP_CHR '/'

/**
 *  @brief          標準入出力を破棄する null device のパスです。
 *                  Linux では `"/dev/null"`、Windows では `"NUL"` です。
 */
#ifdef DOXYGEN
    #define PLATFORM_NULL_DEVICE_PATH "/dev/null"
#elif defined(PLATFORM_LINUX)
    #define PLATFORM_NULL_DEVICE_PATH "/dev/null"
#elif defined(PLATFORM_WINDOWS)
    #define PLATFORM_NULL_DEVICE_PATH "NUL"
#endif /* DOXYGEN */

/** @cond */
#define CPLAT_PATH_CONCAT_COUNT_IMPL(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, count, \
                                     ...) \
    count
#define CPLAT_PATH_CONCAT_COUNT(...) \
    CPLAT_PATH_CONCAT_COUNT_IMPL(__VA_ARGS__, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1)
/** @endcond */

/**
 *  @brief          パス断片を指定順にそのまま連結します。
 *
 *  @param[out]     path_out   連結結果の格納先。NULL を渡してはなりません。
 *  @param[in]      path_size  @p path_out のサイズ [byte]。0 を渡してはなりません。
 *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
 *                  エラー詳細を設定せず、返却しません。
 *                  NULL 以外を指定した場合、成功時は空の値を格納します。
 *  @param[in]      ...        連結する UTF-8 文字列断片。1 個以上 16 個以下を指定してください。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
 *
 *  断片は自動補正せず、そのまま連結されます。\n
 *  断片が 16 個を超える場合は cplat_path_concat_n() (または cplat_path_join_n()) を使用してください。\n
 *  パス区切り文字が必要な場合は @ref PLATFORM_PATH_SEP を明示的に指定してください。
 *
 *  @par            スレッド セーフ
 *  本マクロはスレッド セーフです。
 */
#define cplat_path_concat(path_out, path_size, detail_out, ...) \
    cplat_path_concat_n((path_out), (path_size), (detail_out), CPLAT_PATH_CONCAT_COUNT(__VA_ARGS__), __VA_ARGS__)

/**
 *  @brief          パス断片をパス区切り文字で自動補完しながら連結します。
 *
 *  @param[out]     path_out   連結結果の格納先。NULL を渡してはなりません。
 *  @param[in]      path_size  @p path_out のサイズ [byte]。0 を渡してはなりません。
 *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
 *                  エラー詳細を設定せず、返却しません。
 *                  NULL 以外を指定した場合、成功時は空の値を格納します。
 *  @param[in]      ...        連結する UTF-8 文字列断片。1 個以上 16 個以下を指定してください。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
 *
 *  cplat_path_concat() と異なり、断片間に @ref PLATFORM_PATH_SEP を自動的に補完します。\n
 *  断片が 16 個を超える場合は cplat_path_concat_n() (または cplat_path_join_n()) を使用してください。\n
 *  詳細は cplat_path_join_n() を参照してください。
 *
 *  @par            スレッド セーフ
 *  本マクロはスレッド セーフです。
 */
#define cplat_path_join(path_out, path_size, detail_out, ...) \
    cplat_path_join_n((path_out), (path_size), (detail_out), CPLAT_PATH_CONCAT_COUNT(__VA_ARGS__), __VA_ARGS__)

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          パスが絶対パスかを判定します。
     *  @param[in]      path  判定対象のパス (UTF-8)。NULL 可。
     *  @return         絶対パスであれば 1、相対パスまたは NULL または空文字列であれば 0 を返します。
     *
     *  ファイル システムにはアクセスしない純粋な文字列判定であり、パスが実在するかは確認しません。\n
     *  判定はビルドした OS の規則に従います。\n
     *  Linux では、先頭が `'/'` であれば絶対パスです。\n
     *  Windows では、次を絶対パスとして扱います。
     *  - `X:\...` または `X:/...` の形のドライブ付きパス (X は英字のドライブ文字)
     *  - `\\` または `//` で始まる UNC パス (拡張パスの `\\?\...` と `//?/...`、デバイスのパスの `\\.\...` を含む)
     *
     *  Windows で次のパスは絶対パスではありません。
     *  - `\foo` や `/foo` (現在のドライブのルートからの相対)
     *  - `C:foo` (ドライブ相対)
     *  - `C:` だけ (ドライブのみ)
     *  - 通常の相対パス
     *
     *  see: https://man7.org/linux/man-pages/man7/path_resolution.7.html (Linux)\n
     *  see: https://learn.microsoft.com/en-us/dotnet/standard/io/file-path-formats (Windows)
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_is_absolute(const char *path);

    /**
     *  @brief          パス文字列内の '\\' を '/' に正規化します (インプレース)。
     *  @param[in,out]  path  正規化対象のパス文字列 (UTF-8)。NULL を渡してはなりません。
     *  @return         path を返します (連鎖呼び出し用)。
     *
     *  環境変数や設定ファイルから読み取ったパスに Windows スタイルの '\\' が含まれる場合に
     *  使用します。\n
     *  本ライブラリが出力するパス (`path_out` 等) はすでに @ref PLATFORM_PATH_SEP (`"/"`) に
     *  正規化済みのため、本関数を呼び出す必要はありません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT char *CPLAT_API cplat_path_normalize_sep(char *path);

    /**
     *  @brief          パスを絶対化し、'.' と '..' を解消して返します。
     *  @param[out]     path_out    絶対化済みパス (UTF-8) の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size   @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      path        入力パス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_NOT_FOUND 、@ref CPLAT_ERR_UNKNOWN などの
     *                  共通結果コードを返します。
     *
     *  相対パスはカレント ディレクトリ基準で絶対化します。\n
     *  Linux では realpath() による symlink 解決を可能な範囲で試み、失敗した場合は
     *  '.' / '..' を解消した絶対パス文字列を返します。\n
     *  Linux では `'\\'` を通常文字として扱い、区切り文字へ変換しません。\n
     *  正規化用メモリを確保できない場合、@p detail_out に errno ドメインの `ENOMEM` を格納します。\n
     *  Windows では GetFullPathNameW() により絶対化し、返却値は常に
     *  @ref PLATFORM_PATH_SEP (`"/"`) 区切りへ正規化されます。\n
     *  Windows では、入力が `\\?\...` や `//?/...` の形の拡張パスの場合は、絶対化せず、拡張パスの接頭辞を除いた形で返します
     *  (`\\?\C:\dir` は `C:/dir`、`\\?\UNC\server\share` は `//server/share`)。結果は接頭辞のない `/` 区切りの形です。\n
     *  Windows では、結果が @p path_size に収まらない場合だけ @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *  入力または結果が UTF-16 で @ref PLATFORM_LONG_PATH_WCHAR_COUNT 文字 (終端を含む) を超える場合も同じです。
     *  入力が不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING と詳細 EILSEQ を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_get_full(char *path_out, size_t path_size, cplat_error *detail_out,
                                                   const char *path);

    /**
     *  @brief          2 つのパスを、絶対パスにしてから文字列として比べます。
     *  @param[in]      lhs        比較対象の 1 つ目のパス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @param[in]      rhs        比較対象の 2 つ目のパス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @param[out]     equal_out  一致時は 1、不一致時は 0 の格納先。NULL を渡してはなりません。
     *                             戻り値が @ref CPLAT_OK の場合のみ有効です。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  内部でそれぞれのパスに対して cplat_path_get_full() を呼び、絶対化と
     *  '.' / '..' の解消 (Windows では区切り文字の正規化も) を行ったうえで比較します。\n
     *  Linux では `'\\'` を通常文字として扱います。\n
     *  Windows では、UTF-16 へ変換し、OS の大文字の表で大文字と小文字を区別せずに比べます
     *  (CompareStringOrdinal。言語の規則による同一視は行いません)。\n
     *  Linux では、絶対化と正規化の後、realpath() が成功した場合はリンクを解決したパス、
     *  失敗した場合は正規化済みの絶対パスを、バイト列の完全一致で比べます。\n
     *  Windows ではシンボリック リンクを解決しません。両方の OS でハード リンクによる同一性は
     *  判定しません。Windows のディレクトリごとの大文字と小文字の区別の設定と、
     *  ファイル システムが持つ大文字の表との違いは考慮しません。\n
     *  本関数はパスの文字列を比べ、ファイル システムの実体は調べません。2 つのパスが同じ実体を指すか
     *  (ハード リンクや別の表記のパスを含む) を判定する場合は、cplat_path_is_same_file() を使用してください。\n
     *  Windows でも、@ref PLATFORM_LONG_PATH_WCHAR_COUNT 文字 (終端を含む) までのパスを扱います。
     *  絶対化した結果が内部の領域に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *  どちらかの入力が不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING と詳細 EILSEQ を返します。\n
     *  失敗した場合、@p equal_out は変更しません。
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringordinal
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_equal(const char *lhs, const char *rhs, int *equal_out,
                                                cplat_error *detail_out);

    /**
     *  @brief          2 つのパスが、同じファイル システムの実体を指すかを判定します。
     *  @param[in]      lhs        比較対象の 1 つ目のパス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @param[in]      rhs        比較対象の 2 つ目のパス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @param[out]     same_out   同じ実体を指す場合は 1、異なる場合は 0 の格納先。NULL を渡してはなりません。
     *                             戻り値が @ref CPLAT_OK の場合のみ有効です。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  パスの文字列ではなく、OS のファイルの識別子で比べます。cplat_path_equal() と異なり、
     *  ハード リンクや、別の表記のパス (相対パスと絶対パス、Windows の大文字と小文字の違いなど) が
     *  同じ実体を指す場合も 1 を格納します。\n
     *  Linux では stat() の `st_dev` と `st_ino`、Windows では GetFileInformationByHandleEx() の
     *  `FileIdInfo` (ボリュームのシリアル番号と 128 ビットのファイル識別子) を比べます。\n
     *  シンボリック リンクは解決し、リンク先の実体で比べます。ディレクトリも比べられます。\n
     *  どちらかのパスが存在しない場合は、@ref CPLAT_OK を返し、@p same_out に 0 を格納します。
     *  Linux の `ENOENT` と `ENOTDIR`、Windows の `ERROR_FILE_NOT_FOUND` と `ERROR_PATH_NOT_FOUND` を、
     *  存在しないものとして扱います。\n
     *  Windows では、アクセス権 0 (属性の照会だけ)、`FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE`、
     *  `FILE_FLAG_BACKUP_SEMANTICS` で一時的に開くため、他プロセスが開いているファイルとディレクトリも比べられます。\n
     *  Windows でも、@ref PLATFORM_LONG_PATH_WCHAR_COUNT 文字 (終端を含む) までの入力を扱います。
     *  入力がそれを超える場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *  どちらかの入力が不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING と詳細 EILSEQ を返します。\n
     *  OS の照会の失敗は、権限の拒否を @ref CPLAT_ERR_PERMISSION_DENIED 、パスの長さの超過を
     *  @ref CPLAT_ERR_BUFFER_TOO_SMALL 、メモリ不足を @ref CPLAT_ERR_OUT_OF_MEMORY 、それ以外を
     *  @ref CPLAT_ERR_UNKNOWN として返し、OS のエラー値を @p detail_out に格納します。\n
     *  失敗した場合、@p same_out は変更しません。
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_info
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_is_same_file(const char *lhs, const char *rhs, int *same_out,
                                                       cplat_error *detail_out);

    /**
     *  @brief          ディスクの容量と空き容量です。
     *
     *  Windows で、ユーザーごとの割り当て (クォータ) がある場合は、`total_size` が割り当ての大きさになります。
     */
    typedef struct cplat_disk_space
    {
        uint64_t total_size;     /**< 全体の容量 [byte]。 */
        uint64_t free_size;      /**< 空き容量 [byte]。 */
        uint64_t available_size; /**< 呼び出したユーザーが使える空き容量 [byte]。 */
    } cplat_disk_space;

    /**
     *  @brief          パスがあるディスクの容量と空き容量を取得します。
     *  @param[in]      path        既存のファイルまたはディレクトリのパス (UTF-8)。NULL または空文字列を渡してはなりません。
     *  @param[out]     space_out   結果の格納先。NULL を渡してはなりません。失敗した場合は書き換えません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @retval         CPLAT_OK                    取得しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  引数が不正です。
     *  @retval         CPLAT_ERR_NOT_FOUND         パスが存在しません。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED パスを調べる権限がありません。
     *  @return         上記以外の失敗時は、結果コードを返します。
     *
     *  書き込む前に空きを確かめる場合は、`available_size` を使用してください。
     *  取得した後に、ほかの処理が空き容量を変えることがあります。書き込みの失敗は、別に検査してください。
     *
     *  Table: 空き容量の取得の方式
     *
     *  | 項目 | Linux | Windows |
     *  | --- | --- | --- |
     *  | 使う関数 | `statvfs()` | `GetDiskFreeSpaceExW()` |
     *  | ファイルを指定した場合 | そのファイルがあるファイル システムを調べます。 | ファイルを置いたディレクトリで調べます。 |
     *  | ファイルを指すシンボリック リンク | リンク先のファイルで調べます。 | リンクを置いたディレクトリで調べます。 |
     *
     *  Linux で、容量が 64 ビットに収まらない場合は `UINT64_MAX` を格納します。
     *  see: https://man7.org/linux/man-pages/man3/statvfs.3.html
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_get_disk_space(const char *path, cplat_disk_space *space_out,
                                                         cplat_error *detail_out);

    /**
     *  @brief          プラットフォームの一時ディレクトリのパスを取得します。
     *  @param[out]     path_out    一時ディレクトリの絶対パス (UTF-8) の格納先。
     *                              末尾パス区切り文字 (@ref PLATFORM_PATH_SEP_CHR) は付きません。
     *                              NULL を渡してはなりません。
     *  @param[in]      path_size   @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  Linux 環境では環境変数 `TMPDIR` を参照し、未設定または空の場合は `"/tmp"` を使用します。\n
     *  Windows 環境では `GetTempPath2W()` が利用できる場合は `GetTempPath2W()`、利用できない場合は
     *  `GetTempPathW()` で取得したパスを UTF-8 に変換して使用します。\n
     *  `GetTempPath2W()` がある Windows で SYSTEM アカウントのプロセスとして実行する場合、
     *  一時ディレクトリは環境変数 `SystemTemp` の値、未設定時は既定のシステム用一時ディレクトリ
     *  (`C:\\Windows\\SystemTemp`) になります。SYSTEM 以外のアカウント (管理者へ昇格した通常の利用者の
     *  プロセスを含む) は `GetTempPathW()` と同じ規則に従います。\n
     *  ただし、環境変数 `TMP` (未設定または空なら `TEMP`) の完全なパスが、末尾の区切りを含めて
     *  262 文字以上の場合は、OS の関数を呼ばずにそのパスを使います。長いパスを宣言したプロセスでは、
     *  この場合に OS の関数が戻らないためです。このとき SYSTEM アカウントのプロセスでも、
     *  `SystemTemp` ではなく `TMP` (または `TEMP`) の値を使います。\n
     *  不正な UTF-8 または UTF-16 が変換境界で検出された場合は、置換せず @ref CPLAT_ERR_INVALID_ENCODING を返します。\n
     *  出力パスは常に @ref PLATFORM_PATH_SEP (`"/"`) 区切りで正規化されており、末尾の区切り文字は含まれません。\n
     *  ファイル パスを構築する際は @ref PLATFORM_PATH_SEP を挟んでください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では環境変数 `TMPDIR`、Windows 環境では `TMP` と `TEMP` を参照します。\n
     *  他スレッドが環境変数を同時に変更しない場合は、同時に実行できます。\n
     *  他スレッドが同時に環境変数を変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_get_temp_dir(char *path_out, size_t path_size, cplat_error *detail_out);

    /**
     *  @brief          パス断片を指定順にそのまま連結します。
     *  @param[out]     path_out    連結結果の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size   @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      part_count  連結する断片数。1 以上を渡してください。
     *  @param[in]      ...         連結する UTF-8 文字列断片。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  断片は自動補正せず、そのまま連結されます。\n
     *  いずれかの断片が NULL、または @p part_count が 0 の場合は @ref CPLAT_ERR_INVALID_ARGUMENT (詳細 `EINVAL`) を返します。\n
     *  結果が @p path_out に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL (詳細 `ENAMETOOLONG`) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_concat_n(char *path_out, size_t path_size, cplat_error *detail_out,
                                                   size_t part_count, ...);

    /**
     *  @brief          パス断片を指定順にそのまま連結します (`cplat_path_concat_n` の `va_list` 版)。
     *  @param[out]     path_out    連結結果の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size   @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      part_count  連結する断片数。1 以上を渡してください。
     *  @param[in]      args        連結する UTF-8 文字列断片の引数リスト。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vpath_concat_n(char *path_out, size_t path_size, cplat_error *detail_out,
                                                    size_t part_count, va_list args);

    /**
     *  @brief          パスのベース名 (最後のセパレータの次の位置) を指すポインターを返します。
     *  @param[in]      path  対象パス (UTF-8)。NULL 可。
     *  @return         @p path 内のベース名先頭を指すポインター。
     *
     *  GNU basename() 相当の非破壊動作です。@p path 内を指すポインターを返すため、
     *  複製やバッファーは必要ありません。\n
     *  セパレータが見つからない場合は @p path 自身を返します。\n
     *  末尾がセパレータの場合は終端 `'\0'` を指す空文字列を返します
     *  (例: `"/opt/bin/"` → `""`)。\n
     *  @p path が NULL の場合は NULL を返します。\n
     *  本関数は `'\\'` もセパレータとして扱います。詳細は本ヘッダー冒頭の
     *  「basename / dirname / extension 系の例外」を参照してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_path_basename(const char *path);

    /**
     *  @brief          パスの親ディレクトリ部分を取得します。
     *  @param[out]     path_out   親ディレクトリ パス (UTF-8) の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size  @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      path       入力パス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  POSIX dirname() 相当の規約で親ディレクトリ部分を求めます。\n
     *  末尾のセパレータ群を除去したうえで、最後のセパレータより前を返します。\n
     *  セパレータが見つからない場合は `"."` を返します。\n
     *  ルート (`"/"`) や `"/name"` のようにセパレータより前が空になる場合は `"/"` を返します。\n
     *  出力は常に @ref PLATFORM_PATH_SEP (`"/"`) 区切りに正規化されます。\n
     *  本関数は `'\\'` もセパレータとして扱います。詳細は本ヘッダー冒頭の
     *  「basename / dirname / extension 系の例外」を参照してください。\n
     *  いずれかの引数が不正な場合は @ref CPLAT_ERR_INVALID_ARGUMENT (詳細 `EINVAL`)、
     *  結果が @p path_out に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL (詳細 `ENAMETOOLONG`) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_dirname(char *path_out, size_t path_size, cplat_error *detail_out,
                                                  const char *path);

    /**
     *  @brief          パスの拡張子 (ドット込み) を指すポインターを返します。
     *  @param[in]      path  対象パス (UTF-8)。NULL 可。
     *  @return         @p path 内の拡張子 (先頭の `'.'` を含む) を指すポインター。
     *
     *  ベース名部分のみを対象に、最後の `'.'` 以降を拡張子として返します
     *  (例: `"a/b.tar.gz"` → `".gz"`)。\n
     *  ベース名の先頭文字が `'.'` の場合 (ドットファイル、例: `".bashrc"`) はそのドットを
     *  拡張子とみなしません。\n
     *  拡張子が見つからない場合は @p path の終端 (`'\0'` を指す空文字列) を返します。\n
     *  @p path が NULL の場合は NULL を返します。\n
     *  本関数は `'\\'` もセパレータとして扱います。詳細は本ヘッダー冒頭の
     *  「basename / dirname / extension 系の例外」を参照してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_path_extension(const char *path);

    /**
     *  @brief          パスから拡張子を除いた文字列を取得します。
     *  @param[out]     path_out   拡張子を除いたパス (UTF-8) の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size  @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      path       入力パス (UTF-8)。NULL および空文字は渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  cplat_path_extension() が返す拡張子部分を除いて @p path を @p path_out へ
     *  コピーします。\n
     *  拡張子が見つからない場合は @p path をそのままコピーします。\n
     *  本関数は `'\\'` もセパレータとして扱います。詳細は本ヘッダー冒頭の
     *  「basename / dirname / extension 系の例外」を参照してください。\n
     *  いずれかの引数が不正な場合は @ref CPLAT_ERR_INVALID_ARGUMENT (詳細 `EINVAL`)、
     *  結果が @p path_out に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL (詳細 `ENAMETOOLONG`) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_strip_extension(char *path_out, size_t path_size, cplat_error *detail_out,
                                                          const char *path);

    /**
     *  @brief          パス断片をパス区切り文字で自動補完しながら連結します。
     *  @param[out]     path_out    連結結果の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size   @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      part_count  連結する断片数。1 以上を渡してください。
     *  @param[in]      ...         連結する UTF-8 文字列断片。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  隣り合う非空断片の境界 (前の断片の末尾と次の断片の先頭) に区切りがない場合は
     *  @ref PLATFORM_PATH_SEP_CHR を 1 つ補完し、両側が区切りの場合は次の断片の先頭の区切りを
     *  1 文字除いて連結します
     *  (例: `"a/"` + `"/b"` → `"a/b"`、`"a"` + `"b"` → `"a/b"`)。\n
     *  境界で区切りとみなす文字は、Linux では `'/'` だけ、Windows では `'/'` と `'\\'` の両方です。
     *  Linux では `'\\'` を通常の文字として扱います
     *  (例: 文字列リテラルの表記で `a\\` と `b` を連結した結果は、実際の文字で Linux では `a\/b`、Windows では
     *  `a\b` です)。\n
     *  補完する区切りは、どちらの OS でも @ref PLATFORM_PATH_SEP_CHR (`'/'`) です。\n
     *  空文字列の断片は結合対象から除外されます。\n
     *  先頭断片が `'/'` から始まる場合、その絶対パスとしての性質は保持されます。\n
     *  断片の途中にある連続セパレータや `'\\'` は正規化しません。必要な場合は
     *  事前に cplat_path_normalize_sep() を適用してください。\n
     *  いずれかの断片が NULL、または @p part_count が 0 の場合は @ref CPLAT_ERR_INVALID_ARGUMENT (詳細 `EINVAL`) を返します。\n
     *  結果が @p path_out に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL (詳細 `ENAMETOOLONG`) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_path_join_n(char *path_out, size_t path_size, cplat_error *detail_out,
                                                 size_t part_count, ...);

    /**
     *  @brief          パス断片をパス区切り文字で自動補完しながら連結します (`cplat_path_join_n` の `va_list` 版)。
     *  @param[out]     path_out    連結結果の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size   @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      part_count  連結する断片数。1 以上を渡してください。
     *  @param[in]      args        連結する UTF-8 文字列断片の引数リスト。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vpath_join_n(char *path_out, size_t path_size, cplat_error *detail_out,
                                                  size_t part_count, va_list args);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CRT_PATH_H */
