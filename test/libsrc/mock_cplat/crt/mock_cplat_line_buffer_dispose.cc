#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

void delegate_real_cplat_line_buffer_dispose(cplat_line_buffer *buffer)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_line_buffer_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_line_buffer_dispose"));

    real_fn(buffer);
}

MOCK_WEAK_IMPL(void, cplat_line_buffer_dispose, cplat_line_buffer *buffer)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_line_buffer_dispose(buffer);
    }
    else
    {
        delegate_real_cplat_line_buffer_dispose(buffer);
    }
}
