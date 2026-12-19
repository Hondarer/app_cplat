#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

// 通常の関数として定義する (MOCK_WEAK_IMPL を使わない)。
// cplat の製品の関数を置き換えず、MOCK_CPLAT_ENABLE_CALLER を定義したテスト対象の翻訳単位から直接参照されるため。
void *mock_cplat_realloc_caller(const char *file, int line, const char *func, void *ptr, size_t count, size_t size)
{
    void *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_realloc_caller(file, line, func, ptr, count, size);
    }
    else
    {
        mock_ret = delegate_real_cplat_realloc(ptr, count, size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p %zu %zu from %s:%d %s -> 0x%p\n", __func__, ptr, count, size, file, line, func, mock_ret);
    }

    return mock_ret;
}
