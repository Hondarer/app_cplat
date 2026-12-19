#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)

int delegate_real_cplat_process_priority_linux_set_nice(uint32_t thread_id, int nice_value, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_priority_linux_set_nice)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_priority_linux_set_nice"));

    return real_fn(thread_id, nice_value, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_process_priority_linux_set_nice, uint32_t thread_id, int nice_value, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_process_priority_linux_set_nice(thread_id, nice_value, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_priority_linux_set_nice(thread_id, nice_value, detail_out);
    }

    return mock_ret;
}

#endif /* PLATFORM_LINUX */
