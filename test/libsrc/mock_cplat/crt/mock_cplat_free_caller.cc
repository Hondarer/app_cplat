#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

// 通常の関数として定義する (MOCK_WEAK_IMPL を使わない)。
// cplat の製品の関数を置き換えず、MOCK_CPLAT_ENABLE_CALLER を定義したテスト対象の翻訳単位から直接参照されるため。
void mock_cplat_free_caller(const char *file, int line, const char *func, void *ptr)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_free_caller(file, line, func, ptr);
    }
    else
    {
        delegate_real_cplat_free(ptr);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p from %s:%d %s\n", __func__, ptr, file, line, func);
    }
}
