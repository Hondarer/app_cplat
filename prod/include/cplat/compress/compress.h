/**
 *******************************************************************************
 *  @file           compress.h
 *  @brief          データを圧縮および展開する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/03/05
 *  @version        1.0.0
 *
 *  Linux と Windows で app/zlib の deflate/inflate を使用します。\n
 *  raw DEFLATE (windowBits = -15) と元サイズを組み合わせ、両 OS で同じ形式を扱います。
 *
 *  圧縮ペイロードのフォーマット:
    @code
    [元サイズ: uint64_t (ネットワークバイトオーダー)] [raw DEFLATE データ]
    @endcode
 *
 *  扱える展開後の長さは @ref CPLAT_COMPRESS_MAX_UNCOMPRESSED_SIZE 以下です。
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

#ifndef COMPRESS_H
#define COMPRESS_H

#include <assert.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <stddef.h>
#include <stdint.h>

/**
 *  @ingroup        CPLAT_COMPRESS
 *  @{
 */

/** @brief 圧縮ペイロード先頭に付加する展開後長さフィールドのバイト数です。 */
#define CPLAT_COMPRESS_HEADER_SIZE 8U

static_assert(sizeof(uint64_t) == CPLAT_COMPRESS_HEADER_SIZE, "cplat: header must hold a 64-bit length");

/** @brief 圧縮および展開が扱う展開後長さの上限 [byte] です。4 [GiB] 未満です。 */
#define CPLAT_COMPRESS_MAX_UNCOMPRESSED_SIZE UINT32_MAX

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          データを圧縮します。
     *  @param[out]     dst      圧縮後データを格納するバッファー。NULL を渡してはなりません。
     *                           先頭 8 [byte] に元サイズ (NBO) が書き込まれます。
     *  @param[in,out]  dst_size NULL を渡してはなりません。\n
     *                           入力: @p dst のバッファー サイズ [byte]。@ref CPLAT_COMPRESS_HEADER_SIZE + 1 [byte] 以上を指定します。\n
     *                           出力: 書き込んだバイト数 [byte]。
     *  @param[in]      src      圧縮前データへのポインター。NULL を渡してはなりません。
     *  @param[in]      src_size 圧縮前データのバイト数。
     *                           1 以上 @ref CPLAT_COMPRESS_MAX_UNCOMPRESSED_SIZE 以下で指定します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  zlib の初期化または処理中のメモリ不足は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。
     *
     *  @note           成功時だけ @p dst_size を更新します。
     *                  失敗時は @p dst にヘッダーや途中結果が書き込まれ得るため、出力内容は使用できません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_compress(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size);

    /**
     *  @brief          圧縮データを展開します。
     *  @param[out]     dst      展開後データを格納するバッファー。NULL を渡してはなりません。
     *  @param[in,out]  dst_size NULL を渡してはなりません。\n
     *                           入力: @p dst のバッファー サイズ [byte]。\n
     *                           出力: 書き込んだバイト数 [byte]。
     *  @param[in]      src      圧縮後データへのポインター (先頭 8 [byte] は元サイズ)。NULL を渡してはなりません。
     *  @param[in]      src_size 圧縮後データのバイト数 (ヘッダーを含む)。
     *                           @ref CPLAT_COMPRESS_HEADER_SIZE より大きい値を指定します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_CORRUPT_DATA 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  zlib の初期化または処理中のメモリ不足は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。
     *
     *  @note           不正または途中で切れたストリーム、宣言長と実際の展開長の不一致は
     *                  CPLAT_ERR_CORRUPT_DATA を返します。宣言長を超えて dst へ書き込みません。
     *                  成功時だけ dst_size を更新します。失敗時の出力内容は使用できません。
     *                  ストリーム終端後の付加バイトは許可します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_decompress(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* COMPRESS_H */
