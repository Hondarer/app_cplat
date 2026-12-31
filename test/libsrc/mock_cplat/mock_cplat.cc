#include <cplat/base/platform.h>
#include <testfw.h>
#include <mock_cplat.h>

#include <errno.h>

Mock_cplat *_mock_cplat = nullptr;

Mock_cplat::Mock_cplat()
{
#define MOCK_CPLAT_RET(type, name, params, args) ON_CALL(*this, name).WillByDefault(delegate_real_##name);
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET

    // 書式を受け取る関数のメソッドは、展開した後の文字列を受け取る。va_list を受け取る関数も、同じ委譲を使う。
    ON_CALL(*this, cplat_open_fmt(_, _, _, _)).WillByDefault(delegate_real_cplat_open_fmt);
    ON_CALL(*this, cplat_vopen_fmt(_, _, _, _)).WillByDefault(delegate_real_cplat_open_fmt);
    ON_CALL(*this, cplat_snprintf(_, _, _)).WillByDefault(delegate_real_cplat_snprintf);
    ON_CALL(*this, cplat_vsnprintf(_, _, _)).WillByDefault(delegate_real_cplat_snprintf);
    ON_CALL(*this, cplat_fprintf(_, _)).WillByDefault(delegate_real_cplat_fprintf);
    ON_CALL(*this, cplat_vfprintf(_, _)).WillByDefault(delegate_real_cplat_fprintf);
    ON_CALL(*this, cplat_fopen_fmt(_, _, _)).WillByDefault(delegate_real_cplat_fopen_fmt);
    ON_CALL(*this, cplat_vfopen_fmt(_, _, _)).WillByDefault(delegate_real_cplat_fopen_fmt);
    ON_CALL(*this, cplat_remove_fmt(_, _)).WillByDefault(delegate_real_cplat_remove_fmt);
    ON_CALL(*this, cplat_vremove_fmt(_, _)).WillByDefault(delegate_real_cplat_remove_fmt);
    ON_CALL(*this, cplat_stat_fmt(_, _, _)).WillByDefault(delegate_real_cplat_stat_fmt);
    ON_CALL(*this, cplat_vstat_fmt(_, _, _)).WillByDefault(delegate_real_cplat_stat_fmt);
    ON_CALL(*this, cplat_mkdir_fmt(_, _)).WillByDefault(delegate_real_cplat_mkdir_fmt);
    ON_CALL(*this, cplat_vmkdir_fmt(_, _)).WillByDefault(delegate_real_cplat_mkdir_fmt);
    ON_CALL(*this, cplat_access_fmt(_, _, _)).WillByDefault(delegate_real_cplat_access_fmt);
    ON_CALL(*this, cplat_vaccess_fmt(_, _, _)).WillByDefault(delegate_real_cplat_access_fmt);
    ON_CALL(*this, cplat_pinned_prompt_printf(_, _, _)).WillByDefault(delegate_real_cplat_pinned_prompt_printf);
    ON_CALL(*this, cplat_tracer_writef_at(_, _, _, _)).WillByDefault(delegate_real_cplat_tracer_writef_at);
    ON_CALL(*this, cplat_tracer_write_hexf_at(_, _, _, _, _, _))
        .WillByDefault(delegate_real_cplat_tracer_write_hexf_at);

    // 可変長引数を va_list でメソッドへ渡す関数は、va_list を受け取る実関数へ委譲する。
    ON_CALL(*this, cplat_path_concat_n(_, _, _, _, _)).WillByDefault(delegate_real_cplat_vpath_concat_n);
    ON_CALL(*this, cplat_path_join_n(_, _, _, _, _)).WillByDefault(delegate_real_cplat_vpath_join_n);
    ON_CALL(*this, cplat_sscanf(_, _, _)).WillByDefault(delegate_real_cplat_sscanf);
    ON_CALL(*this, cplat_string_catalog_format(_, _, _, _, _))
        .WillByDefault(delegate_real_cplat_string_catalog_vformat);
    ON_CALL(*this, cplat_string_catalog_filter_slot_format(_, _, _, _, _, _))
        .WillByDefault(delegate_real_cplat_string_catalog_filter_slot_vformat);
    ON_CALL(*this, cplat_pinned_prompt_readline_fmt_at(_, _, _, _, _, _))
        .WillByDefault(delegate_real_cplat_pinned_prompt_readline_fmt_at);
    ON_CALL(*this, cplat_prompt_readline_fmt_at(_, _, _, _, _, _))
        .WillByDefault(delegate_real_cplat_prompt_readline_fmt_at);

    // 内部の関数は、共有ライブラリから呼べないため、表に書いた値を返す。
#define MOCK_CPLAT_INTERNAL_RET(type, name, params, args, default_value) \
    ON_CALL(*this, name).WillByDefault(Return(default_value));
#define MOCK_CPLAT_INTERNAL_VOID(type, name, params, args)
#include <mock_cplat_internal_api_table.h>
#undef MOCK_CPLAT_INTERNAL_VOID
#undef MOCK_CPLAT_INTERNAL_RET

    // 呼び出し元の情報を受け取る確保の関数は、既定で上の MOCK_METHOD へ委ねる。
    // 上の MOCK_METHOD に設定した期待値も、そのまま働く。
    ON_CALL(*this, cplat_malloc_caller(_, _, _, _))
        .WillByDefault([this](const char *, int, const char *, size_t size) { return cplat_malloc(size); });
    ON_CALL(*this, cplat_malloc_zerofill_caller(_, _, _, _))
        .WillByDefault([this](const char *, int, const char *, size_t size) { return cplat_malloc_zerofill(size); });
    ON_CALL(*this, cplat_calloc_caller(_, _, _, _, _))
        .WillByDefault([this](const char *, int, const char *, size_t count, size_t size)
                       { return cplat_calloc(count, size); });
    ON_CALL(*this, cplat_realloc_caller(_, _, _, _, _, _))
        .WillByDefault([this](const char *, int, const char *, void *ptr, size_t count, size_t size)
                       { return cplat_realloc(ptr, count, size); });
    ON_CALL(*this, cplat_realloc_zerofill_caller(_, _, _, _, _, _, _))
        .WillByDefault([this](const char *, int, const char *, void *ptr, size_t old_count, size_t count, size_t size)
                       { return cplat_realloc_zerofill(ptr, old_count, count, size); });
    ON_CALL(*this, cplat_free_caller(_, _, _, _))
        .WillByDefault([this](const char *, int, const char *, void *ptr) { cplat_free(ptr); });

    // 登録の直後に別のスレッドから呼ばれても既定の委譲が効くよう、すべての ON_CALL を設定してから登録する。
    // 登録が先だと、その間に呼ばれた cplat_local_lock_lock() が gmock の既定値 0 を返してロックを取らずに進み、
    // 続く実体の unlock で mutex の利用数がずれて、破棄が失敗する。
    TESTFW_REGISTER_MOCK_INSTANCE(_mock_cplat);
}

Mock_cplat::~Mock_cplat()
{
    TESTFW_UNREGISTER_MOCK_INSTANCE(_mock_cplat);
}
