#include <testfw.h>
#include "../promptTestLine.h"

#include <cstring>

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/prompt/pinned_prompt.h>
#include <cplat/prompt/prompt_platform.h>
#include <mock_cplat.h>
#include <mock_stdio.h>

#include "pinned_prompt.inject.h"
#include "pinnedPromptTestSupport.h"

using testing::_;
using testing::DoAll;
using testing::DoDefault;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::ReturnArg;
using testing::SetArrayArgument;
using testing::StrEq;

// ミューテックス無効状態とプロンプト確保失敗を処理することの確認
TEST(pinnedPromptCoverageTest, internal_state_handles_inactive_mutex_and_prompt_failure)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    NiceMock<Mock_cplat> mock_cplat;
    int null_prompt_result = 0;
    int allocation_result = 0;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_realloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_realloc(_, _, _)).WillOnce(Return(nullptr));

    // Act
    test_pinned_prompt_set_mutex_active(screen, 0);
    test_pinned_prompt_lock_and_unlock(
        screen); // [手順] - ミューテックス無効の状態で test_pinned_prompt_lock_and_unlock() を呼び出す。
    test_pinned_prompt_set_mutex_active(screen, 1);
    null_prompt_result = test_pinned_prompt_set_prompt(
        screen, nullptr); // [手順] - プロンプトに nullptr を指定して test_pinned_prompt_set_prompt() を呼び出す。
    allocation_result = test_pinned_prompt_set_prompt(
        screen,
        "prompt requiring allocation"); // [手順] - 再確保に失敗する長いプロンプトを指定して test_pinned_prompt_set_prompt() を呼び出す。

    // Assert
    // [確認_正常系] - nullptr のプロンプトに対する test_pinned_prompt_set_prompt() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, null_prompt_result);
    // [確認_異常系] - 再確保に失敗する長いプロンプトに対する test_pinned_prompt_set_prompt() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, allocation_result);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 表示範囲調整とレイアウトの最小・最大境界を処理することの確認
TEST(pinnedPromptCoverageTest, layout_and_view_cover_narrow_and_status_boundaries)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    int prompt_row = 0;
    int separator_row = 0;
    int main_bottom_row = 0;
    int show_top = 0;
    int show_bottom = 0;

    // Pre-Assert

    // Act
    int actual_ret_set_prompt = test_pinned_prompt_set_prompt(
        screen, "long-prompt"); // [手順] - 長いプロンプトを指定して test_pinned_prompt_set_prompt() を呼び出す。
    // [状態確認] - test_pinned_prompt_set_prompt() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_set_prompt);
    test_pinned_prompt_set_edit_line(screen, "abcdef");
    test_pinned_prompt_set_internal_state(screen, 1, 0, test_pinned_prompt_row_unset(), 1, 1, 1, 6U, 4U);
    test_pinned_prompt_set_cursor(screen, 2U);
    test_pinned_prompt_adjust_view(
        screen); // [手順] - カーソルが表示開始位置より前にある狭幅表示の状態で test_pinned_prompt_adjust_view() を呼び出す。
    size_t backward_view = test_pinned_prompt_view_start(screen);
    test_pinned_prompt_set_cursor(screen, 6U);
    test_pinned_prompt_adjust_view(
        screen); // [手順] - カーソルが表示列数を超える狭幅表示の状態で test_pinned_prompt_adjust_view() を呼び出す。
    size_t forward_view = test_pinned_prompt_view_start(screen);
    test_pinned_prompt_layout(
        screen, &prompt_row, &separator_row, &main_bottom_row, &show_top,
        &show_bottom); // [手順] - 行数 0 で上下ステータスを有効にした状態で test_pinned_prompt_layout() を呼び出す。
    int minimum_prompt_row = prompt_row;
    int minimum_separator_row = separator_row;
    int minimum_main_bottom_row = main_bottom_row;
    test_pinned_prompt_set_internal_state(screen, 80, 6, test_pinned_prompt_row_unset(), 1, 1, 1, 6U, forward_view);
    test_pinned_prompt_layout(
        screen, &prompt_row, &separator_row, &main_bottom_row, &show_top,
        &show_bottom); // [手順] - 上下ステータスを表示できる状態で test_pinned_prompt_layout() を呼び出す。

    // Assert
    // [確認_正常系] - 後退後の test_pinned_prompt_view_start() の戻り値が 2 であること。(表示開始位置がカーソル位置になったことの確認)
    EXPECT_EQ(2U, backward_view);
    // [確認_正常系] - 前方調整後の test_pinned_prompt_view_start() の戻り値が 2 より大きいこと。(狭幅表示で表示開始位置が前方へ移動したことの確認)
    EXPECT_GT(forward_view, 2U);
    EXPECT_EQ(1, minimum_prompt_row);      // [確認_正常系] - minimum_prompt_row が 1 であること。
    EXPECT_EQ(1, minimum_separator_row);   // [確認_正常系] - minimum_separator_row が 1 であること。
    EXPECT_EQ(1, minimum_main_bottom_row); // [確認_正常系] - minimum_main_bottom_row が 1 であること。
    EXPECT_EQ(1, show_top); // [確認_正常系] - show_top が 1 であること。(6 行では上部ステータスが表示されたことの確認)
    // [確認_正常系] - show_bottom が 1 であること。(6 行では下部ステータスが表示されたことの確認)
    EXPECT_EQ(1, show_bottom);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#if defined(PLATFORM_LINUX)

