#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_process_get_child_pid(cplat_process *process, uint32_t *pid_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_get_child_pid)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_get_child_pid"));

    return real_fn(process, pid_out);
}

MOCK_WEAK_IMPL(int, cplat_process_get_child_pid, cplat_process *process, uint32_t *pid_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_process_get_child_pid(process, pid_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_get_child_pid(process, pid_out);
    }

    return mock_ret;
}
