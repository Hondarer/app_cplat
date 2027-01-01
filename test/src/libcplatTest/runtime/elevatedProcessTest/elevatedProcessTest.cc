#include <cplat/base/macro.h>
#include <cplat/base/platform.h>
#if defined(PLATFORM_WINDOWS)
    // testfw.h が using namespace std; を行う前に Windows SDK の rpcndr.h (byte typedef) を取り込む。
    #include <cplat/base/windows_sdk.h>
    #include <shellapi.h>
#endif /* PLATFORM_WINDOWS */

#include <testfw.h>
#include "../../../cplat_test_process_exit_status.h"
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include <mock_unistd.h>
#include <cplat/base/result.h>
#include <cplat/runtime/elevated_process.h>

using testing::_;
using testing::NiceMock;
using testing::Return;

#if defined(PLATFORM_WINDOWS)
    #include <cplat/crt/temp_dir_internal.h>
    #include <cplat/runtime/process_internal.h>
    #include <cplat/runtime/shutdown_internal.h>
    #include <mock_shellapi.h>
    #include <mock_stdio.h>
    #include <mock_windows.h>
    #include <atomic>
    #include <chrono>
    #include <cstring>
    #include <string>
    #include <thread>
    #include <vector>

// このテストでは process_internal の実体を持たないため、リンク用の fake として非 null の偽ポインターを返す。
extern "C" cplat_process *cplat_internal_process_adopt_native(intptr_t native_handle)
{
    (void)native_handle;
    static int dummy_process = 0;
    return reinterpret_cast<cplat_process *>(&dummy_process);
}

// 内部の後始末の段 (shutdown.c) の実体を持たないため、登録された後始末を記録する fake とする。
static cplat_internal_cleanup_fn s_registered_cleanup = nullptr;

extern "C" int cplat_internal_cleanup_register(cplat_internal_cleanup_fn cleanup)
{
    s_registered_cleanup = cleanup;
    return CPLAT_OK;
}
#endif /* PLATFORM_WINDOWS */

// 昇格結果報告先が未検出の場合に出力フラグが 0 になることの確認
TEST(elevatedProcessTest, elevated_result_target_initializes_output)
{
    // Arrange
    int argc = 1;
    char program[] = "resultBehaviorTest";
    char *argv[] = {program, nullptr};
    int detected = 1;

    // Pre-Assert

    // Act
    int result = cplat_elevated_process_extract_result_target(
        &argc, argv,
        &detected); // [手順] - 結果報告先フラグのない引数を指定して cplat_elevated_process_extract_result_target() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_elevated_process_extract_result_target() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    EXPECT_EQ(0, detected); // [確認_正常系] - detected が 0 であること。(結果報告先が未検出であることの確認)
}

#if defined(PLATFORM_LINUX)
// Linux の root 判定が geteuid の結果を elevated へ反映することの確認
TEST(elevatedProcessTest, is_elevated_reflects_effective_user_id)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    int elevated = -1;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - geteuid() が 1 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から実効ユーザー ID 0 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).WillOnce(Return(static_cast<uid_t>(0)));

    // Act
    int root_result = cplat_elevated_process_is_elevated(
        &elevated); // [手順] - geteuid() が 0 を返す状態で cplat_elevated_process_is_elevated() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_elevated_process_is_elevated() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, root_result);
    // [確認_正常系] - elevated が 1 であること。(実効ユーザー ID 0 が昇格状態と判定されることの確認)
    EXPECT_EQ(1, elevated);
}

// Linux の非 root 判定が elevated を 0 にすることの確認
TEST(elevatedProcessTest, is_elevated_rejects_non_root_as_not_elevated)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    int elevated = -1;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - geteuid() が 1 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から実効ユーザー ID 1000 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).WillOnce(Return(static_cast<uid_t>(1000)));

    // Act
    int result = cplat_elevated_process_is_elevated(
        &elevated); // [手順] - geteuid() が 1000 を返す状態で cplat_elevated_process_is_elevated() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_elevated_process_is_elevated() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - elevated が 0 であること。(実効ユーザー ID 1000 が非昇格状態と判定されることの確認)
    EXPECT_EQ(0, elevated);
}
#endif /* PLATFORM_LINUX */

// 昇格判定 API が NULL 出力を拒否することの確認
TEST(elevatedProcessTest, elevated_apis_reject_null_outputs)
{
    // Arrange
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status result_exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;

    // Pre-Assert

    // Act
    int is_elevated_result = cplat_elevated_process_is_elevated(
        nullptr); // [手順] - 昇格状態の出力先に nullptr を指定して cplat_elevated_process_is_elevated() を呼び出す。

    // [手順] - status_out に nullptr を指定して cplat_elevated_process_run_if_needed() を呼び出す。
    int run_result = cplat_elevated_process_run_if_needed(nullptr, nullptr, &handled);
    int run_handled_result = cplat_elevated_process_run_if_needed(
        nullptr, &exit_status,
        nullptr); // [手順] - handled に nullptr を指定して cplat_elevated_process_run_if_needed() を呼び出す。
    int result_run_with_result = cplat_elevated_process_run_with_result(
        nullptr, &result_exit_status, nullptr, nullptr,
        0U); // [手順] - handled に nullptr を指定して cplat_elevated_process_run_with_result() を呼び出す。

    // [手順] - status_out に nullptr を指定して cplat_elevated_process_run_with_result() を呼び出す。
    int result_run_with_null_exit = cplat_elevated_process_run_with_result(nullptr, nullptr, &handled, nullptr, 0U);
    int report_null_result = cplat_elevated_process_report_result(
        nullptr); // [手順] - message に nullptr を指定して cplat_elevated_process_report_result() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_is_elevated() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, is_elevated_result);

    // [確認_異常系] - status_out が nullptr の cplat_elevated_process_run_if_needed() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, run_result);
    // [確認_異常系] - handled が nullptr の cplat_elevated_process_run_if_needed() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, run_handled_result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_異常系] - handled が nullptr の cplat_elevated_process_run_with_result() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_run_with_result);
    EXPECT_THAT(result_exit_status, HasNoExitStatus()); // [確認_異常系] - result_exit_status が「値なし」であること。

    // [確認_異常系] - status_out が nullptr の cplat_elevated_process_run_with_result() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_run_with_null_exit);
    // [確認_異常系] - cplat_elevated_process_report_result() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, report_null_result);
}

// run_piped が NULL 出力を拒否することの確認
TEST(elevatedProcessTest, run_piped_rejects_null_outputs)
{
    // Arrange
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;

    // Pre-Assert

    // Act
    // [手順] - status_out に nullptr を指定して cplat_elevated_process_run_piped() を呼び出す。
    int null_exit_result = cplat_elevated_process_run_piped(nullptr, nullptr, nullptr, nullptr, &handled);
    int null_handled_result = cplat_elevated_process_run_piped(
        nullptr, nullptr, nullptr, &exit_status,
        nullptr); // [手順] - handled に nullptr を指定して cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - status_out が nullptr の cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_exit_result);
    // [確認_異常系] - handled が nullptr の cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_handled_result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
}

// 出力パイプ フラグがない場合に attach_output_pipes が何もしないことの確認
TEST(elevatedProcessTest, attach_output_pipes_without_flag_keeps_arguments)
{
    // Arrange
    char program[] = "pipeTest";
    char command[] = "install";
    char *argv[] = {program, command, nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert

    // Act
    int result = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - 出力パイプ フラグのない引数を指定して cplat_elevated_process_attach_output_pipes() を呼び出す。
    int null_result = cplat_elevated_process_attach_output_pipes(
        nullptr, nullptr,
        nullptr); // [手順] - すべての引数に nullptr を指定して cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_正常系] - フラグがない場合の cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    EXPECT_EQ(0, attached);           // [確認_正常系] - attached が 0 であること。(パイプが接続されないことの確認)
    EXPECT_EQ(2, argc);               // [確認_正常系] - argc が 2 であること。(引数の個数が変更されないことの確認)
    EXPECT_STREQ("install", argv[1]); // [確認_正常系] - argv[1] が "install" であること。
    // [確認_正常系] - nullptr 引数の cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, null_result);
}

#if defined(PLATFORM_WINDOWS)
// 出力パイプ フラグの値が不正な場合にフラグを取り除いて失敗することの確認
TEST(elevatedProcessTest, attach_output_pipes_removes_malformed_flag_and_fails)
{
    // Arrange
    char program[] = "pipeTest";
    char flag[] = "--cplat-output-pipes=123-xyz";
    char command[] = "install";
    char *argv[] = {program, flag, command, nullptr};
    int argc = 3;
    int attached = -1;

    // Pre-Assert

    // Act
    int result = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - 不正な文字を含むトークンのフラグを指定して cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。(パイプが接続されないことの確認)
    EXPECT_EQ(2, argc); // [確認_異常系] - argc が 2 であること。(フラグの除去で引数の個数が 3 から 1 減ることの確認)
    // [確認_異常系] - argv[1] が "install" であること。(後続の引数が前へ詰められることの確認)
    EXPECT_STREQ("install", argv[1]);
    EXPECT_EQ(nullptr, argv[2]); // [確認_異常系] - argv[2] が nullptr であること。
}

// 出力パイプ フラグから開いたオブジェクトがパイプ以外の場合に付け替えないことの確認
TEST(elevatedProcessTest, attach_output_pipes_rejects_non_pipe_object)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    HANDLE fake_stdout = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x210U));
    HANDLE fake_stderr = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x310U));
    std::string flag_text =
        "--cplat-output-pipes=" + std::to_string(GetCurrentProcessId()) + "-0123456789abcdef0123456789abcdef";
    char program[] = "pipeTest";
    char *argv[] = {program, &flag_text[0], nullptr};
    int argc = 2;
    int attached = -1;
    HANDLE stdout_before = GetStdHandle(STD_OUTPUT_HANDLE);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateFileW() が 2 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽の stdout と stderr ハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, GENERIC_WRITE, 0U, nullptr, OPEN_EXISTING,
                                          SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr))
        .WillOnce(Return(fake_stdout))
        .WillOnce(Return(fake_stderr));
    // [Pre-Assert確認_異常系] - GetFileType() が fake_stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetFileType() から FILE_TYPE_DISK を返す。
    EXPECT_CALL(mock_windows, GetFileType(_, _, _, fake_stdout)).WillOnce(Return(static_cast<DWORD>(FILE_TYPE_DISK)));
    // [Pre-Assert確認_異常系] - 後始末で fake_stdout の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_stdout)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - 後始末で fake_stderr の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_stderr)).WillOnce(Return(TRUE));
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - SetStdHandle() が呼び出されないこと。

    // Act
    int result = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - GetFileType() が FILE_TYPE_DISK を返す状態で cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。(パイプが接続されないことの確認)
    EXPECT_EQ(1, argc); // [確認_異常系] - argc が 1 であること。(フラグの除去で引数の個数が 2 から 1 減ることの確認)
    // [確認_異常系] - 標準出力に対する GetStdHandle() の戻り値が stdout_before と一致すること。(標準出力ハンドルが変更されないことの確認)
    EXPECT_EQ(stdout_before, GetStdHandle(STD_OUTPUT_HANDLE));
}

