#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_file_copy_security(const char *src_path, const char *dst_path, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_file_copy_security)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_file_copy_security"));

    return real_fn(src_path, dst_path, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_file_copy_security, const char *src_path, const char *dst_path, cplat_error *detail_out)
{
    if (_mock_cplat != nullptr)
    {
        return _mock_cplat->cplat_file_copy_security(src_path, dst_path, detail_out);
    }

    return delegate_real_cplat_file_copy_security(src_path, dst_path, detail_out);
}
