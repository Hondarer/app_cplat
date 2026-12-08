/**
 *******************************************************************************
 *  @file           ipc_protocol.h
 *  @brief          汎用 IPC 層の固定長バイナリ ヘッダー定義とフレーム送受信ヘルパーを宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *  @version        2.0.0
 *
 *  プロトコルの版 2 のヘッダーは 32 バイトで、ネットワーク バイト オーダーです。\n
 *  `magic` と `version` は、将来の版でも先頭の同じ位置に置きます。
 *
 *  Table: フレーム ヘッダーの構成
 *
 *  | オフセット | 長さ [byte] | 名前           | 内容                           |
 *  | ---------- | ----------- | -------------- | ------------------------------ |
 *  | 0          | 4           | `magic`        | @ref CPLAT_IPC_INTERNAL_FRAME_MAGIC       |
 *  | 4          | 2           | `version`      | @ref CPLAT_IPC_INTERNAL_FRAME_VERSION     |
 *  | 6          | 2           | `flags`        | 要求・応答・IPC 層の判定フラグ |
 *  | 8          | 8           | `request_id`   | 要求番号                       |
 *  | 16         | 4           | `method_id`    | 操作識別子                     |
 *  | 20         | 4           | `status_code`  | 要求は 0、応答は結果コード     |
 *  | 24         | 4           | `payload_size` | 後続のペイロードのバイト数     |
 *  | 28         | 4           | `reserved`     | 0 固定                         |
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_IPC_INTERNAL_IPC_PROTOCOL_H
#define CPLAT_IPC_INTERNAL_IPC_PROTOCOL_H

#include <cplat/base/error.h>
#include <cplat_ipc/ipc_transport.h>
#include <stddef.h>
#include <stdint.h>

/** @brief フレーム ヘッダーの固定マジック値 ("CPIC")。 */
#define CPLAT_IPC_INTERNAL_FRAME_MAGIC 0x43504943U

/** @brief 現在のプロトコル バージョン。 */
#define CPLAT_IPC_INTERNAL_FRAME_VERSION 2U

/** @brief 固定長フレーム ヘッダーのバイト数。 */
#define CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE 32U

/** @brief 版の不一致を先頭で判別するために必要なバイト数 (`magic`、`version`、`flags`)。 */
#define CPLAT_IPC_INTERNAL_FRAME_PREFIX_SIZE 8U

/** @brief 要求フレームを示すフラグ。 */
#define CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST 0x0001U

/** @brief 応答フレームを示すフラグ。 */
#define CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE 0x0002U

