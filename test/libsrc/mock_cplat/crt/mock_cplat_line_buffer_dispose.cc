#include <testfw.h>
#include <mock_cplat.h>

void delegate_real_cplat_line_buffer_dispose(cplat_line_buffer *buffer)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_line_buffer_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_line_buffer_dispose"));

    real_fn(buffer);
}

MOCK_WEAK_IMPL(void, cplat_line_buffer_dispose, cplat_line_buffer *buffer)
{
    if (_mock_cplat != nullptr)
    {
        _mock_cplat->cplat_line_buffer_dispose(buffer);
    }
    else
    {
        delegate_real_cplat_line_buffer_dispose(buffer);
    }
}
