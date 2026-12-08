/**
 *******************************************************************************
 *  @file           ipc_protocol.c
 *  @brief          汎用 IPC 層のフレーム ヘッダーの変換、検証、送受信を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_protocol.h>

#include <cplat/net/byteorder.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 *  @brief          16 ビットの値をビッグ エンディアンで書き込みます。
 *  @param[out]     dst   書き込み先。
 *  @param[in]      value 書き込む値。
 */
static void write_u16_be(uint8_t *dst, uint16_t value);

/**
 *  @brief          32 ビットの値をビッグ エンディアンで書き込みます。
 *  @param[out]     dst   書き込み先。
 *  @param[in]      value 書き込む値。
 */
static void write_u32_be(uint8_t *dst, uint32_t value);

/**
 *  @brief          64 ビットの値をビッグ エンディアンで書き込みます。
 *  @param[out]     dst   書き込み先。
 *  @param[in]      value 書き込む値。
 */
static void write_u64_be(uint8_t *dst, uint64_t value);

/**
 *  @brief          ビッグ エンディアンの 16 ビットの値を読み取ります。
 *  @param[in]      src 読み取り元。
 *  @return         読み取った値を返します。
 */
static uint16_t read_u16_be(const uint8_t *src);

/**
 *  @brief          ビッグ エンディアンの 32 ビットの値を読み取ります。
 *  @param[in]      src 読み取り元。
 *  @return         読み取った値を返します。
 */
static uint32_t read_u32_be(const uint8_t *src);

/**
 *  @brief          ビッグ エンディアンの 64 ビットの値を読み取ります。
 *  @param[in]      src 読み取り元。
 *  @return         読み取った値を返します。
 */
static uint64_t read_u64_be(const uint8_t *src);

