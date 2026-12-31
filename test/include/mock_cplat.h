#ifndef MOCK_CPLAT_H
#define MOCK_CPLAT_H

#include <cplat/base/platform.h>
#include <testfw.h>
#include <stdint.h>
#include <time.h>
#include <stdarg.h>
#include <vector>

#include <cplat/account/account.h>
#include <cplat/account/account_token.h>
#include <cplat/argparser/argparser.h>
#include <cplat/hashtable/hashtable.h>
#include <cplat/clock/clock.h>
#include <cplat/clock/timespan.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/deadline.h>
#include <cplat/clock/utc_time.h>
#include <cplat/clock/local_time.h>
#include <cplat/compress/compress.h>
#include <cplat/console/console.h>
#include <cplat/crt/fcntl.h>
#include <cplat/crt/file.h>
#include <cplat/crt/path.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/string.h>
#include <cplat/crt/sys/stat.h>
#include <cplat/crt/time.h>
#include <cplat/crt/unistd.h>
#include <cplat/base/error.h>
#include <cplat/base/error_message.h>
#include <cplat/crypto/crypto.h>
#include <cplat/crypto/random.h>
#include <cplat/locale/ui_language.h>
#include <cplat/mmap/mmap.h>
#include <cplat/net/byteorder.h>
#include <cplat/net/endpoint.h>
#include <cplat/net/socket.h>
#include <cplat/regex/regex.h>
#include <cplat/runtime/abort.h>
#include <cplat/runtime/elevated_process.h>
#include <cplat/runtime/host.h>
#include <cplat/runtime/memory_lock.h>
#include <cplat/runtime/module.h>
#include <cplat/runtime/process.h>
#include <cplat/runtime/process_priority.h>
#include <cplat/runtime/shutdown.h>
#include <cplat/runtime/sym_loader.h>
#include <cplat/service/service.h>
#include <cplat/string_catalog/filter.h>
#include <cplat/session/session_id.h>
#include <cplat/session/session.h>
#include <cplat/string_catalog/string_catalog.h>
#include <cplat/sync/sync.h>
#include <cplat/trace/trace_file.h>
#include <cplat/trace/tracer.h>
#include <cplat/test/syslog_test.h>
#include <cplat/prompt/prompt.h>
#include <cplat/prompt/pinned_prompt.h>
#if __has_include(<cplat/prompt/prompt_platform.h>)
    #include <cplat/prompt/prompt_platform.h>
#else
/* 他 app のビルドでは app/cplat/prod/include_internal が探索パスに入らないため前方宣言で受ける。 */
struct prompt_platform_context;
#endif
#if __has_include(<cplat/regex/regex_utf8.h>)
    #include <cplat/regex/regex_utf8.h>
#else
    /* 他 app のビルドでは app/cplat/prod/include_internal が探索パスに入らないため標準型のみ確保する。 */
    #include <cstddef>
    #include <string>
#endif
#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/account_token_windows.h>
    #if __has_include(<cplat/account/security_windows.h>)
        #include <cplat/account/security_windows.h>
    #else
/* 他 app のビルドでは app/cplat/prod/include_internal が探索パスに入らないため前方宣言で受ける。 */
typedef struct cplat_internal_security cplat_internal_security;
    #endif
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/runtime/process_priority_windows.h>
    #include <cplat/runtime/process_windows.h>
    #include <cplat/session/session_windows.h>
    #include <cplat/trace/etw.h>
    #include <cplat/trace/eventlog.h>
    #include <cplat/win32/win32.h>
#elif defined(PLATFORM_LINUX)
    #include <cplat/net/socket_linux.h>
    #include <cplat/runtime/process_priority_linux.h>
    #include <cplat/runtime/stack_limit_linux.h>
    #include <cplat/trace/syslog.h>
#endif /* PLATFORM_ */

inline constexpr char kLibCplatName[] = "libcplat" TESTFW_SHARED_LIBRARY_EXTENSION;

