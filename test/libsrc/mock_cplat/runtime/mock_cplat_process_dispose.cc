#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

void delegate_real_cplat_process_dispose(cplat_process *process)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_dispose"));

    real_fn(process);
}

MOCK_WEAK_IMPL(void, cplat_process_dispose, cplat_process *process)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_process_dispose(process);
    }
    else
    {
        delegate_real_cplat_process_dispose(process);
    }
}
