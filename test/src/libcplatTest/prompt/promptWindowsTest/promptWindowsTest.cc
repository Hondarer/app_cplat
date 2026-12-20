#include <testfw.h>
#include "../promptTestLine.h"
#include <mock_cplat.h>
#include "../../../../../prod/libsrc/cplat/prompt/prompt_state.h"

#if defined(PLATFORM_WINDOWS)

    #include <atomic>
    #include <thread>
    #include <mock_windows.h>
    #include "prompt_windows.inject.h"

static size_t platform_columns(void)
{
    int cols;
    int rows;
    prompt_platform_get_size(&cols, &rows);
    return (size_t)cols;
}

class promptWindowsTest : public Test
{
  protected:
    prompt_platform_context handle_ = {};
};

/*
 * prompt_platform_os_enter_raw / prompt_platform_os_leave_raw
 */

// 端末でない標準入力では raw モードへ移行しないことの確認
TEST_F(promptWindowsTest, enter_raw_does_nothing_for_non_terminal)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() からダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(dummy_handle));
    // [Pre-Assert確認_異常系] - GetConsoleMode() が dummy_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetConsoleMode() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetConsoleMode(_, _, _, dummy_handle, _)).WillOnce(Return(FALSE));

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_異常系] - handle_.raw_active が 0 であること。(GetConsoleMode() の失敗で raw モードへ移行しないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
}

// 標準入力ハンドルが無効な場合に raw モードへ移行しないことの確認
TEST_F(promptWindowsTest, enter_raw_does_nothing_when_stdin_handle_invalid)
{
    // Arrange
    Mock_windows mock_windows;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(INVALID_HANDLE_VALUE));
    EXPECT_CALL(mock_windows, GetConsoleMode(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetConsoleMode() が呼び出されないこと。

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_異常系] - handle_.raw_active が 0 であること。(標準入力ハンドルが無効で raw モードへ移行しないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
}

// 端末に対して raw モードへ移行できることと渡されるモード値が正しいことの確認
TEST_F(promptWindowsTest, enter_raw_succeeds_and_changes_mode)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    DWORD orig_mode = ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT;
    DWORD captured_mode = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() からダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(dummy_handle));
    // [Pre-Assert確認_正常系] - GetConsoleMode() が dummy_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetConsoleMode() から、元のコンソール モードを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetConsoleMode(_, _, _, dummy_handle, _))
        .WillOnce(DoAll(SetArgPointee<4>(orig_mode), Return(TRUE)));
    // [Pre-Assert確認_正常系] - SetConsoleMode() が dummy_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetConsoleMode() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetConsoleMode(_, _, _, dummy_handle, _))
        .WillOnce(DoAll(SaveArg<4>(&captured_mode), Return(TRUE)));

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 1 であること。(raw モードが有効になったことの確認)
    EXPECT_EQ(1, handle_.raw_active);
    // [確認_正常系] - captured_mode & ENABLE_VIRTUAL_TERMINAL_INPUT が 0 以外であること。(仮想端末入力が有効化されたことの確認)
    EXPECT_NE(0U, captured_mode & (DWORD)ENABLE_VIRTUAL_TERMINAL_INPUT);
    // [確認_正常系] - captured_mode & (ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT) が 0 であること。(エコー・行入力・Ctrl+C シグナル化が無効化されたことの確認)
    EXPECT_EQ(0U, captured_mode & (DWORD)(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT));
}

// SetConsoleMode が失敗した場合に raw モードへ移行しないことの確認
TEST_F(promptWindowsTest, enter_raw_does_nothing_when_set_console_mode_fails)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    DWORD orig_mode = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() からダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(dummy_handle));
    // [Pre-Assert確認_正常系] - GetConsoleMode() が dummy_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetConsoleMode() から、元のコンソール モードを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetConsoleMode(_, _, _, dummy_handle, _))
        .WillOnce(DoAll(SetArgPointee<4>(orig_mode), Return(TRUE)));
    // [Pre-Assert確認_異常系] - SetConsoleMode() が dummy_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetConsoleMode() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetConsoleMode(_, _, _, dummy_handle, _)).WillOnce(Return(FALSE));

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_異常系] - handle_.raw_active が 0 であること。(SetConsoleMode() の失敗で raw モードが有効にならないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
}

