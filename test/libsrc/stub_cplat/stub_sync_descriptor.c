/**
 *  @file           stub_sync_descriptor.c
 *  @brief          プロセス間同期ディスクリプターの内部 API を、呼び出し元の単体テスト向けに提供します。
 *
 *  sync_descriptor.c のカバレッジは syncDescriptorTest が担う。
 *  本スタブは identity と flags の往復と、種別不一致の拒否だけを行い、ワイヤ形式の詳細は対象にしない。
 */

#include <stdlib.h>
#include <string.h>

#include <cplat/crt/stdlib.h>
#include <cplat/sync/sync_descriptor.h>

int cplat_internal_interprocess_sync_descriptor_export(const char *identity, const unsigned int flags,
                                                       const cplat_internal_interprocess_sync_kind kind,
                                                       const cplat_interprocess_sync_backend backend, void *descriptor,
                                                       size_t *descriptor_size)
{
    uint8_t *out;
    size_t identity_len;
    size_t required;

    if (identity == NULL || descriptor_size == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    identity_len = strlen(identity);
    if (identity_len > 255U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    required = 4U + identity_len;
    if (descriptor == NULL || *descriptor_size < required)
    {
        *descriptor_size = required;
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    out = (uint8_t *)descriptor;
    out[0] = (uint8_t)kind;
    out[1] = (uint8_t)backend;
    out[2] = (uint8_t)flags;
    out[3] = (uint8_t)identity_len;
    memcpy(out + 4U, identity, identity_len);
    *descriptor_size = required;

    return CPLAT_OK;
}

int cplat_internal_interprocess_sync_descriptor_import(const void *descriptor, const size_t descriptor_size,
                                                       const cplat_internal_interprocess_sync_kind kind,
                                                       const cplat_interprocess_sync_backend backend,
                                                       char **identity_out, unsigned int *flags_out)
{
    const uint8_t *in = (const uint8_t *)descriptor;
    size_t identity_len;
    char *identity;

    if (descriptor == NULL || identity_out == NULL || flags_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (descriptor_size < 4U || in[0] != (uint8_t)kind || in[1] != (uint8_t)backend)
    {
        return CPLAT_ERR_CORRUPT_DESCRIPTOR;
    }

    identity_len = (size_t)in[3];
    if (identity_len == 0U || descriptor_size != 4U + identity_len)
    {
        return CPLAT_ERR_CORRUPT_DESCRIPTOR;
    }

    identity = (char *)cplat_malloc(identity_len + 1U);
    if (identity == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    memcpy(identity, in + 4U, identity_len);
    identity[identity_len] = '\0';
    *identity_out = identity;
    *flags_out = (unsigned int)in[2];

    return CPLAT_OK;
}