/** @brief 応答の `status_code` が、サーバーの IPC 層の判定であることを示すフラグ。 */
#define CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT 0x0004U

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** @brief ホスト表現の IPC フレーム ヘッダー。 */
    typedef struct cplat_ipc_internal_frame_header
    {
        uint32_t magic;        /**< マジック値 (@ref CPLAT_IPC_INTERNAL_FRAME_MAGIC)。 */
        uint16_t version;      /**< プロトコル版 (@ref CPLAT_IPC_INTERNAL_FRAME_VERSION)。 */
        uint16_t flags;        /**< 要求・応答・IPC 層の判定フラグ。 */
        uint64_t request_id;   /**< 要求番号。応答は要求の値を写す。版の不一致の応答は 0。 */
        uint32_t method_id;    /**< 操作識別子。 */
        int32_t status_code;   /**< 要求時は 0、応答時は CPLAT_OK / CPLAT_ERR_*。 */
        uint32_t payload_size; /**< 後続ペイロードのバイト数。 */
        uint32_t reserved;     /**< 予約領域 (0 固定)。 */
    } cplat_ipc_internal_frame_header;

    /** @brief 検証するフレームの種別。 */
    typedef enum cplat_ipc_internal_frame_kind
    {
        CPLAT_IPC_INTERNAL_FRAME_KIND_REQUEST = 1, /**< 要求 (サーバーが受信する)。 */
        CPLAT_IPC_INTERNAL_FRAME_KIND_RESPONSE = 2 /**< 応答 (クライアントが受信する)。 */
    } cplat_ipc_internal_frame_kind;

    /** @brief 固定長ヘッダーをネットワーク バイト オーダー (32 バイト) へシリアライズします。 */
    void cplat_ipc_internal_frame_encode_header(const cplat_ipc_internal_frame_header *header,
                                                uint8_t out_bytes[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE]);

    /** @brief 32 バイト列からヘッダーをデコードします (検証はしません)。 */
    void cplat_ipc_internal_frame_decode_header(const uint8_t in_bytes[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE],
                                                cplat_ipc_internal_frame_header *header_out);

    /**
     *  @brief          受信した先頭 8 バイトで `magic` と `version` を検証します。
     *  @param[in]      prefix_bytes 受信した先頭 @ref CPLAT_IPC_INTERNAL_FRAME_PREFIX_SIZE バイト。
     *  @return         `CPLAT_OK`、`CPLAT_ERR_VERSION_MISMATCH` (`magic` が正しく版だけが異なる)、または
     *                  `CPLAT_ERR_CORRUPT_DATA` (`magic` が不一致) を返します。
     */
    int cplat_ipc_internal_frame_check_prefix(const uint8_t prefix_bytes[CPLAT_IPC_INTERNAL_FRAME_PREFIX_SIZE]);

    /**
     *  @brief          デコード済みヘッダーを検証します。
     *  @param[in]      header          検証するヘッダー。
     *  @param[in]      kind            要求または応答。
     *  @param[in]      max_payload_size 許可する最大ペイロード長 [byte]。
     *  @return         `CPLAT_OK`、`CPLAT_ERR_VERSION_MISMATCH`、または `CPLAT_ERR_CORRUPT_DATA` を返します。
     *
     *  `magic`、`version`、`flags` (種別ごとに許可された組み合わせ)、`reserved` (0)、`payload_size` (上限以内)、
     *  要求の `status_code` (0) を確認します。
     */
    int cplat_ipc_internal_frame_validate_header(const cplat_ipc_internal_frame_header *header,
                                                 cplat_ipc_internal_frame_kind kind, uint32_t max_payload_size);

    /** @brief 接続へ 1 フレーム (ヘッダー + ペイロード) を送信します。 */
    int cplat_ipc_internal_frame_send(const cplat_ipc_internal_transport_ops *ops,
                                      cplat_ipc_internal_transport_conn *conn,
                                      const cplat_ipc_internal_frame_header *header, const void *payload,
                                      cplat_deadline deadline, cplat_error *detail_out);

    /**
     *  @brief          接続から 1 つの応答フレームを受信し、要求との照合まで行います。
     *  @param[in]      ops                 トランスポート操作。
     *  @param[in]      conn                接続。
     *  @param[in]      expected_request_id 送った要求の要求番号。
     *  @param[in]      expected_method_id  送った要求のメソッド ID。
     *  @param[in]      max_payload_size    許可する最大ペイロード長 [byte]。
     *  @param[out]     header_out          受信したヘッダーの格納先。
     *  @param[out]     payload_buffer      ペイロードの格納先。
     *  @param[in]      buffer_capacity     @p payload_buffer の容量 [byte]。
     *  @param[in]      deadline            単調時計の期限。
     *  @param[out]     detail_out          詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK`、`CPLAT_ERR_VERSION_MISMATCH`、`CPLAT_ERR_CORRUPT_DATA`、
     *                  `CPLAT_ERR_BUFFER_TOO_SMALL`、またはトランスポートの結果コードを返します。
     *
     *  ペイロード長が @p buffer_capacity を超える場合は、ストリーム整合を保つため残余バイトを読み捨てたうえで
     *  `CPLAT_ERR_BUFFER_TOO_SMALL` を返します (`header_out->payload_size` に必要長が格納されます)。
     */
    int cplat_ipc_internal_frame_recv_response(const cplat_ipc_internal_transport_ops *ops,
                                               cplat_ipc_internal_transport_conn *conn, uint64_t expected_request_id,
                                               uint32_t expected_method_id, uint32_t max_payload_size,
                                               cplat_ipc_internal_frame_header *header_out, void *payload_buffer,
                                               size_t buffer_capacity, cplat_deadline deadline,
                                               cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_IPC_INTERNAL_IPC_PROTOCOL_H */