// raw モード中の再入で二重に移行しないことの確認
TEST_F(promptWindowsTest, enter_raw_is_ignored_while_already_raw)
{
    // Arrange
    handle_.raw_active = 1; // [状態] - すでに raw モードとして扱う。

    // Pre-Assert

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - raw モード中に prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 1 であること。(raw モードの状態が変化しないことの確認)
    EXPECT_EQ(1, handle_.raw_active);

    // Cleanup
    handle_.raw_active = 0;
}

// raw モードでないときの復帰が何もしないことの確認
TEST_F(promptWindowsTest, leave_raw_is_ignored_when_not_raw)
{
    // Arrange
    handle_.raw_active = 0; // [状態] - raw モードでない状態とする。

    // Pre-Assert

    // Act
    prompt_platform_os_leave_raw(&handle_); // [手順] - prompt_platform_os_leave_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 0 であること。(raw モードの状態が変化しないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
}

// raw モードからの復帰時に保存済みのコンソール モードで復元されることの確認
TEST_F(promptWindowsTest, leave_raw_restores_mode)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    DWORD captured_mode = 0;
    handle_.raw_active = 1;
    handle_.stdin_handle = dummy_handle;
    handle_.orig_in_mode =
        ENABLE_PROCESSED_INPUT; // [状態] - raw モード中で、復元対象のモードを保持している状態にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - SetConsoleMode() が dummy_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetConsoleMode() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetConsoleMode(_, _, _, dummy_handle, _))
        .WillOnce(DoAll(SaveArg<4>(&captured_mode), Return(TRUE)));

    // Act
    prompt_platform_os_leave_raw(&handle_); // [手順] - prompt_platform_os_leave_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 0 であること。(raw モードが無効になったことの確認)
    EXPECT_EQ(0, handle_.raw_active);
    // [確認_正常系] - captured_mode が handle_.orig_in_mode と一致すること。
    EXPECT_EQ(handle_.orig_in_mode, captured_mode);
}

/*
 * prompt_platform_read_char
 */

// 標準入力から 1 バイトが読み取れることの確認
TEST_F(promptWindowsTest, read_char_returns_next_byte)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    char byte_value = 'A';
    handle_.stdin_handle = dummy_handle;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WaitForSingleObject() が dummy_handle、100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 100U)).WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - ReadConsoleW() が dummy_handle、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ReadConsoleW() から、出力バッファーへ 'A' を書き込み、読み取りバイト数に 1 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, dummy_handle, _, 1U, _, _))
        .WillOnce(
            [byte_value](const char *, int, const char *, HANDLE, LPVOID buffer, DWORD, LPDWORD bytes_read,
                         PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(buffer) = byte_value;
                *bytes_read = 1UL;
                return TRUE;
            });

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    EXPECT_EQ('A', actual_ret); // [確認_正常系] - prompt_platform_read_char() の戻り値が 'A' であること。
}

// 標準入力が閉じられた場合に EOF が返ることの確認
TEST_F(promptWindowsTest, read_char_returns_minus1_at_eof)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    handle_.stdin_handle = dummy_handle;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WaitForSingleObject() が dummy_handle、100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 100U)).WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_異常系] - ReadConsoleW() が dummy_handle、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ReadConsoleW() から、読み取りバイト数に 0 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, dummy_handle, _, 1U, _, _))
        .WillOnce(DoAll(SetArgPointee<6>(0UL), Return(TRUE)));

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    // [確認_異常系] - prompt_platform_read_char() の戻り値が -1 であること。(EOF であることの確認)
    EXPECT_EQ(-1, actual_ret);
}

// 入力がない場合に待機がタイムアウトしリサイズ チェック通知が返ることの確認
TEST_F(promptWindowsTest, read_char_returns_minus2_on_timeout)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    handle_.stdin_handle = dummy_handle;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WaitForSingleObject() が dummy_handle、100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 100U)).WillOnce(Return(WAIT_TIMEOUT));
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - ReadConsoleW() が呼び出されないこと。

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    // [確認_正常系] - prompt_platform_read_char() の戻り値が -2 であること。(リサイズ チェック用タイムアウトであることの確認)
    EXPECT_EQ(-2, actual_ret);
}

