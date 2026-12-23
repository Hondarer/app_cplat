/**
 *******************************************************************************
 *  @file           endpoint.h
 *  @brief          IPv4 の通信エンドポイントを表す型と、アドレスの列挙、MTU の取得、解決および整形を行う API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/08/11
 *  @version        1.0.0
 *
 *  プラットフォームごとに異なるアドレス表現を共通の型で抽象化します。\n
 *  `struct sockaddr_in` を公開面へ出さないため、利用側はシステムのソケット ヘッダーへ
 *  依存せずにアドレスを扱えます。
 *
 *  Table: プラットフォーム別のアドレス処理 API
 *
 *  | OS      | 使用 API                                        |
 *  | ------- | ----------------------------------------------- |
 *  | Linux   | `inet_pton` / `inet_ntop` / `getaddrinfo` / `getifaddrs` / `ioctl` |
 *  | Windows | `inet_pton` / `inet_ntop` / `getaddrinfo` (Winsock) / `GetAdaptersAddresses` |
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

#ifndef CPLAT_NET_ENDPOINT_H
#define CPLAT_NET_ENDPOINT_H

#include <assert.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <cplat/net/byteorder.h>
#include <stddef.h>
#include <stdint.h>

/** @brief IPv4 アドレス文字列の容量 [byte] (終端 NUL を含む) です。 */
#define CPLAT_IPV4_ADDR_TEXT_SIZE 16U

static_assert(sizeof("255.255.255.255") == CPLAT_IPV4_ADDR_TEXT_SIZE, "cplat: buffer must hold the longest IPv4 text");

/** @brief 任意のアドレスを表す IPv4 アドレス (0.0.0.0)。ネットワーク バイト オーダー。 */
#define CPLAT_IPV4_ADDR_ANY ((uint32_t)0U)