// 描画補助が非表示、狭幅、消去範囲の境界を処理することの確認
TEST(pinnedPromptCoverageTest, drawing_helpers_cover_hidden_narrow_and_clear_ranges)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_size(1, 2);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert
    // (端末サイズは PinnedPromptPlatformMock が 1x2 を返す)

    // Act
    test_pinned_prompt_render_state(screen, 1, 0, 1, 1, "prompt", "abcdef", "", "", "123", "456");
    test_pinned_prompt_render(
        screen);                     // [手順] - TTY でプロンプト非表示の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_hide(screen); // [手順] - TTY でプロンプト非表示の状態で test_pinned_prompt_hide() を呼び出す。
    test_pinned_prompt_finish(
        screen); // [手順] - TTY でプロンプト非表示の状態で test_pinned_prompt_finish() を呼び出す。
    test_pinned_prompt_render_state(screen, 1, 1, 1, 1, "prompt", "abcdef", "", "", "123", "456");
    test_pinned_prompt_render(
        screen); // [手順] - 1 列端末に長いプロンプトとステータスがある状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 1, 2, 0, 1, 1, 1, 6U, 0U);
    test_pinned_prompt_clear_control_area(
        screen,
        1); // [手順] - 前回領域が新しい領域より上にある状態で、行数 1 を指定して test_pinned_prompt_clear_control_area() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 1, 2, 5, 1, 1, 1, 6U, 0U);
    test_pinned_prompt_clear_control_area(
        screen, 5); // [手順] - 端末行数を超える行数 5 を指定して test_pinned_prompt_clear_control_area() を呼び出す。
    test_pinned_prompt_hide(screen);   // [手順] - プロンプト行を表示中の状態で test_pinned_prompt_hide() を呼び出す。
    test_pinned_prompt_finish(screen); // [手順] - プロンプトを表示中の状態で test_pinned_prompt_finish() を呼び出す。
    test_pinned_prompt_cleanup_terminal(
        screen); // [手順] - TTY の状態で test_pinned_prompt_cleanup_terminal() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(非表示、狭幅、消去範囲の各描画処理が完了したことの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#endif /* PLATFORM_LINUX */

// 履歴の容量拡張、上限循環、NULL 要素を処理することの確認
TEST(pinnedPromptCoverageTest, history_helpers_cover_capacity_and_null_entries)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert

    // Act
    test_pinned_prompt_history_null_inputs(
        screen); // [手順] - nullptr と空文字列を指定して test_pinned_prompt_history_null_inputs() を呼び出す。
    test_pinned_prompt_set_input_limits(screen, 3U, 4096U);
    int fill_result = test_pinned_prompt_history_fill(
        screen,
        4U); // [手順] - 履歴上限を超える件数の異なる入力を指定して test_pinned_prompt_history_fill() を呼び出す。
    test_pinned_prompt_history_null_entry_paths(
        screen); // [手順] - nullptr の履歴要素がある状態で test_pinned_prompt_history_null_entry_paths() を呼び出す。
    int context_result = 0;
    for (int line = 1; line <= 5; line++)
    {
        context_result |= test_pinned_prompt_history_failure_state(screen, "capacity.c", line);
    }
    int context_count = test_pinned_prompt_history_count(
        screen); // [手順] - 初期容量を超えて履歴コンテキストを生成した状態で test_pinned_prompt_history_count() を呼び出す。

    // Assert
    // [確認_正常系] - 履歴上限を超える入力に対する test_pinned_prompt_history_fill() の戻り値が 0 であること。
    EXPECT_EQ(0, fill_result);
    // [確認_正常系] - context_result が 0 であること。(履歴コンテキストの容量拡張が成功したことの確認)
    EXPECT_EQ(0, context_result);
    // [確認_正常系] - test_pinned_prompt_history_count() の戻り値が 7 であること。(初期容量を超えて生成した履歴コンテキスト数であることの確認)
    EXPECT_EQ(7, context_count);

    // Cleanup
    test_pinned_prompt_history_release_entries(screen);
    cplat_pinned_prompt_dispose(screen);
}

// 履歴コンテキストの各確保失敗を分類することの確認
TEST(pinnedPromptCoverageTest, history_context_reports_allocation_failures)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    NiceMock<Mock_cplat> mock_cplat;
    int realloc_failure = 0;
    int calloc_failure = 0;
    int malloc_failure = 0;

    // Pre-Assert
    // calloc.c: 配列確保は成功させる
    // [Pre-Assert確認_異常系] - cplat_realloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_realloc(_, _, _))
        .WillOnce(Return(nullptr)) // realloc.c: 配列確保失敗
        .WillOnce(Invoke(delegate_real_cplat_realloc));
    // malloc.c: 要素配列確保は成功させる
    // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr)) // calloc.c: 要素配列確保失敗
        .WillOnce(Invoke(delegate_real_cplat_calloc));
    // malloc.c: saved_line 確保失敗
    // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Invoke(delegate_real_cplat_malloc)) // calloc.c: saved_line 確保は成功 (calloc 失敗と対で必ず呼ばれる)
        .WillOnce(Return(nullptr));

    // Act
    realloc_failure = test_pinned_prompt_history_failure_state(
        screen, "realloc.c",
        1); // [手順] - 履歴コンテキスト配列の再確保が失敗する状態で test_pinned_prompt_history_failure_state() を呼び出す。
    calloc_failure = test_pinned_prompt_history_failure_state(
        screen, "calloc.c",
        2); // [手順] - 履歴要素配列の確保が失敗する状態で test_pinned_prompt_history_failure_state() を呼び出す。
    malloc_failure = test_pinned_prompt_history_failure_state(
        screen, "malloc.c",
        3); // [手順] - 履歴保存行の確保が失敗する状態で test_pinned_prompt_history_failure_state() を呼び出す。

    // Assert
    // [確認_異常系] - 履歴コンテキスト配列の再確保失敗時の test_pinned_prompt_history_failure_state() の戻り値が -1 であること。
    EXPECT_EQ(-1, realloc_failure);
    // [確認_異常系] - 履歴要素配列の確保失敗時の test_pinned_prompt_history_failure_state() の戻り値が -1 であること。
    EXPECT_EQ(-1, calloc_failure);
    // [確認_異常系] - 履歴保存行の確保失敗時の test_pinned_prompt_history_failure_state() の戻り値が -1 であること。
    EXPECT_EQ(-1, malloc_failure);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 入力編集が最大容量と確保失敗を処理することの確認