namespace
{

// 付け替えの検証で使う偽のハンドル。実際の OS のハンドルとして閉じないよう、CloseHandle() も差し替える。
HANDLE const k_stdout_pipe = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x200U));
HANDLE const k_stderr_pipe = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x300U));
HANDLE const k_stdin_null = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x400U));

bool ends_with_wide(const wchar_t *text, const wchar_t *suffix)
{
    if (text == nullptr || suffix == nullptr)
    {
        return false;
    }

    const size_t text_len = wcslen(text);
    const size_t suffix_len = wcslen(suffix);
    if (text_len < suffix_len)
    {
        return false;
    }

    return wcscmp(text + text_len - suffix_len, suffix) == 0;
}

// [サブ手順 名前=elevatedProcessTest.setup_attach_output_pipes_mocks]
// 付け替えの最後 (setvbuf) まで到達するよう、途中の OS と C ランタイムの関数をすべて成功させる。
void setup_attach_output_pipes_mocks(Mock_windows &mock_windows, Mock_stdio &mock_stdio, Mock_unistd &mock_unistd)
{
    // [状態] - CreateFileW() が対象名 (-out、-err、NUL) に応じて別の偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, LPCWSTR file_name, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD,
               DWORD, HANDLE) -> HANDLE
            {
                if (file_name != nullptr && wcscmp(file_name, L"NUL") == 0)
                {
                    return k_stdin_null;
                }
                if (ends_with_wide(file_name, L"-out"))
                {
                    return k_stdout_pipe;
                }
                if (ends_with_wide(file_name, L"-err"))
                {
                    return k_stderr_pipe;
                }
                return INVALID_HANDLE_VALUE;
            });
    // [状態] - 偽のハンドルを閉じないよう、CloseHandle() から TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, CloseHandle(_, _, _, _)).WillByDefault(Return(TRUE));
    // [状態] - GetFileType() から FILE_TYPE_PIPE を返すように既定動作を設定する。
    ON_CALL(mock_windows, GetFileType(_, _, _, _)).WillByDefault(Return(static_cast<DWORD>(FILE_TYPE_PIPE)));
    // [状態] - 実際の標準ハンドルを変えないよう、SetStdHandle() から TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, SetStdHandle(_, _, _, _, _)).WillByDefault(Return(TRUE));
    // [状態] - _fileno() から 7 を返すように既定動作を設定する。
    ON_CALL(mock_stdio, _fileno(_, _, _, _)).WillByDefault(Return(7));
    // [状態] - fflush() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_stdio, fflush(_, _, _, _)).WillByDefault(Return(0));
    // [状態] - 実際のバッファリングを変えないよう、setvbuf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0));
    // [状態] - 実際の標準ストリームを閉じないよう、_close() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_unistd, _close(_, _, _, _)).WillByDefault(Return(0));
    // [状態] - _open_osfhandle() から _fileno() と同じ 7 を返すように既定動作を設定する。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, _, _)).WillByDefault(Return(7));
    // [状態] - _get_osfhandle() から偽のハンドル値を返すように既定動作を設定する。
    ON_CALL(mock_unistd, _get_osfhandle(_, _, _, _)).WillByDefault(Return(static_cast<intptr_t>(0x500U)));
}
// [サブ手順終了]

// [サブ手順 名前=elevatedProcessTest.setup_run_piped_base_mocks]
// 未昇格・対話セッションの状態と、パイプのセキュリティ属性の組み立ておよび偽プロセス破棄を設定する。
void setup_run_piped_base_mocks(Mock_cplat &mock_cplat, Mock_windows &mock_windows)
{
    // [状態] - GetTokenInformation() は TokenElevation で未昇格 (0) を返し、ほかは実物へ委譲するように既定動作を設定する。
    ON_CALL(mock_windows, GetTokenInformation(_, _, _, _, _, _, _, _))
        .WillByDefault(
            [](const char *file, const int line, const char *func, HANDLE token_handle,
               TOKEN_INFORMATION_CLASS info_class, LPVOID info, DWORD info_len, PDWORD return_len) -> BOOL
            {
                if (info_class == TokenElevation)
                {
                    if (info != nullptr && info_len >= sizeof(TOKEN_ELEVATION))
                    {
                        static_cast<TOKEN_ELEVATION *>(info)->TokenIsElevated = 0;
                    }
                    if (return_len != nullptr)
                    {
                        *return_len = static_cast<DWORD>(sizeof(TOKEN_ELEVATION));
                    }
                    return TRUE;
                }
                return delegate_real_GetTokenInformation(file, line, func, token_handle, info_class, info, info_len,
                                                         return_len);
            });
    // [状態] - ProcessIdToSessionId() から対話セッション ID 1 を設定して TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, ProcessIdToSessionId(_, _, _, _, _)).WillByDefault(DoAll(SetArgPointee<4>(1U), Return(TRUE)));
    // [状態] - リンク用の fake ポインターを解放しないよう、cplat_process_dispose() を無効化する既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_dispose(_)).WillByDefault(Return());
    // [状態] - cplat_internal_security_init_elevated_output_pipe() から、OS の既定の保護を指す属性を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_security_init_elevated_output_pipe(_, _))
        .WillByDefault(
            [](cplat_internal_security *security, cplat_error *) -> int
            {
                std::memset(security, 0, sizeof(*security));
                security->attributes.nLength = static_cast<DWORD>(sizeof(security->attributes));
                return CPLAT_OK;
            });
}
// [サブ手順終了]

std::wstring extract_pipe_token_from_wide_params(LPCWSTR params)
{
    if (params == nullptr)
    {
        return L"";
    }

    const wchar_t prefix[] = L"--cplat-output-pipes=";
    const wchar_t *found = wcsstr(params, prefix);
    if (found == nullptr)
    {
        return L"";
    }

    const wchar_t *start = found + (CPLAT_COUNTOF(prefix) - 1U);
    const wchar_t *end = start;
    while (*end != L'\0' && *end != L' ')
    {
        end++;
    }

    return std::wstring(start, static_cast<size_t>(end - start));
}

} // namespace

// 出力パイプへの付け替えがすべて成功した場合に attached_out が 1 になることの確認
TEST(elevatedProcessTest, attach_output_pipes_succeeds_when_all_steps_succeed)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_stdio> mock_stdio;
    NiceMock<Mock_unistd> mock_unistd;
    // [サブ手順参照 名前=elevatedProcessTest.setup_attach_output_pipes_mocks]
    setup_attach_output_pipes_mocks(mock_windows, mock_stdio, mock_unistd);
    const std::string token = std::to_string(GetCurrentProcessId()) + "-0123456789abcdef0123456789abcdef";
    const std::wstring wide_token(token.begin(), token.end());
    const std::wstring expected_out = L"\\\\.\\pipe\\cplat-elevated-" + wide_token + L"-out";
    const std::wstring expected_err = L"\\\\.\\pipe\\cplat-elevated-" + wide_token + L"-err";
    std::string flag_text = "--cplat-output-pipes=" + token;
    char program[] = "pipeTest";
    char *argv[] = {program, &flag_text[0], nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が期待する stdout パイプ名と匿名偽装フラグで 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽の stdout パイプを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected_out.c_str()), GENERIC_WRITE, 0U, nullptr,
                                          OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr))
        .Times(1)
        .WillOnce(Return(k_stdout_pipe));
    // [Pre-Assert確認_正常系] - CreateFileW() が期待する stderr パイプ名と匿名偽装フラグで 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽の stderr パイプを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected_err.c_str()), GENERIC_WRITE, 0U, nullptr,
                                          OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr))
        .Times(1)
        .WillOnce(Return(k_stderr_pipe));
    // [Pre-Assert確認_正常系] - CreateFileW() が NUL デバイスで 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽の NUL ハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(L"NUL"), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                          nullptr, OPEN_EXISTING, 0U, nullptr))
        .Times(1)
        .WillOnce(Return(k_stdin_null));
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(
            3); // [Pre-Assert確認_正常系] - SetStdHandle() が 3 回呼び出されること。(stdout、stderr、stdin の付け替えの確認)
    EXPECT_CALL(mock_stdio, setvbuf(_, _, _, stdout, nullptr, _IONBF, 0U))
        .Times(1); // [Pre-Assert確認_正常系] - setvbuf() が stdout と _IONBF を指定して 1 回呼び出されること。

    // Act
    int result = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - 付け替えがすべて成功する状態で cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    EXPECT_EQ(1, attached); // [確認_正常系] - attached が 1 であること。
    EXPECT_EQ(1, argc);     // [確認_正常系] - argc が 1 であること。(フラグが取り除かれることの確認)
}

