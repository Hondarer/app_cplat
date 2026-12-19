#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_hashtable_next_record(const cplat_hashtable *ht, uint64_t from, unsigned int status_mask,
                                              uint64_t *record_out, int *has_record_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_hashtable_next_record)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_hashtable_next_record"));

    return real_fn(ht, from, status_mask, record_out, has_record_out);
}

MOCK_WEAK_IMPL(int, cplat_hashtable_next_record, const cplat_hashtable *ht, uint64_t from, unsigned int status_mask,
               uint64_t *record_out, int *has_record_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_hashtable_next_record(ht, from, status_mask, record_out, has_record_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_hashtable_next_record(ht, from, status_mask, record_out, has_record_out);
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