TEST(pinnedPromptCoverageTest, edit_helpers_preserve_text_when_capacity_is_exhausted)
{
    // Arrange
    cplat_pinned_prompt_options options = {};
    options.input.input_initial_size = 2U;
    options.input.input_max_size = 2U;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(&options); // [状態] - 指定オプションのハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert

    // Act
    test_pinned_prompt_set_edit_line(
        screen, "long"); // [手順] - 最大容量を超える編集行を指定して test_pinned_prompt_set_edit_line() を呼び出す。
    test_pinned_prompt_insert_byte(
        screen,
        'X'); // [手順] - 最大容量へ達した編集行に 1 バイトを指定して test_pinned_prompt_insert_byte() を呼び出す。
    test_pinned_prompt_set_cursor(screen, 0U);
    test_pinned_prompt_backspace(
        screen); // [手順] - カーソルが先頭にある状態で test_pinned_prompt_backspace() を呼び出す。

    // Assert
    // [確認_正常系] - test_pinned_prompt_edit_text() の戻り値が "l" であること。(最大容量内の先頭文字だけが保持されたことの確認)
    EXPECT_STREQ("l", test_pinned_prompt_edit_text(screen));
    // [確認_正常系] - test_pinned_prompt_edit_length() の戻り値が 1 であること。(編集行の長さが 1 のままであることの確認)
    EXPECT_EQ(1U, test_pinned_prompt_edit_length(screen));

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 書式バッファーの初回確保、書式処理、再確保の失敗を処理することの確認
TEST(pinnedPromptCoverageTest, format_helper_handles_allocation_and_format_failures)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_stdio> mock_stdio;
    const char long_text[300] = {};
    int malloc_failure = 0;
    int format_failure = 0;
    int realloc_failure = 0;

    // Pre-Assert
    // 2 回目: 初回確保は成功させる
    // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr)) // 1 回目: 初回確保失敗
        .WillOnce(Invoke(delegate_real_cplat_malloc));
    // 3 回目: fmt_cap(256) を超える長さを返し realloc を誘発する
    // [Pre-Assert確認_異常系] - vsnprintf() が 2 回呼び出されること。
    // [Pre-Assert手順] - vsnprintf() から 1 回目は -1、2 回目は 500 を返す。
    EXPECT_CALL(mock_stdio, vsnprintf(_, _, _, _, _, _))
        .WillOnce(Return(-1)) // 2 回目: 書式処理失敗
        .WillOnce(Return(500));
    // [Pre-Assert確認_異常系] - cplat_realloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_realloc(_, _, _)).WillOnce(Return(nullptr));

    // Act
    malloc_failure = test_pinned_prompt_format(
        screen, "%s",
        "x"); // [手順] - 書式バッファーの初回確保が失敗する状態で test_pinned_prompt_format() を呼び出す。
    format_failure = test_pinned_prompt_format(
        screen, "%s", "x"); // [手順] - 書式処理が失敗する状態で test_pinned_prompt_format() を呼び出す。
    realloc_failure = test_pinned_prompt_format(
        screen, "%s",
        long_text); // [手順] - 長い書式結果の再確保が失敗する状態で test_pinned_prompt_format() を呼び出す。

    // Assert
    // [確認_異常系] - 書式バッファーの初回確保失敗時の test_pinned_prompt_format() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, malloc_failure);
    // [確認_異常系] - 書式処理失敗時の test_pinned_prompt_format() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, format_failure);
    // [確認_異常系] - 書式バッファー再確保失敗時の test_pinned_prompt_format() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, realloc_failure);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// ハンドル生成が構造体、ロック、各文字列の確保失敗を処理することの確認
TEST(pinnedPromptCoverageTest, create_reports_each_resource_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    int allocation_call = 0;
    int failure_target = 1;
    cplat_pinned_prompt *calloc_failure = nullptr;
    cplat_pinned_prompt *lock_failure = nullptr;
    cplat_pinned_prompt *allocation_failures[6] = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Invoke(delegate_real_cplat_calloc));
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_create() から 1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(Invoke(delegate_real_cplat_local_lock_create));
    // [Pre-Assert確認_異常系] - cplat_malloc() が任意の回数呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から対象回は nullptr を返し、それ以外は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillRepeatedly(Invoke(
            [&allocation_call, &failure_target](size_t size)
            {
                allocation_call++;
                if (allocation_call == failure_target)
                {
                    return static_cast<void *>(nullptr);
                }
                return delegate_real_cplat_malloc(size);
            }));

    // Act
    calloc_failure = cplat_pinned_prompt_create(
        nullptr); // [手順] - ハンドル本体の確保が失敗する状態で cplat_pinned_prompt_create() を呼び出す。
    lock_failure = cplat_pinned_prompt_create(
        nullptr); // [手順] - ハンドルのロック生成が失敗する状態で cplat_pinned_prompt_create() を呼び出す。
    for (int index = 0; index < 6; index++)
    {
        allocation_call = 0;
        failure_target = index + 1;
        allocation_failures[index] = cplat_pinned_prompt_create(nullptr);
    }

    // Assert
    // [確認_異常系] - ハンドル本体の確保失敗時の cplat_pinned_prompt_create() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, calloc_failure);
    // [確認_異常系] - ロック生成失敗時の cplat_pinned_prompt_create() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, lock_failure);
    for (cplat_pinned_prompt *screen : allocation_failures)
    {
        // [確認_異常系 回数=6] - 各文字列バッファーの確保失敗時の cplat_pinned_prompt_create() の戻り値が nullptr であること。
        EXPECT_EQ(nullptr, screen);
    }

    // Cleanup
    cplat_pinned_prompt_dispose(nullptr);
}

#if defined(PLATFORM_LINUX)