// 標準ハンドルの付け替えに失敗した場合に CPLAT_ERR_UNKNOWN を返すことの確認
TEST(elevatedProcessTest, attach_output_pipes_fails_when_set_std_handle_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_stdio> mock_stdio;
    NiceMock<Mock_unistd> mock_unistd;
    // [サブ手順参照 名前=elevatedProcessTest.setup_attach_output_pipes_mocks]
    setup_attach_output_pipes_mocks(mock_windows, mock_stdio, mock_unistd);
    std::string flag_text =
        "--cplat-output-pipes=" + std::to_string(GetCurrentProcessId()) + "-0123456789abcdef0123456789abcdef";
    char program[] = "pipeTest";
    char *argv[] = {program, &flag_text[0], nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SetStdHandle() が STD_OUTPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetStdHandle() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_OUTPUT_HANDLE, _)).WillOnce(Return(FALSE));
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, k_stderr_pipe))
        .Times(1); // [Pre-Assert確認_異常系] - 失敗の後始末で stderr パイプの CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, k_stdin_null))
        .Times(1); // [Pre-Assert確認_異常系] - 失敗の後始末で NUL デバイスの CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - setvbuf() が呼び出されないこと。

    // Act
    int result = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - SetStdHandle() が失敗する状態で cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。
}

// stdout をバッファーなしにできない場合に CPLAT_ERR_UNKNOWN を返すことの確認
TEST(elevatedProcessTest, attach_output_pipes_fails_when_setvbuf_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_stdio> mock_stdio;
    NiceMock<Mock_unistd> mock_unistd;
    // [サブ手順参照 名前=elevatedProcessTest.setup_attach_output_pipes_mocks]
    setup_attach_output_pipes_mocks(mock_windows, mock_stdio, mock_unistd);
    std::string flag_text =
        "--cplat-output-pipes=" + std::to_string(GetCurrentProcessId()) + "-0123456789abcdef0123456789abcdef";
    char program[] = "pipeTest";
    char *argv[] = {program, &flag_text[0], nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - setvbuf() が stdout と _IONBF を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setvbuf() から -1 を返す。
    EXPECT_CALL(mock_stdio, setvbuf(_, _, _, stdout, nullptr, _IONBF, 0U)).WillOnce(Return(-1));

    // Act
    int result = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - setvbuf() が失敗する状態で cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。
}

// stdout パイプを開けない場合にフラグを取り除いて失敗することの確認
TEST(elevatedProcessTest, attach_output_pipes_fails_when_pipe_cannot_be_opened)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::string flag_text =
        "--cplat-output-pipes=" + std::to_string(GetCurrentProcessId()) + "-0123456789abcdef0123456789abcdef";
    char program[] = "pipeTest";
    char *argv[] = {program, &flag_text[0], nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - stdout パイプの CreateFileW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _)).WillOnce(Return(INVALID_HANDLE_VALUE));
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - SetStdHandle() が呼び出されないこと。

    // Act
    int actual_ret = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - stdout パイプを開けない状態で cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。
    EXPECT_EQ(1, argc);     // [確認_異常系] - argc が 1 であること。(フラグが取り除かれることの確認)
}

// stderr パイプを開けない場合に stdout パイプを閉じて失敗することの確認
TEST(elevatedProcessTest, attach_output_pipes_closes_stdout_pipe_when_stderr_pipe_cannot_be_opened)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::string flag_text =
        "--cplat-output-pipes=" + std::to_string(GetCurrentProcessId()) + "-0123456789abcdef0123456789abcdef";
    char program[] = "pipeTest";
    char *argv[] = {program, &flag_text[0], nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateFileW() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目 (-out) は偽の stdout ハンドル、2 回目 (-err) は INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(k_stdout_pipe))
        .WillOnce(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_異常系] - 開いた stdout ハンドルの CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, k_stdout_pipe)).Times(1).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - stderr パイプだけ開けない状態で cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。
}

// パス区切りやコロンなど不正な文字を含むトークンを拒否し CreateFileW を呼ばないことの確認
TEST(elevatedProcessTest, attach_output_pipes_rejects_flag_value_with_path_characters)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    char program[] = "pipeTest";
    char flag[] = "--cplat-output-pipes=123\\../a:b";
    char *argv[] = {program, flag, nullptr};
    int argc = 2;
    int attached = -1;

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateFileW() が呼び出されないこと。

    // Act
    int actual_ret = cplat_elevated_process_attach_output_pipes(
        &argc, argv,
        &attached); // [手順] - パス文字を含むトークンを指定して cplat_elevated_process_attach_output_pipes() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_attach_output_pipes() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, attached); // [確認_異常系] - attached が 0 であること。
    EXPECT_EQ(1, argc);     // [確認_異常系] - argc が 1 であること。(フラグが取り除かれることの確認)
}
#endif /* PLATFORM_WINDOWS */

#if defined(PLATFORM_LINUX)
// Linux では root の場合だけ run_piped が完了扱いにすることの確認
TEST(elevatedProcessTest, run_piped_reports_linux_elevation_state)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_exit_status root_exit_status = cplat_test_process_exit_status_unset();
    int root_handled = -1;
    cplat_process_exit_status user_exit_status = cplat_test_process_exit_status_unset();
    int user_handled = -1;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - geteuid() が 2 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から 1 回目は 0、2 回目は 1000 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _))
        .WillOnce(Return(static_cast<uid_t>(0)))
        .WillOnce(Return(static_cast<uid_t>(1000)));

    // Act
    int root_result = cplat_elevated_process_run_piped(
        "--test", nullptr, nullptr, &root_exit_status,
        &root_handled); // [手順] - geteuid() が 0 を返す状態で cplat_elevated_process_run_piped() を呼び出す。
    int user_result = cplat_elevated_process_run_piped(
        "--test", nullptr, nullptr, &user_exit_status,
        &user_handled); // [手順] - geteuid() が 1000 を返す状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_正常系] - root 状態の cplat_elevated_process_run_piped() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, root_result);
    EXPECT_THAT(root_exit_status, HasNoExitStatus()); // [確認_正常系] - root_exit_status が「値なし」であること。
    // [確認_正常系] - root_handled が 0 であること。(Linux では昇格処理を実行しないことの確認)
    EXPECT_EQ(0, root_handled);
    // [確認_異常系] - 非 root 状態の cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, user_result);
    EXPECT_THAT(user_exit_status, HasNoExitStatus()); // [確認_異常系] - user_exit_status が「値なし」であること。
    // [確認_異常系] - user_handled が 0 であること。(Linux では昇格処理を実行しないことの確認)
    EXPECT_EQ(0, user_handled);
}
#endif /* PLATFORM_LINUX */

// Linux 固有 API が省略可能な出力と結果報告を処理することの確認
TEST(elevatedProcessTest, linux_helpers_accept_optional_output_and_report_unavailable_target)
{
    // Arrange
    int argc = 1;
    char program[] = "resultBehaviorTest";
    char *argv[] = {program, nullptr};

    // Pre-Assert

    // Act
    int extract_result = cplat_elevated_process_extract_result_target(
        &argc, argv,
        nullptr); // [手順] - detected_out に nullptr を指定して cplat_elevated_process_extract_result_target() を呼び出す。
#if defined(PLATFORM_LINUX)
    int report_result = cplat_elevated_process_report_result(
        "result"); // [手順] - Linux で結果メッセージ "result" を指定して cplat_elevated_process_report_result() を呼び出す。
#elif defined(PLATFORM_WINDOWS)
    (void)cplat_elevated_process_report_result(
        "result"); // [手順] - Windows でも戻り値を使わずに結果メッセージ "result" を指定して cplat_elevated_process_report_result() を呼び出す。
#endif /* PLATFORM_ */

    // Assert
    // [確認_正常系] - detected_out を省略した cplat_elevated_process_extract_result_target() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, extract_result);
#if defined(PLATFORM_LINUX)
    // [確認_異常系] - Linux の cplat_elevated_process_report_result() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, report_result);
#endif /* PLATFORM_LINUX */
}

#if defined(PLATFORM_LINUX)
// Linux では root の場合だけ昇格処理を完了扱いにすることの確認
TEST(elevatedProcessTest, run_apis_report_linux_elevation_state)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status result_exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;
    char result_message[16] = "stale";

    // Pre-Assert
    // [Pre-Assert確認_正常系] - geteuid() が 2 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から実効ユーザー ID 0 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).Times(2).WillRepeatedly(Return(static_cast<uid_t>(0)));

    // Act
    int run_result = cplat_elevated_process_run_if_needed(
        "--test", &exit_status,
        &handled); // [手順] - root 状態で cplat_elevated_process_run_if_needed() を呼び出す。
    int result_run_with_result = cplat_elevated_process_run_with_result(
        "--test", &result_exit_status, &handled, result_message,
        sizeof(result_message)); // [手順] - root 状態で cplat_elevated_process_run_with_result() を呼び出す。

    // Assert
    // [確認_正常系] - root 状態の cplat_elevated_process_run_if_needed() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, run_result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_正常系] - exit_status が「値なし」であること。
    EXPECT_EQ(0, handled); // [確認_正常系] - handled が 0 であること。(Linux では昇格処理を実行しないことの確認)
    // [確認_正常系] - root 状態の cplat_elevated_process_run_with_result() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result_run_with_result);
    EXPECT_THAT(result_exit_status, HasNoExitStatus()); // [確認_正常系] - result_exit_status が「値なし」であること。
    EXPECT_EQ(0, handled); // [確認_正常系] - handled が 0 であること。(Linux では昇格処理を実行しないことの確認)
    EXPECT_STREQ("", result_message); // [確認_正常系] - result_message が "" であること。
}

