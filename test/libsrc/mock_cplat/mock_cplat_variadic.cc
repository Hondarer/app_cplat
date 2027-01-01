#include <cplat/base/platform.h>
#include <testfw.h>
#include <mock_trace.h>
#include <mock_cplat.h>

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

// 可変長引数用の表の関数を定義する。
// 可変長引数と va_list は、そのままではほかの関数へ渡し直せないため、受け取り方ごとに分けて定義する。

#define MOCK_CPLAT_EXPAND(...) __VA_ARGS__

#define MOCK_CPLAT_REAL(name) reinterpret_cast<decltype(&name)>(resolveSharedSymbolOrExit(kLibCplatName, #name))

// mock が登録されていればメソッドを、なければ real を呼び、呼び出しを記録する。
#define MOCK_CPLAT_CALL(ret, name, args, trace_args, real) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) trace_args; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            ret = mock_call->name args; \
        } \
        else \
        { \
            ret = real; \
        } \
        trace.finish(ret); \
    }

std::vector<char> mock_cplat_expand_format(const char *format, va_list args)
{
    char *text;
    std::vector<char> buf;

    if (format == nullptr)
    {
        return std::vector<char>(1u, '\0');
    }

    /* 必要長の算出と確保は testfw の allocvprintf に委ねる (mock_libc の書式系モックと同じ方式) */
    text = allocvprintf(format, args);
    if (text == nullptr)
    {
        return std::vector<char>(1u, '\0');
    }

    buf.assign(text, text + strlen(text) + 1u);
    free(text);

    return buf;
}

// ---------------------------------------------------------------------------
// 可変長引数で書式を受け取る関数
//
// 書式を展開した文字列 text を、メソッドと実関数へ渡す。
// delegate_real_<関数> は、展開した後の文字列を format に受け取り、書式として解釈させずに実関数へ渡す。
// ---------------------------------------------------------------------------