// readline が引数、raw 移行、履歴、プロンプトの失敗を分類することの確認
TEST(pinnedPromptCoverageTest, readline_reports_setup_failures)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    PromptTestLine output(16U);
    int invalid_screen = 0;
    int invalid_buffer = 0;
    int raw_failure = 0;
    int history_failure = 0;
    int prompt_failure = 0;

    // Pre-Assert
    platform.set_raw_results(1, 0);
    platform.set_read_line_result(CPLAT_OK, "fallback");
    // 6 回目の readline: プロンプト文字列の再確保失敗
    // [Pre-Assert確認_異常系] - cplat_realloc() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から 1 回目と 3 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(platform.mock(), cplat_realloc(_, _, _))
        .WillOnce(Return(nullptr))                     // history-failure.c: 履歴コンテキスト配列確保失敗
        .WillOnce(Invoke(delegate_real_cplat_realloc)) // prompt-failure.c の事前生成: 配列確保は成功させる
        .WillOnce(Return(nullptr));

    // Act
    invalid_screen = cplat_pinned_prompt_readline_at(
        nullptr, &output, "", "invalid.c",
        1); // [手順] - ハンドルに nullptr を指定して cplat_pinned_prompt_readline_at() を呼び出す。
    invalid_buffer = cplat_pinned_prompt_readline_at(
        screen, nullptr, "", "invalid.c",
        2); // [手順] - 出力バッファーに nullptr を指定して cplat_pinned_prompt_readline_at() を呼び出す。
    test_pinned_prompt_set_tty(screen, 1);
    raw_failure = cplat_pinned_prompt_readline_at(
        screen, &output, "", "raw.c",
        4); // [手順] - raw モードへの移行が失敗する状態で cplat_pinned_prompt_readline_at() を呼び出す。
    platform.set_raw_results(0, 0);
    test_pinned_prompt_set_raw_active(screen, 1);
    history_failure = cplat_pinned_prompt_readline_at(
        screen, &output, "", "history-failure.c",
        5); // [手順] - 履歴コンテキストの確保が失敗する状態で cplat_pinned_prompt_readline_at() を呼び出す。
    int actual_ret_history_state = test_pinned_prompt_history_failure_state(
        screen, "prompt-failure.c",
        6); // [手順] - プロンプトの再確保に失敗する履歴状態を用意するために test_pinned_prompt_history_failure_state() を呼び出す。
    // [状態確認] - test_pinned_prompt_history_failure_state() の戻り値が 0 であること。
    ASSERT_EQ(0, actual_ret_history_state);
    platform.set_raw_results(0, 0);
    test_pinned_prompt_set_raw_active(screen, 1);
    prompt_failure = cplat_pinned_prompt_readline_at(
        screen, &output, "long prompt", "prompt-failure.c",
        6); // [手順] - プロンプトの再確保が失敗する状態で cplat_pinned_prompt_readline_at() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr ハンドルの cplat_pinned_prompt_readline_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_screen);
    // [確認_異常系] - nullptr 出力バッファーの cplat_pinned_prompt_readline_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_buffer);
    // [確認_異常系] - raw モード移行失敗時の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。(fallback 入力が成功したことの確認)
    EXPECT_EQ(CPLAT_OK, raw_failure);
    // [確認_異常系] - 履歴コンテキスト確保失敗時の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, history_failure);
    // [確認_異常系] - プロンプト再確保失敗時の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, prompt_failure);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// readline がクリア、移動、未知キー、領域の拡張、EOF を処理することの確認
TEST(pinnedPromptCoverageTest, readline_covers_remaining_key_actions)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    const unsigned char input[] = {'a',   'b', 0x1BU, '[', 'C',   0x1BU, '[',  'H', 0x1BU, '[', 'F', 0x7FU,
                                   0x1BU, '[', '3',   'x', 0x1BU, 0x01U, '\n', 'a', 'b',   'c', '\n'};
    platform.set_size(80, 24);
    platform.set_input_bytes(input, sizeof(input));
    platform.set_read_char_nb_timeout_at(10U);
    PromptTestLine first_output(8U);
    PromptTestLine short_output(2U);
    PromptTestLine eof_output(2U);

    // Pre-Assert
    // (10 回目の read_char_nb だけ PROMPT_PLATFORM_TIMEOUT を返し、それ以外は input を順に返す)

    // Act
    platform.set_raw_results(0, 0);
    test_pinned_prompt_set_raw_active(screen, 1);
    int first_result = cplat_pinned_prompt_readline_at(
        screen, &first_output, "", "keys.c",
        1); // [手順] - 右移動、Home、End、削除、クリア、未知キーを含む入力の状態で cplat_pinned_prompt_readline_at() を呼び出す。
    platform.set_raw_results(0, 0);
    test_pinned_prompt_set_raw_active(screen, 1);
    int short_result = cplat_pinned_prompt_readline_at(
        screen, &short_output, "", "keys.c",
        2); // [手順] - 出力バッファーより長い入力の状態で cplat_pinned_prompt_readline_at() を呼び出す。
    platform.set_raw_results(0, 0);
    test_pinned_prompt_set_raw_active(screen, 1);
    int eof_result = cplat_pinned_prompt_readline_at(
        screen, &eof_output, "", "keys.c",
        3); // [手順] - EOF を受信する状態で cplat_pinned_prompt_readline_at() を呼び出す。

    // Assert
    // [確認_正常系] - 残りのキー操作を含む cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, first_result);
    // [確認_正常系] - first_output が "" であること。(クリア後の確定入力が空文字列であることの確認)
    EXPECT_STREQ("", first_output.data);
    // [確認_正常系] - 長い入力の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, short_result);
    // [確認_正常系] - 領域を広げて入力全体を返すこと。
    EXPECT_STREQ("abc", short_output.data);
    // [確認_正常系] - EOF を受信した cplat_pinned_prompt_readline_at() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, eof_result);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#endif /* PLATFORM_LINUX */

