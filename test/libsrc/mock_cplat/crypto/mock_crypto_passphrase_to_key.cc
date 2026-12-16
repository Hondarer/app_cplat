#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_passphrase_to_key(uint8_t *key_out, const uint8_t *passphrase, size_t passphrase_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_passphrase_to_key)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_passphrase_to_key"));

    return real_fn(key_out, passphrase, passphrase_size);
}

MOCK_WEAK_IMPL(int, cplat_passphrase_to_key, uint8_t *key_out, const uint8_t *passphrase, size_t passphrase_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_passphrase_to_key(key_out, passphrase, passphrase_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_passphrase_to_key(key_out, passphrase, passphrase_size);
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
