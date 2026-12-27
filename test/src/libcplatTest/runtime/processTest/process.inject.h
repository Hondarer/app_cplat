/* テスト対象ソース ファイルの注入用追加ヘッダー
 * このヘッダーをテスト プログラムが参照することで
 * テスト プログラムからテスト対象ソースの static 関数にアクセスできます
 */
#ifndef CPLAT_PROCESS_TEST_INJECT_H
#define CPLAT_PROCESS_TEST_INJECT_H

#include <stddef.h>
#include <cplat/account/account_token.h>
#include <cplat/runtime/process.h>
#include <cplat/runtime/process_internal.h>

#ifdef __cplusplus
extern "C"
{
#endif

    extern char *test_process_string_duplicate(const char *text);
    extern size_t test_process_env_key_len(const char *entry);
    extern int test_process_env_key_matches(const char *entry, const char *key, size_t key_len);
    extern int test_process_set_env_entry(char **envp, size_t capacity, const char *entry);
    extern char **test_process_build_environment(char *const *overrides);
    extern int test_process_build_launch_environment(const cplat_internal_process_launch *launch,
                                                     char *const *overrides, char ***envp_out);
    extern void test_process_free_envp(char **envp);
    extern const char *test_process_find_env_value(char *const *envp, const char *key);
    extern int test_process_setup_child_stdio_one(const cplat_process_stdio *spec, int target_fd, int null_flags);
    extern int test_process_setup_child_stdio(const cplat_process_options *options);
    extern void test_process_exec_with_path(char *const *argv, char *const *envp);
    extern cplat_process_start_stage test_process_run_child(const cplat_process_options *options, char *const *envp);
    extern cplat_process_start_stage test_process_run_child_with_token(const cplat_process_options *options,
                                                                       char *const *envp,
                                                                       const cplat_account_token *token);

#ifdef __cplusplus
}
#endif

#endif /* CPLAT_PROCESS_TEST_INJECT_H */
