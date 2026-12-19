#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_decompress(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size)
{
    static auto real_decompress =
        reinterpret_cast<decltype(&cplat_decompress)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_decompress"));

    return real_decompress(dst, dst_size, src, src_size);
}

MOCK_WEAK_IMPL(int, cplat_decompress, uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_decompress(dst, dst_size, src, src_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_decompress(dst, dst_size, src, src_size);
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