/**
 *  @brief          指定したバイト数を受信して捨て、ストリームの境界を保ちます。
 *  @param[in]      ops         トランスポートの操作テーブル。
 *  @param[in]      conn        対象の接続。
 *  @param[in]      remaining   読み捨てるバイト数。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int drain_bytes(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                       size_t remaining, cplat_deadline deadline, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

void cplat_ipc_internal_frame_encode_header(const cplat_ipc_internal_frame_header *header,
                                            uint8_t out_bytes[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE])
{
    write_u32_be(&out_bytes[0], header->magic);
    write_u16_be(&out_bytes[4], header->version);
    write_u16_be(&out_bytes[6], header->flags);
    write_u64_be(&out_bytes[8], header->request_id);
    write_u32_be(&out_bytes[16], header->method_id);
    write_u32_be(&out_bytes[20], (uint32_t)header->status_code);
    write_u32_be(&out_bytes[24], header->payload_size);
    write_u32_be(&out_bytes[28], header->reserved);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_ipc_internal_frame_decode_header(const uint8_t in_bytes[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE],
                                            cplat_ipc_internal_frame_header *header_out)
{
    header_out->magic = read_u32_be(&in_bytes[0]);
    header_out->version = read_u16_be(&in_bytes[4]);
    header_out->flags = read_u16_be(&in_bytes[6]);
    header_out->request_id = read_u64_be(&in_bytes[8]);
    header_out->method_id = read_u32_be(&in_bytes[16]);
    header_out->status_code = (int32_t)read_u32_be(&in_bytes[20]);
    header_out->payload_size = read_u32_be(&in_bytes[24]);
    header_out->reserved = read_u32_be(&in_bytes[28]);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_frame_check_prefix(const uint8_t prefix_bytes[CPLAT_IPC_INTERNAL_FRAME_PREFIX_SIZE])
{
    if (read_u32_be(&prefix_bytes[0]) != CPLAT_IPC_INTERNAL_FRAME_MAGIC)
    {
        return CPLAT_ERR_CORRUPT_DATA;
    }

    if (read_u16_be(&prefix_bytes[4]) != CPLAT_IPC_INTERNAL_FRAME_VERSION)
    {
        return CPLAT_ERR_VERSION_MISMATCH;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_frame_validate_header(const cplat_ipc_internal_frame_header *header,
                                             cplat_ipc_internal_frame_kind kind, uint32_t max_payload_size)
{
    int flags_ok = 0;

    if (header->magic != CPLAT_IPC_INTERNAL_FRAME_MAGIC)
    {
        return CPLAT_ERR_CORRUPT_DATA;
    }

    if (header->version != CPLAT_IPC_INTERNAL_FRAME_VERSION)
    {
        return CPLAT_ERR_VERSION_MISMATCH;
    }

    if (kind == CPLAT_IPC_INTERNAL_FRAME_KIND_REQUEST)
    {
        flags_ok = (header->flags == CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST) ? 1 : 0;
        if ((flags_ok != 0) && (header->status_code != CPLAT_OK))
        {
            return CPLAT_ERR_CORRUPT_DATA;
        }
    }
    else
    {
        flags_ok =
            ((header->flags == CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE) ||
             (header->flags == (CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE | CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT)))
                ? 1
                : 0;
    }

    if ((flags_ok == 0) || (header->reserved != 0U) || (header->payload_size > max_payload_size))
    {
        return CPLAT_ERR_CORRUPT_DATA;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_frame_send(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                                  const cplat_ipc_internal_frame_header *header, const void *payload,
                                  cplat_deadline deadline, cplat_error *detail_out)
{
    uint8_t raw_header[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE];
    int rc;

    cplat_error_clear(detail_out);

    if ((ops == NULL) || (conn == NULL) || (header == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if ((header->payload_size > 0U) && (payload == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    cplat_ipc_internal_frame_encode_header(header, raw_header);

    rc = ops->conn_send_all(conn, raw_header, sizeof(raw_header), deadline, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if (header->payload_size > 0U)
    {
        rc = ops->conn_send_all(conn, payload, (size_t)header->payload_size, deadline, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_frame_recv_response(const cplat_ipc_internal_transport_ops *ops,
                                           cplat_ipc_internal_transport_conn *conn, uint64_t expected_request_id,
                                           uint32_t expected_method_id, uint32_t max_payload_size,
                                           cplat_ipc_internal_frame_header *header_out, void *payload_buffer,
                                           size_t buffer_capacity, cplat_deadline deadline, cplat_error *detail_out)
{
    uint8_t raw_header[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE];
    cplat_ipc_internal_frame_header hdr;
    int rc;

    cplat_error_clear(detail_out);

    if ((ops == NULL) || (conn == NULL) || (header_out == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    rc = ops->conn_recv_all(conn, raw_header, sizeof(raw_header), deadline, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_ipc_internal_frame_check_prefix(raw_header);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    cplat_ipc_internal_frame_decode_header(raw_header, &hdr);
    rc = cplat_ipc_internal_frame_validate_header(&hdr, CPLAT_IPC_INTERNAL_FRAME_KIND_RESPONSE, max_payload_size);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* 版の不一致の応答は、要求番号 0・ペイロードなし・IPC 層の判定として、この形のものだけを許容する。 */
    if ((hdr.request_id == 0U) && ((hdr.flags & CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT) != 0U) &&
        (hdr.status_code == CPLAT_ERR_VERSION_MISMATCH) && (hdr.payload_size == 0U))
    {
        return CPLAT_ERR_VERSION_MISMATCH;
    }

    if ((hdr.request_id != expected_request_id) || (hdr.method_id != expected_method_id))
    {
        return CPLAT_ERR_CORRUPT_DATA;
    }

    *header_out = hdr;

    if (hdr.payload_size == 0U)
    {
        return CPLAT_OK;
    }

    if ((payload_buffer == NULL) || ((size_t)hdr.payload_size > buffer_capacity))
    {
        /* 持続接続のストリーム境界を保つため、上限内の残余ペイロードを読み捨ててから通知する。 */
        int drain_rc = drain_bytes(ops, conn, (size_t)hdr.payload_size, deadline, detail_out);
        if (drain_rc != CPLAT_OK)
        {
            return drain_rc;
        }

        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    return ops->conn_recv_all(conn, payload_buffer, (size_t)hdr.payload_size, deadline, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static void write_u16_be(uint8_t *dst, uint16_t value)
{
    uint16_t net_val = cplat_hton16(value);
    memcpy(dst, &net_val, sizeof(net_val));
}

/* Doxygen コメントは、宣言に記載 */

static void write_u32_be(uint8_t *dst, uint32_t value)
{
    uint32_t net_val = cplat_hton32(value);
    memcpy(dst, &net_val, sizeof(net_val));
}

/* Doxygen コメントは、宣言に記載 */

static void write_u64_be(uint8_t *dst, uint64_t value)
{
    write_u32_be(&dst[0], (uint32_t)(value >> 32U));
    write_u32_be(&dst[4], (uint32_t)(value & 0xFFFFFFFFU));
}

/* Doxygen コメントは、宣言に記載 */

static uint16_t read_u16_be(const uint8_t *src)
{
    uint16_t net_val = 0U;
    memcpy(&net_val, src, sizeof(net_val));

    return cplat_ntoh16(net_val);
}

/* Doxygen コメントは、宣言に記載 */

static uint32_t read_u32_be(const uint8_t *src)
{
    uint32_t net_val = 0U;
    memcpy(&net_val, src, sizeof(net_val));

    return cplat_ntoh32(net_val);
}

/* Doxygen コメントは、宣言に記載 */

static uint64_t read_u64_be(const uint8_t *src)
{
    return ((uint64_t)read_u32_be(&src[0]) << 32U) | (uint64_t)read_u32_be(&src[4]);
}

/* Doxygen コメントは、宣言に記載 */

static int drain_bytes(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                       size_t remaining, cplat_deadline deadline, cplat_error *detail_out)
{
    uint8_t scratch[4096];

    while (remaining > 0U)
    {
        size_t chunk = (remaining < sizeof(scratch)) ? remaining : sizeof(scratch);
        int rc = ops->conn_recv_all(conn, scratch, chunk, deadline, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        remaining -= chunk;
    }

    return CPLAT_OK;
}
