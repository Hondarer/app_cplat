#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_line_buffer_read(cplat_line_buffer *buffer, FILE *stream, size_t max_size,
                                         cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_line_buffer_read)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_line_buffer_read"));

    return real_fn(buffer, stream, max_size, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_line_buffer_read, cplat_line_buffer *buffer, FILE *stream, size_t max_size,
               cplat_error *detail_out)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        return mock_call->cplat_line_buffer_read(buffer, stream, max_size, detail_out);
    }
    else
    {
        return delegate_real_cplat_line_buffer_read(buffer, stream, max_size, detail_out);
    }
}
