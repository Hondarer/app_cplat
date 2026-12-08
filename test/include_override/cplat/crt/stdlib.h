#ifndef MOCK_OVERRIDE_CPLAT_CRT_STDLIB_H
#define MOCK_OVERRIDE_CPLAT_CRT_STDLIB_H

/*
 * テスト対象 (TEST_SRCS) の cplat/crt/stdlib.h を置き換える。
 * MOCK_CPLAT_ENABLE_CALLER を定義したテストに限り、確保の関数の呼び出しを、
 * 呼び出し元の情報 (ファイル名、行番号、関数名) を受け取る mock_cplat_<関数>_caller へ置き換える。
 * 定義しないテストには置き換えが起きず、実際のヘッダーを取り込むだけとなる。
 */

#if defined(_WIN32)
    #include "../../../../prod/include/cplat/crt/stdlib.h"
#else
    #include_next <cplat/crt/stdlib.h>
#endif

#if defined(MOCK_CPLAT_ENABLE_CALLER)

    #ifdef __cplusplus
extern "C"
{
    #endif

    extern void *mock_cplat_malloc_caller(const char *file, int line, const char *func, size_t size);
    extern void *mock_cplat_malloc_zerofill_caller(const char *file, int line, const char *func, size_t size);
    extern void *mock_cplat_calloc_caller(const char *file, int line, const char *func, size_t count, size_t size);
    extern void *mock_cplat_realloc_caller(const char *file, int line, const char *func, void *ptr, size_t count,
                                           size_t size);
    extern void *mock_cplat_realloc_zerofill_caller(const char *file, int line, const char *func, void *ptr,
                                                    size_t old_count, size_t count, size_t size);
    extern void mock_cplat_free_caller(const char *file, int line, const char *func, void *ptr);

    #ifdef __cplusplus
}
    #endif

    #define cplat_malloc(size)          mock_cplat_malloc_caller(__FILE__, __LINE__, __func__, (size))
    #define cplat_malloc_zerofill(size) mock_cplat_malloc_zerofill_caller(__FILE__, __LINE__, __func__, (size))
    #define cplat_calloc(count, size)   mock_cplat_calloc_caller(__FILE__, __LINE__, __func__, (count), (size))
    #define cplat_realloc(ptr, count, size) \
        mock_cplat_realloc_caller(__FILE__, __LINE__, __func__, (ptr), (count), (size))
    #define cplat_realloc_zerofill(ptr, old_count, count, size) \
        mock_cplat_realloc_zerofill_caller(__FILE__, __LINE__, __func__, (ptr), (old_count), (count), (size))
    #define cplat_free(ptr) mock_cplat_free_caller(__FILE__, __LINE__, __func__, (ptr))

#endif /* MOCK_CPLAT_ENABLE_CALLER */

#endif /* MOCK_OVERRIDE_CPLAT_CRT_STDLIB_H */
