/**
 *******************************************************************************
 *  @file           utf8.h
 *  @brief          UTF-8 文字列の境界処理を行う内部 API を提供します。
 *
 *  切り詰め時に多バイト文字の途中で切れない位置を求める内部共有関数と、
 *  バイト列が UTF-8 として正しいかを検査する内部共有関数を提供します。
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_CRT_UTF8_INTERNAL_H
#define CPLAT_CRT_UTF8_INTERNAL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          UTF-8 の文字境界で切り詰めた長さを返します。
     *  @param[in]      text  対象の UTF-8 バイト列です。NULL を渡した場合は 0 を返します。
     *  @param[in]      len   検査対象の長さ [byte] です。
     *  @return         末尾の不完全な UTF-8 多バイト文字を除いた長さ [byte] を返します。
     *
     *  長さ @p len の末尾から最大 3 [byte] の後続バイト (`10xxxxxx`) をさかのぼり、
     *  直前の先頭バイトが示す文字バイト長 (2、3、または 4 [byte]) に満たない場合に、
     *  その先頭バイトの直前までの長さを返します。\n
     *  先頭バイトがない孤立した後続バイトの並びなど、UTF-8 として不正な並びは変更せず @p len を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    size_t cplat_internal_utf8_trimmed_length(const char *text, size_t len);

    /**
     *  @brief          バイト列が UTF-8 として正しい並びかを判定します。
     *  @param[in]      text  対象のバイト列です。NUL 終端は要りません。NULL を渡した場合は 0 を返します。
     *  @param[in]      len   検査対象の長さ [byte] です。0 の場合は、@p text が NULL でなければ 1 を返します。
     *  @return         先頭から @p len [byte] がすべて正しい UTF-8 の並びなら 1、そうでなければ 0 を返します。
     *
     *  Unicode の Table 3-7 (Well-Formed UTF-8 Byte Sequences) に沿って、先頭から 1 バイトずつ判定します。\n
     *  次の並びを不正とします。
     *  - 過長な表現 (先頭バイト `C0`、`C1`、`E0` の後の `80`-`9F`、`F0` の後の `80`-`8F`)
     *  - サロゲート (`ED` の後の `A0`-`BF`)
     *  - `U+10FFFF` を超える値 (`F4` の後の `90`-`BF`、先頭バイト `F5`-`FF`)
     *  - 先頭バイトのない単独の後続バイト (`80`-`BF`)
     *  - 後続バイトが足りない並び (@p len の末尾で途切れた並びを含む)
     *
     *  Windows の MultiByteToWideChar() に MB_ERR_INVALID_CHARS を指定した変換と同じ基準です。\n
     *  NUL (`00`) は 1 [byte] の正しい文字として扱います。
     *
     *  see: https://www.unicode.org/versions/latest/core-spec/chapter-3/ (Table 3-7)
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    int cplat_internal_utf8_is_valid(const char *text, size_t len);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_CRT_UTF8_INTERNAL_H */
