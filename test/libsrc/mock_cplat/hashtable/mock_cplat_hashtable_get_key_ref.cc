#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_hashtable_get_key_ref(const cplat_hashtable *ht, uint64_t record, const void **key_out,
                                              size_t *key_size_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_hashtable_get_key_ref)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_hashtable_get_key_ref"));

    return real_fn(ht, record, key_out, key_size_out);
}

MOCK_WEAK_IMPL(int, cplat_hashtable_get_key_ref, const cplat_hashtable *ht, uint64_t record, const void **key_out,
               size_t *key_size_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_hashtable_get_key_ref(ht, record, key_out, key_size_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_hashtable_get_key_ref(ht, record, key_out, key_size_out);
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
