/**
 *******************************************************************************
 *  @file           stdio_internal.h
 *  @brief          行の読み取りに使う内部関数を宣言します。
 *******************************************************************************
 */

#ifndef CPLAT_CRT_STDIO_INTERNAL_H
#define CPLAT_CRT_STDIO_INTERNAL_H

#include <cplat/crt/stdio.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          BOM の除去と行数の更新を指定して 1 行を読みます。
     *  @param[in,out]  buffer     初期化済みの行の領域。NULL は指定できません。
     *  @param[in]      stream     入力ストリーム。NULL は指定できません。
     *  @param[in]      max_bytes  終端を含む上限 [byte]。0 は既定値です。
     *  @param[in]      strip_bom  0 以外の場合、最初の行の BOM を除去します。
     *  @param[in]      count_line 0 以外の場合、取得または読み捨てた行を数えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定できます。
     *  @return         cplat_line_buffer_read と同じ結果コードを返します。
     *  @par            スレッド セーフ
     *  異なるストリームと領域に対して同時に実行できます。
     */
    int cplat_internal_line_buffer_read(cplat_line_buffer *buffer, FILE *stream, size_t max_bytes, int strip_bom,
                                        int count_line, cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_CRT_STDIO_INTERNAL_H */
