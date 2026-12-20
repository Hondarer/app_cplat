/**
 *******************************************************************************
 *  @file           crypto.h
 *  @brief          鍵の導出とデータの暗号化および復号を行う API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/03/12
 *  @version        1.0.0
 *
 *  プラットフォームごとに異なる暗号 API を共通インターフェイスで抽象化します。\n
 *
 *  Table: プラットフォーム別の暗号ライブラリとアルゴリズム
 *
 *  | OS      | 使用ライブラリ                                           | アルゴリズム    |
 *  | ------- | -------------------------------------------------------- | --------------- |
 *  | Linux   | OpenSSL (libcrypto) EVP_aes_256_gcm() / EVP_sha256() / EVP_MAC | AES-256-GCM / SHA-256 / HKDF-SHA-256 |
 *  | Windows | CNG (BCrypt) BCRYPT_AES_ALGORITHM / BCRYPT_SHA256_ALGORITHM | AES-256-GCM / SHA-256 / HKDF-SHA-256 |
 *
 *  暗号化ペイロードのフォーマット:
    @code
    [暗号文: src_size バイト] [GCM 認証タグ: CPLAT_CRYPTO_TAG_SIZE バイト]
    @endcode
 *
 *  ノンス構成 (12 [byte]):
    @code
    [session_id: 4B NBO] [seq_num: 4B NBO] [padding: 4B 0x00]
    @endcode
 *
 *  追加認証データ (AAD): 呼び出し元が任意のバイト列を指定可能。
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

#ifndef CRYPTO_H
#define CRYPTO_H

#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <stddef.h>
#include <stdint.h>

/**
 *  @ingroup        CPLAT_CRYPTO
 *  @{
 */