// TTY 書き込みと printf の失敗経路を分類することの確認
TEST(pinnedPromptCoverageTest, tty_write_and_printf_cover_empty_short_and_failure_paths)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    NiceMock<Mock_stdio> mock_stdio;
    NiceMock<Mock_cplat> mock_cplat;
    const char data[] = "abc";
    size_t written = 0U;

    // Pre-Assert
    // write_failure: 1 バイト書き込みに対し 0 バイト (完全な書き込み失敗)
    // [Pre-Assert確認_異常系] - fwrite() が 2 回呼び出されること。
    // [Pre-Assert手順] - fwrite() から 1 回目は 2 バイト、2 回目は 0 バイトを返す。
    EXPECT_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _))
        .WillOnce(Return(2U)) // short_result: 3 バイト書き込みに対し 2 バイトの短い書き込み
        .WillOnce(Return(0U));
    // write_failure: 書式長計算 (needed=1) は成功させる
    // [Pre-Assert確認_異常系] - vsnprintf() が 3 回呼び出されること。
    // [Pre-Assert手順] - vsnprintf() から 1 回目は -1、以降は 1 を返す。出力書き込みは cplat_vsnprintf() へ委譲する。
    EXPECT_CALL(mock_stdio, vsnprintf(_, _, _, _, _, _))
        .WillOnce(Return(-1)) // format_failure: 書式長計算そのものを失敗させる
        .WillOnce(Return(1))  // malloc_failure: 書式長計算 (needed=1) は成功させる
        .WillOnce(Return(1));
    // write_failure: 出力バッファー確保は成功させる
    // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr)) // malloc_failure: 出力バッファー確保失敗
        .WillOnce(Invoke(delegate_real_cplat_malloc));

    // Act
    int empty_result = cplat_pinned_prompt_write(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, nullptr, 0U,
        nullptr); // [手順] - TTY でサイズ 0 を指定して cplat_pinned_prompt_write() を呼び出す。
    int short_result = cplat_pinned_prompt_write(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, data, 3U,
        &written); // [手順] - TTY で短い書き込みになる状態で cplat_pinned_prompt_write() を呼び出す。
    int format_failure = cplat_pinned_prompt_printf(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, "%s",
        "x"); // [手順] - 書式長の計算が失敗する状態で cplat_pinned_prompt_printf() を呼び出す。
    int malloc_failure = cplat_pinned_prompt_printf(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, "%s",
        "x"); // [手順] - 出力バッファーの確保が失敗する状態で cplat_pinned_prompt_printf() を呼び出す。
    int write_failure = cplat_pinned_prompt_printf(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, "%s",
        "x"); // [手順] - 内部の書き込みが失敗する状態で cplat_pinned_prompt_printf() を呼び出す。

    // Assert
    // [確認_正常系] - サイズ 0 の cplat_pinned_prompt_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, empty_result);
    // [確認_異常系] - 短い書き込みの cplat_pinned_prompt_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, short_result);
    EXPECT_EQ(2U, written); // [確認_異常系] - written が 2 であること。(TTY の短い書き込みバイト数であることの確認)
    // [確認_異常系] - 書式長計算失敗時の cplat_pinned_prompt_printf() の戻り値が -1 であること。
    EXPECT_EQ(-1, format_failure);
    // [確認_異常系] - 出力バッファー確保失敗時の cplat_pinned_prompt_printf() の戻り値が -1 であること。
    EXPECT_EQ(-1, malloc_failure);
    // [確認_異常系] - 内部書き込み失敗時の cplat_pinned_prompt_printf() の戻り値が -1 であること。
    EXPECT_EQ(-1, write_failure);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// ステータスの無効化、有効化、再確保失敗を分類することの確認
TEST(pinnedPromptCoverageTest, status_apis_cover_toggle_and_allocation_failure)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_realloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_realloc(_, _, _)).WillOnce(Return(nullptr)).WillOnce(Return(nullptr));

    // Act
    int top_disable = cplat_pinned_prompt_status_enable(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP,
        0); // [手順] - 上部ステータスを無効にする指定で cplat_pinned_prompt_status_enable() を呼び出す。
    int bottom_enable = cplat_pinned_prompt_status_enable(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_BOTTOM,
        1); // [手順] - 下部ステータスを有効にする指定で cplat_pinned_prompt_status_enable() を呼び出す。
    int direct_failure = test_pinned_prompt_set_status_content(
        screen,
        "long status"); // [手順] - ステータス内容の再確保が失敗する状態で test_pinned_prompt_set_status_content() を呼び出す。
    int public_failure = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP, CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT,
        "long status"); // [手順] - ステータス内容の再確保が失敗する状態で cplat_pinned_prompt_status_set() を呼び出す。

    // Assert
    // [確認_正常系] - 上部ステータスを無効にした cplat_pinned_prompt_status_enable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, top_disable);
    // [確認_正常系] - 下部ステータスを有効にした cplat_pinned_prompt_status_enable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, bottom_enable);
    // [確認_異常系] - 直接のステータス再確保失敗時の test_pinned_prompt_set_status_content() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, direct_failure);
    // [確認_異常系] - 公開 API の cplat_pinned_prompt_status_set() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, public_failure);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#if defined(PLATFORM_LINUX)