#define MOCK_CPLAT_FORMAT(type, name, params, args, real_args) \
    type delegate_real_##name params \
    { \
        static const auto real_fn = MOCK_CPLAT_REAL(name); \
        return real_fn real_args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        type mock_ret; \
        va_list variadic_args; \
        va_start(variadic_args, format); \
        const std::vector<char> expanded = mock_cplat_expand_format(format, variadic_args); \
        va_end(variadic_args); \
        const char *const text = expanded.data(); \
        MOCK_CPLAT_CALL(mock_ret, name, args, args, delegate_real_##name args) \
        return mock_ret; \
    }

// clang-format off
MOCK_CPLAT_FORMAT(int, cplat_open_fmt, (int flags, int mode, cplat_error *detail_out, const char *format, ...), (flags, mode, detail_out, text), (flags, mode, detail_out, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_snprintf, (char *dest, size_t dest_size, const char *format, ...), (dest, dest_size, text), (dest, dest_size, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_fprintf, (FILE *stream, const char *format, ...), (stream, text), (stream, "%s", format))
MOCK_CPLAT_FORMAT(FILE *, cplat_fopen_fmt, (const char *modes, cplat_error *detail_out, const char *format, ...), (modes, detail_out, text), (modes, detail_out, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_remove_fmt, (cplat_error *detail_out, const char *format, ...), (detail_out, text), (detail_out, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_stat_fmt, (cplat_file_stat_t *buf, cplat_error *detail_out, const char *format, ...), (buf, detail_out, text), (buf, detail_out, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_mkdir_fmt, (cplat_error *detail_out, const char *format, ...), (detail_out, text), (detail_out, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_access_fmt, (int mode, cplat_error *detail_out, const char *format, ...), (mode, detail_out, text), (mode, detail_out, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_pinned_prompt_printf, (cplat_pinned_prompt *screen, cplat_pinned_prompt_channel channel, const char *format, ...), (screen, channel, text), (screen, channel, "%s", (format != nullptr) ? format : ""))
MOCK_CPLAT_FORMAT(int, cplat_tracer_writef_at, (cplat_tracer *handle, cplat_trace_level level, const cplat_utc_time *timestamp, const char *format, ...), (handle, level, timestamp, text), (handle, level, timestamp, "%s", format))
MOCK_CPLAT_FORMAT(int, cplat_tracer_write_hexf_at, (cplat_tracer *handle, cplat_trace_level level, const cplat_utc_time *timestamp, const void *data, size_t size, const char *format, ...), (handle, level, timestamp, data, size, text), (handle, level, timestamp, data, size, "%s", format))

// clang-format on

// ---------------------------------------------------------------------------
// va_list で書式を受け取る関数
//
// メソッドには、書式を展開した文字列 text を渡す。実関数には、受け取った書式と va_list をそのまま渡す。
// ---------------------------------------------------------------------------

#define MOCK_CPLAT_VFORMAT(type, name, params, args, real_args) \
    type delegate_real_##name params \
    { \
        static const auto real_fn = MOCK_CPLAT_REAL(name); \
        return real_fn real_args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        type mock_ret; \
        const std::vector<char> expanded = mock_cplat_expand_format(format, format_args); \
        const char *const text = expanded.data(); \
        MOCK_CPLAT_CALL(mock_ret, name, args, args, delegate_real_##name real_args) \
        return mock_ret; \
    }

// clang-format off
MOCK_CPLAT_VFORMAT(int, cplat_vopen_fmt, (int flags, int mode, cplat_error *detail_out, const char *format, va_list format_args), (flags, mode, detail_out, text), (flags, mode, detail_out, format, format_args))
MOCK_CPLAT_VFORMAT(int, cplat_vsnprintf, (char *dest, size_t dest_size, const char *format, va_list format_args), (dest, dest_size, text), (dest, dest_size, format, format_args))
MOCK_CPLAT_VFORMAT(int, cplat_vfprintf, (FILE *stream, const char *format, va_list format_args), (stream, text), (stream, format, format_args))
MOCK_CPLAT_VFORMAT(FILE *, cplat_vfopen_fmt, (const char *modes, cplat_error *detail_out, const char *format, va_list format_args), (modes, detail_out, text), (modes, detail_out, format, format_args))
MOCK_CPLAT_VFORMAT(int, cplat_vremove_fmt, (cplat_error *detail_out, const char *format, va_list format_args), (detail_out, text), (detail_out, format, format_args))
MOCK_CPLAT_VFORMAT(int, cplat_vstat_fmt, (cplat_file_stat_t *buf, cplat_error *detail_out, const char *format, va_list format_args), (buf, detail_out, text), (buf, detail_out, format, format_args))
MOCK_CPLAT_VFORMAT(int, cplat_vmkdir_fmt, (cplat_error *detail_out, const char *format, va_list format_args), (detail_out, text), (detail_out, format, format_args))
MOCK_CPLAT_VFORMAT(int, cplat_vaccess_fmt, (int mode, cplat_error *detail_out, const char *format, va_list format_args), (mode, detail_out, text), (mode, detail_out, format, format_args))

// clang-format on

// ---------------------------------------------------------------------------
// 可変長引数を、va_list を受け取る実関数へ渡す関数
//
// メソッドには、可変長引数を va_list で渡す。
// ---------------------------------------------------------------------------

#define MOCK_CPLAT_FORWARD(name, real_name, last, params, args, trace_args) \
    int delegate_real_##name params \
    { \
        int real_ret; \
        va_list variadic_args; \
        va_start(variadic_args, last); \
        real_ret = delegate_real_##real_name args; \
        va_end(variadic_args); \
        return real_ret; \
    } \
    MOCK_WEAK_IMPL(int, name, MOCK_CPLAT_EXPAND params) \
    { \
        int mock_ret; \
        va_list variadic_args; \
        va_start(variadic_args, last); \
        MOCK_CPLAT_CALL(mock_ret, name, args, trace_args, delegate_real_##real_name args) \
        va_end(variadic_args); \
        return mock_ret; \
    }

// clang-format off
MOCK_CPLAT_FORWARD(cplat_path_concat_n, cplat_vpath_concat_n, part_count, (char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, ...), (path_out, path_size, detail_out, part_count, variadic_args), (path_out, path_size, detail_out, part_count))
MOCK_CPLAT_FORWARD(cplat_path_join_n, cplat_vpath_join_n, part_count, (char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, ...), (path_out, path_size, detail_out, part_count, variadic_args), (path_out, path_size, detail_out, part_count))
MOCK_CPLAT_FORWARD(cplat_string_catalog_format, cplat_string_catalog_vformat, string_key, (const cplat_string_catalog *catalog, char *dest, size_t dest_size, int string_key, ...), (catalog, dest, dest_size, string_key, variadic_args), (catalog, dest, dest_size, string_key))
MOCK_CPLAT_FORWARD(cplat_string_catalog_filter_slot_format, cplat_string_catalog_filter_slot_vformat, string_key, (cplat_string_catalog_filter_slot *slot, char *dest, size_t dest_size, int *matched_out, int string_key, ...), (slot, dest, dest_size, matched_out, string_key, variadic_args), (slot, dest, dest_size, matched_out, string_key))

// clang-format on

// ---------------------------------------------------------------------------
// 対応する va_list 版の公開の関数がない、または引数が異なる関数
// ---------------------------------------------------------------------------

int delegate_real_cplat_sscanf(const char *buffer, const char *format, va_list args)
{
    return delegate_real_cplat_vsscanf(buffer, format, args);
}

MOCK_WEAK_IMPL(int, cplat_sscanf, const char *buffer, const char *format, ...)
{
    int mock_ret;
    va_list args;

    va_start(args, format);
    MOCK_CPLAT_CALL(mock_ret, cplat_sscanf, (buffer, format, args), (buffer, format),
                    delegate_real_cplat_sscanf(buffer, format, args))
    va_end(args);

    return mock_ret;
}

int delegate_real_cplat_pinned_prompt_readline_fmt_at(cplat_pinned_prompt *screen, cplat_line_buffer *line,
                                                      const char *file, int source_line, const char *fmt, va_list args)
{
    /* 実装側は必要長に応じてバッファーを伸長するため、モックでも切り詰めずに展開する */
    const std::vector<char> prompt = mock_cplat_expand_format(fmt, args);

    return delegate_real_cplat_pinned_prompt_readline_at(screen, line, prompt.data(), file, source_line);
}

MOCK_WEAK_IMPL(int, cplat_pinned_prompt_readline_fmt_at, cplat_pinned_prompt *screen, cplat_line_buffer *line,
               const char *file, int source_line, const char *fmt, ...)
{
    int mock_ret;
    va_list args;

    va_start(args, fmt);
    const std::vector<char> prompt = mock_cplat_expand_format(fmt, args);
    const char *const text = prompt.data();
    MOCK_CPLAT_CALL(mock_ret, cplat_pinned_prompt_readline_fmt_at, (screen, line, file, source_line, fmt, args),
                    (screen, line, file, source_line, text),
                    delegate_real_cplat_pinned_prompt_readline_fmt_at(screen, line, file, source_line, fmt, args))
    va_end(args);

    return mock_ret;
}

int delegate_real_cplat_prompt_readline_fmt_at(cplat_prompt *p, cplat_line_buffer *line, const char *file,
                                               int source_line, const char *fmt, va_list args)
{
    /* 実装側は必要長に応じてバッファーを伸長するため、モックでも切り詰めずに展開する */
    const std::vector<char> prompt = mock_cplat_expand_format(fmt, args);

    return delegate_real_cplat_prompt_readline_at(p, line, prompt.data(), file, source_line);
}

MOCK_WEAK_IMPL(int, cplat_prompt_readline_fmt_at, cplat_prompt *p, cplat_line_buffer *line, const char *file,
               int source_line, const char *fmt, ...)
{
    int mock_ret;
    va_list args;

    va_start(args, fmt);
    const std::vector<char> prompt = mock_cplat_expand_format(fmt, args);
    const char *const text = prompt.data();
    MOCK_CPLAT_CALL(mock_ret, cplat_prompt_readline_fmt_at, (p, line, file, source_line, fmt, args),
                    (p, line, file, source_line, text),
                    delegate_real_cplat_prompt_readline_fmt_at(p, line, file, source_line, fmt, args))
    va_end(args);

    return mock_ret;
}
