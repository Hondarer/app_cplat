/**
 *  @file           cplat_test_wait_timer.h
 *  @brief          高分解能タイマーを使う Windows の待機のテストで共有する補助を提供します。
 *
 *  取り込む側で、先に testfw.h と mock_cplat.h を取り込んでください。
 */

#ifndef CPLAT_TEST_WAIT_TIMER_H
#define CPLAT_TEST_WAIT_TIMER_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <mock_windows.h>

    #include <cplat/base/result.h>
    #include <cplat/clock/monotonic_time.h>

    #include <cstddef>
    #include <cstdint>
    #include <memory>
    #include <ostream>
    #include <vector>

/* CreateWaitableTimerExW() の代わりに返す、実体のないタイマーの値 */
const HANDLE kFakeWaitTimer = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x7100U));

/* タイマーの作成に指定するアクセス権 */
const DWORD kWaitTimerAccess = TIMER_MODIFY_STATE | SYNCHRONIZE;

/* SetWaitableTimer() に渡した時間 (100 ナノ秒単位。相対時間は負の値) が expected であることを判定する。 */
MATCHER_P(DueTimeIs, expected, "")
{
    if (arg == nullptr)
    {
        *result_listener << "nullptr";
        return false;
    }

    *result_listener << arg->QuadPart;

    return arg->QuadPart == static_cast<LONGLONG>(expected);
}

/* 待機の失敗を起こす段階 */
enum class WaitTimerFailure : int64_t
{
    Create, /* タイマーの作成 */
    Set,    /* 時間の設定 */
    Wait    /* 待機 */
};

struct WaitTimerFailureParam
{
    const char *name;
    WaitTimerFailure stage;
    DWORD os_error;      /* 起こす OS のエラー */
    int expected_result; /* 返すべき結果コード */
};

inline void PrintTo(const WaitTimerFailureParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", stage: " << static_cast<int64_t>(p.stage) << ", os_error: " << p.os_error
        << ", expected_result: " << p.expected_result;
}

/* 結果コードで段階を見分けられるよう、段階ごとに異なるエラーを割り当てる。 */
const WaitTimerFailureParam kWaitTimerFailures[] = {
    {"create", WaitTimerFailure::Create, ERROR_NOT_ENOUGH_MEMORY, CPLAT_ERR_OUT_OF_MEMORY},
    {"set", WaitTimerFailure::Set, ERROR_ACCESS_DENIED, CPLAT_ERR_PERMISSION_DENIED},
    {"wait", WaitTimerFailure::Wait, ERROR_NOT_SUPPORTED, CPLAT_ERR_UNSUPPORTED}};

/*
 * cplat_monotonic_time_now() から、起点からのナノ秒で指定した時刻を順に返す動作を作る。
 * 最後の時刻に達した後は、最後の時刻を返し続ける。
 */
inline auto wait_timer_clock(std::vector<int64_t> times_ns)
{
    auto index = std::make_shared<size_t>(0U);

    return [times_ns, index](cplat_monotonic_time *time) -> int
    {
        const int64_t now_ns = times_ns[*index];

        if (*index + 1U < times_ns.size())
        {
            ++*index;
        }

        time->tv_sec = now_ns / INT64_C(1000000000);
        time->tv_nsec = now_ns % INT64_C(1000000000);

        return CPLAT_OK;
    };
}

/* タイマーを 1 つだけ作り、1 回だけ閉じ、Sleep() を使わないことを期待する。 */
// [サブ手順 名前=waitTimer.expect_one_timer]
inline void expect_one_wait_timer(Mock_windows &mock_windows)
{
    // [Pre-Assert確認_正常系] - CreateWaitableTimerExW() が、名前なし、高分解能の指定、必要なアクセス権だけを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateWaitableTimerExW() から kFakeWaitTimer を返す。
    EXPECT_CALL(mock_windows, CreateWaitableTimerExW(testing::_, testing::_, testing::_, nullptr, nullptr,
                                                     CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, kWaitTimerAccess))
        .WillOnce(testing::Return(kFakeWaitTimer));
    // [Pre-Assert確認_正常系] - CloseHandle() が kFakeWaitTimer を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(testing::_, testing::_, testing::_, kFakeWaitTimer))
        .WillOnce(testing::Return(TRUE));
    EXPECT_CALL(mock_windows, Sleep(testing::_, testing::_, testing::_, testing::_))
        .Times(0); // [Pre-Assert確認_正常系] - Sleep() が呼び出されないこと。
}
// [サブ手順終了]