// 待機に失敗した場合に読み取り失敗が返ることの確認
TEST_F(promptWindowsTest, read_char_reports_wait_error)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    handle_.stdin_handle = dummy_handle;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WaitForSingleObject() が dummy_handle、100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から、WAIT_TIMEOUT でも WAIT_OBJECT_0 でもない WAIT_FAILED を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 100U)).WillOnce(Return(WAIT_FAILED));
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ReadConsoleW() が呼び出されないこと。

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    // [確認_異常系] - prompt_platform_read_char() の戻り値が PROMPT_PLATFORM_ERROR であること。(読み取り失敗であることの確認)
    EXPECT_EQ(PROMPT_PLATFORM_ERROR, actual_ret);
}

/*
 * prompt_platform_read_char_nb
 */

// 入力がある場合に 1 バイトが読み取れることの確認
TEST_F(promptWindowsTest, read_char_nb_returns_next_byte_when_available)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    char byte_value = 'B';
    handle_.stdin_handle = dummy_handle;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WaitForSingleObject() が dummy_handle、50 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 50U)).WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - WaitForSingleObject() が dummy_handle、100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 100U)).WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - ReadConsoleW() が dummy_handle、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ReadConsoleW() から、出力バッファーへ 'B' を書き込み、読み取りバイト数に 1 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, dummy_handle, _, 1U, _, _))
        .WillOnce(
            [byte_value](const char *, int, const char *, HANDLE, LPVOID buffer, DWORD, LPDWORD bytes_read,
                         PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(buffer) = byte_value;
                *bytes_read = 1UL;
                return TRUE;
            });

    // Act
    int actual_ret = prompt_platform_read_char_nb(&handle_); // [手順] - prompt_platform_read_char_nb() を呼び出す。

    // Assert
    EXPECT_EQ('B', actual_ret); // [確認_正常系] - prompt_platform_read_char_nb() の戻り値が 'B' であること。
}

// 入力がない場合にタイムアウトすることの確認
TEST_F(promptWindowsTest, read_char_nb_reports_timeout)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE dummy_handle = (HANDLE)0x1234;
    handle_.stdin_handle = dummy_handle;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WaitForSingleObject() が dummy_handle、50 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 50U)).WillOnce(Return(WAIT_TIMEOUT));
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, dummy_handle, 100U))
        .Times(
            0); // [Pre-Assert確認_異常系] - dummy_handle、100 を指定した WaitForSingleObject() の呼び出しがないこと。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - ReadConsoleW() が呼び出されないこと。

    // Act
    int actual_ret = prompt_platform_read_char_nb(&handle_); // [手順] - prompt_platform_read_char_nb() を呼び出す。

    // Assert
    // [確認_異常系] - prompt_platform_read_char_nb() の戻り値が PROMPT_PLATFORM_TIMEOUT であること。(50 ミリ秒待っても入力がないことの確認)
    EXPECT_EQ(PROMPT_PLATFORM_TIMEOUT, actual_ret);
}

// 出力端末の幅を取得し、取得失敗時は 80 桁を返すことの確認
TEST_F(promptWindowsTest, columns_use_console_window_and_fallback)
{
    // Arrange
    Mock_windows mock_windows;
    CONSOLE_SCREEN_BUFFER_INFO info = {};
    info.srWindow.Left = 10;
    info.srWindow.Right = 109;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 出力ハンドルを取得すること。
    // [Pre-Assert手順] - GetStdHandle() から (HANDLE)0x1234 を返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE)).WillRepeatedly(Return((HANDLE)0x1234));
    // [Pre-Assert確認_正常系] - サイズ取得を 3 回行うこと。
    // [Pre-Assert手順] - 正常値、失敗、逆順の座標を返す。
    EXPECT_CALL(mock_windows, GetConsoleScreenBufferInfo(_, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(info), Return(TRUE)))
        .WillOnce(Return(FALSE))
        .WillOnce(Invoke(
            [](const char *, int, const char *, HANDLE, CONSOLE_SCREEN_BUFFER_INFO *out)
            {
                out->srWindow.Left = 2;
                out->srWindow.Right = 1;
                return TRUE;
            }));
    // Act
    size_t columns = platform_columns();  // [手順] - 正常な端末幅を取得する。
    size_t fallback = platform_columns(); // [手順] - 取得失敗時の幅を取得する。
    size_t invalid = platform_columns();  // [手順] - 逆順の座標で幅を取得する。
    // Assert
    EXPECT_EQ(100U, columns); // [確認_正常系] - ウィンドウ幅が 100 桁であること。
    EXPECT_EQ(80U, fallback); // [確認_異常系] - 取得失敗時は 80 桁であること。
    EXPECT_EQ(80U, invalid);  // [確認_異常系] - 不正な座標では 80 桁であること。
}

