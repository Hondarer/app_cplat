#include <testfw.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include <cplat/base/error.h>
#include <cplat/test/syslog_test.h>
#include <cplat/base/platform.h>
#include <cplat/account/account.h>
#include <cplat/account/account_token.h>
#include <cplat/argparser/argparser.h>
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
#include <cplat/base/error_message.h>
#include <cplat/crypto/crypto.h>
#include <cplat/crypto/random.h>
#include <cplat/net/byteorder.h>
#include <cplat/net/endpoint.h>
#include <cplat/net/socket.h>
#include <cplat/hashtable/hashtable.h>
#include <cplat/mmap/mmap.h>
#include <cplat/prompt/pinned_prompt.h>
#include <cplat/prompt/prompt.h>
#include <cplat/runtime/abort.h>
#include <cplat/runtime/elevated_process.h>
#include <cplat/locale/ui_language.h>
#include <cplat/runtime/host.h>
#include <cplat/runtime/memory_lock.h>
#include <cplat/regex/regex.h>

#include <cplat/runtime/module.h>
#include <cplat/runtime/process.h>
#include <cplat/runtime/shutdown.h>
#include <cplat/runtime/sym_loader.h>
#include <cplat/service/service.h>
#include <cplat/session/session.h>
#include <cplat/session/session_id.h>
#include <cplat/string_catalog/filter.h>
#include <cplat/string_catalog/string_catalog.h>
#include <cplat/sync/sync.h>
#include <cplat/trace/trace_file.h>
#include <cplat/trace/tracer.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/account_token_windows.h>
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