#define CPLAT_CRYPTO_KEY_SIZE   32U /**< AES-256-GCM 鍵サイズ [byte]。 */
#define CPLAT_CRYPTO_NONCE_SIZE 12U /**< AES-256-GCM ノンス サイズ [byte]。 */
#define CPLAT_CRYPTO_TAG_SIZE   16U /**< AES-256-GCM 認証タグ サイズ [byte]。暗号文の直後に付加する。 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          AES-256-GCM でデータを暗号化します。
     *  @param[out]     dst      暗号化後データを格納するバッファー。NULL を渡してはなりません。\n
     *                           内容: [暗号文: src_size バイト][GCM タグ: CPLAT_CRYPTO_TAG_SIZE バイト]\n
     *                           dst == src の in-place 暗号化も可能。
     *  @param[in,out]  dst_size 入力: dst のバッファー サイズ (>= src_size + CPLAT_CRYPTO_TAG_SIZE)。NULL を渡してはなりません。\n
     *                           出力: 書き込んだバイト数 (= src_size + CPLAT_CRYPTO_TAG_SIZE)。
     *  @param[in]      src      平文データへのポインター。@p src_size が 0 の場合のみ NULL 可。
     *  @param[in]      src_size 平文データのバイト数。
     *  @param[in]      key      AES-256 鍵 (CPLAT_CRYPTO_KEY_SIZE バイト)。NULL を渡してはなりません。
     *  @param[in]      nonce    ノンス (CPLAT_CRYPTO_NONCE_SIZE バイト)。NULL を渡してはなりません。
     *  @param[in]      aad      追加認証データへのポインター。NULL の場合は AAD なし。
     *  @param[in]      aad_size AAD のバイト数。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @note           成功時だけ dst_size を更新します (@ref CPLAT_ERR_BUFFER_TOO_SMALL を含む失敗時は変更しません)。
     *                  本文と非 NULL の AAD は INT_MAX [byte] 以下です。
     *                  NULL の AAD では長さを無視します。範囲外は CPLAT_ERR_OUT_OF_RANGE を返し、出力を変更しません。
     *
     *  @attention      Windows の実装は、CNG のハンドルの解放に失敗した場合にプロセスを異常終了させます。
     *                  解放の失敗は内部状態の破壊を示し、続行すると鍵のデータがメモリに残る可能性があるためです。
     *                  Linux の実装は、OpenSSL の解放関数が失敗を返さないため、異常終了しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_crypto_encrypt(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size,
                                                    const uint8_t *key, const uint8_t *nonce, const uint8_t *aad,
                                                    size_t aad_size);

    /**
     *  @brief          AES-256-GCM でデータを復号し、認証タグを検証します。
     *  @param[out]     dst      復号後データを格納するバッファー。
     *  @param[in,out]  dst_size 入力: dst のバッファー サイズ (>= src_size - CPLAT_CRYPTO_TAG_SIZE)。\n
     *                           出力: 書き込んだバイト数 (= src_size - CPLAT_CRYPTO_TAG_SIZE)。
     *  @param[in]      src      暗号化データへのポインター。\n
     *                           内容: [暗号文: src_size - CPLAT_CRYPTO_TAG_SIZE バイト][GCM タグ: CPLAT_CRYPTO_TAG_SIZE バイト]
     *  @param[in]      src_size 暗号化データのバイト数 (タグを含む)。>= CPLAT_CRYPTO_TAG_SIZE。
     *  @param[in]      key      AES-256 鍵 (CPLAT_CRYPTO_KEY_SIZE バイト)。
     *  @param[in]      nonce    ノンス (CPLAT_CRYPTO_NONCE_SIZE バイト)。
     *  @param[in]      aad      追加認証データへのポインター。NULL の場合は AAD なし。
     *  @param[in]      aad_size AAD のバイト数。
     *  @return         @ref CPLAT_OK (認証タグ検証 OK)、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_AUTHENTICATION_FAILED (認証タグ不一致)、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @note           認証に失敗した出力は平文として使用できません。成功時だけ dst_size を更新します。
     *                  タグを除いた本文と非 NULL の AAD は INT_MAX [byte] 以下です。
     *                  NULL の AAD では長さを無視します。範囲外は CPLAT_ERR_OUT_OF_RANGE を返し、出力を変更しません。
     *
     *  @attention      Windows の実装は、CNG のハンドルの解放に失敗した場合にプロセスを異常終了させます。
     *                  解放の失敗は内部状態の破壊を示し、続行すると鍵のデータがメモリに残る可能性があるためです。
     *                  Linux の実装は、OpenSSL の解放関数が失敗を返さないため、異常終了しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_crypto_decrypt(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size,
                                                    const uint8_t *key, const uint8_t *nonce, const uint8_t *aad,
                                                    size_t aad_size);

    /**
     *  @brief          任意のパスフレーズを SHA-256 ハッシュにより AES-256 鍵に変換します。
     *
     *  入力バイト列の SHA-256 ダイジェストをそのまま鍵として使用します。\n
     *  送受信の双方で同一のパスフレーズを指定すれば、同一の鍵が導出されます。
     *
     *  @param[out]     key_out         出力鍵バッファー (CPLAT_CRYPTO_KEY_SIZE = 32 [byte])。
     *  @param[in]      passphrase      パスフレーズへのポインター (任意のバイト列)。
     *  @param[in]      passphrase_size パスフレーズの長さ [byte]。0 の場合も有効。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @note           パスフレーズは UINT32_MAX [byte] 以下です。超過は CPLAT_ERR_OUT_OF_RANGE を返します。
     *                  NULL と長さ 0 の組み合わせを許可します。範囲外では出力を変更しません。
     *
     *  @attention      Windows の実装は、CNG のハンドルの解放に失敗した場合にプロセスを異常終了させます。
     *                  解放の失敗は内部状態の破壊を示し、続行すると鍵のデータがメモリに残る可能性があるためです。
     *                  Linux の実装は、OpenSSL の解放関数が失敗を返さないため、異常終了しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_passphrase_to_key(uint8_t *key_out, const uint8_t *passphrase,
                                                       size_t passphrase_size);

    /**
     *  @brief          RFC 5869 の HKDF-SHA-256 で入力鍵から鍵を抽出し、用途に応じて展開します。
     *
     *  @param[out]     key_out         出力鍵の格納先。入力領域とは重ねません。
     *  @param[in]      key_size        出力鍵の長さ [byte] (1 ～ 8,160)。
     *  @param[in]      input_key       入力鍵。長さが 0 でも NULL は指定できません。
     *  @param[in]      input_key_size  入力鍵の長さ [byte]。
     *  @param[in]      salt            ソルト。長さが 0 なら NULL を指定できます。
     *  @param[in]      salt_size       ソルトの長さ [byte]。
     *  @param[in]      info            用途を区別する情報。長さが 0 なら NULL を指定できます。
     *  @param[in]      info_size       情報の長さ [byte]。
     *  @retval         CPLAT_OK 鍵を導出しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力長が範囲外、または必須のポインターが NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 入力鍵、ソルト、情報のいずれかが UINT32_MAX [byte] を超えています。
     *  @retval         CPLAT_ERR_UNKNOWN 暗号処理に失敗しました。出力は使用できません。
     *
     *  @attention      Windows で CNG ハンドルの解放に失敗すると異常終了します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_hkdf_sha256(uint8_t *key_out, size_t key_size, const uint8_t *input_key,
                                                 size_t input_key_size, const uint8_t *salt, size_t salt_size,
                                                 const uint8_t *info, size_t info_size);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CRYPTO_H */