#endif /* PLATFORM_WINDOWS */

#if defined(PLATFORM_WINDOWS)
// 不完全な UTF-8 の後続バイトを待機せずに取得することの確認
TEST_F(promptWindowsTest, reads_surrogate_pair_and_drains_utf8)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - UTF-16 の入力ごとに 1 回だけ待機すること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, _, 100U)).Times(2).WillRepeatedly(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - ReadConsoleW() が 2 回呼び出されること。
    // [Pre-Assert手順] - サロゲートペアを返す。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, 1U, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPVOID buf, DWORD, LPDWORD read, PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(buf) = 0xD83DU;
                *read = 1U;
                return TRUE;
            })
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPVOID buf, DWORD, LPDWORD read, PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(buf) = 0xDE00U;
                *read = 1U;
                return TRUE;
            });
    // Act
    int first = prompt_platform_read_char(&handle_);     // [手順] - UTF-8 の先頭を読む。
    int second = prompt_platform_read_char_nb(&handle_); // [手順] - バッファー内の続きを読む。
    int third = prompt_platform_read_char(&handle_);     // [手順] - 3 バイト目を読む。
    int fourth = prompt_platform_read_char(&handle_);    // [手順] - 4 バイト目を読む。
    // Assert
    EXPECT_EQ(0xF0, first);  // [確認_正常系] - 先頭を取得すること。
    EXPECT_EQ(0x9F, second); // [確認_正常系] - 2 バイト目を取得すること。
    EXPECT_EQ(0x98, third);  // [確認_正常系] - 3 バイト目を取得すること。
    EXPECT_EQ(0x80, fourth); // [確認_正常系] - 最終バイトを取得すること。
}
#endif
#if defined(PLATFORM_WINDOWS)
// ReadConsoleW mock が未注入時と既定動作で実 API へ委譲することの確認
TEST_F(promptWindowsTest, readconsole_mock_uses_real_delegate)
{
    // Arrange
    WCHAR character = 0;
    DWORD count = 0;
    // Pre-Assert
    // Act 1
    BOOL direct =
        mock_ReadConsoleW(__FILE__, __LINE__, __func__, INVALID_HANDLE_VALUE, &character, 1U, &count, nullptr);
    // [手順] - mock 未注入で無効ハンドルを渡す。
    // Assert 1
    EXPECT_FALSE(direct); // [確認_異常系] - 実 API が無効ハンドルを拒否すること。
    // Arrange 2
    NiceMock<Mock_windows> mock_windows;
    // Pre-Assert 2
    // Act 2
    BOOL injected =
        mock_ReadConsoleW(__FILE__, __LINE__, __func__, INVALID_HANDLE_VALUE, &character, 1U, &count, nullptr);
    // [手順] - 既定 delegate へ無効ハンドルを渡す。
    // Assert 2
    EXPECT_FALSE(injected); // [確認_異常系] - 既定動作でも実 API が無効ハンドルを拒否すること。
}
#endif
#if defined(PLATFORM_WINDOWS)
// 上位サロゲートの待機中にタイムアウトしても状態を失わないことの確認
TEST_F(promptWindowsTest, preserves_high_surrogate_across_timeout)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 2 コード単位の間でタイムアウトを受け付けること。
    // [Pre-Assert手順] - WaitForSingleObject() から 1 回目は WAIT_OBJECT_0、2 回目は WAIT_TIMEOUT、3 回目は WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, _, 100U))
        .WillOnce(Return(WAIT_OBJECT_0))
        .WillOnce(Return(WAIT_TIMEOUT))
        .WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - ReadConsoleW() が 2 回呼び出されること。
    // [Pre-Assert手順] - 上位・下位サロゲートを返す。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, 1U, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPVOID p, DWORD, LPDWORD n, PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(p) = 0xD83DU;
                *n = 1U;
                return TRUE;
            })
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPVOID p, DWORD, LPDWORD n, PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(p) = 0xDE00U;
                *n = 1U;
                return TRUE;
            });
    // Act 1
    int timeout = prompt_platform_read_char(&handle_); // [手順] - 上位サロゲートの後でタイムアウトする。
    // Assert 1
    EXPECT_EQ(-2, timeout);                                   // [確認_正常系] - タイムアウトを返すこと。
    EXPECT_EQ(0xD83DU, handle_.windows_input.high_surrogate); // [確認_正常系] - 上位サロゲートを保持すること。
    // Act 2
    int first = prompt_platform_read_char(&handle_); // [手順] - 続く下位サロゲートを受け取る。
    // Assert 2
    EXPECT_EQ(0xF0, first);                      // [確認_正常系] - 完成した UTF-8 の先頭を返すこと。
    EXPECT_EQ(4U, handle_.windows_input.len);    // [確認_正常系] - 4 バイトへ変換すること。
}