// Linux の結果バッファー初期化が NULL とサイズ 0 を受理することの確認
TEST(elevatedProcessTest, run_with_result_accepts_absent_or_zero_sized_message_buffer)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;
    char result_message[2] = "x";

    // Pre-Assert
    // [Pre-Assert確認_正常系] - geteuid() が 2 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から実効ユーザー ID 0 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).Times(2).WillRepeatedly(Return(static_cast<uid_t>(0)));

    // Act
    int null_buffer_result = cplat_elevated_process_run_with_result(
        nullptr, &exit_status, &handled, nullptr,
        1U); // [手順] - result_message に nullptr を指定して cplat_elevated_process_run_with_result() を呼び出す。
    int zero_size_result = cplat_elevated_process_run_with_result(
        nullptr, &exit_status, &handled, result_message,
        0U); // [手順] - result_message_size に 0 を指定して cplat_elevated_process_run_with_result() を呼び出す。

    // Assert
    // [確認_正常系] - nullptr バッファー指定時の cplat_elevated_process_run_with_result() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, null_buffer_result);
    // [確認_正常系] - サイズ 0 指定時の cplat_elevated_process_run_with_result() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, zero_size_result);
    // [確認_正常系] - result_message が "x" であること。(サイズ 0 のバッファー内容が変更されないことの確認)
    EXPECT_STREQ("x", result_message);
}

// Linux の非 root 状態では昇格 API が失敗を報告することの確認
TEST(elevatedProcessTest, run_apis_reject_linux_non_root)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status result_exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - geteuid() が 2 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から実効ユーザー ID 1000 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).Times(2).WillRepeatedly(Return(static_cast<uid_t>(1000)));

    // Act
    // [手順] - 非 root 状態で cplat_elevated_process_run_if_needed() を呼び出す。
    int run_result = cplat_elevated_process_run_if_needed(nullptr, &exit_status, &handled);
    int result_run_with_result = cplat_elevated_process_run_with_result(
        nullptr, &result_exit_status, &handled, nullptr,
        0U); // [手順] - 非 root 状態で cplat_elevated_process_run_with_result() を呼び出す。

    // Assert
    // [確認_異常系] - 非 root 状態の cplat_elevated_process_run_if_needed() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, run_result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    EXPECT_EQ(0, handled); // [確認_異常系] - handled が 0 であること。(Linux では昇格処理を実行しないことの確認)
    // [確認_異常系] - 非 root 状態の cplat_elevated_process_run_with_result() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result_run_with_result);
    EXPECT_THAT(result_exit_status, HasNoExitStatus()); // [確認_異常系] - result_exit_status が「値なし」であること。
}
#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// 長い報告先を動的に確保して保持することの確認
TEST(elevatedProcessTest, long_result_target_is_dynamically_allocated)
{
    // Arrange
    std::string argument = "--cplat-result-file=" + std::string(32768, 'x');
    char program[] = "program";
    char *argv[] = {program, &argument[0], nullptr};
    int argc = 2;
    int detected = 0;

    // Pre-Assert

    // Act
    // [手順] - 32768 バイトの報告先を指定して cplat_elevated_process_extract_result_target() を呼び出す。
    int result = cplat_elevated_process_extract_result_target(&argc, argv, &detected);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 動的確保で成功すること。
    EXPECT_EQ(1, detected);      // [確認_正常系] - 検出の状態を返すこと。
    EXPECT_EQ(1, argc);          // [確認_正常系] - 引数の数を 1 減らすこと。
}

// UTF-8 で 779、780、781 バイトの報告先 (非 ASCII を含む) を設定して書き込めることの確認
TEST(elevatedProcessTest, extract_and_report_accepts_long_utf8_result_target)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE fake_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x600U));
    std::vector<size_t> target_lengths = {779U, 780U, 781U};

    for (size_t target_len : target_lengths)
    {
        // 非 ASCII を含む UTF-8 パスを作成 ("日本語" = 9 バイト、"a" = 1 バイト)
        std::string path;
        const char *jp_chars = "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e"; // "日本語" (9 bytes)
        while (path.size() + 9U <= target_len)
        {
            path += jp_chars;
        }
        while (path.size() < target_len)
        {
            path += 'a';
        }
        // [状態確認] - path.size() の戻り値が target_len と一致すること。
        ASSERT_EQ(target_len, path.size());

        std::string argument = "--cplat-result-file=" + path;
        char program[] = "program";
        char *argv[] = {program, &argument[0], nullptr};
        int argc = 2;
        int detected = 0;
        std::string written_message;

        // Pre-Assert
        // [Pre-Assert確認_正常系 回数=3] - CreateFileU() が、設定した報告先と等しいパスを指定して 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileU() から偽のハンドルを返す。
        EXPECT_CALL(mock_cplat, CreateFileU(StrEq(path), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                            FILE_ATTRIBUTE_NORMAL, nullptr))
            .WillOnce(Return(fake_handle));
        // [Pre-Assert確認_正常系 回数=3] - WriteFile() が 1 回呼び出されること。
        // [Pre-Assert手順] - WriteFile() で書き込み内容を記録して TRUE を返す。
        EXPECT_CALL(mock_windows, WriteFile(_, _, _, fake_handle, _, _, _, _))
            .WillOnce(
                [&written_message](const char *, int, const char *, HANDLE, LPCVOID data, DWORD size, LPDWORD written,
                                   LPOVERLAPPED) -> BOOL
                {
                    written_message = std::string(static_cast<const char *>(data), size);
                    if (written != nullptr)
                    {
                        *written = size;
                    }
                    return TRUE;
                });
        // [Pre-Assert確認_正常系 回数=3] - CloseHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_handle)).WillOnce(Return(TRUE));

        // Act
        int extract_result = cplat_elevated_process_extract_result_target(&argc, argv, &detected);
        int report_result = cplat_elevated_process_report_result("test-message");

        // Assert
        // [確認_正常系 回数=3] - 779/780/781 バイトの報告先で cplat_elevated_process_extract_result_target() が CPLAT_OK を返すこと。
        EXPECT_EQ(CPLAT_OK, extract_result) << "target_len=" << target_len;
        // [確認_正常系 回数=3] - detected が 1 であること。
        EXPECT_EQ(1, detected) << "target_len=" << target_len;
        // [確認_正常系 回数=3] - cplat_elevated_process_report_result() が CPLAT_OK を返すこと。
        EXPECT_EQ(CPLAT_OK, report_result) << "target_len=" << target_len;
        // [確認_正常系 回数=3] - 書き込み内容が "test-message" であること。
        EXPECT_EQ("test-message", written_message) << "target_len=" << target_len;

        testing::Mock::VerifyAndClearExpectations(&mock_windows);
        testing::Mock::VerifyAndClearExpectations(&mock_cplat);
    }
}

// 報告先の再設定で新しい値に置き換わることの確認
TEST(elevatedProcessTest, extract_result_target_replaces_on_re_extract)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE fake_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x610U));
    std::string first_path = "/first/path";
    std::string second_path = "/second/path/longer";
    std::string first_arg = "--cplat-result-file=" + first_path;
    std::string second_arg = "--cplat-result-file=" + second_path;
    char program[] = "program";
    char *argv1[] = {program, &first_arg[0], nullptr};
    char *argv2[] = {program, &second_arg[0], nullptr};
    int argc1 = 2;
    int argc2 = 2;
    int detected1 = 0;
    int detected2 = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 報告で CreateFileU() が 2 回目に設定したパスと等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() から偽のハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(StrEq(second_path), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL, nullptr))
        .WillOnce(Return(fake_handle));
    // [Pre-Assert確認_正常系] - WriteFile() が fake_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WriteFile() から、書き込んだ大きさに要求された大きさを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, WriteFile(_, _, _, fake_handle, _, _, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPCVOID, DWORD size, LPDWORD written, LPOVERLAPPED) -> BOOL
            {
                if (written != nullptr)
                {
                    *written = size;
                }
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_handle)).WillOnce(Return(TRUE));

    // Act
    int result1 = cplat_elevated_process_extract_result_target(&argc1, argv1, &detected1);
    int result2 = cplat_elevated_process_extract_result_target(&argc2, argv2, &detected2);
    int report_result = cplat_elevated_process_report_result("message");

    // Assert
    EXPECT_EQ(CPLAT_OK, result1);       // [確認_正常系] - 1 回目の抽出が成功すること。
    EXPECT_EQ(1, detected1);            // [確認_正常系] - 1 回目で検出すること。
    EXPECT_EQ(CPLAT_OK, result2);       // [確認_正常系] - 2 回目の抽出 (再設定) が成功すること。
    EXPECT_EQ(1, detected2);            // [確認_正常系] - 2 回目も検出すること。
    EXPECT_EQ(CPLAT_OK, report_result); // [確認_正常系] - 報告が成功すること。
}