// 書式を展開した NUL 終端文字列を返す。
// 期待値の照合と実関数への委譲の双方で使用する。固定長バッファーで展開すると長い出力が
// 切り詰められ、被テスト側の切り詰め判定が実関数と一致しなくなるため、testfw の allocvprintf で
// 必要な長さを確保する。戻り値は解放不要で、.data() は常に有効な NUL 終端文字列を指す。
extern std::vector<char> mock_cplat_expand_format(const char *format, va_list args);

#if defined(COMPILER_MSVC)
    // /ALTERNATENAME だけでは静的ライブラリから実装を取り込めないため、利用側で実体の参照を強制する。
    #define MOCK_CPLAT_LINK_IMPL(func) __pragma(comment(linker, "/INCLUDE:_mock_impl_" #func))

    #define MOCK_CPLAT_RET(type, name, params, args) MOCK_CPLAT_LINK_IMPL(name)
    #define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
    #include <mock_cplat_api_table.h>
    #undef MOCK_CPLAT_VOID
    #undef MOCK_CPLAT_RET

    #define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) MOCK_CPLAT_LINK_IMPL(name)
    #include <mock_cplat_variadic_api_table.h>
    #undef MOCK_CPLAT_VARIADIC

    #define MOCK_CPLAT_INTERNAL_RET(type, name, params, args, default_value) MOCK_CPLAT_LINK_IMPL(name)
    #define MOCK_CPLAT_INTERNAL_VOID(type, name, params, args)               MOCK_CPLAT_LINK_IMPL(name)
    #include <mock_cplat_internal_api_table.h>
    #undef MOCK_CPLAT_INTERNAL_VOID
    #undef MOCK_CPLAT_INTERNAL_RET

    #undef MOCK_CPLAT_LINK_IMPL
#endif /* COMPILER_MSVC */

// 実関数へ委譲する関数。
#define MOCK_CPLAT_RET(type, name, params, args) extern type delegate_real_##name params;
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET

// 可変長引数用の表の関数は、委譲の引数が公開の宣言と異なるものがあるため、個別に宣言する。
// 可変長引数で書式を受け取る関数は、展開した後の文字列を format に受け取る。
extern int delegate_real_cplat_open_fmt(int flags, int mode, cplat_error *detail_out, const char *format, ...);
extern int delegate_real_cplat_vopen_fmt(int flags, int mode, cplat_error *detail_out, const char *format,
                                         va_list args);
extern int delegate_real_cplat_path_concat_n(char *path_out, size_t path_size, cplat_error *detail_out,
                                             size_t part_count, ...);
extern int delegate_real_cplat_path_join_n(char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count,
                                           ...);
extern int delegate_real_cplat_snprintf(char *dest, size_t dest_size, const char *format, ...);
extern int delegate_real_cplat_vsnprintf(char *dest, size_t dest_size, const char *format, va_list args);
extern int delegate_real_cplat_fprintf(FILE *stream, const char *format, ...);
extern int delegate_real_cplat_vfprintf(FILE *stream, const char *format, va_list args);
extern FILE *delegate_real_cplat_fopen_fmt(const char *modes, cplat_error *detail_out, const char *format, ...);
extern FILE *delegate_real_cplat_vfopen_fmt(const char *modes, cplat_error *detail_out, const char *format,
                                            va_list args);
extern int delegate_real_cplat_remove_fmt(cplat_error *detail_out, const char *format, ...);
extern int delegate_real_cplat_vremove_fmt(cplat_error *detail_out, const char *format, va_list args);
extern int delegate_real_cplat_sscanf(const char *buffer, const char *format, va_list args);
extern int delegate_real_cplat_stat_fmt(cplat_file_stat_t *buf, cplat_error *detail_out, const char *format, ...);
extern int delegate_real_cplat_vstat_fmt(cplat_file_stat_t *buf, cplat_error *detail_out, const char *format,
                                         va_list args);