// 不正なサロゲートの直後に来た ASCII を消費し直すことの確認
TEST_F(promptWindowsTest, drains_deferred_unit_before_waiting)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_internal_prompt_edit_utf16_feed(&handle_.windows_input, 0xD800U);
    cplat_internal_prompt_edit_utf16_feed(&handle_.windows_input, 0x41U);
    handle_.windows_input.offset = handle_.windows_input.len;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 保留中の入力を待機せず処理すること。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - 保留中の入力より先にコンソールを読まないこと。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, _, _, _)).Times(0);
    // Act
    int actual = prompt_platform_read_char_nb(&handle_); // [手順] - 保留したコード単位を読む。
    // Assert
    EXPECT_EQ('A', actual);                                // [確認_正常系] - 後続文字を失わないこと。
    EXPECT_EQ(0U, handle_.windows_input.has_pending_unit); // [確認_正常系] - 保留状態を解除すること。
}

namespace
{

std::atomic<int> g_cancel_attempts{0};
std::atomic<int> g_not_found_returns{0};
std::atomic<int> g_cancel_true_returns{0};
std::atomic<HANDLE> g_cancel_target{nullptr};

template <typename Predicate> bool wait_until_ms(Predicate pred, const int timeout_ms)
{
    const int step_ms = 5;
    int elapsed_ms = 0;

    while (!pred() && elapsed_ms < timeout_ms)
    {
        Sleep(step_ms);
        elapsed_ms += step_ms;
    }

    return pred();
}

BOOL WINAPI fake_cancel_success_then_end(HANDLE thread_handle)
{
    g_cancel_target.store(thread_handle);
    g_cancel_attempts.fetch_add(1);
    g_cancel_true_returns.fetch_add(1);

    return TRUE;
}

BOOL WINAPI fake_cancel_not_found_then_succeeds(HANDLE thread_handle)
{
    g_cancel_target.store(thread_handle);

    if (g_cancel_attempts.fetch_add(1) == 0)
    {
        g_not_found_returns.fetch_add(1);
        SetLastError(ERROR_NOT_FOUND);

        return FALSE;
    }

    g_cancel_true_returns.fetch_add(1);

    return TRUE;
}

} // namespace