/**
 *  @ingroup        CPLAT_NET
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          ループバック アドレスを取得します。
     *  @return         127.0.0.1 のネットワーク バイト オーダー値を返します。
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT uint32_t CPLAT_API cplat_ipv4_addr_loopback(void);

    /**
     *  @brief          IPv4 の通信エンドポイント (アドレスとポート) を表します。
     *
     *  アドレスとポートは、いずれもネットワーク バイト オーダーで保持します。\n
     *  ホスト バイト オーダーの値を設定する場合は、@ref cplat_hton32 と
     *  @ref cplat_hton16 を使用します。
     */
    typedef struct cplat_ipv4_endpoint
    {
        uint32_t address; /**< IPv4 アドレス (ネットワーク バイト オーダー)。 */
        uint16_t port;    /**< ポート番号 (ネットワーク バイト オーダー)。 */
        uint16_t pad;     /**< 明示的アラインメント */
    } cplat_ipv4_endpoint;

    /**
     *  @brief          ドット区切りの IPv4 アドレス文字列を数値へ変換します。
     *  @param[in]      text        変換元の文字列 (例: "192.168.0.1")。
     *  @param[out]     address_out 変換後のアドレス (ネットワーク バイト オーダー) の格納先。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、または Windows ソケット初期化の結果コードを返します。
     *
     *  名前解決は行いません。ホスト名を解決する場合は @ref cplat_ipv4_resolve を使用します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_ipv4_parse(const char *text, uint32_t *address_out);

    /**
     *  @brief          ホスト名または IPv4 アドレス文字列を数値へ解決します。
     *  @param[in]      text        ホスト名または IPv4 アドレス文字列。
     *  @param[out]     address_out 解決後のアドレス (ネットワーク バイト オーダー) の格納先。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_BUSY 、@ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_UNKNOWN 、
     *                  または Windows ソケット初期化の結果コードを返します。
     *
     *  複数のアドレスが解決された場合は、先頭の IPv4 アドレスを採用します。\n
     *  解決に失敗した場合、@p detail_out には @ref CPLAT_ERROR_DOMAIN_GAI ドメインの
     *  エラー コードを格納します。\n
     *  ホスト名が見つからない場合は `CPLAT_ERR_NOT_FOUND`、名前解決が一時的に失敗した場合は
     *  `CPLAT_ERR_BUSY`、名前解決でメモリが不足した場合は `CPLAT_ERR_OUT_OF_MEMORY` を返します。\n
     *  Windows でソケットの初期化に失敗した場合は、その失敗に対応する結果コードを返し、
     *  @p detail_out には @ref CPLAT_ERROR_DOMAIN_WINSOCK ドメインのエラー コードを格納します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_ipv4_resolve(const char *text, uint32_t *address_out, cplat_error *detail_out);

    /**
     *  @brief          IPv4 アドレスをドット区切りの文字列へ変換します。
     *  @param[in]      address     変換元のアドレス (ネットワーク バイト オーダー)。
     *  @param[out]     buffer      文字列の格納先。
     *  @param[in]      buffer_size @p buffer のバイト数。@ref CPLAT_IPV4_ADDR_TEXT_SIZE 以上を指定します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL 、または OS の失敗に対応する結果コードを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_ipv4_to_string(uint32_t address, char *buffer, size_t buffer_size,
                                                    cplat_error *detail_out);

    /**
     *  @brief          稼働中の自局インターフェイスの IPv4 アドレスをループバックも含めて列挙します。
     *
     *  @param[out]     addresses_out   ネットワーク バイト オーダーで格納する配列。件数だけを調べる場合は NULL。
     *  @param[in]      capacity        配列の要素数。件数だけを調べる場合は 0。
     *  @param[out]     count_out       容量にかかわらず全件数を受け取る格納先。NULL は指定できません。
     *  @retval         CPLAT_OK 列挙または件数の取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 件数の格納先が NULL、または配列が NULL で容量が 0 以外です。
     *  @retval         CPLAT_ERR_BUFFER_TOO_SMALL 配列に収まる分だけ格納しました。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE Windows でアダプター情報が約 64 KiB の作業領域を超えました。
     *  @return         OS の情報を取得できない場合は負のエラー コードを返します。
     *
     *  @note           件数の取得後にインターフェイスの状態が変化する場合があります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_net_local_ipv4_addresses(uint32_t *addresses_out, size_t capacity,
                                                              size_t *count_out);

    /**
     *  @brief          指定した IPv4 アドレスを持つ、稼働中の自局インターフェイスの MTU を取得します。
     *
     *  @param[in]      address     自局の IPv4 アドレス (ネットワーク バイト オーダー)。\n
     *                              @ref CPLAT_IPV4_ADDR_ANY を指定すると、IPv4 アドレスを持つ稼働中の
     *                              インターフェイス (ループバックを除く) のすべてを対象とします。
     *  @param[out]     mtu_out     MTU [byte] の格納先。NULL は指定できません。成功した場合だけ変更します。
     *  @retval         CPLAT_OK MTU を取得しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT @p mtu_out が NULL です。
     *  @retval         CPLAT_ERR_NOT_FOUND 対象のインターフェイスがありません。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE Windows でアダプター情報が約 64 KiB の作業領域を超えたか、
     *                  Linux で OS の返した値を表現できません。
     *  @return         OS の情報を取得できない場合は負のエラー コードを返します。
     *
     *  MTU は、OS が IPv4 のパケットを分割せずに送信できる最大の大きさで、IP ヘッダーを含みます。\n
     *  Windows では、アダプターの MTU ではなく、IPv4 のインターフェイスに設定された MTU です。\n
     *  対象のインターフェイスが複数ある場合は、MTU の最小値を格納します。上限がない場合 (Windows のループバックなど) は
     *  `UINT32_MAX` を格納します。\n
     *  ループバックの MTU は、ループバックのアドレスを指定した場合に取得できます。
     *
     *  @note           取得後にインターフェイスの状態や MTU が変化する場合があります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_net_local_ipv4_mtu(uint32_t address, uint32_t *mtu_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_NET_ENDPOINT_H */
