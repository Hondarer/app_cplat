#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

size_t delegate_real_cplat_fread(void *buffer, size_t size, size_t count, FILE *stream, cplat_error *detail_out)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_fread)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_fread"));

    return real_fn(buffer, size, count, stream, detail_out);
}

MOCK_WEAK_IMPL(size_t, cplat_fread, void *buffer, size_t size, size_t count, FILE *stream, cplat_error *detail_out)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        return mock_call->cplat_fread(buffer, size, count, stream, detail_out);
    }

    return delegate_real_cplat_fread(buffer, size, count, stream, detail_out);
}
