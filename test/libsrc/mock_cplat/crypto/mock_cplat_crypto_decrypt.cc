#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_crypto_decrypt(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size,
                                       const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, size_t aad_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_crypto_decrypt)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_crypto_decrypt"));

    return real_fn(dst, dst_size, src, src_size, key, nonce, aad, aad_size);
}

MOCK_WEAK_IMPL(int, cplat_crypto_decrypt, uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size,
               const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, size_t aad_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_crypto_decrypt(dst, dst_size, src, src_size, key, nonce, aad, aad_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_crypto_decrypt(dst, dst_size, src, src_size, key, nonce, aad, aad_size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s", __func__);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %d\n", mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
