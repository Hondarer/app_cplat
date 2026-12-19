#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_hashtable_insert_direct_with_key_size(cplat_hashtable *ht, uint64_t record, const void *key,
                                                              size_t key_size, int status, const void *value,
                                                              const cplat_utc_time *timestamp, uint64_t generation)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_hashtable_insert_direct_with_key_size)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_hashtable_insert_direct_with_key_size"));

    return real_fn(ht, record, key, key_size, status, value, timestamp, generation);
}

MOCK_WEAK_IMPL(int, cplat_hashtable_insert_direct_with_key_size, cplat_hashtable *ht, uint64_t record, const void *key,
               size_t key_size, int status, const void *value, const cplat_utc_time *timestamp, uint64_t generation)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_hashtable_insert_direct_with_key_size(ht, record, key, key_size, status, value,
                                                                            timestamp, generation);
    }
    else
    {
        mock_ret = delegate_real_cplat_hashtable_insert_direct_with_key_size(ht, record, key, key_size, status, value,
                                                                             timestamp, generation);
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
