/* テスト対象ソース ファイルの注入用追加ソース
 * このソースはテスト対象ソースの末尾に結合されます
 * この static 関数へのアクセサーによって
 * テスト プログラムからテスト対象ソースの static 関数にアクセスできます
 */
#ifndef _IN_TEST_SRC
    #include "process.c"
#endif /* _IN_TEST_SRC */

#include "process.inject.h"

#if defined(PLATFORM_LINUX)

char *test_process_string_duplicate(const char *text)
{
    return string_duplicate(text);
}

size_t test_process_env_key_len(const char *entry)
{
    return env_key_len(entry);
}

int test_process_env_key_matches(const char *entry, const char *key, size_t key_len)
{
    return env_key_matches(entry, key, key_len);
}

int test_process_set_env_entry(char **envp, size_t capacity, const char *entry)
{
    return set_env_entry(envp, capacity, entry);
}

char **test_process_build_environment(char *const *overrides)
{
    char **envp = NULL;

    if (build_environment(&envp, NULL, NULL, overrides) != CPLAT_OK)
    {
        return NULL;
    }

    return envp;
}

int test_process_build_launch_environment(const cplat_internal_process_launch *launch, char *const *overrides,
                                          char ***envp_out)
{
    struct process_start_report report;

    begin_start_report(&report);

    return build_launch_environment(launch, overrides, envp_out, &report);
}

void test_process_free_envp(char **envp)
{
    free_envp(envp);
}

const char *test_process_find_env_value(char *const *envp, const char *key)
{
    return find_env_value(envp, key);
}

int test_process_setup_child_stdio_one(const cplat_process_stdio *spec, int target_fd, int null_flags)
{
    return setup_child_stdio_one(spec, target_fd, null_flags);
}

int test_process_setup_child_stdio(const cplat_process_options *options)
{
    return setup_child_stdio(options);
}

void test_process_exec_with_path(char *const *argv, char *const *envp)
{
    exec_with_path(argv, envp, NULL, 0U);
}

cplat_process_start_stage test_process_run_child(const cplat_process_options *options, char *const *envp)
{
    return run_child_process(options, envp, NULL, NULL);
}

cplat_process_start_stage test_process_run_child_with_token(const cplat_process_options *options, char *const *envp,
                                                            const cplat_account_token *token)
{
    return run_child_process(options, envp, token, NULL);
}

#endif /* PLATFORM_LINUX */