// 内部の後始末の段で報告先の領域を解放し、解放後も再設定できることの確認
TEST(elevatedProcessTest, result_target_is_released_by_internal_cleanup)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE fake_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x620U));
    std::string first_path = "/cleanup/first";
    std::string second_path = "/cleanup/second";
    std::string first_arg = "--cplat-result-file=" + first_path;
    std::string second_arg = "--cplat-result-file=" + second_path;
    char program[] = "program";
    char *argv1[] = {program, &first_arg[0], nullptr};
    char *argv2[] = {program, &second_arg[0], nullptr};
    int argc1 = 2;
    int argc2 = 2;
    int detected1 = 0;
    int detected2 = 0;
    int result1 = cplat_elevated_process_extract_result_target(
        &argc1, argv1, &detected1);           // [状態] - 報告先を設定し、内部の後始末を登録させる。
    ASSERT_EQ(CPLAT_OK, result1);             // [状態確認] - 報告先の設定が成功すること。
    ASSERT_NE(nullptr, s_registered_cleanup); // [状態確認] - 内部の後始末が登録されていること。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 解放後の報告で CreateFileU() が呼び出されないこと。
    EXPECT_CALL(mock_cplat, CreateFileU(StrEq(first_path), _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - 再設定後の報告で CreateFileU() が再設定したパスを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() から偽のハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(StrEq(second_path), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL, nullptr))
        .WillOnce(Return(fake_handle));
    // [Pre-Assert確認_正常系] - WriteFile() が fake_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WriteFile() から、書き込んだ大きさに要求された大きさを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, WriteFile(_, _, _, fake_handle, _, _, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPCVOID, DWORD size, LPDWORD written, LPOVERLAPPED) -> BOOL
            {
                if (written != nullptr)
                {
                    *written = size;
                }
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_handle)).WillOnce(Return(TRUE));

    // Act
    s_registered_cleanup();                                                // [手順] - 内部の後始末を呼び出す。
    s_registered_cleanup();                                                // [手順] - 内部の後始末をもう一度呼び出す。
    int released_report = cplat_elevated_process_report_result("message"); // [手順] - 解放後に報告する。
    int result2 = cplat_elevated_process_extract_result_target(&argc2, argv2, &detected2); // [手順] - 再設定する。
    int report_result = cplat_elevated_process_report_result("message"); // [手順] - 再設定後に報告する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, released_report); // [確認_正常系] - 解放後の報告は報告先がないため失敗すること。
    EXPECT_EQ(CPLAT_OK, result2);                  // [確認_正常系] - 解放後の再設定が成功すること。
    EXPECT_EQ(1, detected2);                       // [確認_正常系] - 再設定で検出すること。
    EXPECT_EQ(CPLAT_OK, report_result);            // [確認_正常系] - 再設定後の報告が成功すること。
}

// 確保の失敗で CPLAT_ERR_OUT_OF_MEMORY を返すことの確認
TEST(elevatedProcessTest, extract_result_target_returns_out_of_memory_on_allocation_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    std::string argument = "--cplat-result-file=/some/path";
    char program[] = "program";
    char *argv[] = {program, &argument[0], nullptr};
    char *original = argv[1];
    int argc = 2;
    int detected = 1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から NULL を返す。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr));

    // Act
    // [手順] - cplat_malloc() が失敗する状態で cplat_elevated_process_extract_result_target() を呼び出す。
    int result = cplat_elevated_process_extract_result_target(&argc, argv, &detected);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result); // [確認_異常系] - メモリ不足を返すこと。
    EXPECT_EQ(0, detected);                     // [確認_異常系] - 未検出の状態を返すこと。
    EXPECT_EQ(2, argc);                         // [確認_異常系] - 引数の数を変更しないこと。
    EXPECT_EQ(original, argv[1]);               // [確認_異常系] - 引数配列を変更しないこと。
}

namespace
{

struct pipe_test_outputs
{
    std::string out;
    std::string err;
    int call_count;
};

void collect_stream_output(cplat_elevated_process_stream stream, const char *data, size_t size, void *context)
{
    auto *outputs = static_cast<pipe_test_outputs *>(context);
    outputs->call_count++;
    if (stream == CPLAT_ELEVATED_PROCESS_STREAM_STDOUT)
    {
        outputs->out.append(data, size);
    }
    else if (stream == CPLAT_ELEVATED_PROCESS_STREAM_STDERR)
    {
        outputs->err.append(data, size);
    }
}

} // namespace

// Windows の昇格済みのプロセスで、昇格が不要な場合に「値なし」になることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(elevatedProcessTest, run_apis_report_no_exit_status_when_already_elevated)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status result_exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status piped_exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;
    int result_handled = -1;
    int piped_handled = -1;

    // [状態] - GetTokenInformation() から、昇格済みを表す TOKEN_ELEVATION を設定して TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, GetTokenInformation(_, _, _, _, TokenElevation, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, HANDLE, TOKEN_INFORMATION_CLASS, LPVOID info, DWORD,
               PDWORD return_len) -> BOOL
            {
                static_cast<TOKEN_ELEVATION *>(info)->TokenIsElevated = 1;
                if (return_len != nullptr)
                {
                    *return_len = static_cast<DWORD>(sizeof(TOKEN_ELEVATION));
                }
                return TRUE;
            });

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ShellExecuteExW() が呼び出されないこと。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _)).Times(0);

    // Act
    // [手順] - 昇格済みの状態で cplat_elevated_process_run_if_needed() を呼び出す。
    int run_result = cplat_elevated_process_run_if_needed(nullptr, &exit_status, &handled);

    // [手順] - 昇格済みの状態で cplat_elevated_process_run_with_result() を呼び出す。
    int with_result =
        cplat_elevated_process_run_with_result(nullptr, &result_exit_status, &result_handled, nullptr, 0U);

    // [手順] - 昇格済みの状態で cplat_elevated_process_run_piped() を呼び出す。
    int piped_result = cplat_elevated_process_run_piped(nullptr, nullptr, nullptr, &piped_exit_status, &piped_handled);

    // Assert
    // [確認_正常系] - cplat_elevated_process_run_if_needed() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, run_result);
    EXPECT_EQ(0, handled);                       // [確認_正常系] - handled が 0 であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_正常系] - exit_status が「値なし」であること。

    // [確認_正常系] - cplat_elevated_process_run_with_result() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, with_result);
    EXPECT_EQ(0, result_handled);                       // [確認_正常系] - result_handled が 0 であること。
    EXPECT_THAT(result_exit_status, HasNoExitStatus()); // [確認_正常系] - result_exit_status が「値なし」であること。

    // [確認_正常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, piped_result);
    EXPECT_EQ(0, piped_handled);                       // [確認_正常系] - piped_handled が 0 であること。
    EXPECT_THAT(piped_exit_status, HasNoExitStatus()); // [確認_正常系] - piped_exit_status が「値なし」であること。
}

// Windows の昇格したプロセスが異常終了した場合に、その値を返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(elevatedProcessTest, run_apis_return_abnormal_exit_of_elevated_process)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status result_exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;
    int result_handled = 0;

    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ShellExecuteExW() が 2 回呼び出されること。
    // [Pre-Assert手順] - ShellExecuteExW() から、テスト自身のプロセス ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                exec_info->hProcess = ::GetCurrentProcess();
                return TRUE;
            });

    // [Pre-Assert確認_正常系] - cplat_process_wait() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_wait() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _)).Times(2).WillRepeatedly(Return(CPLAT_OK));

    // [Pre-Assert確認_正常系] - cplat_process_get_exit_status() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_get_exit_status() から、異常終了の値 0xC0000005 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_get_exit_status(_, _))
        .Times(2)
        .WillRepeatedly(
            DoAll(SetArgPointee<1>(cplat_test_process_exit_status_abnormal(0xC0000005U)), Return(CPLAT_OK)));

    // Act
    // [手順] - 昇格したプロセスが異常終了する状態で cplat_elevated_process_run_if_needed() を呼び出す。
    int run_result = cplat_elevated_process_run_if_needed(nullptr, &exit_status, &handled);

    // [手順] - 昇格したプロセスが異常終了する状態で cplat_elevated_process_run_with_result() を呼び出す。
    int with_result =
        cplat_elevated_process_run_with_result(nullptr, &result_exit_status, &result_handled, nullptr, 0U);

    // Assert
    // [確認_正常系] - cplat_elevated_process_run_if_needed() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, run_result);
    EXPECT_EQ(1, handled); // [確認_正常系] - handled が 1 であること。

    // [確認_正常系] - exit_status が、異常終了の値 0xC0000005 の異常終了であること。
    EXPECT_THAT(exit_status, AbnormalWith(0xC0000005U));

    // [確認_正常系] - cplat_elevated_process_run_with_result() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, with_result);
    EXPECT_EQ(1, result_handled); // [確認_正常系] - result_handled が 1 であること。

    // [確認_正常系] - result_exit_status が、異常終了の値 0xC0000005 の異常終了であること。
    EXPECT_THAT(result_exit_status, AbnormalWith(0xC0000005U));
}

