#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_hashtable_find_generation_with_key_size(const cplat_hashtable *ht, const void *key,
                                                                size_t key_size, uint64_t *generation_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_hashtable_find_generation_with_key_size)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_hashtable_find_generation_with_key_size"));

    return real_fn(ht, key, key_size, generation_out);
}

MOCK_WEAK_IMPL(int, cplat_hashtable_find_generation_with_key_size, const cplat_hashtable *ht, const void *key,
               size_t key_size, uint64_t *generation_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_hashtable_find_generation_with_key_size(ht, key, key_size, generation_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_hashtable_find_generation_with_key_size(ht, key, key_size, generation_out);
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
