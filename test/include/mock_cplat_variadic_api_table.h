// libcplat が公開する関数のうち、mock のメソッドの引数が、公開の宣言と異なるものを記す。
// 列は、戻り値の型、関数名、公開の仮引数、mock のメソッドの仮引数。
// 可変長引数の関数と、va_list を受け取り、書式を展開した文字列をメソッドへ渡す関数が当てはまる。
// 実装は libsrc/mock_cplat/mock_cplat_variadic.cc に置く。
// 繰り返し展開するため、インクルード ガードを置かない。
#ifndef MOCK_CPLAT_VARIADIC
    #error Define MOCK_CPLAT_VARIADIC before including mock_cplat_variadic_api_table.h
#endif

// clang-format off
// cplat/crt/fcntl.h
MOCK_CPLAT_VARIADIC(int, cplat_open_fmt, (int flags, int mode, cplat_error *detail_out, const char *format, ...), (int flags, int mode, cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vopen_fmt, (int flags, int mode, cplat_error *detail_out, const char *format, va_list args), (int flags, int mode, cplat_error *detail_out, const char *format))

// cplat/crt/path.h
MOCK_CPLAT_VARIADIC(int, cplat_path_concat_n, (char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, ...), (char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, va_list args))
MOCK_CPLAT_VARIADIC(int, cplat_path_join_n, (char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, ...), (char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, va_list args))

// cplat/crt/stdio.h
MOCK_CPLAT_VARIADIC(int, cplat_snprintf, (char *dest, size_t dest_size, const char *format, ...), (char *dest, size_t dest_size, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vsnprintf, (char *dest, size_t dest_size, const char *format, va_list args), (char *dest, size_t dest_size, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_fprintf, (FILE *stream, const char *format, ...), (FILE *stream, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vfprintf, (FILE *stream, const char *format, va_list args), (FILE *stream, const char *format))
MOCK_CPLAT_VARIADIC(FILE *, cplat_fopen_fmt, (const char *modes, cplat_error *detail_out, const char *format, ...), (const char *modes, cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(FILE *, cplat_vfopen_fmt, (const char *modes, cplat_error *detail_out, const char *format, va_list args), (const char *modes, cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_remove_fmt, (cplat_error *detail_out, const char *format, ...), (cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vremove_fmt, (cplat_error *detail_out, const char *format, va_list args), (cplat_error *detail_out, const char *format))

// cplat/crt/string.h
MOCK_CPLAT_VARIADIC(int, cplat_sscanf, (const char *buffer, const char *format, ...), (const char *buffer, const char *format, va_list args))

// cplat/crt/sys/stat.h
MOCK_CPLAT_VARIADIC(int, cplat_stat_fmt, (cplat_file_stat_t *buf, cplat_error *detail_out, const char *format, ...), (cplat_file_stat_t *buf, cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vstat_fmt, (cplat_file_stat_t *buf, cplat_error *detail_out, const char *format, va_list args), (cplat_file_stat_t *buf, cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_mkdir_fmt, (cplat_error *detail_out, const char *format, ...), (cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vmkdir_fmt, (cplat_error *detail_out, const char *format, va_list args), (cplat_error *detail_out, const char *format))

// cplat/crt/unistd.h
MOCK_CPLAT_VARIADIC(int, cplat_access_fmt, (int mode, cplat_error *detail_out, const char *format, ...), (int mode, cplat_error *detail_out, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_vaccess_fmt, (int mode, cplat_error *detail_out, const char *format, va_list args), (int mode, cplat_error *detail_out, const char *format))

// cplat/prompt/pinned_prompt.h
MOCK_CPLAT_VARIADIC(int, cplat_pinned_prompt_readline_fmt_at, (cplat_pinned_prompt *screen, cplat_line_buffer *line, const char *file, int source_line, const char *fmt, ...), (cplat_pinned_prompt *screen, cplat_line_buffer *line, const char *file, int source_line, const char *fmt, va_list args))
MOCK_CPLAT_VARIADIC(int, cplat_pinned_prompt_printf, (cplat_pinned_prompt *screen, cplat_pinned_prompt_channel channel, const char *fmt, ...), (cplat_pinned_prompt *screen, cplat_pinned_prompt_channel channel, const char *fmt))

// cplat/prompt/prompt.h
MOCK_CPLAT_VARIADIC(int, cplat_prompt_readline_fmt_at, (cplat_prompt *p, cplat_line_buffer *line, const char *file, int source_line, const char *fmt, ...), (cplat_prompt *p, cplat_line_buffer *line, const char *file, int source_line, const char *fmt, va_list args))

// cplat/string_catalog/filter.h
MOCK_CPLAT_VARIADIC(int, cplat_string_catalog_filter_slot_format, (cplat_string_catalog_filter_slot *slot, char *dest, size_t dest_size, int *matched_out, int string_key, ...), (cplat_string_catalog_filter_slot *slot, char *dest, size_t dest_size, int *matched_out, int string_key, va_list args))

// cplat/string_catalog/string_catalog.h
MOCK_CPLAT_VARIADIC(int, cplat_string_catalog_format, (const cplat_string_catalog *catalog, char *dest, size_t dest_size, int string_key, ...), (const cplat_string_catalog *catalog, char *dest, size_t dest_size, int string_key, va_list args))

// cplat/trace/tracer.h
MOCK_CPLAT_VARIADIC(int, cplat_tracer_writef_at, (cplat_tracer *handle, cplat_trace_level level, const cplat_utc_time *timestamp, const char *format, ...), (cplat_tracer *handle, cplat_trace_level level, const cplat_utc_time *timestamp, const char *format))
MOCK_CPLAT_VARIADIC(int, cplat_tracer_write_hexf_at, (cplat_tracer *handle, cplat_trace_level level, const cplat_utc_time *timestamp, const void *data, size_t size, const char *format, ...), (cplat_tracer *handle, cplat_trace_level level, const cplat_utc_time *timestamp, const void *data, size_t size, const char *format))

// clang-format on
