/**
 *  @file           cplat_test_process_exit_status.h
 *  @brief          子プロセスの終了の値を照合するテスト用のヘルパーを提供します。
 */

#ifndef CPLAT_TEST_PROCESS_EXIT_STATUS_H
#define CPLAT_TEST_PROCESS_EXIT_STATUS_H

#include <testfw.h>

#include <cplat/runtime/process.h>

#include <stdint.h>
#include <stdlib.h>

/** 関数が書き込んだことを見分けるための、どの関数も返さない値です。 */
static inline cplat_process_exit_status cplat_test_process_exit_status_unset(void)
{
    cplat_process_exit_status value;

    value.kind = CPLAT_PROCESS_EXIT_KIND_ABNORMAL;
    value.exit_code = 99;
    value.abnormal_code = 99U;

    return value;
}

/** 通常の終了で、終了コードが exit_code の値です。 */
static inline cplat_process_exit_status cplat_test_process_exit_status_exited(int exit_code)
{
    cplat_process_exit_status value;

    value.kind = CPLAT_PROCESS_EXIT_KIND_EXITED;
    value.exit_code = exit_code;
    value.abnormal_code = 0U;

    return value;
}

/** 異常終了で、原因の値が abnormal_code の値です。 */
static inline cplat_process_exit_status cplat_test_process_exit_status_abnormal(uint32_t abnormal_code)
{
    cplat_process_exit_status value;

    value.kind = CPLAT_PROCESS_EXIT_KIND_ABNORMAL;
    value.exit_code = EXIT_FAILURE;
    value.abnormal_code = abnormal_code;

    return value;
}

/** 「値なし」 (種別が NONE、終了コードが EXIT_FAILURE、異常終了の値が 0) の値です。 */
static inline cplat_process_exit_status cplat_test_process_exit_status_none(void)
{
    cplat_process_exit_status value;

    value.kind = CPLAT_PROCESS_EXIT_KIND_NONE;
    value.exit_code = EXIT_FAILURE;
    value.abnormal_code = 0U;

    return value;
}

/** 3 つのメンバーがすべて expected と一致することを判定します。 */
MATCHER_P(ProcessExitStatusEq, expected, "")
{
    *result_listener << "kind=" << static_cast<int>(arg.kind) << " exit_code=" << arg.exit_code
                     << " abnormal_code=" << arg.abnormal_code;
    return arg.kind == expected.kind && arg.exit_code == expected.exit_code &&
           arg.abnormal_code == expected.abnormal_code;
}

/** 種別が EXITED、終了コードが exit_code、異常終了の値が 0 であることを判定するマッチャーを返します。 */
static inline testing::Matcher<const cplat_process_exit_status &> ExitedWith(int exit_code)
{
    return ProcessExitStatusEq(cplat_test_process_exit_status_exited(exit_code));
}

/** 種別が ABNORMAL、終了コードが EXIT_FAILURE、異常終了の値が abnormal_code であることを判定するマッチャーを返します。 */
static inline testing::Matcher<const cplat_process_exit_status &> AbnormalWith(uint32_t abnormal_code)
{
    return ProcessExitStatusEq(cplat_test_process_exit_status_abnormal(abnormal_code));
}

/** 種別が NONE、終了コードが EXIT_FAILURE、異常終了の値が 0 (値なし) であることを判定するマッチャーを返します。 */
static inline testing::Matcher<const cplat_process_exit_status &> HasNoExitStatus(void)
{
    return ProcessExitStatusEq(cplat_test_process_exit_status_none());
}

#endif /* CPLAT_TEST_PROCESS_EXIT_STATUS_H */