// CancelSynchronousIo による対象スレッド中止、ERROR_NOT_FOUND 再試行、完了通知待機と非アクティブ時の非呼び出しの確認
TEST_F(promptWindowsTest, stop_input_cancels_active_thread_waits_for_completion_and_retries_not_found)
{
    // Arrange
    // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    ASSERT_EQ(0, prompt_platform_init_cancelable(&handle_));
    g_cancel_attempts.store(0);
    g_not_found_returns.store(0);
    g_cancel_true_returns.store(0);
    g_cancel_target.store(nullptr);
    test_prompt_windows_set_cancel_sync_io_fn(fake_cancel_not_found_then_succeeds);

    // 入力区間に入る前は CancelSynchronousIo を呼ばずに完了すること (他の出力 I/O を誤って止めない)
    // [確認_正常系] - 入力区間に入る前の prompt_platform_stop_input() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, prompt_platform_stop_input(&handle_));
    // [確認_正常系] - g_cancel_attempts.load() の戻り値が 0 であること。(CancelSynchronousIo を呼ばないことの確認)
    EXPECT_EQ(0, g_cancel_attempts.load());
    // [確認_正常系] - 入力区間に入る前の prompt_platform_is_input_canceled() の戻り値が 1 であること。
    EXPECT_EQ(1, prompt_platform_is_input_canceled(&handle_));

    // 新規ハンドルで入力区間在籍中の ERROR_NOT_FOUND 再試行 -> TRUE -> end_sync_input で完了通知
    prompt_platform_context active_ctx = {};
    // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    ASSERT_EQ(0, prompt_platform_init_cancelable(&active_ctx));
    NiceMock<Mock_windows> mock_windows;
    HANDLE dup_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x4444U));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - DuplicateHandle() が THREAD_TERMINATE、FALSE、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、出力引数に dup_handle を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, THREAD_TERMINATE, FALSE, 0U))
        .WillOnce(DoAll(SetArgPointee<6>(dup_handle), Return(TRUE)));
    // [Pre-Assert確認_正常系] - CloseHandle() が dup_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, dup_handle)).WillOnce(Return(TRUE));

    // Act
    // [状態確認] - test_prompt_windows_begin_sync_input() の戻り値が 0 であること。
    ASSERT_EQ(0, test_prompt_windows_begin_sync_input(&active_ctx));
    std::atomic<int> stop_ret{CPLAT_ERR_UNKNOWN};
    std::atomic<bool> stop_done{false};
    std::thread stopper(
        [&]()
        {
            stop_ret.store(prompt_platform_stop_input(&active_ctx));
            stop_done.store(true);
        });

    // CancelSynchronousIo の初回の ERROR_NOT_FOUND (50 ms 再試行) と 2 回目の TRUE 到達を上限付きで待ってから終了通知する
    const bool reached = wait_until_ms([&]() { return g_cancel_true_returns.load() > 0 || stop_done.load(); }, 3000);

    // タイムアウト時も入力区間を必ず終了し、stopper スレッドを解放してから join する
    const int end_canceled = test_prompt_windows_end_sync_input(&active_ctx);
    stopper.join();
    test_prompt_windows_reset_cancel_sync_io_fn();

    // Assert
    EXPECT_TRUE(reached);                 // [確認_正常系] - reached が true であること。
    EXPECT_EQ(1, end_canceled);           // [確認_正常系] - end_canceled が 1 であること。
    EXPECT_EQ(CPLAT_OK, stop_ret.load()); // [確認_正常系] - stop_ret.load() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - g_cancel_target.load() の戻り値が dup_handle と一致すること。
    EXPECT_EQ(dup_handle, g_cancel_target.load());
    EXPECT_EQ(1, g_not_found_returns.load()); // [確認_正常系] - g_not_found_returns.load() の戻り値が 1 であること。
    // [確認_正常系] - g_cancel_true_returns.load() の戻り値が 1 以上であること。
    EXPECT_GE(g_cancel_true_returns.load(), 1);
    EXPECT_GE(g_cancel_attempts.load(), 2); // [確認_正常系] - g_cancel_attempts.load() の戻り値が 2 以上であること。

    // Cleanup
    prompt_platform_dispose(&active_ctx);
    prompt_platform_dispose(&handle_);
}

// CancelSynchronousIo が TRUE 後も input_active が継続する場合に 50 ms 待機後に再試行して終了することの確認
TEST_F(promptWindowsTest, stop_input_retries_cancel_when_input_stays_active_after_true)
{

    // Arrange
    prompt_platform_context retry_ctx = {};
    // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    ASSERT_EQ(0, prompt_platform_init_cancelable(&retry_ctx));
    g_cancel_attempts.store(0);
    g_not_found_returns.store(0);
    g_cancel_true_returns.store(0);
    g_cancel_target.store(nullptr);
    test_prompt_windows_set_cancel_sync_io_fn(fake_cancel_success_then_end);

    NiceMock<Mock_windows> mock_windows;
    HANDLE dup_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x4445U));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - DuplicateHandle() が THREAD_TERMINATE、FALSE、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、出力引数に dup_handle を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, THREAD_TERMINATE, FALSE, 0U))
        .WillOnce(DoAll(SetArgPointee<6>(dup_handle), Return(TRUE)));
    // [Pre-Assert確認_正常系] - CloseHandle() が dup_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, dup_handle)).WillOnce(Return(TRUE));

    // Act
    // [状態確認] - test_prompt_windows_begin_sync_input() の戻り値が 0 であること。
    ASSERT_EQ(0, test_prompt_windows_begin_sync_input(&retry_ctx));
    std::atomic<int> stop_ret{CPLAT_ERR_UNKNOWN};
    std::atomic<bool> stop_done{false};
    std::thread stopper(
        [&]()
        {
            stop_ret.store(prompt_platform_stop_input(&retry_ctx));
            stop_done.store(true);
        });

    // 1 回目の CancelSynchronousIo TRUE 後、input_active が残る間は 50 ms 待機後に 2 回目を再送すること
    const bool reached = wait_until_ms([&]() { return g_cancel_true_returns.load() >= 2 || stop_done.load(); }, 3000);

    // タイムアウト時も入力区間を必ず終了し、stopper スレッドを解放してから join する
    const int end_canceled = test_prompt_windows_end_sync_input(&retry_ctx);
    stopper.join();
    test_prompt_windows_reset_cancel_sync_io_fn();

    // Assert
    EXPECT_TRUE(reached);                 // [確認_正常系] - reached が true であること。
    EXPECT_EQ(1, end_canceled);           // [確認_正常系] - end_canceled が 1 であること。
    EXPECT_EQ(CPLAT_OK, stop_ret.load()); // [確認_正常系] - stop_ret.load() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - g_cancel_target.load() の戻り値が dup_handle と一致すること。
    EXPECT_EQ(dup_handle, g_cancel_target.load());
    // [確認_正常系] - g_cancel_true_returns.load() の戻り値が 2 以上であること。
    EXPECT_GE(g_cancel_true_returns.load(), 2);

    // Cleanup
    prompt_platform_dispose(&retry_ctx);
}