// 名前付きパイプ経由で昇格プロセスの標準出力と標準エラー出力を受信できることの確認
TEST(elevatedProcessTest, run_piped_delivers_output_through_named_pipes)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    pipe_test_outputs outputs = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;
    std::wstring captured_verb;
    int captured_show = -1;
    std::wstring captured_params;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - ShellExecuteExW() のモック内で実パイプへ書き込み、テスト自身のプロセス ハンドルを返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .WillOnce(
            [&captured_verb, &captured_show, &captured_params](const char *, const int, const char *,
                                                               SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                captured_verb = exec_info->lpVerb != nullptr ? exec_info->lpVerb : L"";
                captured_show = exec_info->nShow;
                captured_params = exec_info->lpParameters != nullptr ? exec_info->lpParameters : L"";
                exec_info->hProcess = ::GetCurrentProcess();

                const std::wstring token = extract_pipe_token_from_wide_params(exec_info->lpParameters);
                const std::wstring out_name = L"\\\\.\\pipe\\cplat-elevated-" + token + L"-out";
                const std::wstring err_name = L"\\\\.\\pipe\\cplat-elevated-" + token + L"-err";

                HANDLE out_pipe = ::CreateFileW(out_name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                HANDLE err_pipe = ::CreateFileW(err_name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                if (out_pipe != INVALID_HANDLE_VALUE)
                {
                    const char msg[] = "stdout-line\n";
                    DWORD written = 0;
                    ::WriteFile(out_pipe, msg, static_cast<DWORD>(sizeof(msg) - 1U), &written, nullptr);
                    ::CloseHandle(out_pipe);
                }
                if (err_pipe != INVALID_HANDLE_VALUE)
                {
                    const char msg[] = "stderr-line\n";
                    DWORD written = 0;
                    ::WriteFile(err_pipe, msg, static_cast<DWORD>(sizeof(msg) - 1U), &written, nullptr);
                    ::CloseHandle(err_pipe);
                }
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - cplat_process_wait() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_wait() から CPLAT_ERR_TIMEOUT を 2 回の後 CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _))
        .WillOnce(Return(CPLAT_ERR_TIMEOUT))
        .WillOnce(Return(CPLAT_ERR_TIMEOUT))
        .WillOnce(Return(CPLAT_OK));

    // [Pre-Assert確認_正常系] - cplat_process_get_exit_status() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_get_exit_status() から終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_get_exit_status(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        "--install", collect_stream_output, &outputs, &exit_status,
        &handled); // [手順] - 昇格プロセスが名前付きパイプへ出力する状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_EQ(1, handled);                   // [確認_正常系] - handled が 1 であること。
    EXPECT_THAT(exit_status, ExitedWith(0)); // [確認_正常系] - exit_status が終了コード 0 の通常の終了であること。
    EXPECT_STREQ("stdout-line\n", outputs.out.c_str()); // [確認_正常系] - stdout の出力内容が一致すること。
    EXPECT_STREQ("stderr-line\n", outputs.err.c_str()); // [確認_正常系] - stderr の出力内容が一致すること。
    EXPECT_EQ(L"runas", captured_verb);                 // [確認_正常系] - lpVerb が L"runas" であること。
    EXPECT_EQ(SW_HIDE, captured_show);                  // [確認_正常系] - nShow が SW_HIDE であること。
    // [確認_正常系] - lpParameters が --cplat-output-pipes= フラグを含むこと。
    EXPECT_NE(std::wstring::npos, captured_params.find(L"--cplat-output-pipes="));
}

// 同じ名前のパイプがすでに存在する場合に UAC を出さず失敗することの確認
TEST(elevatedProcessTest, run_piped_fails_when_pipe_name_already_exists)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    const std::string expected_token = std::to_string(GetCurrentProcessId()) + "-11111111111111111111111111111111";
    const std::wstring wide_token(expected_token.begin(), expected_token.end());
    const std::wstring existing_name = L"\\\\.\\pipe\\cplat-elevated-" + wide_token + L"-out";
    HANDLE existing_pipe =
        ::CreateNamedPipeW(existing_name.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE,
                           PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1U, 0U, 4096U, 0U, nullptr);
    ASSERT_NE(INVALID_HANDLE_VALUE, existing_pipe); // [状態確認] - 既存のパイプを先に作成できていること。
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_random_bytes() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_random_bytes() から全バイト 0x11 の固定値を返す。
    EXPECT_CALL(mock_cplat, cplat_random_bytes(_, 16U))
        .WillOnce(
            [](void *dest, size_t dest_size) -> int
            {
                std::memset(dest, 0x11, dest_size);
                return CPLAT_OK;
            });
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ShellExecuteExW() が呼び出されないこと。

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, nullptr, nullptr, &exit_status,
        &handled); // [手順] - 同名のパイプが先取りされた状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, handled);                       // [確認_異常系] - handled が 0 であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。

    // Cleanup
    ::CloseHandle(existing_pipe);
}

// UAC が取り消された場合に待機せず即座に失敗することの確認
TEST(elevatedProcessTest, run_piped_fails_without_waiting_when_elevation_is_cancelled)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - ShellExecuteExW() から FALSE を返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _)).WillOnce(Return(FALSE));
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_process_wait() が呼び出されないこと。

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, nullptr, nullptr, &exit_status,
        &handled); // [手順] - ShellExecuteExW() が失敗する状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(1, handled);                       // [確認_異常系] - handled が 1 であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
}

// 昇格プロセスがパイプへ接続せず終了した場合に失敗を返すことの確認
TEST(elevatedProcessTest, run_piped_reports_child_that_exits_without_connecting)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    pipe_test_outputs outputs = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - パイプを開かずにテスト自身のプロセス ハンドルを返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                exec_info->hProcess = ::GetCurrentProcess();
                return TRUE;
            });
    // [Pre-Assert確認_異常系] - cplat_process_wait() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_wait() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _)).WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, collect_stream_output, &outputs, &exit_status,
        &handled); // [手順] - 子プロセスがパイプに接続せずに終了する状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    EXPECT_EQ(0, outputs.call_count);            // [確認_異常系] - コールバックが 1 回も呼ばれないこと。
}

// 終了直前に大量出力を書き込んだ場合も残りを読み切って受信できることの確認
TEST(elevatedProcessTest, run_piped_receives_output_written_just_before_exit)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    const size_t payload_size = 200U * 1024U;
    std::string expected_payload(payload_size, '\0');
    for (size_t i = 0; i < payload_size; i++)
    {
        expected_payload[i] = static_cast<char>('A' + static_cast<int>(i % 26U));
    }
    pipe_test_outputs outputs = {};
    std::atomic<bool> writer_done(false);
    std::thread writer_thread;
    const auto test_start = std::chrono::steady_clock::now();
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - 別スレッドで 200 KiB を実パイプへ書き込んで閉じるように設定する。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .WillOnce(
            [&expected_payload, &writer_done, &writer_thread](const char *, const int, const char *,
                                                              SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                exec_info->hProcess = ::GetCurrentProcess();
                const std::wstring token = extract_pipe_token_from_wide_params(exec_info->lpParameters);
                const std::wstring out_name = L"\\\\.\\pipe\\cplat-elevated-" + token + L"-out";
                const std::wstring err_name = L"\\\\.\\pipe\\cplat-elevated-" + token + L"-err";

                writer_thread = std::thread(
                    [out_name, err_name, &expected_payload, &writer_done]()
                    {
                        HANDLE out_pipe = ::CreateFileW(out_name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                        SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                        HANDLE err_pipe = ::CreateFileW(err_name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                        SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                        if (out_pipe != INVALID_HANDLE_VALUE)
                        {
                            size_t offset = 0;
                            while (offset < expected_payload.size())
                            {
                                DWORD chunk = static_cast<DWORD>(expected_payload.size() - offset);
                                DWORD written = 0;
                                if (!::WriteFile(out_pipe, expected_payload.data() + offset, chunk, &written,
                                                 nullptr) ||
                                    written == 0)
                                {
                                    break;
                                }
                                offset += static_cast<size_t>(written);
                            }
                            ::CloseHandle(out_pipe);
                        }
                        if (err_pipe != INVALID_HANDLE_VALUE)
                        {
                            ::CloseHandle(err_pipe);
                        }
                        writer_done.store(true);
                    });
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - cplat_process_wait() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 別スレッドの書き込み完了まで CPLAT_ERR_TIMEOUT、完了後は CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _))
        .WillRepeatedly(
            [&writer_done, test_start](cplat_process *, cplat_timespan) -> int
            {
                if (writer_done.load())
                {
                    return CPLAT_OK;
                }
                const auto elapsed = std::chrono::steady_clock::now() - test_start;
                if (elapsed > std::chrono::seconds(10))
                {
                    ADD_FAILURE() << "timed out waiting for writer thread";
                    return CPLAT_OK;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                return CPLAT_ERR_TIMEOUT;
            });

    // [Pre-Assert確認_正常系] - cplat_process_get_exit_status() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_get_exit_status() から終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_get_exit_status(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, collect_stream_output, &outputs, &exit_status,
        &handled); // [手順] - 別スレッドが 200 KiB を書いて閉じる状態で cplat_elevated_process_run_piped() を呼び出す。

    if (writer_thread.joinable())
    {
        writer_thread.join();
    }

    // Assert
    // [確認_正常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_THAT(exit_status, ExitedWith(0));     // [確認_正常系] - exit_status が終了コード 0 の通常の終了であること。
    EXPECT_EQ(payload_size, outputs.out.size()); // [確認_正常系] - 受信バイト数が 200 KiB と一致すること。
    EXPECT_EQ(expected_payload, outputs.out);    // [確認_正常系] - 受信内容が書き込んだデータと一致すること。
}

// 乱数生成に失敗した場合に UAC を出さず失敗することの確認
TEST(elevatedProcessTest, run_piped_fails_when_random_bytes_cannot_be_generated)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_random_bytes() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_random_bytes() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_random_bytes(_, 16U)).WillOnce(Return(CPLAT_ERR_UNKNOWN));
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ShellExecuteExW() が呼び出されないこと。

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, nullptr, nullptr, &exit_status,
        &handled); // [手順] - 乱数生成が失敗する状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, handled);                       // [確認_異常系] - handled が 0 であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
}

