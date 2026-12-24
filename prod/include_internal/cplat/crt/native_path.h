/**
 *******************************************************************************
 *  @file           native_path.h
 *  @brief          UTF-8 のパスを OS へ渡す形へ変える内部 API を宣言します。
 *
 *  Windows で、UTF-8 のパスを Win32 の API と CRT のワイド文字の関数へ渡す形へ変える共通の変換と、
 *  OS から受け取ったパスを通常の形の UTF-8 へ戻す変換を提供します。\n
 *  cplat のパスを扱う箇所は、パスを OS へ渡す前に、この変換を通します。
 *
 *  **変換の規則**
 *
 *  1. UTF-8 を、必要な長さを動的に確保して UTF-16 へ変えます。不正な UTF-8 は置換せず、失敗を返します。
 *  2. 入力が拡張パスまたはデバイスのパス (`\\?\...`、`\\.\...`、`//?/...`、`//./...` の形。区切りはどちらでもよい) の場合は、
 *     区切りをバックスラッシュへそろえ、絶対パスにせずにそのまま使います。
 *  3. それ以外の場合は、`GetFullPathNameW()` で必要な長さを照会して絶対パスにします。
 *  4. 絶対パスの長さ (終端を含まない文字数) が `CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD` 未満の場合は、
 *     入力を変えずに渡します。
 *  5. しきい値以上の場合は、絶対パスに接頭辞を付けます。ドライブのパスは `\\?\C:\...`、
 *     共有のパスは `\\?\UNC\server\share\...` にします。
 *
 *  Table: 接頭辞を付ける条件
 *
 *  | 絶対パスの長さ | OS へ渡すパス |
 *  | --- | --- |
 *  | 247 文字以下 | 入力のまま |
 *  | 248 文字以上 | 拡張パス (`\\?\C:\...` または `\\?\UNC\server\share\...`) の形の絶対パス |
 *
 *  - しきい値は、ファイルとディレクトリで同じです。操作の種類で分けません。
 *  - プロセスが長いパスを使えるか (マニフェストとレジストリの値) によって、経路を変えません。
 *  - 空文字列は、絶対パスにせず、そのまま OS へ渡します。
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_CRT_NATIVE_PATH_INTERNAL_H
#define CPLAT_CRT_NATIVE_PATH_INTERNAL_H

#include <cplat/base/error.h>
#include <cplat/base/platform.h>

#include <stddef.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_WINDOWS */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

#if defined(PLATFORM_WINDOWS)

    /**
     *  接頭辞を付ける、絶対パスの長さ (終端を含まない) [wchar_t] のしきい値です。
     *
     *  248 文字は、Windows がディレクトリの作成で課す上限 (`MAX_PATH` から 12 を引いた値) です。
     *  この値を一律に使うと、ディレクトリの作成の上限を満たしたうえで、長さの境界が 1 つになります。
     *  see: https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation
     */
    #define CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD 248U

    /**
     *  @brief          UTF-8 のパスを、Win32 の API へ渡す形のワイド文字列へ変えます (Windows だけ)。
     *  @param[in]      utf8_path  変換元のパス (UTF-8、NUL 終端)。区切りは `/` とバックスラッシュのどちらでもかまいません。
     *  @param[out]     wpath_out  変換したパス (NUL 終端) の格納先。成功時は cplat_free で解放します。
     *                             失敗時は NULL を格納します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         成功時は CPLAT_OK を返します。失敗時は、引数の誤り、不正な文字コード、メモリ不足、
     *                  長さの超過 (ENAMETOOLONG)、`GetFullPathNameW()` の失敗に対応する結果コードを返し、
     *                  原因を @p detail_out へ記録します。
     *
     *  変換の規則は、このヘッダーの説明を参照してください。\n
     *  結果の長さが @ref PLATFORM_LONG_PATH_WCHAR_COUNT (終端を含む) を超える場合は ENAMETOOLONG で失敗します。\n
     *  パスは `CreateFileW()`、`MoveFileExW()`、`DeleteFileW()` と、CRT のワイド文字の関数 (`_wfsopen()`、
     *  `_wsopen_s()`、`_waccess()`、`_wstat64()`、`_wmkdir()`、`_wrmdir()`、`_wremove()`) へそのまま渡せます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    int cplat_internal_native_path_from_utf8(const char *utf8_path, wchar_t **wpath_out, cplat_error *detail_out);

    /**
     *  @brief          UTF-8 のパスを、接頭辞を付けない絶対パスのワイド文字列へ変えます (Windows だけ)。
     *  @param[in]      utf8_path  変換元のパス (UTF-8、NUL 終端)。空文字列を渡してはなりません。
     *  @param[out]     wpath_out  変換したパス (NUL 終端) の格納先。成功時は cplat_free で解放します。
     *                             失敗時は NULL を格納します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         成功時は CPLAT_OK を返します。失敗時は、引数の誤り、不正な文字コード、メモリ不足、
     *                  長さの超過 (ENAMETOOLONG)、`GetFullPathNameW()` の失敗に対応する結果コードを返し、
     *                  原因を @p detail_out へ記録します。
     *
     *  変換の規則の手順 1 から 3 だけを行い、手順 4 と 5 の接頭辞は付けません。
     *  拡張パスとデバイスのパスは、区切りをバックスラッシュへそろえるだけで、絶対化しません。\n
     *  結果は cplat_internal_native_path_to_utf8() で通常の形の UTF-8 へ戻せます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    int cplat_internal_full_path_from_utf8(const char *utf8_path, wchar_t **wpath_out, cplat_error *detail_out);

    /**
     *  @brief          OS から受け取ったパスを、通常の形の UTF-8 へ変えます (Windows だけ)。
     *  @param[out]     dest       変換先。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest の大きさ [byte]。終端 NUL を含みます。
     *  @param[out]     count_out  書いたバイト数 (終端 NUL を含む) の格納先。NULL 可。
     *  @param[in]      wpath      変換元のパス (UTF-16、NUL 終端)。
     *  @return         成功時は CPLAT_OK を返します。失敗時は、変換の失敗に対応する結果コードを返します。
     *                  @p dest に収まらない場合は CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  `\\?\UNC\server\share` は `//server/share` へ、`\\?\C:\dir` は `C:/dir` へ、接頭辞を除いて戻します。
     *  それ以外の接頭辞 (`\\.\...` など) は戻さず、そのまま変換します。\n
     *  区切りのバックスラッシュは `/` へそろえます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    int cplat_internal_native_path_to_utf8(char *dest, size_t dest_size, size_t *count_out, const wchar_t *wpath);

#endif /* PLATFORM_WINDOWS */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_CRT_NATIVE_PATH_INTERNAL_H */