// 非 TTY の行入力でも別スレッドの stop_input 後に通常読取結果を上書きして CPLAT_ERR_CANCELED を返すことの確認
TEST_F(promptWindowsTest, read_line_prioritizes_cancel_over_normal_line_completion)
{

    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    ASSERT_EQ(0, prompt_platform_init_cancelable(&handle_));
    g_cancel_attempts.store(0);
    g_cancel_true_returns.store(0);
    g_cancel_target.store(nullptr);
    test_prompt_windows_set_cancel_sync_io_fn(fake_cancel_success_then_end);

    HANDLE dup_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x4446U));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - DuplicateHandle() が THREAD_TERMINATE、FALSE、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、出力引数に dup_handle を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, THREAD_TERMINATE, FALSE, 0U))
        .WillOnce(DoAll(SetArgPointee<6>(dup_handle), Return(TRUE)));
    // [Pre-Assert確認_正常系] - CloseHandle() が dup_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, dup_handle)).WillOnce(Return(TRUE));

    std::atomic<bool> in_line_read{false};
    std::atomic<int> stop_ret{CPLAT_ERR_UNKNOWN};
    std::thread stopper(
        [&]()
        {
            (void)wait_until_ms([&]() { return in_line_read.load(); }, 2000);
            stop_ret.store(prompt_platform_stop_input(&handle_));
        });

    bool saw_canceled = false;
    PromptTestLine buf(32U, "stale");
    // [Pre-Assert確認_正常系] - cplat_line_buffer_read() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_line_buffer_read() から、dst に "ok" を書き込んで CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_line_buffer_read(_, _, _, _))
        .WillOnce(Invoke(
            [this, &in_line_read, &saw_canceled](cplat_line_buffer *line, FILE *, size_t, cplat_error *) -> int
            {
                in_line_read.store(true);
                saw_canceled =
                    wait_until_ms([this]() { return prompt_platform_is_input_canceled(&handle_) != 0; }, 2000);
                char *dst = line->data;
                line->len = 2U;
                dst[0] = 'o';
                dst[1] = 'k';
                dst[2] = '\0';
                return CPLAT_OK;
            }));

    // Act
    const int read_ret = prompt_platform_read_line(&handle_, &buf, 32U);
    stopper.join();
    test_prompt_windows_reset_cancel_sync_io_fn();

    // Assert
    // [確認_異常系] - saw_canceled が true であること。(読み取り中に中止要求が通知されたことの確認)
    EXPECT_TRUE(saw_canceled);
    EXPECT_EQ(CPLAT_OK, stop_ret.load()); // [確認_正常系] - stop_ret.load() の戻り値が CPLAT_OK であること。
    // [確認_異常系] - prompt_platform_read_line() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, read_ret);
    EXPECT_STREQ("", buf.data); // [確認_異常系] - buf が "" であること。

    // Cleanup
    prompt_platform_dispose(&handle_);
}