// 2 つの出力パイプを、昇格した子プロセス向けのセキュリティ属性で作成することの確認
// (属性が許可する主体と権利は、account/accountSecurityWindowsTest で確認する)
TEST(elevatedProcessTest, run_piped_creates_pipes_with_elevated_output_security)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    LPSECURITY_ATTRIBUTES built_attributes = nullptr;
    std::vector<LPSECURITY_ATTRIBUTES> passed_attributes;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_internal_security_init_elevated_output_pipe() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_elevated_output_pipe() から、属性の位置を記録し、OS の既定の保護を指す属性を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_elevated_output_pipe(_, _))
        .WillOnce(
            [&built_attributes](cplat_internal_security *security, cplat_error *) -> int
            {
                std::memset(security, 0, sizeof(*security));
                security->attributes.nLength = static_cast<DWORD>(sizeof(security->attributes));
                built_attributes = &security->attributes;
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - CreateNamedPipeW() が 2 回呼び出されること。
    // [Pre-Assert手順] - CreateNamedPipeW() から、受け取った属性の位置を記録し、実物へ委譲する。
    EXPECT_CALL(mock_windows, CreateNamedPipeW(_, _, _, _, _, _, _, _, _, _, _))
        .Times(2)
        .WillRepeatedly(
            [&passed_attributes](const char *file, const int line, const char *func, LPCWSTR name, DWORD open_mode,
                                 DWORD pipe_mode, DWORD max_instances, DWORD out_size, DWORD in_size, DWORD timeout,
                                 LPSECURITY_ATTRIBUTES attributes) -> HANDLE
            {
                passed_attributes.push_back(attributes);
                return delegate_real_CreateNamedPipeW(file, line, func, name, open_mode, pipe_mode, max_instances,
                                                      out_size, in_size, timeout, attributes);
            });
    // [Pre-Assert確認_正常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - ShellExecuteExW() から、2 本のパイプを開いて閉じ、TRUE を返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                exec_info->hProcess = ::GetCurrentProcess();
                const std::wstring token = extract_pipe_token_from_wide_params(exec_info->lpParameters);
                for (const wchar_t *suffix : {L"-out", L"-err"})
                {
                    const std::wstring name = L"\\\\.\\pipe\\cplat-elevated-" + token + suffix;
                    HANDLE pipe = ::CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                    if (pipe != INVALID_HANDLE_VALUE)
                    {
                        ::CloseHandle(pipe);
                    }
                }
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - cplat_process_wait() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_wait() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _)).WillOnce(Return(CPLAT_OK));

    // [Pre-Assert確認_正常系] - cplat_process_get_exit_status() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_get_exit_status() から終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_get_exit_status(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));

    // Act
    // [手順] - cplat_elevated_process_run_piped() を呼び出す。
    int actual_ret = cplat_elevated_process_run_piped(nullptr, nullptr, nullptr, &exit_status, &handled);

    // Assert
    // [確認_正常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    ASSERT_NE(nullptr, built_attributes); // [確認_正常系] - 属性が組み立てられたこと。
    // [確認_正常系] - 2 本のパイプの作成に、組み立てた属性が渡されること。
    EXPECT_EQ((std::vector<LPSECURITY_ATTRIBUTES>{built_attributes, built_attributes}), passed_attributes);
}

// パイプのセキュリティ属性を組み立てられない場合に、パイプを作成せず、昇格プロセスを起動しないことの確認
TEST(elevatedProcessTest, run_piped_fails_without_creating_pipe_when_security_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_security_init_elevated_output_pipe() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_elevated_output_pipe() から CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_elevated_output_pipe(_, _))
        .WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    EXPECT_CALL(mock_windows, CreateNamedPipeW(_, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateNamedPipeW() が呼び出されないこと。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ShellExecuteExW() が呼び出されないこと。

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, nullptr, nullptr, &exit_status,
        &handled); // [手順] - 属性を組み立てられない状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    EXPECT_EQ(0, handled);                       // [確認_異常系] - handled が 0 であること。
}

// 起動した昇格プロセス以外の PID からのパイプ接続を拒否することの確認
TEST(elevatedProcessTest, run_piped_rejects_client_other_than_launched_process)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    pipe_test_outputs outputs = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;
    const ULONG unexpected_pid = static_cast<ULONG>(GetCurrentProcessId()) + 1UL;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - パイプへ接続して文字列を書き込むが、クライアント PID は別プロセスとして返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                exec_info->hProcess = ::GetCurrentProcess();
                const std::wstring token = extract_pipe_token_from_wide_params(exec_info->lpParameters);
                const std::wstring out_name = L"\\\\.\\pipe\\cplat-elevated-" + token + L"-out";
                const std::wstring err_name = L"\\\\.\\pipe\\cplat-elevated-" + token + L"-err";

                HANDLE out_pipe = ::CreateFileW(out_name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                HANDLE err_pipe = ::CreateFileW(err_name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
                if (out_pipe != INVALID_HANDLE_VALUE)
                {
                    const char msg[] = "should-not-be-read";
                    DWORD written = 0;
                    ::WriteFile(out_pipe, msg, static_cast<DWORD>(sizeof(msg) - 1U), &written, nullptr);
                    ::CloseHandle(out_pipe);
                }
                if (err_pipe != INVALID_HANDLE_VALUE)
                {
                    ::CloseHandle(err_pipe);
                }
                return TRUE;
            });
    // [Pre-Assert確認_異常系] - GetNamedPipeClientProcessId() が 1 回呼び出されること。
    // [Pre-Assert手順] - 起動したプロセスと異なる PID を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetNamedPipeClientProcessId(_, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(unexpected_pid), Return(TRUE)));
    // [Pre-Assert確認_異常系] - cplat_process_wait() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_wait() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_wait(_, _)).WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_elevated_process_run_piped(
        nullptr, collect_stream_output, &outputs, &exit_status,
        &handled); // [手順] - 別 PID のクライアントが接続した状態で cplat_elevated_process_run_piped() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_elevated_process_run_piped() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    EXPECT_EQ(0, outputs.call_count);            // [確認_異常系] - コールバックが 1 回も呼ばれないこと。
}

namespace
{

// 一時ディレクトリの取得の差し替えで返すパス。テストごとに設定する。
std::wstring g_elevated_temp_dir;

DWORD WINAPI elevated_temp_resolver_failing(DWORD, LPWSTR)
{
    SetLastError(ERROR_ACCESS_DENIED);
    return 0U;
}

DWORD WINAPI elevated_temp_resolver_from_global(DWORD buffer_capacity, LPWSTR buffer)
{
    const DWORD len = static_cast<DWORD>(g_elevated_temp_dir.size());
    if (buffer != nullptr && buffer_capacity > len)
    {
        std::memcpy(buffer, g_elevated_temp_dir.c_str(), (g_elevated_temp_dir.size() + 1U) * sizeof(wchar_t));
    }
    return len;
}

// 実在の一時ディレクトリの配下に、合計の長さが dir_wchar_len 以上になるディレクトリを作る。破棄で削除する。
class ElevatedTempDirGuard
{
  public:
    explicit ElevatedTempDirGuard(size_t dir_wchar_len)
    {
        constexpr size_t kBaseWcharCount = MAX_PATH + 2U;
        wchar_t base[kBaseWcharCount] = {};
        const DWORD base_wchar_len = GetTempPathW(static_cast<DWORD>(CPLAT_COUNTOF(base)), base);
        if (base_wchar_len == 0U)
        {
            return;
        }

        std::wstring dir = std::wstring(base) + L"cplat_elevated_temp_" + std::to_wstring(GetCurrentProcessId());
        if (!create_dir(dir))
        {
            return;
        }

        while (dir.size() < dir_wchar_len)
        {
            dir += L"\\" + std::wstring(50U, L'd');
            if (!create_dir(dir))
            {
                return;
            }
        }

        dir_ = dir + L"\\";
    }

    ~ElevatedTempDirGuard()
    {
        for (auto it = created_.rbegin(); it != created_.rend(); ++it)
        {
            (void)RemoveDirectoryW((L"\\\\?\\" + *it).c_str());
        }
    }

    ElevatedTempDirGuard(const ElevatedTempDirGuard &) = delete;
    ElevatedTempDirGuard &operator=(const ElevatedTempDirGuard &) = delete;

    // 用意したディレクトリ (末尾の区切りを含む)。用意できなかった場合は空。
    const std::wstring &dir() const
    {
        return dir_;
    }

    // 用意したディレクトリが空であれば true を返す (作成した一時ファイルが削除されたことの確認に使う)。
    bool is_empty() const
    {
        WIN32_FIND_DATAW data;
        const std::wstring pattern = L"\\\\?\\" + dir_ + L"*";
        HANDLE find = FindFirstFileW(pattern.c_str(), &data);
        bool empty = true;
        if (find == INVALID_HANDLE_VALUE)
        {
            return true;
        }
        do
        {
            if (std::wcscmp(data.cFileName, L".") != 0 && std::wcscmp(data.cFileName, L"..") != 0)
            {
                empty = false;
            }
        } while (FindNextFileW(find, &data));
        (void)FindClose(find);
        return empty;
    }

  private:
    bool create_dir(const std::wstring &dir)
    {
        if (!CreateDirectoryW((L"\\\\?\\" + dir).c_str(), nullptr))
        {
            return false;
        }
        created_.push_back(dir);
        return true;
    }