// CSI の default 枝が未知シーケンスを UNKNOWN に分類することの確認
TEST(pinnedPromptCoverageTest, read_key_classifies_unknown_csi_default)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    const unsigned char input[] = {0x1BU, '[', '2', 0x1BU, '[', '4', 'x'};
    platform.set_input_bytes(input, sizeof(input));
    int ch = -1;
    int key = TEST_PINNED_PROMPT_KEY_CHAR;
    int four_key = TEST_PINNED_PROMPT_KEY_CHAR;

    // Pre-Assert
    // (入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - ESC [ 2 の未知 CSI を読み取る状態で test_pinned_prompt_read_key() を呼び出す。
    four_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - ESC [ 4 x の不正終端を読み取る状態で test_pinned_prompt_read_key() を呼び出す。

    // Assert
    // [確認_異常系] - ESC [ 2 に対する test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, key);
    // [確認_異常系] - ESC [ 4 x に対する test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, four_key);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// CR、BS、空ステータス、幅不足のステータス行を処理することの確認
TEST(pinnedPromptCoverageTest, read_key_and_status_cover_remaining_conditions)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    const unsigned char input[] = {'\r', 0x08U, 0x1BU, '[', '3', 'x'};
    platform.set_size(80, 24);
    platform.set_input_bytes(input, sizeof(input));
    int ch = -1;
    int cr_key = TEST_PINNED_PROMPT_KEY_CHAR;
    int bs_key = TEST_PINNED_PROMPT_KEY_CHAR;
    int three_key = TEST_PINNED_PROMPT_KEY_CHAR;

    // Pre-Assert
    // (端末サイズと入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    cr_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - CR を読み取る状態で test_pinned_prompt_read_key() を呼び出す。
    bs_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - BS を読み取る状態で test_pinned_prompt_read_key() を呼び出す。
    three_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - ESC [ 3 x を読み取る状態で test_pinned_prompt_read_key() を呼び出す。
    test_pinned_prompt_render_state(screen, 1, 1, 1, 1, "p", "e", "", "RIGHT", "LEFT", "");
    test_pinned_prompt_render(
        screen); // [手順] - 空の左ステータスと右ステータスがある 80 列の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 80, 24, 24, 1, 1, 1, 0U, 0U);
    test_pinned_prompt_cleanup_terminal(
        screen); // [手順] - main_bottom が行数と同じ端末の状態で test_pinned_prompt_cleanup_terminal() を呼び出す。

    // Assert
    // [確認_正常系] - CR に対する test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_ENTER であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_ENTER, cr_key);
    // [確認_正常系] - BS に対する test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_BACKSPACE であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_BACKSPACE, bs_key);
    // [確認_異常系] - ESC [ 3 x に対する test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, three_key);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 残っている複合条件をステータス、履歴、破棄、書き込みで充足することの確認
TEST(pinnedPromptCoverageTest, remaining_conditions_cover_null_status_history_and_write)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    size_t written = 99U;
    int write_null_out = CPLAT_OK;
    int write_with_out = CPLAT_OK;
    const char payload[] = "xy";

    test_pinned_prompt_set_internal_state(screen, 80, 24, 1, 1, 1, 1, 0U, 0U);

    // Pre-Assert

    // Act
    test_pinned_prompt_render_status(
        screen, 1, nullptr,
        nullptr); // [手順] - 左右とも nullptr を指定して test_pinned_prompt_render_status() を呼び出す。
    test_pinned_prompt_render_status(
        screen, 1, "", "RIGHT"); // [手順] - 空の左と非空の右を指定して test_pinned_prompt_render_status() を呼び出す。
    test_pinned_prompt_render_status(
        screen, 1, "LEFT",
        nullptr); // [手順] - 非空の左と nullptr の右を指定して test_pinned_prompt_render_status() を呼び出す。
    test_pinned_prompt_render_status(
        screen, 1, "LEFT", ""); // [手順] - 非空の左と空の右を指定して test_pinned_prompt_render_status() を呼び出す。
    test_pinned_prompt_set_status_dirty(screen, 1);
    test_pinned_prompt_set_internal_state(screen, 80, 2, 1, 1, 1, 1, 0U, 0U);
    test_pinned_prompt_render(
        screen); // [手順] - ステータス有効だが表示できない低さの状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_tty(screen, 0);
    test_pinned_prompt_hide(screen);   // [手順] - 非 TTY の状態で test_pinned_prompt_hide() を呼び出す。
    test_pinned_prompt_finish(screen); // [手順] - 非 TTY の状態で test_pinned_prompt_finish() を呼び出す。
    test_pinned_prompt_set_tty(screen, 1);
    test_pinned_prompt_set_internal_state(screen, 80, 24, 10, 1, 0, 0, 0U, 0U);
    test_pinned_prompt_cleanup_terminal(
        screen); // [手順] - main_bottom が行数より小さい端末の状態で test_pinned_prompt_cleanup_terminal() を呼び出す。
    test_pinned_prompt_set_edit_line(
        screen, nullptr); // [手順] - 行に nullptr を指定して test_pinned_prompt_set_edit_line() を呼び出す。
    test_pinned_prompt_history_next_null(
        screen); // [手順] - 履歴コンテキストに nullptr を指定して test_pinned_prompt_history_next_null() を呼び出す。
    test_pinned_prompt_set_input_limits(screen, 4U, 4096U);
    test_pinned_prompt_history_next_null_entry(
        screen); // [手順] - nullptr の履歴要素がある状態で test_pinned_prompt_history_next_null_entry() を呼び出す。
    test_pinned_prompt_set_input_limits(screen, 2U, 4096U);
    (void)test_pinned_prompt_history_fill(screen, 1U);
    test_pinned_prompt_set_tty(screen, 0);
    write_null_out = cplat_pinned_prompt_write(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, payload, sizeof(payload) - 1U,
        nullptr); // [手順] - written_out に nullptr を指定して cplat_pinned_prompt_write() を呼び出す。
    write_with_out =
        cplat_pinned_prompt_write(screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, payload, sizeof(payload) - 1U,
                                  &written); // [手順] - written_out を指定して cplat_pinned_prompt_write() を呼び出す。
    test_pinned_prompt_destroy_mutex(screen);
    cplat_pinned_prompt_dispose(
        screen); // [手順] - mutex を先に破棄したハンドルを指定して cplat_pinned_prompt_dispose() を呼び出す。
    screen = nullptr;

    // Assert
    // [確認_正常系] - written_out が nullptr のときの cplat_pinned_prompt_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, write_null_out);
    // [確認_正常系] - written_out 付きの cplat_pinned_prompt_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, write_with_out);
}

// ステータス幅不足、低画面、履歴の nullptr 要素、malloc 失敗を充足することの確認
TEST(pinnedPromptCoverageTest, remaining_five_branches)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert

    // Act
    test_pinned_prompt_set_internal_state(screen, 2, 24, 1, 1, 0, 0, 0U, 0U);
    test_pinned_prompt_render_status(
        screen, 1, "AB",
        "CD"); // [手順] - 2 列画面で左右とも幅 2 のステータスを指定して test_pinned_prompt_render_status() を呼び出す。
    test_pinned_prompt_set_status_dirty(screen, 1);
    test_pinned_prompt_set_internal_state(screen, 80, 2, 1, 1, 0, 1, 0U, 0U);
    test_pinned_prompt_render(
        screen); // [手順] - 下部ステータスだけ有効な 2 行画面の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 80, 1, 1, 1, 0, 0, 0U, 0U);
    test_pinned_prompt_cleanup_terminal(
        screen); // [手順] - 1 行画面の状態で test_pinned_prompt_cleanup_terminal() を呼び出す。
    test_pinned_prompt_set_input_limits(screen, 4U, 4096U);
    test_pinned_prompt_history_add_after_null_last(
        screen); // [手順] - 直前要素が nullptr の履歴の状態で test_pinned_prompt_history_add_after_null_last() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(描画と直前要素 nullptr の履歴追加が完了したことの確認)

    // Arrange_2
    {
        NiceMock<Mock_cplat> mock_cplat;

        // Pre-Assert_2
        // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。
        EXPECT_CALL(mock_cplat, cplat_malloc(_))
            .WillOnce(Return(nullptr))
            .WillRepeatedly(Invoke(delegate_real_cplat_malloc));

        // Act_2
        test_pinned_prompt_history_add_after_null_last(
            screen); // [手順] - malloc が失敗する状態で test_pinned_prompt_history_add_after_null_last() を呼び出す。
    }

    // Assert_2
    SUCCEED(); // [確認_異常系] - SUCCEED() に到達すること。(malloc 失敗時の履歴追加が安全に完了したことの確認)

    // Cleanup
    test_pinned_prompt_history_release_entries(screen);
    cplat_pinned_prompt_dispose(screen);
}