// prompt_platform_get_size が正常値、失敗、0 行、無効ハンドルを 80x24 へ補正することの確認
TEST_F(promptWindowsTest, get_size_validates_dimensions_and_invalid_handle)
{
    // Arrange
    Mock_windows mock_windows;
    HANDLE out_handle = (HANDLE)0x1234;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_OUTPUT_HANDLE を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - 3 回まではダミー ハンドル、4 回目は INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE))
        .WillOnce(Return(out_handle))
        .WillOnce(Return(out_handle))
        .WillOnce(Return(out_handle))
        .WillOnce(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_正常系] - GetConsoleScreenBufferInfo() が out_handle を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - 120x40、FALSE、80x0 の順に返す。
    EXPECT_CALL(mock_windows, GetConsoleScreenBufferInfo(_, _, _, out_handle, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, PCONSOLE_SCREEN_BUFFER_INFO info)
            {
                *info = {};
                info->srWindow.Right = 119;
                info->srWindow.Bottom = 39;
                return TRUE;
            })
        .WillOnce(Return(FALSE))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, PCONSOLE_SCREEN_BUFFER_INFO info)
            {
                *info = {};
                info->srWindow.Right = 79;
                info->srWindow.Bottom = -1;
                return TRUE;
            });

    // Act
    int valid_cols = 0;
    int valid_rows = 0;
    int fail_cols = 0;
    int fail_rows = 0;
    int row_zero_cols = 0;
    int row_zero_rows = 0;
    int invalid_cols = 0;
    int invalid_rows = 0;
    prompt_platform_get_size(&valid_cols, &valid_rows);
    prompt_platform_get_size(&fail_cols, &fail_rows);
    prompt_platform_get_size(&row_zero_cols, &row_zero_rows);
    prompt_platform_get_size(&invalid_cols, &invalid_rows);

    // Assert
    EXPECT_EQ(120, valid_cols);   // [確認_正常系] - valid_cols が 120 であること。
    EXPECT_EQ(40, valid_rows);    // [確認_正常系] - valid_rows が 40 であること。
    EXPECT_EQ(80, fail_cols);     // [確認_異常系] - fail_cols が 80 であること。
    EXPECT_EQ(24, fail_rows);     // [確認_異常系] - fail_rows が 24 であること。
    EXPECT_EQ(80, row_zero_cols); // [確認_異常系] - row_zero_cols が 80 であること。
    EXPECT_EQ(24, row_zero_rows); // [確認_異常系] - row_zero_rows が 24 であること。
    EXPECT_EQ(80, invalid_cols);  // [確認_異常系] - invalid_cols が 80 であること。
    EXPECT_EQ(24, invalid_rows);  // [確認_異常系] - invalid_rows が 24 であること。
}

// ReadConsoleW から不正なサロゲートの後に来た文字を失わずに返すことの確認
TEST_F(promptWindowsTest, preserves_deferred_character_from_readconsole)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::string actual;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 2 コード単位だけを待機すること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, _, 100U)).Times(2).WillRepeatedly(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - ReadConsoleW() が 2 回呼び出されること。
    // [Pre-Assert手順] - 不正な上位サロゲートと 'A' を返す。
    EXPECT_CALL(mock_windows, ReadConsoleW(_, _, _, _, _, 1U, _, _))
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPVOID p, DWORD, LPDWORD n, PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(p) = 0xD800U;
                *n = 1U;
                return TRUE;
            })
        .WillOnce(
            [](const char *, int, const char *, HANDLE, LPVOID p, DWORD, LPDWORD n, PCONSOLE_READCONSOLE_CONTROL)
            {
                *static_cast<WCHAR *>(p) = L'A';
                *n = 1U;
                return TRUE;
            });

    // Act
    actual.push_back(static_cast<char>(prompt_platform_read_char(&handle_)));
    actual.push_back(static_cast<char>(prompt_platform_read_char_nb(&handle_)));
    actual.push_back(static_cast<char>(prompt_platform_read_char(&handle_)));
    actual.push_back(static_cast<char>(prompt_platform_read_char_nb(&handle_)));

    // Assert
    EXPECT_EQ("\xEF\xBF\xBD"
              "A",
              actual); // [確認_正常系] - 置換後にも後続文字を保持すること。
}
#endif
#if defined(PLATFORM_WINDOWS)
    #include <cplat/crt/stdio_internal.h>

// Windows の内部関数をテスト用に差し替え、引数を確認して mock へ渡す。
extern "C" int cplat_internal_line_buffer_read(cplat_line_buffer *line, FILE *stream, size_t max_size, int strip_bom,
                                               int count_line, cplat_error *detail)
{
    EXPECT_EQ(0, strip_bom);
    EXPECT_EQ(0, count_line);
    return cplat_line_buffer_read(line, stream, max_size, detail);
}
#endif