    std::vector<std::wstring> created_;
    std::wstring dir_;
};

// 昇格の引数 (--cplat-result-file="...") から、結果ファイルのパスを取り出す。見つからない場合は空を返す。
std::wstring extract_result_path_from_wide_params(LPCWSTR params)
{
    if (params == nullptr)
    {
        return L"";
    }

    const wchar_t prefix[] = L"--cplat-result-file=\"";
    const wchar_t *found = wcsstr(params, prefix);
    if (found == nullptr)
    {
        return L"";
    }

    const wchar_t *begin = found + (CPLAT_COUNTOF(prefix) - 1U);
    const wchar_t *end = wcschr(begin, L'"');
    if (end == nullptr)
    {
        return L"";
    }

    return std::wstring(begin, end);
}

// 結果ファイルのパスが、dir の直下の "cur" + 16 進 16 文字 + ".tmp" であるかを判定する。
bool is_result_file_under(const std::wstring &path, const std::wstring &dir)
{
    const size_t name_wchar_len = 3U + 16U + 4U;
    if (path.size() != dir.size() + name_wchar_len || path.compare(0, dir.size(), dir) != 0)
    {
        return false;
    }

    const std::wstring name = path.substr(dir.size());
    if (name.compare(0, 3U, L"cur") != 0 || name.compare(3U + 16U, 4U, L".tmp") != 0)
    {
        return false;
    }

    for (size_t i = 3U; i < 3U + 16U; ++i)
    {
        if (std::wcschr(L"0123456789abcdef", name[i]) == nullptr)
        {
            return false;
        }
    }

    return true;
}

// [サブ手順 名前=elevatedProcessTest.capture_result_file_on_shell_execute]
// ShellExecuteExW() の呼び出しで、結果ファイルのパスとその時点のファイルの有無を記録し、起動の失敗を返す。
void capture_result_file_on_shell_execute(Mock_shellapi &mock_shellapi, std::wstring *result_path, DWORD *attributes)
{
    // [Pre-Assert確認_正常系] - ShellExecuteExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - ShellExecuteExW() から、結果ファイルのパスとファイルの属性を記録して FALSE を返す。
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .WillOnce(
            [result_path, attributes](const char *, const int, const char *, SHELLEXECUTEINFOW *exec_info) -> BOOL
            {
                *result_path = extract_result_path_from_wide_params(exec_info->lpParameters);
                *attributes = GetFileAttributesW(result_path->c_str());
                return FALSE;
            });
}
// [サブ手順終了]

} // namespace

// 内部一時ディレクトリ取得の失敗時に昇格を試みず内部の結果コードを返すことの確認
TEST(elevatedProcessTest, run_with_result_propagates_internal_temp_dir_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 1;
    cplat_error last_err;
    cplat_internal_temp_dir_set_resolver_for_test(
        elevated_temp_resolver_failing); // [状態] - 一時ディレクトリの取得が ERROR_ACCESS_DENIED で失敗するように差し替える。

    // テスト対象は、同じ翻訳単位の昇格の判定を直接呼ぶため、mock_cplat では差し替えられない。
    // 昇格済みのプロセスや、対話のセッションではないプロセス (CI のランナーなど) でも未昇格の経路を通るよう、
    // Windows の API の側で、未昇格と対話のセッションを返す。
    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(
            [](char *path_out, size_t path_size) -> int
            {
                std::snprintf(path_out, path_size, "C:/app/tool.exe");
                return CPLAT_OK;
            }); // [状態] - cplat_process_get_executable_path() から "C:/app/tool.exe" を返すように既定動作を設定する。

    // Pre-Assert
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ShellExecuteExW() が呼び出されないこと。

    // Act
    int rc = cplat_elevated_process_run_with_result(
        nullptr, &exit_status, &handled, nullptr,
        0U); // [手順] - 一時ディレクトリの取得が失敗する状態で cplat_elevated_process_run_with_result() を呼び出す。
    cplat_error_get_last(&last_err); // [手順] - TLS に記録された詳細エラーを取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc);  // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_異常系] - 詳細エラーのドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, cplat_error_get_domain(&last_err));
    // [確認_異常系] - 詳細エラーの Win32 エラーが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ((unsigned long)ERROR_ACCESS_DENIED, cplat_error_get_windows_error(&last_err));

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// 結果ファイルを作成できない場合に昇格を試みず、作成の失敗を返すことの確認
TEST(elevatedProcessTest, run_with_result_reports_result_file_creation_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 1;
    cplat_error last_err;
    ElevatedTempDirGuard guard(0U);    // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(guard.dir().empty()); // [状態確認] - guard.dir() が空でないこと。
    g_elevated_temp_dir = guard.dir() + L"missing\\"; // [状態] - 一時ディレクトリを、存在しないディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(elevated_temp_resolver_from_global);

    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(
            [](char *path_out, size_t path_size) -> int
            {
                std::snprintf(path_out, path_size, "C:/app/tool.exe");
                return CPLAT_OK;
            }); // [状態] - cplat_process_get_executable_path() から "C:/app/tool.exe" を返すように既定動作を設定する。

    // Pre-Assert
    EXPECT_CALL(mock_shellapi, ShellExecuteExW(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ShellExecuteExW() が呼び出されないこと。

    // Act
    int rc = cplat_elevated_process_run_with_result(
        nullptr, &exit_status, &handled, nullptr,
        0U); // [手順] - 結果ファイルを作成できない状態で cplat_elevated_process_run_with_result() を呼び出す。
    cplat_error_get_last(&last_err); // [手順] - TLS に記録された詳細エラーを取得する。

    // Assert
    EXPECT_NE(CPLAT_OK, rc);                     // [確認_異常系] - 戻り値が CPLAT_OK 以外であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_異常系] - 詳細エラーの Win32 エラーが ERROR_PATH_NOT_FOUND であること。
    EXPECT_EQ((unsigned long)ERROR_PATH_NOT_FOUND, cplat_error_get_windows_error(&last_err));

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// 結果ファイルを一時ディレクトリの直下に作成して昇格の引数へ渡し、起動の失敗後に削除することの確認
// [サブ手順参照 名前=elevatedProcessTest.capture_result_file_on_shell_execute]
TEST(elevatedProcessTest, run_with_result_creates_result_file_in_temp_dir)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;
    std::wstring result_path;
    DWORD attributes = INVALID_FILE_ATTRIBUTES;
    ElevatedTempDirGuard guard(0U);    // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(guard.dir().empty()); // [状態確認] - guard.dir() が空でないこと。
    g_elevated_temp_dir = guard.dir(); // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(elevated_temp_resolver_from_global);

    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(
            [](char *path_out, size_t path_size) -> int
            {
                std::snprintf(path_out, path_size, "C:/app/tool.exe");
                return CPLAT_OK;
            }); // [状態] - cplat_process_get_executable_path() から "C:/app/tool.exe" を返すように既定動作を設定する。

    // Pre-Assert
    capture_result_file_on_shell_execute(mock_shellapi, &result_path, &attributes);

    // Act
    int rc = cplat_elevated_process_run_with_result(
        nullptr, &exit_status, &handled, nullptr,
        0U); // [手順] - 昇格の起動が失敗する状態で cplat_elevated_process_run_with_result() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);            // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_正常系] - 結果ファイルのパスが一時ディレクトリの直下の "cur" + 16 進 16 文字 + ".tmp" であること。
    EXPECT_TRUE(is_result_file_under(result_path, guard.dir()));
    EXPECT_NE(INVALID_FILE_ATTRIBUTES, attributes); // [確認_正常系] - 起動の時点で結果ファイルが存在したこと。
    EXPECT_TRUE(guard.is_empty());                  // [確認_正常系] - 戻った後に結果ファイルが削除されていること。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// 完全なパスが MAX_PATH 以上になる一時ディレクトリで、\\?\ 付きのパスの結果ファイルを作成して昇格の引数へ渡すことの確認
// [サブ手順参照 名前=elevatedProcessTest.capture_result_file_on_shell_execute]
TEST(elevatedProcessTest, run_with_result_creates_result_file_in_long_temp_dir)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_shellapi> mock_shellapi;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int handled = 0;
    std::wstring result_path;
    DWORD attributes = INVALID_FILE_ATTRIBUTES;
    ElevatedTempDirGuard guard(static_cast<size_t>(
        MAX_PATH)); // [状態] - 実在の一時ディレクトリの配下に、MAX_PATH 文字以上の作業用のディレクトリを作成する。
    ASSERT_FALSE(guard.dir().empty()); // [状態確認] - guard.dir() が空でないこと。
    g_elevated_temp_dir = guard.dir(); // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(elevated_temp_resolver_from_global);

    // [サブ手順参照 名前=elevatedProcessTest.setup_run_piped_base_mocks]
    setup_run_piped_base_mocks(mock_cplat, mock_windows);
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(
            [](char *path_out, size_t path_size) -> int
            {
                std::snprintf(path_out, path_size, "C:/app/tool.exe");
                return CPLAT_OK;
            }); // [状態] - cplat_process_get_executable_path() から "C:/app/tool.exe" を返すように既定動作を設定する。

    // Pre-Assert
    capture_result_file_on_shell_execute(mock_shellapi, &result_path, &attributes);

    // Act
    int rc = cplat_elevated_process_run_with_result(
        nullptr, &exit_status, &handled, nullptr,
        0U); // [手順] - 長い一時ディレクトリで、昇格の起動が失敗する状態で cplat_elevated_process_run_with_result() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);            // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_正常系] - 結果ファイルのパスが \\?\ を前置した一時ディレクトリの直下の "cur" + 16 進 16 文字 + ".tmp" であること。
    EXPECT_TRUE(is_result_file_under(result_path, L"\\\\?\\" + guard.dir()));
    EXPECT_NE(INVALID_FILE_ATTRIBUTES, attributes); // [確認_正常系] - 起動の時点で結果ファイルが存在したこと。
    EXPECT_TRUE(guard.is_empty());                  // [確認_正常系] - 戻った後に結果ファイルが削除されていること。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}
#endif