#endif /* PLATFORM_LINUX */

// 書式バッファーの再確保成功が新しい容量へ差し替わることの確認
TEST(pinnedPromptCoverageTest, format_helper_grows_buffer_when_realloc_succeeds)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_stdio> mock_stdio;
    char long_text[300];
    int grow_result = -1;

    memset(long_text, 'x', sizeof(long_text) - 1U);
    long_text[sizeof(long_text) - 1U] = '\0';

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_realloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から、新しいバッファーを返す。
    EXPECT_CALL(mock_cplat, cplat_realloc(_, _, _)).WillOnce(Invoke(delegate_real_cplat_realloc));
    // [Pre-Assert確認_正常系] - vsnprintf() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - vsnprintf() から 2 回目は 500 を返し、それ以外は libc の処理へ委譲する。
    EXPECT_CALL(mock_stdio, vsnprintf(_, _, _, _, _, _))
        .WillOnce(DoDefault())
        .WillOnce(Return(500))
        .WillRepeatedly(DoDefault());

    // Act
    int actual_ret_format = test_pinned_prompt_format(
        screen, "%s", "x"); // [手順] - 短い書式を指定して test_pinned_prompt_format() を呼び出す。
    // [確認_正常系] - 短い書式の test_pinned_prompt_format() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_format);
    grow_result = test_pinned_prompt_format(
        screen, "%s", long_text); // [手順] - 長い書式結果になる書式を指定して test_pinned_prompt_format() を呼び出す。

    // Assert
    // [確認_正常系] - 長い書式の test_pinned_prompt_format() の戻り値が CPLAT_OK であること。(書式バッファーの再確保に成功したことの確認)
    EXPECT_EQ(CPLAT_OK, grow_result);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 書式バッファー確保失敗時に readline_fmt が空プロンプトへフォールバックすることの確認
TEST(pinnedPromptCoverageTest, readline_fmt_uses_empty_prompt_when_format_allocation_fails)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine output(16U);
    int readline_result = CPLAT_ERR_UNKNOWN;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(platform.mock(), cplat_malloc(_)).WillOnce(Return(nullptr));
    platform.set_read_line_result(CPLAT_OK, "ok");

    // Act
    readline_result = cplat_pinned_prompt_readline_fmt(
        screen, &output, "%s",
        "prompt"); // [手順] - 書式バッファーの確保が失敗する状態で cplat_pinned_prompt_readline_fmt() を呼び出す。

    // Assert
    // [確認_異常系] - format 失敗後の cplat_pinned_prompt_readline_fmt() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, readline_result);
    // [確認_異常系] - output が "ok" であること。(format 失敗後に空プロンプトで入力を受け取ったことの確認)
    EXPECT_STREQ("ok", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 前回行が未設定かつ 10002 行以上の端末で、現在の main_bottom_row を基準に制御領域を消去することの確認
TEST(pinnedPromptCoverageTest, clear_control_area_uses_current_row_when_previous_row_is_unset)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    NiceMock<Mock_stdio> mock_stdio;
    test_pinned_prompt_set_internal_state(screen, 80, 10002, test_pinned_prompt_row_unset(), 1, 0, 0, 0U, 0U);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 10001 行目から消去する制御シーケンスを指定して printf() が 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio, printf(_, _, _, StrEq("\033[10001;1H\033[J"))).WillOnce(Return(0));

    // Act
    test_pinned_prompt_clear_control_area(
        screen,
        10000); // [手順] - main_bottom_row に 10000 を指定して test_pinned_prompt_clear_control_area() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(未設定の前回行が 10000 より小さくならず、10001 行目から消去されたことの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 書式バッファー再確保失敗時に空プロンプトで入力を続けることの確認