/* タイマーを作らないことを期待する。 */
// [サブ手順 名前=waitTimer.expect_no_timer]
inline void expect_no_wait_timer(Mock_windows &mock_windows)
{
    EXPECT_CALL(mock_windows, CreateWaitableTimerExW(testing::_, testing::_, testing::_, testing::_, testing::_,
                                                     testing::_, testing::_))
        .Times(0); // [Pre-Assert確認_正常系] - CreateWaitableTimerExW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, SetWaitableTimer(testing::_, testing::_, testing::_, testing::_, testing::_, testing::_,
                                               testing::_, testing::_, testing::_))
        .Times(0); // [Pre-Assert確認_正常系] - SetWaitableTimer() が呼び出されないこと。
}
// [サブ手順終了]

/*
 * 指定した段階の失敗を起こし、作ったタイマーを閉じることと、Sleep() に切り替わらないことを期待する。
 * 失敗の値は、mock の動作の中で SetLastError() により設定する。
 */
// [サブ手順 名前=waitTimer.inject_failure]
inline void inject_wait_timer_failure(Mock_windows &mock_windows, const WaitTimerFailureParam &failure)
{
    const DWORD os_error = failure.os_error;
    const int created = (failure.stage == WaitTimerFailure::Create) ? 0 : 1;
    const int waited = (failure.stage == WaitTimerFailure::Wait) ? 1 : 0;

    // [Pre-Assert確認_異常系] - CreateWaitableTimerExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateWaitableTimerExW() から、作成の失敗を起こす場合は os_error を設定して NULL、それ以外は kFakeWaitTimer を返す。
    EXPECT_CALL(mock_windows, CreateWaitableTimerExW(testing::_, testing::_, testing::_, testing::_, testing::_,
                                                     testing::_, testing::_))
        .WillOnce(testing::InvokeWithoutArgs(
            [created, os_error]() -> HANDLE
            {
                if (created == 0)
                {
                    SetLastError(os_error);
                    return nullptr;
                }

                return kFakeWaitTimer;
            }));
    // [Pre-Assert確認_異常系] - SetWaitableTimer() が kFakeWaitTimer を指定して、作成が成功した場合だけ 1 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から、設定の失敗を起こす場合は os_error を設定して FALSE、それ以外は TRUE を返す。
    EXPECT_CALL(mock_windows, SetWaitableTimer(testing::_, testing::_, testing::_, kFakeWaitTimer, testing::_,
                                               testing::_, testing::_, testing::_, testing::_))
        .Times(created)
        .WillRepeatedly(testing::InvokeWithoutArgs(
            [waited, os_error]() -> BOOL
            {
                if (waited == 0)
                {
                    SetLastError(os_error);
                    return FALSE;
                }

                return TRUE;
            }));
    // [Pre-Assert確認_異常系] - WaitForMultipleObjects() が、設定が成功した場合だけ 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、os_error を設定して WAIT_FAILED を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(testing::_, testing::_, testing::_, testing::_, testing::_,
                                                     testing::_, testing::_))
        .Times(waited)
        .WillRepeatedly(testing::InvokeWithoutArgs(
            [os_error]() -> DWORD
            {
                SetLastError(os_error);
                return WAIT_FAILED;
            }));
    // [Pre-Assert確認_異常系] - CloseHandle() が kFakeWaitTimer を指定して、作成が成功した場合だけ 1 回呼び出されること。(タイマーが残らないことの確認)
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(testing::_, testing::_, testing::_, kFakeWaitTimer))
        .Times(created)
        .WillRepeatedly(testing::Return(TRUE));
    EXPECT_CALL(mock_windows, Sleep(testing::_, testing::_, testing::_, testing::_))
        .Times(0); // [Pre-Assert確認_異常系] - Sleep() が呼び出されないこと。(従来の待ちに切り替わらないことの確認)
}
    // [サブ手順終了]

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_TEST_WAIT_TIMER_H */
