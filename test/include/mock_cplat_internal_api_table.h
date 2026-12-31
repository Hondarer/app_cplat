// libcplat が公開していない内部の関数のうち、mock に置き換えるものを記す。
// 列は、戻り値の型、関数名、仮引数、実引数、動作を設定しない場合の戻り値。
// 共有ライブラリから呼べないため、実関数へは委譲しない。
// 動作の設定の漏れが成功に見えると危険な関数 (保護、相手の識別) では、失敗を示す値を選ぶ。
// 繰り返し展開するため、インクルード ガードを置かない。
#ifndef MOCK_CPLAT_INTERNAL_RET
    #error Define MOCK_CPLAT_INTERNAL_RET before including mock_cplat_internal_api_table.h
#endif
#ifndef MOCK_CPLAT_INTERNAL_VOID
    #error Define MOCK_CPLAT_INTERNAL_VOID before including mock_cplat_internal_api_table.h
#endif

// clang-format off
MOCK_CPLAT_INTERNAL_VOID(void, cplat_internal_console_dispose_on_shutdown, (const cplat_shutdown_event *event, void *context), (event, context))
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_file_id_equals, (const cplat_file_id *left, const cplat_file_id *right), (left, right), 0)
MOCK_CPLAT_INTERNAL_VOID(void, prompt_platform_dispose, (prompt_platform_context *context), (context))
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_enter_raw, (prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_VOID(void, prompt_platform_get_size, (int *cols_out, int *rows_out), (cols_out, rows_out))
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_init_cancelable, (prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_is_input_canceled, (const prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_is_tty, (), (), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_leave_raw, (prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_read_char, (prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_read_char_nb, (prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_read_line, (prompt_platform_context *context, cplat_line_buffer *line, size_t max_size), (context, line, max_size), 0)
MOCK_CPLAT_INTERNAL_RET(int, prompt_platform_stop_input, (prompt_platform_context *context), (context), 0)
MOCK_CPLAT_INTERNAL_RET(bool, cplat_internal_regex_index_of_offset, (const std::vector<std::size_t> &offsets, std::size_t offset, std::size_t &index_out), (offsets, offset, index_out), false)
MOCK_CPLAT_INTERNAL_RET(std::size_t, cplat_internal_regex_offset_of_begin, (const std::wstring &units, const std::vector<std::size_t> &offsets, std::size_t index), (units, offsets, index), 0U)
MOCK_CPLAT_INTERNAL_RET(std::size_t, cplat_internal_regex_offset_of_end, (const std::wstring &units, const std::vector<std::size_t> &offsets, std::size_t index), (units, offsets, index), 0U)
MOCK_CPLAT_INTERNAL_RET(bool, cplat_internal_regex_utf8_decode, (const char *text, std::size_t text_len, std::wstring &units_out, std::vector<std::size_t> &offsets_out), (testfw::mockTraceAddress(text), text_len, units_out, offsets_out), false)
MOCK_CPLAT_INTERNAL_RET(bool, cplat_internal_regex_utf8_encode, (const std::wstring &units, std::string &text_out), (units, text_out), false)

#if defined(PLATFORM_WINDOWS)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_account_id_from_process, (cplat_account_id *id_out, cplat_error *detail_out), (id_out, detail_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_account_id_from_token, (HANDLE token, cplat_account_kind kind, cplat_account_id *id_out, cplat_error *detail_out), (token, kind, id_out, detail_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_security_init_elevated_output_pipe, (cplat_internal_security *security, cplat_error *detail_out), (security, detail_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_security_init_owner_only_file, (cplat_internal_security *security, int set_owner, cplat_error *detail_out), (security, set_owner, detail_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_security_init_owner_only_pipe, (cplat_internal_security *security, const cplat_account_id *allowed_client, cplat_error *detail_out), (security, allowed_client, detail_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_security_verify_owner_only, (HANDLE file, int check_owner, cplat_error *detail_out), (file, check_owner, detail_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_file_id_from_handle, (HANDLE handle, cplat_file_id *id_out, cplat_error *detail_out), (handle, id_out, detail_out), 0)
#elif defined(PLATFORM_LINUX)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_account_id_from_number, (uint32_t number, cplat_account_kind kind, cplat_account_id *id_out), (number, kind, id_out), CPLAT_ERR_UNKNOWN)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_file_id_from_handle, (int handle, cplat_file_id *id_out, cplat_error *detail_out), (handle, id_out, detail_out), 0)
MOCK_CPLAT_INTERNAL_RET(int, cplat_internal_owner_only_file_protect, (int fd), (fd), ENOTSUP)
#endif /* PLATFORM_ */

// clang-format on