TEST(pinnedPromptCoverageTest, readline_fmt_uses_empty_prompt_when_format_reallocation_fails)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    platform.set_raw_results(0, 0);
    const int inputs[] = {'a', '\n', 'b', '\n'};
    platform.set_input_results(inputs, 4U);
    PromptTestLine first_output(16U);
    PromptTestLine second_output(16U);
    std::string long_prompt(300U, 'p');

    // [状態確認] - 1 回目の呼び出しで書式バッファーと履歴コンテキストを確保したこと。
    ASSERT_EQ(CPLAT_OK, cplat_pinned_prompt_readline_fmt_at(screen, &first_output, "fmt-realloc.c",
                                                            1, "%s", "init"));

    NiceMock<Mock_stdio> mock_stdio;
    ON_CALL(mock_stdio, printf(_, _, _, _))
        .WillByDefault(Return(0)); // [状態] - printf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _))
        .WillByDefault(ReturnArg<5>()); // [状態] - fwrite() から要素数を返すように既定動作を設定する。
    ON_CALL(mock_stdio, fflush(_, _, _, _))
        .WillByDefault(Return(0)); // [状態] - fflush() から 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_realloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から nullptr を返す。
    EXPECT_CALL(platform.mock(), cplat_realloc(_, _, _)).WillOnce(Return(nullptr));

    // Act
    int result = cplat_pinned_prompt_readline_fmt_at(
        screen, &second_output, "fmt-realloc.c", 1, "%s",
        long_prompt
            .c_str()); // [手順] - 300 文字の書式結果で再確保が失敗する状態で cplat_pinned_prompt_readline_fmt_at() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);           // [確認_異常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("b", second_output.data); // [確認_異常系] - second_output が "b" であること。
    // [確認_異常系] - 保持しているプロンプト文字列が空文字列 "" であること。
    EXPECT_STREQ("", test_pinned_prompt_prompt_text(screen));

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 書式化失敗時に空プロンプトで入力を続けることの確認
TEST(pinnedPromptCoverageTest, readline_fmt_uses_empty_prompt_when_formatting_fails)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    platform.set_raw_results(0, 0);
    const int inputs[] = {'o', 'k', '\n'};
    platform.set_input_results(inputs, 3U);
    PromptTestLine output(16U);
    NiceMock<Mock_stdio> mock_stdio;
    ON_CALL(mock_stdio, printf(_, _, _, _))
        .WillByDefault(Return(0)); // [状態] - printf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _))
        .WillByDefault(ReturnArg<5>()); // [状態] - fwrite() から要素数を返すように既定動作を設定する。
    ON_CALL(mock_stdio, fflush(_, _, _, _))
        .WillByDefault(Return(0)); // [状態] - fflush() から 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - vsnprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - vsnprintf() から -1 を返す。
    EXPECT_CALL(mock_stdio, vsnprintf(_, _, _, _, _, _)).WillOnce(Return(-1));

    // Act
    int result = cplat_pinned_prompt_readline_fmt_at(
        screen, &output, "fmt-error.c", 1, "%s",
        "prompt"); // [手順] - vsnprintf() が -1 を返す状態で cplat_pinned_prompt_readline_fmt_at() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);     // [確認_異常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ok", output.data); // [確認_異常系] - output が "ok" であること。
    // [確認_異常系] - 保持しているプロンプト文字列が空文字列 "" であること。
    EXPECT_STREQ("", test_pinned_prompt_prompt_text(screen));

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#if defined(PLATFORM_LINUX)
// 低い端末では下部ステータス表示条件が偽になり、1 行では scroll region を付けないことの確認
TEST(pinnedPromptCoverageTest, render_and_prepare_output_cover_hidden_bottom_status_and_full_height)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1); // [状態] - ハンドルを TTY とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - prompt_platform_get_size() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - prompt_platform_get_size() から 1 回目は列数 80、行数 2 を設定して戻り、以降は列数 80、行数 1 を設定して戻る。
    EXPECT_CALL(platform.mock(), prompt_platform_get_size(_, _))
        .WillOnce(
            [](int *cols_out, int *rows_out)
            {
                *cols_out = 80;
                *rows_out = 2;
            })
        .WillRepeatedly(
            [](int *cols_out, int *rows_out)
            {
                *cols_out = 80;
                *rows_out = 1;
            });

    // Act
    test_pinned_prompt_set_status_dirty(screen, 1);
    test_pinned_prompt_set_internal_state(screen, 80, 2, 1, 1, 0, 1, 0U, 0U);
    test_pinned_prompt_render(
        screen); // [手順] - 下部ステータスだけ有効な 2 行端末の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 80, 1, 1, 1, 0, 0, 0U, 0U);
    test_pinned_prompt_prepare_output(
        screen); // [手順] - 1 行端末の状態で test_pinned_prompt_prepare_output() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(2 行描画と 1 行の出力準備が完了したことの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}
#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)

// 低い端末では下部ステータス表示条件が偽になり、1 行では scroll region を付けないことの確認
TEST(pinnedPromptCoverageTest, render_and_prepare_output_cover_hidden_bottom_status_and_full_height_on_windows)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1); // [状態] - ハンドルを TTY とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - prompt_platform_get_size() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - prompt_platform_get_size() から 1 回目は列数 80、行数 2 を設定して戻り、以降は列数 80、行数 1 を設定して戻る。
    EXPECT_CALL(platform.mock(), prompt_platform_get_size(_, _))
        .WillOnce(
            [](int *cols_out, int *rows_out)
            {
                *cols_out = 80;
                *rows_out = 2;
            })
        .WillRepeatedly(
            [](int *cols_out, int *rows_out)
            {
                *cols_out = 80;
                *rows_out = 1;
            });

    // Act
    test_pinned_prompt_set_status_dirty(screen, 1);
    test_pinned_prompt_set_internal_state(screen, 80, 2, 1, 1, 0, 1, 0U, 0U);
    test_pinned_prompt_render(
        screen); // [手順] - 下部ステータスだけ有効な 2 行端末の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 80, 1, 1, 1, 0, 0, 0U, 0U);
    test_pinned_prompt_prepare_output(
        screen); // [手順] - 1 行端末の状態で test_pinned_prompt_prepare_output() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(2 行描画と 1 行の出力準備が完了したことの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 描画補助が非表示、狭幅、消去範囲の境界を処理することの確認
TEST(pinnedPromptCoverageTest, drawing_helpers_cover_hidden_narrow_and_clear_ranges_on_windows)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_size(1, 2);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert
    // (端末サイズは PinnedPromptPlatformMock が 1x2 を返す)

    // Act
    test_pinned_prompt_render_state(screen, 1, 0, 1, 1, "prompt", "abcdef", "", "", "123", "456");
    test_pinned_prompt_render(
        screen);                     // [手順] - TTY でプロンプト非表示の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_hide(screen); // [手順] - TTY でプロンプト非表示の状態で test_pinned_prompt_hide() を呼び出す。
    test_pinned_prompt_finish(
        screen); // [手順] - TTY でプロンプト非表示の状態で test_pinned_prompt_finish() を呼び出す。
    test_pinned_prompt_render_state(screen, 1, 1, 1, 1, "prompt", "abcdef", "", "", "123", "456");
    test_pinned_prompt_render(
        screen); // [手順] - 1 列端末に長いプロンプトとステータスがある状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 1, 2, 0, 1, 1, 1, 6U, 0U);
    test_pinned_prompt_clear_control_area(
        screen,
        1); // [手順] - 前回領域が新しい領域より上にある状態で、行数 1 を指定して test_pinned_prompt_clear_control_area() を呼び出す。
    test_pinned_prompt_set_internal_state(screen, 1, 2, 5, 1, 1, 1, 6U, 0U);
    test_pinned_prompt_clear_control_area(
        screen, 5); // [手順] - 端末行数を超える行数 5 を指定して test_pinned_prompt_clear_control_area() を呼び出す。
    test_pinned_prompt_hide(screen);   // [手順] - プロンプト行を表示中の状態で test_pinned_prompt_hide() を呼び出す。
    test_pinned_prompt_finish(screen); // [手順] - プロンプトを表示中の状態で test_pinned_prompt_finish() を呼び出す。
    test_pinned_prompt_cleanup_terminal(
        screen); // [手順] - TTY の状態で test_pinned_prompt_cleanup_terminal() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(非表示、狭幅、消去範囲の各描画処理が完了したことの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#endif /* PLATFORM_WINDOWS */