extern int delegate_real_cplat_mkdir_fmt(cplat_error *detail_out, const char *format, ...);
extern int delegate_real_cplat_vmkdir_fmt(cplat_error *detail_out, const char *format, va_list args);
extern int delegate_real_cplat_access_fmt(int mode, cplat_error *detail_out, const char *format, ...);
extern int delegate_real_cplat_vaccess_fmt(int mode, cplat_error *detail_out, const char *format, va_list args);
extern int delegate_real_cplat_pinned_prompt_readline_fmt_at(cplat_pinned_prompt *screen, cplat_line_buffer *line,
                                                             const char *file, int source_line, const char *fmt,
                                                             va_list args);
extern int delegate_real_cplat_pinned_prompt_printf(cplat_pinned_prompt *screen, cplat_pinned_prompt_channel channel,
                                                    const char *fmt, ...);
extern int delegate_real_cplat_prompt_readline_fmt_at(cplat_prompt *p, cplat_line_buffer *line, const char *file,
                                                      int source_line, const char *fmt, va_list args);
extern int delegate_real_cplat_string_catalog_format(const cplat_string_catalog *catalog, char *dest, size_t dest_size,
                                                     int string_key, ...);
extern int delegate_real_cplat_string_catalog_filter_slot_format(cplat_string_catalog_filter_slot *slot, char *dest,
                                                                 size_t dest_size, int *matched_out, int string_key,
                                                                 ...);
extern int delegate_real_cplat_tracer_writef_at(cplat_tracer *handle, cplat_trace_level level,
                                                const cplat_utc_time *timestamp, const char *format, ...);
extern int delegate_real_cplat_tracer_write_hexf_at(cplat_tracer *handle, cplat_trace_level level,
                                                    const cplat_utc_time *timestamp, const void *data, size_t size,
                                                    const char *format, ...);

// MOCK_CPLAT_ENABLE_CALLER を定義したテストで、test/include_override/cplat/crt/stdlib.h のマクロから呼ばれる。
extern "C"
{
    extern void *mock_cplat_malloc_caller(const char *file, int line, const char *func, size_t size);
    extern void *mock_cplat_malloc_zerofill_caller(const char *file, int line, const char *func, size_t size);
    extern void *mock_cplat_calloc_caller(const char *file, int line, const char *func, size_t count, size_t size);
    extern void *mock_cplat_realloc_caller(const char *file, int line, const char *func, void *ptr, size_t count,
                                           size_t size);
    extern void *mock_cplat_realloc_zerofill_caller(const char *file, int line, const char *func, void *ptr,
                                                    size_t old_count, size_t count, size_t size);
    extern void mock_cplat_free_caller(const char *file, int line, const char *func, void *ptr);
}

class Mock_cplat
{
  public:
#define MOCK_CPLAT_RET(type, name, params, args) MOCK_METHOD(type, name, params);
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET

#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) MOCK_METHOD(type, name, mock_params);
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC

#define MOCK_CPLAT_INTERNAL_RET(type, name, params, args, default_value) MOCK_METHOD(type, name, params);
#define MOCK_CPLAT_INTERNAL_VOID(type, name, params, args)               MOCK_METHOD(type, name, params);
#include <mock_cplat_internal_api_table.h>
#undef MOCK_CPLAT_INTERNAL_VOID
#undef MOCK_CPLAT_INTERNAL_RET

    // 呼び出し元の情報を受け取る確保の関数。既定では、_caller の付かないメソッドへ委ねる。
    MOCK_METHOD(void *, cplat_malloc_caller, (const char *, int, const char *, size_t));
    MOCK_METHOD(void *, cplat_malloc_zerofill_caller, (const char *, int, const char *, size_t));
    MOCK_METHOD(void *, cplat_calloc_caller, (const char *, int, const char *, size_t, size_t));
    MOCK_METHOD(void *, cplat_realloc_caller, (const char *, int, const char *, void *, size_t, size_t));
    MOCK_METHOD(void *, cplat_realloc_zerofill_caller,
                (const char *, int, const char *, void *, size_t, size_t, size_t));
    MOCK_METHOD(void, cplat_free_caller, (const char *, int, const char *, void *));

    Mock_cplat();
    virtual ~Mock_cplat();
};

extern Mock_cplat *_mock_cplat;

#endif /* MOCK_CPLAT_H */
