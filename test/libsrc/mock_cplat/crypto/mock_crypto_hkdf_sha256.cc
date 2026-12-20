#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_hkdf_sha256(uint8_t *key_out, size_t key_size, const uint8_t *input_key, size_t input_key_size,
                                    const uint8_t *salt, size_t salt_size, const uint8_t *info, size_t info_size)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_hkdf_sha256)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_hkdf_sha256"));

    return real_fn(key_out, key_size, input_key, input_key_size, salt, salt_size, info, info_size);
}

MOCK_WEAK_IMPL(int, cplat_hkdf_sha256, uint8_t *key_out, size_t key_size, const uint8_t *input_key,
               size_t input_key_size, const uint8_t *salt, size_t salt_size, const uint8_t *info, size_t info_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_hkdf_sha256(key_out, key_size, input_key, input_key_size, salt, salt_size, info,
                                                info_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_hkdf_sha256(key_out, key_size, input_key, input_key_size, salt, salt_size, info,
                                                   info_size);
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
