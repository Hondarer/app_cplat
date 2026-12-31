#include <testfw.h>
#include <mock_trace.h>
#include <mock_cplat.h>

// 呼び出し元の情報を受け取る確保の関数を定義する。
// 通常の関数として定義する (MOCK_WEAK_IMPL を使わない)。
// cplat の製品の関数を置き換えず、MOCK_CPLAT_ENABLE_CALLER を定義したテスト対象の翻訳単位から直接参照されるため。

#define MOCK_CPLAT_EXPAND(...) __VA_ARGS__

// params と args は、呼び出し元の 3 個に続く引数。
#define MOCK_CPLAT_CALLER(name, params, args) \
    void *mock_##name##_caller(const char *file, int line, const char *func, MOCK_CPLAT_EXPAND params) \
    { \
        const testfw::MockTrace trace = \
            testfw::MockTraceFunction(__func__).withCaller(file, line, func, MOCK_CPLAT_EXPAND args); \
        void *mock_ret; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            mock_ret = mock_call->name##_caller(file, line, func, MOCK_CPLAT_EXPAND args); \
        } \
        else \
        { \
            mock_ret = delegate_real_##name args; \
        } \
        trace.finish(mock_ret); \
        return mock_ret; \
    }

MOCK_CPLAT_CALLER(cplat_malloc, (size_t size), (size))
MOCK_CPLAT_CALLER(cplat_malloc_zerofill, (size_t size), (size))
MOCK_CPLAT_CALLER(cplat_calloc, (size_t count, size_t size), (count, size))
MOCK_CPLAT_CALLER(cplat_realloc, (void *ptr, size_t count, size_t size), (ptr, count, size))
MOCK_CPLAT_CALLER(cplat_realloc_zerofill, (void *ptr, size_t old_count, size_t count, size_t size),
                  (ptr, old_count, count, size))

void mock_cplat_free_caller(const char *file, int line, const char *func, void *ptr)
{
    const testfw::MockTrace trace = testfw::MockTraceFunction(__func__).withCaller(file, line, func, ptr);

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_free_caller(file, line, func, ptr);
    }
    else
    {
        delegate_real_cplat_free(ptr);
    }

    trace.finish();
}