// libcplat が公開エクスポートすべき関数の一覧。
// 関数の追加・削除は、このテーブルのみを編集する。
// 名前一致チェックとシグネチャの static_assert は、いずれも本テーブルから生成する。
#define CPLAT_EXPORT_TABLE_COMMON(EXPORT_ENTRY) \
    /* cplat/account/account.h */ \
    EXPORT_ENTRY(cplat_account_get_current, int(CPLAT_API *)(cplat_account_kind kind, cplat_account_current which, \
                                                             cplat_account_id * id_out, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_account_lookup_name, int(CPLAT_API *)(const char *name, cplat_account_kind kind, \
                                                             cplat_account_id *id_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_account_get_name, int(CPLAT_API *)(char *name_out, size_t name_size, cplat_error *detail_out, \
                                                          const cplat_account_id *id)) \
    EXPORT_ENTRY(cplat_account_id_to_string, \
                 int(CPLAT_API *)(char *text_out, size_t text_size, const cplat_account_id *id)) \
    EXPORT_ENTRY(cplat_account_id_from_string, \
                 int(CPLAT_API *)(cplat_account_id * id_out, const char *text, cplat_account_kind kind)) \
    EXPORT_ENTRY(cplat_account_id_equals, \
                 int(CPLAT_API *)(const cplat_account_id *left, const cplat_account_id *right)) \
    /* cplat/account/account_token.h */ \
    EXPORT_ENTRY( \
        cplat_account_token_from_id, \
        int(CPLAT_API *)(const cplat_account_id *id, cplat_account_token **token_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_account_token_get_id, int(CPLAT_API *)(const cplat_account_token *token, \
                                                              cplat_account_id *id_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_account_token_dispose, void(CPLAT_API *)(cplat_account_token * token)) \
    /* cplat/argparser/argparser.h */ \
    EXPORT_ENTRY(cplat_argparser_handle_create, \
                 cplat_argparser *(CPLAT_API *)(int argc, char *const *argv, const cplat_argparser_options *options)) \
    EXPORT_ENTRY(cplat_argparser_init, int(CPLAT_API *)(int argc, char *const *argv, const char *description)) \
    EXPORT_ENTRY(cplat_argparser_handle_dispose, void(CPLAT_API *)(cplat_argparser * parser)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_flag, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *description, int *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_flag, int(CPLAT_API *)(const char *short_name, const char *long_name, \
                                                                 const char *description, int *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, int *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_string, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  const char **storage)) \
    EXPORT_ENTRY(cplat_argparser_register_option_string, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, const char **storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, int *storage, \
                                  size_t capacity, size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int_array, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int *storage, size_t capacity, \
                                  size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_string_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  const char **storage, size_t capacity, size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_register_option_string_array, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, const char **storage, size_t capacity, \
                                  size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_string, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, const char **storage)) \
    EXPORT_ENTRY( \
        cplat_argparser_register_positional_string, \
        int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, const char **storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int *storage, size_t capacity, size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int_array, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int *storage, \
                                  size_t capacity, size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_string_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, const char **storage, size_t capacity, size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_string_array, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, const char **storage, \
                                  size_t capacity, size_t *count)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, int *storage, \
                                  int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int_range, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int *storage, int min_value, \
                                  int max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int64, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  int64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int64, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int64_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  int64_t *storage, int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int64_range, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int64_t *storage, int64_t min_value, \
                                  int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_uint64, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  uint64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_option_uint64, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, uint64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_uint64_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  uint64_t *storage, uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_option_uint64_range, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, uint64_t *storage, uint64_t min_value, \
                                  uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int_array_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, int *storage, \
                                  size_t capacity, size_t *count_out, int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int_array_range, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int *storage, size_t capacity, \
                                  size_t *count_out, int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int64_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  int64_t *storage, size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int64_array, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int64_t *storage, size_t capacity, \
                                  size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_int64_array_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  int64_t *storage, size_t capacity, size_t *count_out, int64_t min_value, \
                                  int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_option_int64_array_range, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, int64_t *storage, size_t capacity, \
                                  size_t *count_out, int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_uint64_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  uint64_t *storage, size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_register_option_uint64_array, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, uint64_t *storage, size_t capacity, \
                                  size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_option_uint64_array_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *short_name, const char *long_name, \
                                  const char *value_name, const char *description, unsigned int flags, \
                                  uint64_t *storage, size_t capacity, size_t *count_out, uint64_t min_value, \
                                  uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_option_uint64_array_range, \
                 int(CPLAT_API *)(const char *short_name, const char *long_name, const char *value_name, \
                                  const char *description, unsigned int flags, uint64_t *storage, size_t capacity, \
                                  size_t *count_out, uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int *storage, int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int_range, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int *storage, \
                                  int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int64, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int64, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int64_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int64_t *storage, int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int64_range, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int64_t *storage, \
                                  int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_uint64, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, uint64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_uint64, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, uint64_t *storage)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_uint64_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, uint64_t *storage, uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_uint64_range, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, uint64_t *storage, \
                                  uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int_array_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int *storage, size_t capacity, size_t *count_out, int min_value, \
                                  int max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int_array_range, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int *storage, \
                                  size_t capacity, size_t *count_out, int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int64_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int64_t *storage, size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int64_array, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int64_t *storage, \
                                  size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_int64_array_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, int64_t *storage, size_t capacity, size_t *count_out, \
                                  int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_int64_array_range, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, int64_t *storage, \
                                  size_t capacity, size_t *count_out, int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_uint64_array, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, uint64_t *storage, size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_uint64_array, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, uint64_t *storage, \
                                  size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_argparser_handle_register_positional_uint64_array_range, \
                 int(CPLAT_API *)(cplat_argparser * parser, const char *name, const char *description, \
                                  unsigned int flags, uint64_t *storage, size_t capacity, size_t *count_out, \
                                  uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_register_positional_uint64_array_range, \
                 int(CPLAT_API *)(const char *name, const char *description, unsigned int flags, uint64_t *storage, \
                                  size_t capacity, size_t *count_out, uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_argparser_handle_is_specified, \
                 int(CPLAT_API *)(const cplat_argparser *parser, const char *name, int *specified_out)) \
    EXPORT_ENTRY(cplat_argparser_is_specified, int(CPLAT_API *)(const char *name, int *specified_out)) \
    EXPORT_ENTRY(cplat_argparser_handle_parse, int(CPLAT_API *)(cplat_argparser * parser)) \
    EXPORT_ENTRY(cplat_argparser_parse, int(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_error, int(CPLAT_API *)(const cplat_argparser *parser)) \
    EXPORT_ENTRY(cplat_argparser_get_error, int(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_error_target, const char *(CPLAT_API *)(const cplat_argparser *parser)) \
    EXPORT_ENTRY(cplat_argparser_get_error_target, const char *(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_error_index, int(CPLAT_API *)(const cplat_argparser *parser)) \
    EXPORT_ENTRY(cplat_argparser_get_error_index, int(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_error_message, \
                 int(CPLAT_API *)(const cplat_argparser *parser, char *buffer, size_t buffer_size)) \
    EXPORT_ENTRY(cplat_argparser_get_error_message, int(CPLAT_API *)(char *buffer, size_t buffer_size)) \
    EXPORT_ENTRY(cplat_argparser_handle_set_validation_error, \
                 int(CPLAT_API *)(cplat_argparser * parser, int error, const char *target, const char *message)) \
    EXPORT_ENTRY(cplat_argparser_set_validation_error, \
                 int(CPLAT_API *)(int error, const char *target, const char *message)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_program_name, const char *(CPLAT_API *)(const cplat_argparser *parser)) \
    EXPORT_ENTRY(cplat_argparser_get_program_name, const char *(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_usage, int(CPLAT_API *)(const cplat_argparser *parser, char *buffer, \
                                                                    size_t buffer_size, size_t *required_size)) \
    EXPORT_ENTRY(cplat_argparser_get_usage, int(CPLAT_API *)(char *buffer, size_t buffer_size, size_t *required_size)) \
    EXPORT_ENTRY(cplat_argparser_handle_print_usage, int(CPLAT_API *)(const cplat_argparser *parser, FILE *stream)) \
    EXPORT_ENTRY(cplat_argparser_print_usage, int(CPLAT_API *)(FILE * stream)) \
    EXPORT_ENTRY(cplat_argparser_handle_print_error_messages, \
                 int(CPLAT_API *)(const cplat_argparser *parser, FILE *stream)) \
    EXPORT_ENTRY(cplat_argparser_print_error_messages, int(CPLAT_API *)(FILE * stream)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_register_error_count, size_t(CPLAT_API *)(const cplat_argparser *parser)) \
    EXPORT_ENTRY(cplat_argparser_get_register_error_count, size_t(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_register_error, \
                 int(CPLAT_API *)(const cplat_argparser *parser, size_t index)) \
    EXPORT_ENTRY(cplat_argparser_get_register_error, int(CPLAT_API *)(size_t index)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_register_error_target, \
                 const char *(CPLAT_API *)(const cplat_argparser *parser, size_t index)) \
    EXPORT_ENTRY(cplat_argparser_get_register_error_target, const char *(CPLAT_API *)(size_t index)) \
    EXPORT_ENTRY(cplat_argparser_handle_get_register_error_message, \
                 int(CPLAT_API *)(const cplat_argparser *parser, size_t index, char *buffer, size_t buffer_size)) \
    EXPORT_ENTRY(cplat_argparser_get_register_error_message, \
                 int(CPLAT_API *)(size_t index, char *buffer, size_t buffer_size)) \
    EXPORT_ENTRY(cplat_argparser_handle_print_register_error_messages, \
                 int(CPLAT_API *)(const cplat_argparser *parser, FILE *stream)) \
    EXPORT_ENTRY(cplat_argparser_print_register_error_messages, int(CPLAT_API *)(FILE * stream)) \
    /* cplat/hashtable/hashtable.h */ \
    EXPORT_ENTRY(cplat_hashtable_required_size, \
                 int(CPLAT_API *)(const cplat_hashtable_config *config, size_t *mgmt_size_out, size_t *data_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_create, \
                 int(CPLAT_API *)(const cplat_hashtable_config *config, void *buf_mgmt, size_t buf_mgmt_size, \
                                  void *buf_data, size_t buf_data_size, cplat_hashtable **ht_out)) \
    EXPORT_ENTRY(cplat_hashtable_create_growable, \
                 int(CPLAT_API *)(const cplat_hashtable_config *initial_config, \
                                  const cplat_hashtable_growth_config *growth_config, cplat_hashtable **ht_out)) \
    EXPORT_ENTRY(cplat_hashtable_attach, int(CPLAT_API *)(void *buf_mgmt, size_t buf_mgmt_size, void *buf_data, \
                                                          size_t buf_data_size, cplat_hashtable **ht_out)) \
    EXPORT_ENTRY(cplat_hashtable_validate, int(CPLAT_API *)(const cplat_hashtable *ht)) \
    EXPORT_ENTRY(cplat_hashtable_get_config_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const cplat_hashtable_config **config_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_config_val, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, cplat_hashtable_config *config_out)) \
    EXPORT_ENTRY(cplat_hashtable_buffer_size, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, size_t *mgmt_size_out, size_t *data_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_buffer_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void **mgmt_out, const void **data_out)) \
    EXPORT_ENTRY(cplat_hashtable_add, int(CPLAT_API *)(cplat_hashtable * ht, const void *key, const void *value, \
                                                       cplat_hashtable_add_deleted_policy deleted_policy)) \
    EXPORT_ENTRY(cplat_hashtable_add_with_key_size, \
                 int(CPLAT_API *)(cplat_hashtable * ht, const void *key, size_t key_size, const void *value, \
                                  cplat_hashtable_add_deleted_policy deleted_policy)) \
    EXPORT_ENTRY(cplat_hashtable_upsert, \
                 int(CPLAT_API *)(cplat_hashtable * ht, const void *key, const void *value, int *inserted_out)) \
    EXPORT_ENTRY(cplat_hashtable_upsert_with_key_size, \
                 int(CPLAT_API *)(cplat_hashtable * ht, const void *key, size_t key_size, const void *value, \
                                  int *inserted_out)) \
    EXPORT_ENTRY(cplat_hashtable_insert_direct, \
                 int(CPLAT_API *)(cplat_hashtable * ht, uint64_t record, const void *key, int status, \
                                  const void *value, const cplat_utc_time *timestamp, uint64_t generation)) \
    EXPORT_ENTRY(cplat_hashtable_insert_direct_with_key_size, \
                 int(CPLAT_API *)(cplat_hashtable * ht, uint64_t record, const void *key, size_t key_size, int status, \
                                  const void *value, const cplat_utc_time *timestamp, uint64_t generation)) \
    EXPORT_ENTRY(cplat_hashtable_update, int(CPLAT_API *)(cplat_hashtable * ht, const void *key, const void *value)) \
    EXPORT_ENTRY(cplat_hashtable_update_with_key_size, \
                 int(CPLAT_API *)(cplat_hashtable * ht, const void *key, size_t key_size, const void *value)) \
    EXPORT_ENTRY(cplat_hashtable_update_rec, \
                 int(CPLAT_API *)(cplat_hashtable * ht, uint64_t record, const void *value)) \
    EXPORT_ENTRY(cplat_hashtable_find_value_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, const void **value_out)) \
    EXPORT_ENTRY( \
        cplat_hashtable_find_value_ref_with_key_size, \
        int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, size_t key_size, const void **value_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_value_copy, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, void *dest, size_t dest_size, \
                                  size_t *required_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_value_copy_with_key_size, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, size_t key_size, void *dest, \
                                  size_t dest_size, size_t *required_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_recno, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, uint64_t *record_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_recno_with_key_size, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, size_t key_size, uint64_t *record_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_key_ref, int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, \
                                                               const void **key_out, size_t *key_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_key_copy, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, void *dest, size_t dest_size, \
                                  size_t *required_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_value_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, const void **value_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_value_copy, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, void *dest, size_t dest_size, \
                                  size_t *required_size_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_status, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, int *status_out)) \
    EXPORT_ENTRY(cplat_hashtable_next_record, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t from, unsigned int status_mask, \
                                  uint64_t *record_out, int *has_record_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_timestamp_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, const cplat_utc_time **timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_timestamp_val, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, cplat_utc_time *timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_generation, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t record, uint64_t *generation_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_table_timestamp_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const cplat_utc_time **timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_table_timestamp_val, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, cplat_utc_time *timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_get_table_generation, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, uint64_t *generation_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_timestamp_ref, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, const cplat_utc_time **timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_timestamp_ref_with_key_size, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, size_t key_size, \
                                  const cplat_utc_time **timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_timestamp_val, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, cplat_utc_time *timestamp_out)) \
    EXPORT_ENTRY( \
        cplat_hashtable_find_timestamp_val_with_key_size, \
        int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, size_t key_size, cplat_utc_time *timestamp_out)) \
    EXPORT_ENTRY(cplat_hashtable_find_generation, \
                 int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, uint64_t *generation_out)) \
    EXPORT_ENTRY( \
        cplat_hashtable_find_generation_with_key_size, \
        int(CPLAT_API *)(const cplat_hashtable *ht, const void *key, size_t key_size, uint64_t *generation_out)) \
    EXPORT_ENTRY(cplat_hashtable_count_status, int(CPLAT_API *)(const cplat_hashtable *ht, size_t *in_use_out, \
                                                                size_t *deleted_out, size_t *empty_out)) \
    EXPORT_ENTRY(cplat_hashtable_count, int(CPLAT_API *)(const cplat_hashtable *ht, size_t *count_out)) \
    EXPORT_ENTRY(cplat_hashtable_deleted_count, int(CPLAT_API *)(const cplat_hashtable *ht, size_t *count_out)) \
    EXPORT_ENTRY(cplat_hashtable_empty_count, int(CPLAT_API *)(const cplat_hashtable *ht, size_t *count_out)) \
    EXPORT_ENTRY(cplat_hashtable_delete, int(CPLAT_API *)(cplat_hashtable * ht, const void *key)) \
    EXPORT_ENTRY(cplat_hashtable_delete_with_key_size, \
                 int(CPLAT_API *)(cplat_hashtable * ht, const void *key, size_t key_size)) \
    EXPORT_ENTRY(cplat_hashtable_delete_rec, int(CPLAT_API *)(cplat_hashtable * ht, uint64_t record)) \
    EXPORT_ENTRY(cplat_hashtable_push_deleted, int(CPLAT_API *)(cplat_hashtable * ht)) \
    EXPORT_ENTRY(cplat_hashtable_purge_deleted, int(CPLAT_API *)(cplat_hashtable * ht)) \
    EXPORT_ENTRY(cplat_hashtable_compact, int(CPLAT_API *)(cplat_hashtable * ht)) \
    EXPORT_ENTRY(cplat_hashtable_resize, \
                 int(CPLAT_API *)(cplat_hashtable * ht, const cplat_hashtable_config *new_config)) \
    EXPORT_ENTRY(cplat_hashtable_rebuild_into, \
                 int(CPLAT_API *)(const cplat_hashtable *src, const cplat_hashtable_config *new_config, \
                                  void *buf_mgmt, size_t buf_mgmt_size, void *buf_data, size_t buf_data_size, \
                                  cplat_hashtable **ht_out)) \
    EXPORT_ENTRY(cplat_hashtable_clear, int(CPLAT_API *)(cplat_hashtable * ht)) \
    EXPORT_ENTRY(cplat_hashtable_dispose, void(CPLAT_API *)(cplat_hashtable * ht)) \
    /* cplat/clock/timespan.h */ \
    EXPORT_ENTRY(cplat_timespan_zero, cplat_timespan(CPLAT_API *)()) \
    EXPORT_ENTRY(cplat_timespan_infinity, cplat_timespan(CPLAT_API *)()) \
    EXPORT_ENTRY(cplat_timespan_is_zero, bool(CPLAT_API *)(cplat_timespan)) \
    EXPORT_ENTRY(cplat_timespan_is_infinity, bool(CPLAT_API *)(cplat_timespan)) \
    EXPORT_ENTRY(cplat_timespan_from_parts, int(CPLAT_API *)(int64_t, int64_t, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_normalize, int(CPLAT_API *)(const cplat_timespan *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_from_nanoseconds, int(CPLAT_API *)(int64_t, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_to_nanoseconds, int(CPLAT_API *)(const cplat_timespan *, int64_t *)) \
    EXPORT_ENTRY(cplat_timespan_from_microseconds, int(CPLAT_API *)(int64_t, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_to_microseconds, int(CPLAT_API *)(const cplat_timespan *, int64_t *)) \
    EXPORT_ENTRY(cplat_timespan_from_milliseconds, int(CPLAT_API *)(int64_t, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_to_milliseconds, int(CPLAT_API *)(const cplat_timespan *, int64_t *)) \
    EXPORT_ENTRY(cplat_timespan_from_seconds, int(CPLAT_API *)(int64_t, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_to_seconds, int(CPLAT_API *)(const cplat_timespan *, int64_t *)) \
    EXPORT_ENTRY(cplat_timespan_add, \
                 int(CPLAT_API *)(const cplat_timespan *, const cplat_timespan *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_subtract, \
                 int(CPLAT_API *)(const cplat_timespan *, const cplat_timespan *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_negate, int(CPLAT_API *)(const cplat_timespan *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_timespan_compare, int(CPLAT_API *)(const cplat_timespan *, const cplat_timespan *, int *)) \
    EXPORT_ENTRY(cplat_timespan_equals, int(CPLAT_API *)(const cplat_timespan *, const cplat_timespan *, bool *)) \
    /* cplat/clock/monotonic_time.h */ \
    EXPORT_ENTRY(cplat_monotonic_time_from_parts, int(CPLAT_API *)(int64_t, int64_t, cplat_monotonic_time *)) \
    EXPORT_ENTRY(cplat_monotonic_time_normalize, \
                 int(CPLAT_API *)(const cplat_monotonic_time *, cplat_monotonic_time *)) \
    EXPORT_ENTRY(cplat_monotonic_time_now, int(CPLAT_API *)(cplat_monotonic_time *)) \
    EXPORT_ENTRY(cplat_monotonic_time_add_timespan, \
                 int(CPLAT_API *)(const cplat_monotonic_time *, const cplat_timespan *, cplat_monotonic_time *)) \
    EXPORT_ENTRY(cplat_monotonic_time_subtract_timespan, \
                 int(CPLAT_API *)(const cplat_monotonic_time *, const cplat_timespan *, cplat_monotonic_time *)) \
    EXPORT_ENTRY(cplat_monotonic_time_difference, \
                 int(CPLAT_API *)(const cplat_monotonic_time *, const cplat_monotonic_time *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_monotonic_time_compare, \
                 int(CPLAT_API *)(const cplat_monotonic_time *, const cplat_monotonic_time *, int *)) \
    EXPORT_ENTRY(cplat_monotonic_time_equals, \
                 int(CPLAT_API *)(const cplat_monotonic_time *, const cplat_monotonic_time *, bool *)) \
    /* cplat/clock/deadline.h */ \
    EXPORT_ENTRY(cplat_timespan_is_valid_timeout, bool(CPLAT_API *)(cplat_timespan)) \
    EXPORT_ENTRY(cplat_timespan_to_wait_milliseconds, int(CPLAT_API *)(const cplat_timespan *, int32_t *)) \
    EXPORT_ENTRY(cplat_deadline_from_timespan, int(CPLAT_API *)(const cplat_timespan *, cplat_deadline *)) \
    EXPORT_ENTRY(cplat_deadline_remaining, int(CPLAT_API *)(const cplat_deadline *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_deadline_remaining_wait_milliseconds, int(CPLAT_API *)(const cplat_deadline *, int32_t *)) \
    /* cplat/clock/utc_time.h */ \
    EXPORT_ENTRY(cplat_utc_time_from_parts, int(CPLAT_API *)(int64_t, int64_t, cplat_utc_time *)) \
    EXPORT_ENTRY(cplat_utc_time_normalize, int(CPLAT_API *)(const cplat_utc_time *, cplat_utc_time *)) \
    EXPORT_ENTRY(cplat_utc_time_now, int(CPLAT_API *)(cplat_utc_time *)) \
    EXPORT_ENTRY(cplat_utc_time_add_timespan, \
                 int(CPLAT_API *)(const cplat_utc_time *, const struct cplat_timespan *, cplat_utc_time *)) \
    EXPORT_ENTRY(cplat_utc_time_subtract_timespan, \
                 int(CPLAT_API *)(const cplat_utc_time *, const struct cplat_timespan *, cplat_utc_time *)) \
    EXPORT_ENTRY(cplat_utc_time_difference, \
                 int(CPLAT_API *)(const cplat_utc_time *, const cplat_utc_time *, struct cplat_timespan *)) \
    EXPORT_ENTRY(cplat_utc_time_compare, int(CPLAT_API *)(const cplat_utc_time *, const cplat_utc_time *, int *)) \
    EXPORT_ENTRY(cplat_utc_time_equals, int(CPLAT_API *)(const cplat_utc_time *, const cplat_utc_time *, bool *)) \
    EXPORT_ENTRY(cplat_utc_time_format_rfc3339, int(CPLAT_API *)(const cplat_utc_time *, int, char *, size_t)) \
    /* cplat/clock/local_time.h */ \
    EXPORT_ENTRY(cplat_local_time_from_civil, \
                 int(CPLAT_API *)(int, int, int, int, int, int, int64_t, cplat_local_time *)) \
    EXPORT_ENTRY( \
        cplat_local_time_from_civil_with_ambiguous, \
        int(CPLAT_API *)(int, int, int, int, int, int, int64_t, cplat_local_time_ambiguous, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_from_utc, int(CPLAT_API *)(const cplat_utc_time *, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_now, int(CPLAT_API *)(cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_get_year, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_month, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_day, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_hour, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_minute, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_second, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_weekday, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_is_dst, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_get_ambiguous, int(CPLAT_API *)(cplat_local_time *, cplat_local_time_ambiguous *)) \
    EXPORT_ENTRY(cplat_local_time_get_nanosecond, int(CPLAT_API *)(const cplat_local_time *, int64_t *)) \
    EXPORT_ENTRY(cplat_local_time_get_offset_seconds, int(CPLAT_API *)(cplat_local_time *, int32_t *)) \
    EXPORT_ENTRY(cplat_local_time_get_utc, int(CPLAT_API *)(cplat_local_time *, cplat_utc_time *)) \
    EXPORT_ENTRY(cplat_local_time_get_civil, \
                 int(CPLAT_API *)(cplat_local_time *, int *, int *, int *, int *, int *, int *, int64_t *)) \
    EXPORT_ENTRY(cplat_local_time_complete, int(CPLAT_API *)(cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_set_ambiguous, int(CPLAT_API *)(cplat_local_time *, cplat_local_time_ambiguous)) \
    EXPORT_ENTRY(cplat_local_time_add_timespan, \
                 int(CPLAT_API *)(const cplat_local_time *, const cplat_timespan *, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_subtract_timespan, \
                 int(CPLAT_API *)(const cplat_local_time *, const cplat_timespan *, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_add_days, int(CPLAT_API *)(const cplat_local_time *, int64_t, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_add_months, int(CPLAT_API *)(const cplat_local_time *, int64_t, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_add_years, int(CPLAT_API *)(const cplat_local_time *, int64_t, cplat_local_time *)) \
    EXPORT_ENTRY(cplat_local_time_difference, \
                 int(CPLAT_API *)(const cplat_local_time *, const cplat_local_time *, cplat_timespan *)) \
    EXPORT_ENTRY(cplat_local_time_compare, \
                 int(CPLAT_API *)(const cplat_local_time *, const cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_local_time_equals, \
                 int(CPLAT_API *)(const cplat_local_time *, const cplat_local_time *, bool *)) \
    EXPORT_ENTRY(cplat_local_time_get_day_of_year, int(CPLAT_API *)(cplat_local_time *, int *)) \
    EXPORT_ENTRY(cplat_calendar_days_in_month, int(CPLAT_API *)(int, int, int *)) \
    EXPORT_ENTRY(cplat_calendar_is_leap_year, int(CPLAT_API *)(int, bool *)) \
    EXPORT_ENTRY(cplat_local_time_format_rfc3339, int(CPLAT_API *)(cplat_local_time *, int, char *, size_t)) \
    /* cplat/compress/compress.h */ \
    EXPORT_ENTRY(cplat_compress, \
                 int(CPLAT_API *)(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size)) \
    EXPORT_ENTRY(cplat_decompress, \
                 int(CPLAT_API *)(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size)) \
    /* cplat/console/console.h */ \
    EXPORT_ENTRY(cplat_console_init, void(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_console_dispose, void(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_console_attach_parent, int(CPLAT_API *)(int *argc, char **argv, int *attached_out)) \
    EXPORT_ENTRY(cplat_console_write, int(CPLAT_API *)(cplat_stream stream, const char *text)) \
    /* cplat/crt/fcntl.h */ \
    EXPORT_ENTRY(cplat_open, int(CPLAT_API *)(const char *path, int flags, int mode, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_open_fmt, \
                 int(CPLAT_API *)(int flags, int mode, cplat_error *detail_out, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vopen_fmt, \
                 int(CPLAT_API *)(int flags, int mode, cplat_error *detail_out, const char *format, va_list args)) \
    /* cplat/crt/file.h */ \
    EXPORT_ENTRY(cplat_file_init, void(CPLAT_API *)(cplat_file * file)) \
    EXPORT_ENTRY(cplat_file_open, \
                 int(CPLAT_API *)(cplat_file * file, const char *path, int flags, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_write, \
                 int(CPLAT_API *)(cplat_file * file, const void *buf, size_t size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_read, int(CPLAT_API *)(cplat_file * file, void *buf, size_t size, size_t *read_out, \
                                                   cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_get_size, \
                 int(CPLAT_API *)(const cplat_file *file, size_t *size_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_set_size, int(CPLAT_API *)(cplat_file * file, size_t size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_get_id, \
                 int(CPLAT_API *)(const cplat_file *file, cplat_file_id *id_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_get_path_id, \
                 int(CPLAT_API *)(const char *path, cplat_file_id *id_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_id_equals, int(CPLAT_API *)(const cplat_file_id *left, const cplat_file_id *right)) \
    EXPORT_ENTRY(cplat_file_get_modified_timestamp, \
                 int(CPLAT_API *)(const cplat_file *file, cplat_utc_time *timestamp_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_set_modified_timestamp, \
                 int(CPLAT_API *)(cplat_file * file, const cplat_utc_time *timestamp, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_get_path_modified_timestamp, \
                 int(CPLAT_API *)(const char *path, cplat_utc_time *timestamp_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_set_path_modified_timestamp, \
                 int(CPLAT_API *)(const char *path, const cplat_utc_time *timestamp, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_flush, int(CPLAT_API *)(cplat_file * file, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_file_copy_security, \
                 int(CPLAT_API *)(const char *src_path, const char *dst_path, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_file_close, int(CPLAT_API *)(cplat_file * file, cplat_error * detail_out)) \
    /* cplat/crt/path.h */ \
    EXPORT_ENTRY(cplat_path_is_absolute, int(CPLAT_API *)(const char *path)) \
    EXPORT_ENTRY(cplat_path_normalize_sep, char *(CPLAT_API *)(char *path)) \
    EXPORT_ENTRY(cplat_path_get_full, \
                 int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, const char *path)) \
    EXPORT_ENTRY(cplat_path_equal, \
                 int(CPLAT_API *)(const char *lhs, const char *rhs, int *equal_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_path_is_same_file, \
                 int(CPLAT_API *)(const char *lhs, const char *rhs, int *same_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_path_get_disk_space, \
                 int(CPLAT_API *)(const char *path, cplat_disk_space *space_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_path_get_temp_dir, int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_path_concat_n, \
                 int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, ...)) \
    EXPORT_ENTRY(cplat_vpath_concat_n, int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, \
                                                        size_t part_count, va_list args)) \
    EXPORT_ENTRY(cplat_path_basename, const char *(CPLAT_API *)(const char *path)) \
    EXPORT_ENTRY(cplat_path_dirname, \
                 int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, const char *path)) \
    EXPORT_ENTRY(cplat_path_extension, const char *(CPLAT_API *)(const char *path)) \
    EXPORT_ENTRY(cplat_path_strip_extension, \
                 int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, const char *path)) \
    EXPORT_ENTRY(cplat_path_join_n, \
                 int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count, ...)) \
    EXPORT_ENTRY(cplat_vpath_join_n, int(CPLAT_API *)(char *path_out, size_t path_size, cplat_error *detail_out, \
                                                      size_t part_count, va_list args)) \
    /* cplat/crt/stdio.h */ \
    EXPORT_ENTRY(cplat_fopen, FILE *(CPLAT_API *)(const char *path, const char *modes, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_freopen, \
                 FILE *(CPLAT_API *)(const char *path, const char *modes, FILE *stream, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_fclose, int(CPLAT_API *)(FILE * stream, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_fflush, int(CPLAT_API *)(FILE * stream, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_fread, \
                 size_t(CPLAT_API *)(void *buffer, size_t size, size_t count, FILE *stream, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_fwrite, size_t(CPLAT_API *)(const void *buffer, size_t size, size_t count, FILE *stream, \
                                                   cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_remove, int(CPLAT_API *)(const char *path, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_rename, int(CPLAT_API *)(const char *oldpath, const char *newpath, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_snprintf, int(CPLAT_API *)(char *dest, size_t dest_size, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vsnprintf, int(CPLAT_API *)(char *dest, size_t dest_size, const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_line_buffer_init, void(CPLAT_API *)(cplat_line_buffer * buffer)) \
    EXPORT_ENTRY(cplat_line_buffer_read, int(CPLAT_API *)(cplat_line_buffer * buffer, FILE * stream, size_t max_size, \
                                                          cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_line_buffer_dispose, void(CPLAT_API *)(cplat_line_buffer * buffer)) \
    EXPORT_ENTRY(cplat_fgets, int(CPLAT_API *)(char *dest, size_t dest_size, FILE *stream, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_fprintf, int(CPLAT_API *)(FILE * stream, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vfprintf, int(CPLAT_API *)(FILE * stream, const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_fseek, int(CPLAT_API *)(FILE * stream, int64_t offset, int whence)) \
    EXPORT_ENTRY(cplat_ftell, int64_t(CPLAT_API *)(FILE * stream)) \
    EXPORT_ENTRY(cplat_fopen_fmt, \
                 FILE *(CPLAT_API *)(const char *modes, cplat_error *detail_out, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vfopen_fmt, \
                 FILE *(CPLAT_API *)(const char *modes, cplat_error *detail_out, const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_remove_fmt, int(CPLAT_API *)(cplat_error * detail_out, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vremove_fmt, int(CPLAT_API *)(cplat_error * detail_out, const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_fopen_temp, FILE *(CPLAT_API *)(const char *prefix, const char *modes, char *path_out, \
                                                       size_t path_size, cplat_error *detail_out)) \
    /* cplat/crt/stdlib.h */ \
    EXPORT_ENTRY(cplat_getenv, int(CPLAT_API *)(const char *name, char *buf, size_t buf_size, int *exists_out, \
                                                cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_setenv, \
                 int(CPLAT_API *)(const char *name, const char *value, int overwrite, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_unsetenv, int(CPLAT_API *)(const char *name, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_parse_char, int(CPLAT_API *)(char *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_schar, int(CPLAT_API *)(signed char *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_uchar, int(CPLAT_API *)(unsigned char *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_short, int(CPLAT_API *)(short *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_ushort, int(CPLAT_API *)(unsigned short *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_uint, int(CPLAT_API *)(unsigned int *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_longlong, int(CPLAT_API *)(long long *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_ulonglong, int(CPLAT_API *)(unsigned long long *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_int8_range, \
                 int(CPLAT_API *)(int8_t *value_out, const char *text, int base, int8_t min_value, int8_t max_value)) \
    EXPORT_ENTRY(cplat_parse_int16_range, int(CPLAT_API *)(int16_t *value_out, const char *text, int base, \
                                                           int16_t min_value, int16_t max_value)) \
    EXPORT_ENTRY(cplat_parse_int32_range, int(CPLAT_API *)(int32_t *value_out, const char *text, int base, \
                                                           int32_t min_value, int32_t max_value)) \
    EXPORT_ENTRY(cplat_parse_int64_range, int(CPLAT_API *)(int64_t *value_out, const char *text, int base, \
                                                           int64_t min_value, int64_t max_value)) \
    EXPORT_ENTRY(cplat_parse_uint8_range, int(CPLAT_API *)(uint8_t *value_out, const char *text, int base, \
                                                           uint8_t min_value, uint8_t max_value)) \
    EXPORT_ENTRY(cplat_parse_uint16_range, int(CPLAT_API *)(uint16_t *value_out, const char *text, int base, \
                                                            uint16_t min_value, uint16_t max_value)) \
    EXPORT_ENTRY(cplat_parse_uint32_range, int(CPLAT_API *)(uint32_t *value_out, const char *text, int base, \
                                                            uint32_t min_value, uint32_t max_value)) \
    EXPORT_ENTRY(cplat_parse_uint64_range, int(CPLAT_API *)(uint64_t *value_out, const char *text, int base, \
                                                            uint64_t min_value, uint64_t max_value)) \
    EXPORT_ENTRY(cplat_parse_char_range, \
                 int(CPLAT_API *)(char *value_out, const char *text, int base, char min_value, char max_value)) \
    EXPORT_ENTRY(cplat_parse_schar_range, int(CPLAT_API *)(signed char *value_out, const char *text, int base, \
                                                           signed char min_value, signed char max_value)) \
    EXPORT_ENTRY(cplat_parse_uchar_range, int(CPLAT_API *)(unsigned char *value_out, const char *text, int base, \
                                                           unsigned char min_value, unsigned char max_value)) \
    EXPORT_ENTRY(cplat_parse_short_range, \
                 int(CPLAT_API *)(short *value_out, const char *text, int base, short min_value, short max_value)) \
    EXPORT_ENTRY(cplat_parse_ushort_range, int(CPLAT_API *)(unsigned short *value_out, const char *text, int base, \
                                                            unsigned short min_value, unsigned short max_value)) \
    EXPORT_ENTRY(cplat_parse_int_range, \
                 int(CPLAT_API *)(int *value_out, const char *text, int base, int min_value, int max_value)) \
    EXPORT_ENTRY(cplat_parse_uint_range, int(CPLAT_API *)(unsigned int *value_out, const char *text, int base, \
                                                          unsigned int min_value, unsigned int max_value)) \
    EXPORT_ENTRY(cplat_parse_longlong_range, int(CPLAT_API *)(long long *value_out, const char *text, int base, \
                                                              long long min_value, long long max_value)) \
    EXPORT_ENTRY(cplat_parse_ulonglong_range, \
                 int(CPLAT_API *)(unsigned long long *value_out, const char *text, int base, \
                                  unsigned long long min_value, unsigned long long max_value)) \
    EXPORT_ENTRY(cplat_parse_int8, int(CPLAT_API *)(int8_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_int16, int(CPLAT_API *)(int16_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_int32, int(CPLAT_API *)(int32_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_uint8, int(CPLAT_API *)(uint8_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_uint16, int(CPLAT_API *)(uint16_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_uint32, int(CPLAT_API *)(uint32_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_int64, int(CPLAT_API *)(int64_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_uint64, int(CPLAT_API *)(uint64_t *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_int, int(CPLAT_API *)(int *value_out, const char *text, int base)) \
    EXPORT_ENTRY(cplat_parse_double, int(CPLAT_API *)(double *value_out, const char *text)) \
    EXPORT_ENTRY(cplat_malloc, void *(CPLAT_API *)(size_t size)) \
    EXPORT_ENTRY(cplat_malloc_zerofill, void *(CPLAT_API *)(size_t size)) \
    EXPORT_ENTRY(cplat_calloc, void *(CPLAT_API *)(size_t count, size_t size)) \
    EXPORT_ENTRY(cplat_realloc, void *(CPLAT_API *)(void *ptr, size_t count, size_t size)) \
    EXPORT_ENTRY(cplat_realloc_zerofill, void *(CPLAT_API *)(void *ptr, size_t old_count, size_t count, size_t size)) \
    EXPORT_ENTRY(cplat_free, void(CPLAT_API *)(void *ptr)) \
    /* cplat/crt/string.h */ \
    EXPORT_ENTRY(cplat_strcpy, int(CPLAT_API *)(char *dest, size_t dest_size, const char *src)) \
    EXPORT_ENTRY(cplat_strncpy, int(CPLAT_API *)(char *dest, size_t dest_size, const char *src, size_t count)) \
    EXPORT_ENTRY(cplat_strcat, int(CPLAT_API *)(char *dest, size_t dest_size, const char *src)) \
    EXPORT_ENTRY(cplat_strncat, int(CPLAT_API *)(char *dest, size_t dest_size, const char *src, size_t count)) \
    EXPORT_ENTRY(cplat_strtok_r, char *(CPLAT_API *)(char *str, const char *delim, char **saveptr)) \
    EXPORT_ENTRY(cplat_line_split_fields, \
                 int(CPLAT_API *)(char *line, char **fields, size_t fields_capacity, size_t *field_count_out)) \
    EXPORT_ENTRY(cplat_line_next_field, int(CPLAT_API *)(char **cursor, char **field_out)) \
    EXPORT_ENTRY(cplat_line_strip_comment, int(CPLAT_API *)(char *line)) \
    EXPORT_ENTRY(cplat_line_is_blank, int(CPLAT_API *)(const char *line)) \
    EXPORT_ENTRY(cplat_strdup, char *(CPLAT_API *)(const char *src)) \
    EXPORT_ENTRY(cplat_strcasecmp, int(CPLAT_API *)(const char *lhs, const char *rhs)) \
    EXPORT_ENTRY(cplat_strncasecmp, int(CPLAT_API *)(const char *lhs, const char *rhs, size_t count)) \
    EXPORT_ENTRY(cplat_wcscpy, int(CPLAT_API *)(wchar_t * dest, size_t dest_size, const wchar_t *src)) \
    EXPORT_ENTRY(cplat_sscanf, int(CPLAT_API *)(const char *buffer, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vsscanf, int(CPLAT_API *)(const char *buffer, const char *format, va_list args)) \
    /* cplat/crt/sys/stat.h */ \
    EXPORT_ENTRY(cplat_stat, int(CPLAT_API *)(cplat_file_stat_t * buf, cplat_error * detail_out, const char *path)) \
    EXPORT_ENTRY(cplat_mkdir, int(CPLAT_API *)(const char *path, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_makedirs, int(CPLAT_API *)(const char *path, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_rmdir, int(CPLAT_API *)(const char *path, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_stat_fmt, \
                 int(CPLAT_API *)(cplat_file_stat_t * buf, cplat_error * detail_out, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vstat_fmt, int(CPLAT_API *)(cplat_file_stat_t * buf, cplat_error * detail_out, \
                                                   const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_mkdir_fmt, int(CPLAT_API *)(cplat_error * detail_out, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vmkdir_fmt, int(CPLAT_API *)(cplat_error * detail_out, const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_file_stat_is_regular, int(CPLAT_API *)(const cplat_file_stat_t *file_stat)) \
    /* cplat/crt/time.h */ \
    EXPORT_ENTRY(cplat_gmtime, int(CPLAT_API *)(struct tm * utc_tm, const time_t *timep)) \
    EXPORT_ENTRY(cplat_localtime, int(CPLAT_API *)(struct tm * local_tm, const time_t *timep)) \
    EXPORT_ENTRY(cplat_ctime, int(CPLAT_API *)(char *buf, size_t buf_size, const time_t *timep)) \
    /* cplat/crt/unistd.h */ \
    EXPORT_ENTRY(cplat_isatty, int(CPLAT_API *)(cplat_stream stream)) \
    EXPORT_ENTRY(cplat_lseek, int64_t(CPLAT_API *)(int fd, int64_t offset, int whence, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_close, int(CPLAT_API *)(int fd, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_dup, int(CPLAT_API *)(int fd, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_dup2, int(CPLAT_API *)(int oldfd, int newfd, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_read, int64_t(CPLAT_API *)(int fd, void *buf, size_t count, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_write, int64_t(CPLAT_API *)(int fd, const void *buf, size_t count, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_access, int(CPLAT_API *)(const char *path, int mode, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_access_fmt, int(CPLAT_API *)(int mode, cplat_error *detail_out, const char *format, ...)) \
    EXPORT_ENTRY(cplat_vaccess_fmt, \
                 int(CPLAT_API *)(int mode, cplat_error *detail_out, const char *format, va_list args)) \
    /* cplat/crypto/crypto.h */ \
    EXPORT_ENTRY(cplat_crypto_encrypt, \
                 int(CPLAT_API *)(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size, \
                                  const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, size_t aad_size)) \
    EXPORT_ENTRY(cplat_crypto_decrypt, \
                 int(CPLAT_API *)(uint8_t *dst, size_t *dst_size, const uint8_t *src, size_t src_size, \
                                  const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, size_t aad_size)) \
    EXPORT_ENTRY(cplat_hkdf_sha256, \
                 int(CPLAT_API *)(uint8_t *key_out, size_t key_size, const uint8_t *input_key, \
                                  size_t input_key_size, const uint8_t *salt, size_t salt_size, \
                                  const uint8_t *info, size_t info_size)) \
    EXPORT_ENTRY(cplat_passphrase_to_key, \
                 int(CPLAT_API *)(uint8_t *key, const uint8_t *passphrase, size_t passphrase_size)) \
    /* cplat/base/error.h */ \
    EXPORT_ENTRY(cplat_error_clear, void(CPLAT_API *)(cplat_error * error)) \
    EXPORT_ENTRY(cplat_error_capture_errno, void(CPLAT_API *)(cplat_error * error, int errno_value)) \
    EXPORT_ENTRY(cplat_error_capture_current_errno, void(CPLAT_API *)(cplat_error * error)) \
    EXPORT_ENTRY(cplat_error_get_last, void(CPLAT_API *)(cplat_error * error_out)) \
    EXPORT_ENTRY(cplat_error_set_last, void(CPLAT_API *)(const cplat_error *error)) \
    EXPORT_ENTRY(cplat_error_clear_last, void(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_error_is_set, int(CPLAT_API *)(const cplat_error *error)) \
    EXPORT_ENTRY(cplat_error_get_domain, cplat_error_domain(CPLAT_API *)(const cplat_error *error)) \
    EXPORT_ENTRY(cplat_error_get_errno, int(CPLAT_API *)(const cplat_error *error)) \
    EXPORT_ENTRY(cplat_error_to_result, int(CPLAT_API *)(const cplat_error *error)) \
    EXPORT_ENTRY(cplat_error_get_cause, cplat_error_cause(CPLAT_API *)(const cplat_error *error)) \
    EXPORT_ENTRY(cplat_error_is, int(CPLAT_API *)(const cplat_error *error, cplat_error_cause cause)) \
    /* cplat/base/error_message.h */ \
    EXPORT_ENTRY(cplat_result_to_string, const char *(CPLAT_API *)(int result)) \
    EXPORT_ENTRY(cplat_error_message, int(CPLAT_API *)(char *buf, size_t buf_size, const cplat_error *error)) \
    /* cplat/crypto/random.h */ \
    EXPORT_ENTRY(cplat_random_bytes, int(CPLAT_API *)(void *buf, size_t size)) \
    /* cplat/locale/ui_language.h */ \
    EXPORT_ENTRY(cplat_ui_language_get_tag, int(CPLAT_API *)(char *tag_out, size_t tag_size)) \
    /* cplat/mmap/mmap.h */ \
    EXPORT_ENTRY(cplat_mmap_attach, int(CPLAT_API *)(const char *path, cplat_mmap_access access, size_t create_size, \
                                                     cplat_mmap **map, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_mmap_get_address, void *(CPLAT_API *)(const cplat_mmap *map)) \
    EXPORT_ENTRY(cplat_mmap_get_size, size_t(CPLAT_API *)(const cplat_mmap *map)) \
    EXPORT_ENTRY(cplat_mmap_flush, \
                 int(CPLAT_API *)(cplat_mmap * map, void *address, size_t size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_mmap_detach, int(CPLAT_API *)(cplat_mmap * map, cplat_error * detail_out)) \
    /* cplat/net/byteorder.h */ \
    EXPORT_ENTRY(cplat_hton16, uint16_t(CPLAT_API *)(uint16_t value)) \
    EXPORT_ENTRY(cplat_ntoh16, uint16_t(CPLAT_API *)(uint16_t value)) \
    EXPORT_ENTRY(cplat_hton32, uint32_t(CPLAT_API *)(uint32_t value)) \
    EXPORT_ENTRY(cplat_ntoh32, uint32_t(CPLAT_API *)(uint32_t value)) \
    EXPORT_ENTRY(cplat_hton64, uint64_t(CPLAT_API *)(uint64_t value)) \
    EXPORT_ENTRY(cplat_ntoh64, uint64_t(CPLAT_API *)(uint64_t value)) \
    /* cplat/net/endpoint.h */ \
    EXPORT_ENTRY(cplat_ipv4_addr_loopback, uint32_t(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_tracer_write_hex_with_source, \
                 int(CPLAT_API *)(cplat_tracer *, cplat_trace_level, const cplat_utc_time *, const void *, size_t, \
                                  const char *, int, const char *)) \
    EXPORT_ENTRY(cplat_net_local_ipv4_addresses, \
                 int(CPLAT_API *)(uint32_t *addresses_out, size_t capacity, size_t *count_out)) \
    EXPORT_ENTRY(cplat_net_local_ipv4_mtu, int(CPLAT_API *)(uint32_t address, uint32_t *mtu_out)) \
    EXPORT_ENTRY(cplat_ipv4_parse, int(CPLAT_API *)(const char *text, uint32_t *address_out)) \
    EXPORT_ENTRY(cplat_ipv4_resolve, \
                 int(CPLAT_API *)(const char *text, uint32_t *address_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_ipv4_to_string, \
                 int(CPLAT_API *)(uint32_t address, char *buffer, size_t buffer_size, cplat_error *detail_out)) \
    /* cplat/net/socket.h */ \
    EXPORT_ENTRY(cplat_socket_open, \
                 int(CPLAT_API *)(cplat_socket_kind kind, cplat_socket * sock_out, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_close, void(CPLAT_API *)(cplat_socket sock)) \
    EXPORT_ENTRY(cplat_socket_shutdown, void(CPLAT_API *)(cplat_socket sock)) \
    EXPORT_ENTRY(cplat_socket_bind, \
                 int(CPLAT_API *)(cplat_socket sock, const cplat_ipv4_endpoint *endpoint, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_bind_udp_exclusive, \
                 int(CPLAT_API *)(cplat_socket sock, const cplat_ipv4_endpoint *local, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_listen, int(CPLAT_API *)(cplat_socket sock, int backlog, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_accept, int(CPLAT_API *)(cplat_socket sock, cplat_ipv4_endpoint * peer_out, \
                                                       cplat_socket * sock_out, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_connect, \
                 int(CPLAT_API *)(cplat_socket sock, const cplat_ipv4_endpoint *endpoint, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_get_pending_error, int(CPLAT_API *)(cplat_socket sock, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_get_receive_buffer_size, \
                 int(CPLAT_API *)(cplat_socket sock, size_t *size_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_receive_buffer_size, \
                 int(CPLAT_API *)(cplat_socket sock, size_t size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_nonblocking, \
                 int(CPLAT_API *)(cplat_socket sock, int enable, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_reuse_address, \
                 int(CPLAT_API *)(cplat_socket sock, int enable, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_broadcast, int(CPLAT_API *)(cplat_socket sock, int enable, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_nodelay, int(CPLAT_API *)(cplat_socket sock, int enable, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_multicast_interface, \
                 int(CPLAT_API *)(cplat_socket sock, uint32_t interface_address, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_set_multicast_ttl, \
                 int(CPLAT_API *)(cplat_socket sock, unsigned int ttl, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_join_multicast_group, \
                 int(CPLAT_API *)(cplat_socket sock, uint32_t group_address, uint32_t interface_address, \
                                  cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_leave_multicast_group, \
                 int(CPLAT_API *)(cplat_socket sock, uint32_t group_address, uint32_t interface_address, \
                                  cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_send, int(CPLAT_API *)(cplat_socket sock, const void *buf, size_t size, \
                                                     size_t *sent_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_recv, int(CPLAT_API *)(cplat_socket sock, void *buf, size_t size, size_t *received_out, \
                                                     cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_sendto, \
                 int(CPLAT_API *)(cplat_socket sock, const void *buf, size_t size, \
                                  const cplat_ipv4_endpoint *endpoint, size_t *sent_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_recvfrom, \
                 int(CPLAT_API *)(cplat_socket sock, void *buf, size_t size, cplat_ipv4_endpoint *peer_out, \
                                  size_t *received_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_send_all, \
                 int(CPLAT_API *)(cplat_socket sock, const void *buf, size_t size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_recv_all, \
                 int(CPLAT_API *)(cplat_socket sock, void *buf, size_t size, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_wait_readable, int(CPLAT_API *)(cplat_socket, cplat_timespan, cplat_error *)) \
    EXPORT_ENTRY(cplat_socket_wait_writable, int(CPLAT_API *)(cplat_socket, cplat_timespan, cplat_error *)) \
    EXPORT_ENTRY(cplat_socket_wait_readable_multi, \
                 int(CPLAT_API *)(const cplat_socket *socks, size_t count, cplat_timespan timeout, \
                                  unsigned char *ready_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_wait_cancel_create, \
                 int(CPLAT_API *)(cplat_socket_wait_cancel * *cancel_out, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_wait_cancel_signal, \
                 int(CPLAT_API *)(cplat_socket_wait_cancel * cancel, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_wait_cancel_reset, \
                 int(CPLAT_API *)(cplat_socket_wait_cancel * cancel, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_wait_cancel_dispose, void(CPLAT_API *)(cplat_socket_wait_cancel * cancel)) \
    EXPORT_ENTRY(cplat_socket_watch_attach, \
                 int(CPLAT_API *)(cplat_socket sock, cplat_socket_watch * *watch_out, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_socket_watch_detach, void(CPLAT_API *)(cplat_socket_watch * watch)) \
    EXPORT_ENTRY(cplat_socket_watch_wait_readable_multi, \
                 int(CPLAT_API *)(cplat_socket_watch *const *, size_t, cplat_socket_wait_cancel *, cplat_timespan, \
                                  unsigned char *, cplat_error *)) \
    EXPORT_ENTRY(cplat_socket_watch_wait_writable, \
                 int(CPLAT_API *)(cplat_socket_watch *, cplat_socket_wait_cancel *, cplat_timespan, cplat_error *)) \
    EXPORT_ENTRY(cplat_socket_watch_send, int(CPLAT_API *)(cplat_socket_watch * watch, const void *buf, size_t size, \
                                                           size_t *sent_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_watch_sendto, \
                 int(CPLAT_API *)(cplat_socket_watch * watch, const void *buf, size_t size, \
                                  const cplat_ipv4_endpoint *endpoint, size_t *sent_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_watch_sendto_multi, \
                 int(CPLAT_API *)(cplat_socket_watch * watch, const cplat_socket_datagram *datagrams, size_t count, \
                                  size_t *sent_count_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_socket_watch_send_all, \
                 int(CPLAT_API *)(cplat_socket_watch *, const void *, size_t, cplat_socket_wait_cancel *, \
                                  cplat_timespan, size_t *, cplat_error *)) \
    EXPORT_ENTRY(cplat_socket_watch_recv_all, \
                 int(CPLAT_API *)(cplat_socket_watch *, void *, size_t, cplat_socket_wait_cancel *, cplat_timespan, \
                                  size_t *, cplat_error *)) \
    EXPORT_ENTRY(cplat_socket_watch_connect, \
                 int(CPLAT_API *)(cplat_socket_watch *, const cplat_ipv4_endpoint *, cplat_socket_wait_cancel *, \
                                  cplat_timespan, cplat_error *)) \
    /* cplat/prompt/pinned_prompt.h */ \
    EXPORT_ENTRY(cplat_pinned_prompt_create, \
                 cplat_pinned_prompt *(CPLAT_API *)(const cplat_pinned_prompt_options *options)) \
    EXPORT_ENTRY(cplat_pinned_prompt_dispose, void(CPLAT_API *)(cplat_pinned_prompt * screen)) \
    EXPORT_ENTRY(cplat_pinned_prompt_readline_at, \
                 int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_line_buffer * line, const char *prompt_str, \
                                  const char *file, int source_line)) \
    EXPORT_ENTRY(cplat_pinned_prompt_readline_with_initial_at, \
                 int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_line_buffer * line, const char *prompt_str, \
                                  const char *initial_text, const char *file, int source_line)) \
    EXPORT_ENTRY(cplat_pinned_prompt_readline_fmt_at, \
                 int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_line_buffer * line, const char *file, \
                                  int source_line, const char *fmt, ...)) \
    EXPORT_ENTRY(cplat_pinned_prompt_write, \
                 int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_pinned_prompt_channel channel, const void *data, \
                                  size_t size, size_t *written_out)) \
    EXPORT_ENTRY( \
        cplat_pinned_prompt_printf, \
        int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_pinned_prompt_channel channel, const char *fmt, ...)) \
    EXPORT_ENTRY( \
        cplat_pinned_prompt_status_enable, \
        int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_pinned_prompt_status_position position, int enable)) \
    EXPORT_ENTRY(cplat_pinned_prompt_status_set, \
                 int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_pinned_prompt_status_position position, \
                                  cplat_pinned_prompt_status_align align, const char *content)) \
    EXPORT_ENTRY(cplat_pinned_prompt_stop_input, int(CPLAT_API *)(cplat_pinned_prompt * screen)) \
    /* cplat/prompt/prompt.h */ \
    EXPORT_ENTRY(cplat_prompt_completions_add, \
                 int(CPLAT_API *)(cplat_prompt_completions * completions, size_t start, const char *candidate)) \
    EXPORT_ENTRY(cplat_prompt_completion_set, \
                 int(CPLAT_API *)(cplat_prompt * prompt, cplat_prompt_completion_fn fn, void *user_data)) \
    EXPORT_ENTRY(cplat_pinned_prompt_completion_set, \
                 int(CPLAT_API *)(cplat_pinned_prompt * screen, cplat_prompt_completion_fn fn, void *user_data)) \
    EXPORT_ENTRY(cplat_prompt_create, cplat_prompt *(CPLAT_API *)(const cplat_prompt_options *options)) \
    EXPORT_ENTRY(cplat_prompt_dispose, void(CPLAT_API *)(cplat_prompt * prompt)) \
    EXPORT_ENTRY(cplat_prompt_readline_at, \
                 int(CPLAT_API *)(cplat_prompt * prompt, cplat_line_buffer * line, const char *prompt_str, \
                                  const char *file, int source_line)) \
    EXPORT_ENTRY(cplat_prompt_readline_with_initial_at, \
                 int(CPLAT_API *)(cplat_prompt * prompt, cplat_line_buffer * line, const char *prompt_str, \
                                  const char *initial_text, const char *file, int source_line)) \
    EXPORT_ENTRY(cplat_prompt_readline_fmt_at, \
                 int(CPLAT_API *)(cplat_prompt * p, cplat_line_buffer * line, const char *file, int source_line, \
                                  const char *fmt, ...)) \
    /* cplat/runtime/abort.h */ \
    EXPORT_ENTRY(cplat_abort_register, int(CPLAT_API *)(cplat_abort_fn callback, void *context)) \
    EXPORT_ENTRY(cplat_abort_at, void(CPLAT_API *)(cplat_abort_kind kind, const char *message, const char *file, \
                                                   int line, const char *function)) \
    /* cplat/runtime/elevated_process.h */ \
    EXPORT_ENTRY(cplat_elevated_process_is_elevated, int(CPLAT_API *)(int *elevated)) \
    EXPORT_ENTRY(cplat_elevated_process_run_if_needed, \
                 int(CPLAT_API *)(const char *arguments, int *exit_code, int *handled)) \
    EXPORT_ENTRY(cplat_elevated_process_run_with_result, \
                 int(CPLAT_API *)(const char *arguments, int *exit_code, int *handled, char *result_message, \
                                  size_t result_message_size)) \
    EXPORT_ENTRY(cplat_elevated_process_extract_result_target, \
                 int(CPLAT_API *)(int *argc, char **argv, int *detected_out)) \
    EXPORT_ENTRY(cplat_elevated_process_report_result, int(CPLAT_API *)(const char *message)) \
    EXPORT_ENTRY(cplat_elevated_process_run_piped, \
                 int(CPLAT_API *)(const char *arguments, cplat_elevated_process_output_fn output_fn, void *context, \
                                  int *exit_code, int *handled)) \
    EXPORT_ENTRY(cplat_elevated_process_attach_output_pipes, \
                 int(CPLAT_API *)(int *argc, char **argv, int *attached_out)) \
    /* cplat/regex/regex.h */ \
    EXPORT_ENTRY(cplat_regex_create, int(CPLAT_API *)(const char *pattern, unsigned int flags, \
                                                      cplat_regex **regex_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_regex_dispose, void(CPLAT_API *)(cplat_regex * regex)) \
    EXPORT_ENTRY(cplat_regex_get_group_count, size_t(CPLAT_API *)(const cplat_regex *regex)) \
    EXPORT_ENTRY(cplat_regex_search, \
                 int(CPLAT_API *)(const cplat_regex *regex, const char *text, size_t text_len, size_t start_offset, \
                                  unsigned int match_flags, cplat_regex_match *matches_out, size_t matches_capacity, \
                                  int *matched_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_regex_matches, \
                 int(CPLAT_API *)(const cplat_regex *regex, const char *text, size_t text_len, \
                                  unsigned int match_flags, cplat_regex_match *matches_out, size_t matches_capacity, \
                                  int *matched_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_regex_replace, \
                 int(CPLAT_API *)(const cplat_regex *regex, const char *text, size_t text_len, \
                                  const char *replacement, unsigned int flags, char *result_out, size_t result_size, \
                                  size_t *required_size_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_regex_iter_create, \
                 int(CPLAT_API *)(const cplat_regex *regex, const char *text, size_t text_len, \
                                  unsigned int match_flags, cplat_regex_iter **iter_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_regex_iter_next, \
                 int(CPLAT_API *)(cplat_regex_iter * iter, cplat_regex_match * matches_out, size_t matches_capacity, \
                                  int *has_match_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_regex_iter_dispose, void(CPLAT_API *)(cplat_regex_iter * iter)) \
    EXPORT_ENTRY(cplat_regex_split, \
                 int(CPLAT_API *)(const cplat_regex *regex, const char *text, size_t text_len, size_t max_parts, \
                                  unsigned int match_flags, cplat_regex_match *parts_out, size_t parts_capacity, \
                                  size_t *part_count_out, cplat_error *detail_out)) \
    /* cplat/runtime/memory_lock.h */ \
    EXPORT_ENTRY(cplat_memory_lock_range, int(CPLAT_API *)(const void *address, size_t size)) \
    EXPORT_ENTRY(cplat_memory_unlock_range, int(CPLAT_API *)(const void *address, size_t size)) \
    EXPORT_ENTRY(cplat_memory_lock_self, \
                 int(CPLAT_API *)(const cplat_memory_lock_self_options *options, cplat_memory_lock_scope **scope)) \
    EXPORT_ENTRY(cplat_memory_lock_scope_release, int(CPLAT_API *)(cplat_memory_lock_scope * scope)) \
    EXPORT_ENTRY(cplat_secure_zero, void(CPLAT_API *)(void *buf, size_t size)) \
    /* cplat/runtime/host.h */ \
    EXPORT_ENTRY(cplat_host_get_name, int(CPLAT_API *)(char *name_out, size_t name_size)) \
    /* cplat/runtime/module.h */ \
    EXPORT_ENTRY(cplat_module_get_path, int(CPLAT_API *)(char *path_out, size_t path_size, const void *func_addr)) \
    EXPORT_ENTRY(cplat_module_get_basename, \
                 int(CPLAT_API *)(char *basename_out, size_t basename_size, const void *func_addr)) \
    /* cplat/runtime/process.h */ \
    EXPORT_ENTRY(cplat_process_get_executable_path, int(CPLAT_API *)(char *path_out, size_t path_size)) \
    EXPORT_ENTRY(cplat_process_get_pid, uint32_t(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_process_get_tid, uint32_t(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_process_start, \
                 int(CPLAT_API *)(const cplat_process_options *options, cplat_process **process_out, \
                                  cplat_process_start_stage *stage_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_process_wait, int(CPLAT_API *)(cplat_process *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_process_get_exit_code, int(CPLAT_API *)(cplat_process * process, int *exit_code)) \
    EXPORT_ENTRY(cplat_process_get_child_pid, int(CPLAT_API *)(cplat_process * process, uint32_t *pid)) \
    EXPORT_ENTRY(cplat_process_terminate, int(CPLAT_API *)(cplat_process * process)) \
    EXPORT_ENTRY(cplat_process_dispose, void(CPLAT_API *)(cplat_process * process)) \
    EXPORT_ENTRY(cplat_process_run_sync, \
                 int(CPLAT_API *)(const cplat_process_options *, cplat_timespan, int *, cplat_process_start_stage *, \
                                  cplat_error *)) \
    EXPORT_ENTRY(cplat_process_run_shell_sync, \
                 int(CPLAT_API *)(const char *, const cplat_process_options *, cplat_timespan, int *, \
                                  cplat_process_start_stage *, cplat_error *)) \
    /* cplat/runtime/process_priority.h */ \
    EXPORT_ENTRY(cplat_process_set_priority, int(CPLAT_API *)(int priority, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_process_get_priority, int(CPLAT_API *)(int *priority_out, cplat_error *detail_out)) \
    /* cplat/runtime/shutdown.h */ \
    EXPORT_ENTRY(cplat_shutdown_register, int(CPLAT_API *)(cplat_shutdown_fn callback, void *context)) \
    EXPORT_ENTRY(cplat_shutdown_request_register, int(CPLAT_API *)(cplat_shutdown_fn callback, void *context)) \
    EXPORT_ENTRY(cplat_exit, void(CPLAT_API *)(int code)) \
    EXPORT_ENTRY(cplat_shutdown_invoke_for_test, \
                 int(CPLAT_API *)(const cplat_shutdown_event *event, int *invoked_out)) \
    EXPORT_ENTRY(cplat_shutdown_request_invoke_for_test, \
                 int(CPLAT_API *)(const cplat_shutdown_event *event, int *invoked_out)) \
    EXPORT_ENTRY(cplat_shutdown_reset_for_test, void(CPLAT_API *)(void)) \
    /* cplat/runtime/sym_loader.h */ \
    EXPORT_ENTRY(cplat_sym_loader_init, int(CPLAT_API *)(cplat_sym_loader_entry *const *fobj_array, size_t fobj_count, \
                                                         const char *configpath)) \
    EXPORT_ENTRY(cplat_sym_loader_dispose, \
                 int(CPLAT_API *)(cplat_sym_loader_entry *const *fobj_array, size_t fobj_count)) \
    EXPORT_ENTRY(cplat_sym_loader_is_default, int(CPLAT_API *)(cplat_sym_loader_entry * fobj, int *value_out)) \
    EXPORT_ENTRY(cplat_sym_loader_is_failed, int(CPLAT_API *)(cplat_sym_loader_entry * fobj, int *value_out)) \
    EXPORT_ENTRY(cplat_sym_loader_info, \
                 int(CPLAT_API *)(cplat_sym_loader_entry *const *fobj_array, size_t fobj_count)) \
    EXPORT_ENTRY(cplat_sym_loader_count, int(CPLAT_API *)(cplat_sym_loader_entry * fobj, size_t *count_out)) \
    EXPORT_ENTRY(cplat_sym_loader_get, \
                 int(CPLAT_API *)(cplat_sym_loader_entry * fobj, size_t index, void **address_out)) \
    EXPORT_ENTRY(cplat_sym_loader_reject_count, int(CPLAT_API *)(cplat_sym_loader_entry * fobj, size_t *count_out)) \
    EXPORT_ENTRY(cplat_sym_loader_reject_get, \
                 int(CPLAT_API *)(cplat_sym_loader_entry * fobj, size_t index, const char **lib_name, \
                                  const char **func_name, cplat_sym_loader_reject_reason *reason)) \
    /* cplat/service/service.h */ \
    EXPORT_ENTRY(cplat_service_prepare_run, int(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_service_install, \
                 int(CPLAT_API *)(const cplat_service_definition *def, const cplat_service_install_options *options)) \
    EXPORT_ENTRY(cplat_service_uninstall, int(CPLAT_API *)(const cplat_service_definition *def)) \
    EXPORT_ENTRY(cplat_service_run, int(CPLAT_API *)(const cplat_service_definition *def, int *exit_code_out)) \
    EXPORT_ENTRY(cplat_service_run_console, int(CPLAT_API *)(const cplat_service_definition *def, int *exit_code_out)) \
    EXPORT_ENTRY(cplat_service_wait_for_stop, int(CPLAT_API *)(cplat_timespan)) \
    EXPORT_ENTRY(cplat_service_stop_requested, int(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_service_request_stop, void(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_service_set_status_text, void(CPLAT_API *)(const char *text)) \
    /* cplat/session/session_id.h */ \
    EXPORT_ENTRY(cplat_session_id_from_string, int(CPLAT_API *)(cplat_session_id * id_out, const char *text)) \
    EXPORT_ENTRY(cplat_session_id_equals, \
                 int(CPLAT_API *)(const cplat_session_id *left, const cplat_session_id *right)) \
    /* cplat/session/session.h */ \
    EXPORT_ENTRY(cplat_session_enumerate, int(CPLAT_API *)(cplat_session_info * sessions_out, size_t capacity, \
                                                           size_t *count_out, cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_session_get_active_console, \
                 int(CPLAT_API *)(cplat_session_id * session_id_out, cplat_error * detail_out)) \
    EXPORT_ENTRY(cplat_session_token_open_user, \
                 int(CPLAT_API *)(const cplat_session_id *session_id, cplat_account_token **token_out, \
                                  cplat_error *detail_out)) \
    EXPORT_ENTRY(cplat_session_process_start, int(CPLAT_API *)(const cplat_session_process_options *options, \
                                                               cplat_process **process_out, \
                                                               cplat_process_start_stage *stage_out, \
                                                               cplat_error *detail_out)) \
    /* cplat/string_catalog/string_catalog.h */ \
    EXPORT_ENTRY(cplat_string_catalog_set_language, int(CPLAT_API *)(cplat_string_catalog_language language)) \
    EXPORT_ENTRY(cplat_string_catalog_get_language, cplat_string_catalog_language(CPLAT_API *)(void)) \
    EXPORT_ENTRY(cplat_string_catalog_language_from_tag, \
                 int(CPLAT_API *)(const char *tag, cplat_string_catalog_language *language_out)) \
    EXPORT_ENTRY(cplat_string_catalog_format, int(CPLAT_API *)(const cplat_string_catalog *catalog, char *dest, \
                                                               size_t dest_size, int string_key, ...)) \
    EXPORT_ENTRY(cplat_string_catalog_vformat, int(CPLAT_API *)(const cplat_string_catalog *catalog, char *dest, \
                                                                size_t dest_size, int string_key, va_list args)) \
    EXPORT_ENTRY(cplat_string_catalog_verify, \
                 int(CPLAT_API *)(const cplat_string_catalog *catalog, int *string_key_out, \
                                  cplat_string_catalog_language *language_out)) \
    EXPORT_ENTRY(cplat_string_catalog_get_entry, \
                 const cplat_string_catalog_entry *(CPLAT_API *)(const cplat_string_catalog *catalog, int string_key)) \
    EXPORT_ENTRY(cplat_string_catalog_get_category, \
                 int(CPLAT_API *)(const cplat_string_catalog *catalog, int string_key)) \
    EXPORT_ENTRY(cplat_string_catalog_get_id, \
                 const char *(CPLAT_API *)(const cplat_string_catalog *catalog, int string_key)) \
    EXPORT_ENTRY(cplat_string_catalog_get_note, \
                 const char *(CPLAT_API *)(const cplat_string_catalog *catalog, int string_key)) \
    /* cplat/string_catalog/filter.h */ \
    EXPORT_ENTRY(cplat_string_catalog_filter_compile, \
                 int(CPLAT_API *)(const char *lines, size_t line_count, size_t line_size, size_t line_capacity, \
                                  void *image_out, size_t image_size, \
                                  cplat_string_catalog_filter_diagnostic *diagnostics, size_t diagnostic_capacity, \
                                  size_t *invalid_count_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_compile_line, \
                 int(CPLAT_API *)(void *image, size_t image_size, size_t line_index, const char *text, \
                                  cplat_string_catalog_filter_diagnostic *diagnostic_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_insert_line, \
                 int(CPLAT_API *)(void *image, size_t image_size, size_t line_index, const char *text, \
                                  cplat_string_catalog_filter_diagnostic *diagnostic_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_remove_line, \
                 int(CPLAT_API *)(void *image, size_t image_size, size_t line_index)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_validate, int(CPLAT_API *)(const void *image, size_t image_size)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_get_info, \
                 int(CPLAT_API *)(const void *image, size_t image_size, cplat_string_catalog_filter_info *info_out)) \
    EXPORT_ENTRY( \
        cplat_string_catalog_filter_decompile_line, \
        int(CPLAT_API *)(const void *image, size_t image_size, size_t line_index, char *dest, size_t dest_size)) \
    EXPORT_ENTRY( \
        cplat_string_catalog_filter_slot_create, \
        int(CPLAT_API *)(const cplat_string_catalog *catalog, const cplat_string_catalog_filter_key_name *key_names, \
                         size_t key_name_count, const cplat_string_catalog_filter_category_names *category_names, \
                         size_t line_capacity, size_t line_size, cplat_string_catalog_filter_slot **slot_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_dispose, \
                 void(CPLAT_API *)(cplat_string_catalog_filter_slot * *slot)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_get_catalog, \
                 const cplat_string_catalog *(CPLAT_API *)(const cplat_string_catalog_filter_slot *slot)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_get_catalog_id, \
                 int(CPLAT_API *)(const cplat_string_catalog *catalog, uint64_t *catalog_id_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_source_publish, \
                 int(CPLAT_API *)(void *source, size_t source_size, const void *image, size_t image_size, \
                                  uint64_t catalog_id, const cplat_string_catalog_filter_source_lock *lock, \
                                  uint64_t *revision_out)) \
    EXPORT_ENTRY( \
        cplat_string_catalog_filter_source_get_info, \
        int(CPLAT_API *)(const void *source, size_t source_size, cplat_string_catalog_filter_source_info *info_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_attach_source, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, const void *source, size_t source_size, \
                                  const cplat_string_catalog_filter_source_lock *lock)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_get_source_status, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, \
                                  cplat_string_catalog_filter_source_status * status_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_apply, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, const void *image, size_t image_size, \
                                  cplat_string_catalog_filter_diagnostic *diagnostics, size_t diagnostic_capacity, \
                                  size_t *invalid_count_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_check, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, const void *image, size_t image_size, \
                                  cplat_string_catalog_filter_diagnostic *diagnostics, size_t diagnostic_capacity, \
                                  size_t *invalid_count_out, cplat_string_catalog_filter_warning *warnings, \
                                  size_t warning_capacity, size_t *warning_count_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_snapshot, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, void *image_out, size_t image_size)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_get_line_error, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, size_t line_index, \
                                  cplat_string_catalog_filter_line_error *error_out)) \
    EXPORT_ENTRY( \
        cplat_string_catalog_filter_slot_describe_line, \
        int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, size_t line_index, char *dest, size_t dest_size)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_test, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, int string_key, \
                                  cplat_string_catalog_filter_state *state_out)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_vformat, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, char *dest, size_t dest_size, \
                                  int *matched_out, int string_key, va_list args)) \
    EXPORT_ENTRY(cplat_string_catalog_filter_slot_format, \
                 int(CPLAT_API *)(cplat_string_catalog_filter_slot * slot, char *dest, size_t dest_size, \
                                  int *matched_out, int string_key, ...)) \
    /* cplat/sync/sync.h */ \
    EXPORT_ENTRY(cplat_local_lock_create, int(CPLAT_API *)(cplat_local_lock * *mtx)) \
    EXPORT_ENTRY(cplat_local_lock_lock, int(CPLAT_API *)(cplat_local_lock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_local_lock_unlock, void(CPLAT_API *)(cplat_local_lock * mtx)) \
    EXPORT_ENTRY(cplat_local_lock_dispose, void(CPLAT_API *)(cplat_local_lock * mtx)) \
    EXPORT_ENTRY(cplat_condvar_create, int(CPLAT_API *)(cplat_condvar * *cv)) \
    EXPORT_ENTRY(cplat_condvar_wait, int(CPLAT_API *)(cplat_condvar *, cplat_local_lock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_condvar_signal, void(CPLAT_API *)(cplat_condvar * cv)) \
    EXPORT_ENTRY(cplat_condvar_broadcast, void(CPLAT_API *)(cplat_condvar * cv)) \
    EXPORT_ENTRY(cplat_condvar_dispose, void(CPLAT_API *)(cplat_condvar * cv)) \
    EXPORT_ENTRY(cplat_local_rwlock_create, int(CPLAT_API *)(cplat_local_rwlock * *rwlock)) \
    EXPORT_ENTRY(cplat_local_rwlock_lock_shared, int(CPLAT_API *)(cplat_local_rwlock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_local_rwlock_lock_exclusive, int(CPLAT_API *)(cplat_local_rwlock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_local_rwlock_unlock_shared, void(CPLAT_API *)(cplat_local_rwlock * rwlock)) \
    EXPORT_ENTRY(cplat_local_rwlock_unlock_exclusive, void(CPLAT_API *)(cplat_local_rwlock * rwlock)) \
    EXPORT_ENTRY(cplat_local_rwlock_dispose, void(CPLAT_API *)(cplat_local_rwlock * rwlock)) \
    EXPORT_ENTRY(cplat_thread_create, int(CPLAT_API *)(cplat_thread * *thread, cplat_thread_fn func, void *arg)) \
    EXPORT_ENTRY(cplat_thread_create_holding_module, \
                 int(CPLAT_API *)(cplat_thread * *thread, cplat_thread_fn func, void *arg)) \
    EXPORT_ENTRY(cplat_thread_join, int(CPLAT_API *)(cplat_thread *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_thread_detach, void(CPLAT_API *)(cplat_thread * thread)) \
    EXPORT_ENTRY(cplat_interprocess_lock_open, \
                 int(CPLAT_API *)(const char *identity, unsigned int flags, cplat_interprocess_lock **lock)) \
    EXPORT_ENTRY(cplat_interprocess_lock_import_descriptor, \
                 int(CPLAT_API *)(const void *descriptor, size_t descriptor_size, cplat_interprocess_lock **lock)) \
    EXPORT_ENTRY(cplat_interprocess_lock_export_descriptor, \
                 int(CPLAT_API *)(const cplat_interprocess_lock *lock, void *descriptor, size_t *descriptor_size)) \
    EXPORT_ENTRY(cplat_interprocess_lock_lock, int(CPLAT_API *)(cplat_interprocess_lock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_interprocess_lock_unlock, int(CPLAT_API *)(cplat_interprocess_lock * lock)) \
    EXPORT_ENTRY(cplat_interprocess_lock_dispose, void(CPLAT_API *)(cplat_interprocess_lock * lock)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_open, \
                 int(CPLAT_API *)(const char *identity, unsigned int flags, cplat_interprocess_rwlock **lock)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_import_descriptor, \
                 int(CPLAT_API *)(const void *descriptor, size_t descriptor_size, cplat_interprocess_rwlock **lock)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_export_descriptor, \
                 int(CPLAT_API *)(const cplat_interprocess_rwlock *lock, void *descriptor, size_t *descriptor_size)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_lock_shared, int(CPLAT_API *)(cplat_interprocess_rwlock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_lock_exclusive, \
                 int(CPLAT_API *)(cplat_interprocess_rwlock *, cplat_timespan)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_unlock, int(CPLAT_API *)(cplat_interprocess_rwlock * lock)) \
    EXPORT_ENTRY(cplat_interprocess_rwlock_dispose, void(CPLAT_API *)(cplat_interprocess_rwlock * lock)) \
    EXPORT_ENTRY(cplat_call_once, void(CPLAT_API *)(cplat_once_flag * flag, cplat_once_fn func)) \
    EXPORT_ENTRY(cplat_thread_yield, void(CPLAT_API *)(void)) \
    /* cplat/trace/trace_file.h */ \
    EXPORT_ENTRY(cplat_trace_file_sink_create, \
                 cplat_trace_file_sink *(CPLAT_API *)(const char *path, size_t max_size, int generations, int flags)) \
    EXPORT_ENTRY(cplat_trace_file_sink_write, \
                 int(CPLAT_API *)(cplat_trace_file_sink * handle, cplat_trace_level level, \
                                  const cplat_utc_time *timestamp, const char *message)) \
    EXPORT_ENTRY(cplat_trace_file_sink_dispose, void(CPLAT_API *)(cplat_trace_file_sink * handle)) \
    /* cplat/trace/tracer.h */ \
    EXPORT_ENTRY(cplat_tracer_create, cplat_tracer *(CPLAT_API *)(cplat_tracer_concurrency_mode)) \
    EXPORT_ENTRY(cplat_tracer_start, int(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_stop, int(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_get_state, cplat_tracer_state(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_write_at, int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, \
                                                         const cplat_utc_time *timestamp, const char *message)) \
    EXPORT_ENTRY(cplat_tracer_writef_at, int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, \
                                                          const cplat_utc_time *timestamp, const char *format, ...)) \
    EXPORT_ENTRY(cplat_tracer_vwritef_at, \
                 int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, const cplat_utc_time *timestamp, \
                                  const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_tracer_write_hex_at, \
                 int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, const cplat_utc_time *timestamp, \
                                  const void *data, size_t size, const char *message)) \
    EXPORT_ENTRY(cplat_tracer_write_hexf_at, \
                 int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, const cplat_utc_time *timestamp, \
                                  const void *data, size_t size, const char *format, ...)) \
    EXPORT_ENTRY(cplat_tracer_vwrite_hexf_at, \
                 int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, const cplat_utc_time *timestamp, \
                                  const void *data, size_t size, const char *format, va_list args)) \
    EXPORT_ENTRY(cplat_tracer_hex_sep, const char *(CPLAT_API *)(const char *message)) \
    EXPORT_ENTRY(cplat_tracer_hex_msg, const char *(CPLAT_API *)(const char *message)) \
    EXPORT_ENTRY(cplat_tracer_write_with_source, \
                 int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level, const cplat_utc_time *timestamp, \
                                  const char *file, int line, const char *message)) \
    EXPORT_ENTRY(cplat_tracer_set_name, int(CPLAT_API *)(cplat_tracer * handle, const char *name, int64_t identifier)) \
    EXPORT_ENTRY(cplat_tracer_get_name, int(CPLAT_API *)(cplat_tracer * handle, char *name_out, size_t name_size)) \
    EXPORT_ENTRY(cplat_tracer_get_identifier, int64_t(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_set_file_name, \
                 int(CPLAT_API *)(cplat_tracer * handle, const char *name, int64_t identifier)) \
    EXPORT_ENTRY(cplat_tracer_get_file_name, \
                 int(CPLAT_API *)(cplat_tracer * handle, char *file_name_out, size_t file_name_size)) \
    EXPORT_ENTRY(cplat_tracer_get_file_identifier, int64_t(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_get_os_level, cplat_trace_level(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_set_os_level, int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level)) \
    EXPORT_ENTRY(cplat_tracer_get_etw_level, cplat_trace_level(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_set_etw_level, int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level)) \
    EXPORT_ENTRY(cplat_tracer_get_file_level, cplat_trace_level(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_set_file_level, \
                 int(CPLAT_API *)(cplat_tracer * handle, const char *path, cplat_trace_level level, size_t max_size, \
                                  int generations, int flags)) \
    EXPORT_ENTRY(cplat_tracer_get_stderr_level, cplat_trace_level(CPLAT_API *)(cplat_tracer * handle)) \
    EXPORT_ENTRY(cplat_tracer_set_stderr_level, int(CPLAT_API *)(cplat_tracer * handle, cplat_trace_level level)) \
    EXPORT_ENTRY(cplat_tracer_dispose, void(CPLAT_API *)(cplat_tracer * *handle)) \
    EXPORT_ENTRY( \
        cplat_tracer_set_hook, \
        cplat_tracer_hook_entry *(CPLAT_API *)(cplat_tracer * handle, cplat_tracer_hook_fn fn, void *context)) \
    EXPORT_ENTRY(cplat_tracer_remove_hook, \
                 void(CPLAT_API *)(cplat_tracer * handle, cplat_tracer_hook_entry * hook_entry)) \
    EXPORT_ENTRY(cplat_tracer_call_next_hook, \
                 void(CPLAT_API *)(cplat_tracer_hook_entry * prev, cplat_tracer * handle, cplat_trace_level level, \
                                   const cplat_utc_time *timestamp, const char *message)) \
    EXPORT_ENTRY(cplat_sleep, int(CPLAT_API *)(cplat_timespan))
#if defined(PLATFORM_WINDOWS)
    #define CPLAT_EXPORT_TABLE_PLATFORM(EXPORT_ENTRY) \
        /* cplat/account/account_token_windows.h */ \
        EXPORT_ENTRY(cplat_account_token_windows_logon, \
                     int(CPLAT_API *)(const char *name, const char *password, cplat_account_token **token_out, \
                                      cplat_error *detail_out)) \
        /* cplat/crt/wchar_conv.h */ \
        EXPORT_ENTRY(cplat_utf8_to_wpath, \
                     int(CPLAT_API *)(wchar_t * dest, size_t dest_size, size_t *count_out, const char *utf8_path)) \
        EXPORT_ENTRY(cplat_utf8_to_wstr, \
                     int(CPLAT_API *)(wchar_t * dest, size_t dest_size, size_t *count_out, const char *utf8_text)) \
        EXPORT_ENTRY(cplat_wpath_to_utf8, \
                     int(CPLAT_API *)(char *dest, size_t dest_size, size_t *count_out, const wchar_t *wpath)) \
        EXPORT_ENTRY(cplat_wstr_to_utf8, \
                     int(CPLAT_API *)(char *dest, size_t dest_size, size_t *count_out, const wchar_t *wtext)) \
        EXPORT_ENTRY(cplat_utf8_to_wstr_alloc, int(CPLAT_API *)(wchar_t * *wtext_out, const char *utf8_text)) \
        EXPORT_ENTRY(cplat_wstr_to_utf8_alloc, int(CPLAT_API *)(char **utf8_text_out, const wchar_t *wtext)) \
        /* cplat/base/error.h */ \
        EXPORT_ENTRY(cplat_error_capture_windows_error, \
                     void(CPLAT_API *)(cplat_error * error, unsigned long error_code)) \
        EXPORT_ENTRY(cplat_error_capture_current_windows_error, void(CPLAT_API *)(cplat_error * error)) \
        EXPORT_ENTRY(cplat_error_get_windows_error, unsigned long(CPLAT_API *)(const cplat_error *error)) \
        /* cplat/net/named_pipe_windows.h */ \
        EXPORT_ENTRY(cplat_named_pipe_create, \
                     int(CPLAT_API *)(const char *name, uint32_t flags, const cplat_account_id *allowed_client, \
                                      HANDLE *pipe_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_named_pipe_get_peer_account, \
                     int(CPLAT_API *)(HANDLE pipe, cplat_account_kind kind, cplat_account_id * id_out, \
                                      cplat_error * detail_out)) \
        /* cplat/runtime/process_priority_windows.h */ \
        EXPORT_ENTRY(cplat_process_priority_windows_set_class, \
                     int(CPLAT_API *)(uint32_t process_id, cplat_process_priority_windows_class priority_class, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_get_class, \
                     int(CPLAT_API *)(uint32_t process_id, cplat_process_priority_windows_class *priority_class_out, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_begin_background_mode, int(CPLAT_API *)(cplat_error * detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_end_background_mode, int(CPLAT_API *)(cplat_error * detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_set_memory_priority, \
                     int(CPLAT_API *)(uint32_t process_id, \
                                      cplat_process_priority_windows_memory_priority memory_priority, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_get_memory_priority, \
                     int(CPLAT_API *)(uint32_t process_id, \
                                      cplat_process_priority_windows_memory_priority *memory_priority_out, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_set_power_throttling, \
                     int(CPLAT_API *)(uint32_t process_id, \
                                      cplat_process_priority_windows_power_throttling power_throttling, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_get_power_throttling, \
                     int(CPLAT_API *)(uint32_t process_id, \
                                      cplat_process_priority_windows_power_throttling *power_throttling_out, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_set_priority_boost, \
                     int(CPLAT_API *)(uint32_t process_id, int enabled, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_get_priority_boost, \
                     int(CPLAT_API *)(uint32_t process_id, int *enabled_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_set_thread_priority, \
                     int(CPLAT_API *)(uint32_t thread_id, \
                                      cplat_process_priority_windows_thread_priority thread_priority, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_windows_get_thread_priority, \
                     int(CPLAT_API *)(uint32_t thread_id, \
                                      cplat_process_priority_windows_thread_priority *thread_priority_out, \
                                      cplat_error *detail_out)) \
        /* cplat/runtime/process_windows.h */ \
        EXPORT_ENTRY(cplat_process_windows_start_with_logon, \
                     int(CPLAT_API *)(const cplat_process_windows_logon_options *options, cplat_process **process_out, \
                                      cplat_process_start_stage *stage_out, cplat_error *detail_out)) \
        /* cplat/session/session_windows.h */ \
        EXPORT_ENTRY(cplat_session_windows_token_logon, \
                     int(CPLAT_API *)(const cplat_session_id *session_id, const char *name, const char *password, \
                                      cplat_account_token **token_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_session_windows_token_from_id, \
                     int(CPLAT_API *)(const cplat_session_id *session_id, const cplat_account_id *id, \
                                      cplat_account_token **token_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_session_windows_token_open_elevated, \
                     int(CPLAT_API *)(const cplat_session_id *session_id, cplat_account_token **token_out, \
                                      cplat_error *detail_out)) \
        /* cplat/trace/etw.h */ \
        EXPORT_ENTRY(cplat_etw_provider_create, \
                     cplat_etw_provider *(CPLAT_API *)(cplat_etw_provider_ref_t provider_ref)) \
        EXPORT_ENTRY(cplat_etw_provider_write, int(CPLAT_API *)(cplat_etw_provider * handle, int level, \
                                                                const char *service, const char *message)) \
        EXPORT_ENTRY(cplat_etw_provider_dispose, void(CPLAT_API *)(cplat_etw_provider * handle)) \
        EXPORT_ENTRY(cplat_etw_session_check_access, int(CPLAT_API *)(void)) \
        EXPORT_ENTRY(cplat_etw_session_start, \
                     int(CPLAT_API *)(const char *session_name, const char *provider_guid_str, \
                                      cplat_etw_event_fn callback, void *context, cplat_etw_session **session_out)) \
        EXPORT_ENTRY(cplat_etw_session_stop, void(CPLAT_API *)(cplat_etw_session * session)) \
        /* cplat/trace/eventlog.h */ \
        EXPORT_ENTRY(cplat_eventlog_sink_create, cplat_eventlog_sink *(CPLAT_API *)(const char *source_name)) \
        EXPORT_ENTRY(cplat_eventlog_sink_write, \
                     int(CPLAT_API *)(cplat_eventlog_sink * handle, cplat_trace_level level, int64_t file_identifier, \
                                      const char *instance_name, int64_t instance_identifier, const char *message)) \
        EXPORT_ENTRY(cplat_eventlog_sink_dispose, void(CPLAT_API *)(cplat_eventlog_sink * handle)) \
        EXPORT_ENTRY(cplat_eventlog_register_source, \
                     int(CPLAT_API *)(const char *source_name, const char *message_file_path)) \
        EXPORT_ENTRY(cplat_eventlog_unregister_source, int(CPLAT_API *)(const char *source_name)) \
        /* cplat/win32/win32.h */ \
        EXPORT_ENTRY(CreateFileU, \
                     HANDLE(CPLAT_API *)(const char *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, \
                                         LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, \
                                         DWORD dwFlagsAndAttributes, HANDLE hTemplateFile)) \
        EXPORT_ENTRY(CreateNamedPipeU, \
                     HANDLE(CPLAT_API *)(const char *lpName, DWORD dwOpenMode, DWORD dwPipeMode, DWORD nMaxInstances, \
                                         DWORD nOutBufferSize, DWORD nInBufferSize, DWORD nDefaultTimeOut, \
                                         LPSECURITY_ATTRIBUTES lpSecurityAttributes)) \
        EXPORT_ENTRY(GetModuleFileNameU, DWORD(CPLAT_API *)(HMODULE hModule, char *lpFilename, DWORD nSize)) \
        EXPORT_ENTRY(WriteConsoleU, \
                     BOOL(CPLAT_API *)(HANDLE hConsoleOutput, const char *lpBuffer, DWORD nNumberOfCharsToWrite, \
                                       LPDWORD lpNumberOfCharsWritten, LPVOID lpReserved)) \
        EXPORT_ENTRY(GetVolumePathNameU, \
                     BOOL(CPLAT_API *)(const char *lpszFileName, char *lpszVolumePathName, DWORD cchBufferLength)) \
        EXPORT_ENTRY(GetVolumeInformationU, \
                     BOOL(CPLAT_API *)(const char *lpRootPathName, char *lpVolumeNameBuffer, DWORD nVolumeNameSize, \
                                       LPDWORD lpVolumeSerialNumber, LPDWORD lpMaximumComponentLength, \
                                       LPDWORD lpFileSystemFlags, char *lpFileSystemNameBuffer, \
                                       DWORD nFileSystemNameSize)) \
        EXPORT_ENTRY(LoadLibraryU, HMODULE(CPLAT_API *)(const char *lpLibFileName)) \
        EXPORT_ENTRY(CreateProcessU, \
                     BOOL(CPLAT_API *)(const char *lpApplicationName, const char *lpCommandLine, \
                                       LPSECURITY_ATTRIBUTES lpProcessAttributes, \
                                       LPSECURITY_ATTRIBUTES lpThreadAttributes, BOOL bInheritHandles, \
                                       DWORD dwCreationFlags, LPVOID lpEnvironment, const char *lpCurrentDirectory, \
                                       LPSTARTUPINFOW lpStartupInfo, LPPROCESS_INFORMATION lpProcessInformation)) \
        EXPORT_ENTRY(OpenSCManagerU, SC_HANDLE(CPLAT_API *)(const char *lpMachineName, const char *lpDatabaseName, \
                                                            DWORD dwDesiredAccess)) \
        EXPORT_ENTRY(CreateServiceU, \
                     SC_HANDLE(CPLAT_API *)( \
                         SC_HANDLE hSCManager, const char *lpServiceName, const char *lpDisplayName, \
                         DWORD dwDesiredAccess, DWORD dwServiceType, DWORD dwStartType, DWORD dwErrorControl, \
                         const char *lpBinaryPathName, const char *lpLoadOrderGroup, LPDWORD lpdwTagId, \
                         const char *lpDependencies, const char *lpServiceStartName, const char *lpPassword)) \
        EXPORT_ENTRY(OpenServiceU, \
                     SC_HANDLE(CPLAT_API *)(SC_HANDLE hSCManager, const char *lpServiceName, DWORD dwDesiredAccess)) \
        EXPORT_ENTRY(ChangeServiceConfig2U, BOOL(CPLAT_API *)(SC_HANDLE hService, DWORD dwInfoLevel, LPVOID lpInfo)) \
        EXPORT_ENTRY(RegisterServiceCtrlHandlerExU, \
                     SERVICE_STATUS_HANDLE(CPLAT_API *)(const char *lpServiceName, \
                                                        LPHANDLER_FUNCTION_EX lpHandlerProc, LPVOID lpContext)) \
        EXPORT_ENTRY(StartServiceCtrlDispatcherU, BOOL(CPLAT_API *)(const SERVICE_TABLE_ENTRYU *lpServiceStartTable))
#elif defined(PLATFORM_LINUX)
    #define CPLAT_EXPORT_TABLE_PLATFORM(EXPORT_ENTRY) \
        /* cplat/net/socket_linux.h */ \
        EXPORT_ENTRY(cplat_socket_linux_get_peer_account, \
                     int(CPLAT_API *)(cplat_socket sock, cplat_account_kind kind, cplat_account_id * id_out, \
                                      cplat_error * detail_out)) \
        /* cplat/runtime/process_priority_linux.h */ \
        EXPORT_ENTRY(cplat_process_priority_linux_set_policy, \
                     int(CPLAT_API *)(uint32_t thread_id, cplat_process_priority_linux_policy policy, \
                                      int static_priority, int reset_on_fork, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_get_policy, \
                     int(CPLAT_API *)(uint32_t thread_id, cplat_process_priority_linux_policy *policy_out, \
                                      int *static_priority_out, int *reset_on_fork_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_set_deadline, \
                     int(CPLAT_API *)(uint32_t thread_id, const cplat_process_priority_linux_deadline *deadline, \
                                      int reset_on_fork, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_get_deadline, \
                     int(CPLAT_API *)(uint32_t thread_id, cplat_process_priority_linux_deadline *deadline_out, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_set_nice, \
                     int(CPLAT_API *)(uint32_t thread_id, int nice_value, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_get_nice, \
                     int(CPLAT_API *)(uint32_t thread_id, int *nice_value_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_set_io_priority, \
                     int(CPLAT_API *)(uint32_t thread_id, cplat_process_priority_linux_io_class io_class, int level, \
                                      cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_get_io_priority, \
                     int(CPLAT_API *)(uint32_t thread_id, cplat_process_priority_linux_io_class *io_class_out, \
                                      int *level_out, cplat_error *detail_out)) \
        EXPORT_ENTRY( \
            cplat_process_priority_linux_set_utilization_clamp, \
            int(CPLAT_API *)(uint32_t thread_id, uint32_t minimum, uint32_t maximum, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_process_priority_linux_get_utilization_clamp, \
                     int(CPLAT_API *)(uint32_t thread_id, uint32_t *minimum_out, uint32_t *maximum_out, \
                                      cplat_error *detail_out)) \
        /* cplat/runtime/stack_limit_linux.h */ \
        EXPORT_ENTRY( \
            cplat_stack_limit_linux_get, \
            int(CPLAT_API *)(uint64_t *soft_limit_size_out, uint64_t *hard_limit_size_out, cplat_error *detail_out)) \
        EXPORT_ENTRY(cplat_stack_limit_linux_raise_to_hard_limit, \
                     int(CPLAT_API *)(uint64_t *soft_limit_size_out, cplat_error *detail_out)) \
        /* cplat/trace/syslog.h */ \
        EXPORT_ENTRY(cplat_syslog_test_fd_write, int(CPLAT_API *)(const char *, size_t)) \
        EXPORT_ENTRY(cplat_syslog_sink_create, cplat_syslog_sink *(CPLAT_API *)(const char *ident, int facility)) \
        EXPORT_ENTRY(cplat_syslog_sink_write, int(CPLAT_API *)(cplat_syslog_sink * handle, int level, \
                                                               const cplat_utc_time *timestamp, const char *message)) \
        EXPORT_ENTRY(cplat_syslog_sink_rename, int(CPLAT_API *)(cplat_syslog_sink * handle, const char *new_ident)) \
        EXPORT_ENTRY(cplat_syslog_sink_dispose, void(CPLAT_API *)(cplat_syslog_sink * handle))
#endif /* PLATFORM_ */

// libcplat が公開エクスポートすべき変数の一覧。
// 現時点ではエントリなし (公開ヘッダーに dllexport 付きの変数エクスポートが存在しないため)。
// 公開ヘッダーへ変数エクスポートを追加する場合は、ここへ X(変数名, 型 *) の形で登録する。
// decltype(&name) はオブジェクトに対しても型 * を返すため、関数と同じ
// static_assert / kExpectedExportNames / symbol_names_match の仕組みがそのまま使える。
#define CPLAT_EXPORT_VARIABLE_TABLE(EXPORT_ENTRY)

#define CPLAT_EXPORT_TABLE(EXPORT_ENTRY) \
    CPLAT_EXPORT_TABLE_COMMON(EXPORT_ENTRY) \
    CPLAT_EXPORT_TABLE_PLATFORM(EXPORT_ENTRY) \
    CPLAT_EXPORT_VARIABLE_TABLE(EXPORT_ENTRY)

// テーブルからシグネチャの static_assert と期待シンボル名一覧を生成する。
// 定型マクロ (TESTFW_EXPORT_STATIC_ASSERT_ENTRY/TESTFW_EXPORT_NAME_ENTRY) は
// framework/testfw/include/export_check.h 側の共通定義を使う。
#if defined(PLATFORM_LINUX)
    // GCC は format 属性付き関数ポインター型を std::is_same のテンプレート引数にすると、
    // ABI シグネチャ比較の対象外である format 属性を無視したことを警告するため、この比較だけ抑制する。
    // see: https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/Warning-Options.html#index-Wignored-attributes
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wignored-attributes"
#endif /* PLATFORM_LINUX */
CPLAT_EXPORT_TABLE(TESTFW_EXPORT_STATIC_ASSERT_ENTRY)
#if defined(PLATFORM_LINUX)
    #pragma GCC diagnostic pop
#endif /* PLATFORM_LINUX */

static const char *const kExpectedExportNames[] = {CPLAT_EXPORT_TABLE(TESTFW_EXPORT_NAME_ENTRY)};

static const std::map<std::string, std::string> kExpectedExportSignatures = {
    CPLAT_EXPORT_TABLE(TESTFW_EXPORT_SIGNATURE_ENTRY)};

class exportTest : public Test
{
  protected:
    std::string workspace_root;
    std::string dll_path;

    // [サブ手順 名前=exportTest.SetUp]
    void SetUp() override
    {
        workspace_root = findWorkspaceRoot();
        // [状態確認] - workspace_root.empty() の戻り値が false であること。
        ASSERT_FALSE(workspace_root.empty()) << "ワークスペースルートが見つかりません";
        dll_path = workspace_root + "/app/cplat/prod/lib/libcplat" TESTFW_SHARED_LIBRARY_EXTENSION;
    }
    // [サブ手順終了]
};

// libcplat のエクスポート シンボル名が期待値テーブルと完全一致することの確認
// [サブ手順参照 名前=exportTest.SetUp]
TEST_F(exportTest, symbol_names_match)
{
    // Arrange
    std::set<std::string> expected(
        std::begin(kExpectedExportNames),
        std::end(kExpectedExportNames)); // [状態] - CPLAT_EXPORT_TABLE から期待シンボル名一覧を構築する。
#if defined(PLATFORM_WINDOWS)
    // _ident_manifest_libcplat_dll は gen_ident_manifest.py が自動生成するビルド識別データであり、
    // 関数ではないためシグネチャ検証の対象外としつつ、名前一致の期待値には含める。
    expected.insert(testing::identManifestSymbolName(
        "libcplat" TESTFW_SHARED_LIBRARY_EXTENSION)); // [状態] - IDENT manifest シンボル名を期待値へ追加する (Windows のみ実際にエクスポートされる)。
#endif                                                /* PLATFORM_WINDOWS */

    // Pre-Assert

    // Act
    std::set<std::string> actual = testing::getActualExportNames(
        dll_path); // [手順] - dumpbin/nm で libcplat の実際のエクスポート一覧を取得するために DLL のパスを指定して testing::getActualExportNames() を呼び出す。

    // Assert
    // [サブ手順参照 名前=testing.expectExportNamesMatch]
    testing::expectExportNamesMatch(
        expected, actual,
        kExpectedExportSignatures); // 期待シンボルとの不足/想定外がないこと (Windows / Linux とも完全一致)。
}

// 公開ヘッダーの変数宣言が dllexport マクロ (CPLAT_EXPORT) を
// 伴わずに追加されていないことの確認
// [サブ手順参照 名前=exportTest.SetUp]
TEST_F(exportTest, public_header_variables_declare_export_macro)
{
    // Arrange
    std::string include_dir =
        workspace_root +
        "/app/cplat/prod/include"; // [状態] - 公開ヘッダーのディレクトリを "/app/cplat/prod/include" に設定する。

    // Pre-Assert

    // Act
    std::vector<std::string> undecorated = testing::findUndecoratedExternVariables(
        include_dir,
        "CPLAT_EXPORT"); // [手順] - CPLAT_EXPORT を伴わない extern 変数宣言を集めるために prod/include を走査対象に指定して testing::findUndecoratedExternVariables() を呼び出す。

    // Assert
    // [確認_正常系] - undecorated.empty() の戻り値が true であること。(CPLAT_EXPORT を伴わない変数宣言が 1 件もないことの確認)
    EXPECT_TRUE(undecorated.empty()) << "CPLAT_EXPORT を伴わない変数宣言: " << testing::joinNames(undecorated);
}
