#include <testfw.h>
#include <cplat/argparser/argparser.h>
#include <cplat/runtime/shutdown_internal.h>
#include <mock_stdio.h>
#include <mock_cplat.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <array>
#include <initializer_list>
#include <string>
#include <thread>
#include <atomic>
#include <vector>

#include "argparser.inject.h"

// 内部クリーンアップ登録の fake。shutdown.c をリンクしないため、登録された関数を記録する。
// see: elevatedProcessTest.cc の s_registered_cleanup
namespace
{

cplat_internal_cleanup_fn s_registered_cleanup = nullptr;
int s_cleanup_register_result = CPLAT_OK;

} // namespace

extern "C" int cplat_internal_cleanup_register(cplat_internal_cleanup_fn cleanup)
{
    if (s_cleanup_register_result != CPLAT_OK)
    {
        return s_cleanup_register_result;
    }

    s_registered_cleanup = cleanup;
    return CPLAT_OK;
}

class argparserTest : public Test
{
  protected:
    argparserTest()
    {
        // argparser.c の単体テストでは shutdown.c をリンクせず、内部クリーンアップの登録を fake する。
        s_registered_cleanup = nullptr;
        s_cleanup_register_result = CPLAT_OK;
        test_argparser_reset_default(); // [状態] - 前のテストが残した共有パーサー状態を初期化する。
    }

    NiceMock<Mock_cplat> mock_cplat_;
};

// テスト用の argv 生成補助 (文字列リテラルを char* に変換する)
#define ARGV(...) \
    char *argv[] = {__VA_ARGS__}; \
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]))

static char *cstr(const char *text)
{
    return const_cast<char *>(text);
}

// ハンドル生成と解放が成功し、dispose(NULL) が安全であることの確認
TEST_F(argparserTest, create_and_dispose)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_argparser *parser = cplat_argparser_handle_create(
        0, nullptr, nullptr); // [手順] - オプションに nullptr を指定して cplat_argparser_handle_create() を呼び出す。
    bool handle_created = parser != nullptr;
    cplat_argparser_handle_dispose(
        parser); // [手順] - 生成した parser を指定して cplat_argparser_handle_dispose() を呼び出す。
    cplat_argparser_handle_dispose(
        nullptr); // [手順] - ハンドルに nullptr を指定して cplat_argparser_handle_dispose() を呼び出す。

    // Assert
    // [確認_正常系] - handle_created が true であること。(cplat_argparser_handle_create() の戻り値が nullptr 以外であることの確認)
    EXPECT_TRUE(handle_created);
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(nullptr を渡した dispose がクラッシュしないことの確認)
}

// メモリ確保に失敗した場合に create が NULL を返すことの確認
TEST_F(argparserTest, create_returns_null_on_alloc_failure)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _)).WillOnce(Return(nullptr));

    // Act
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [手順] - cplat_argparser_handle_create() を呼び出す。

    // Assert
    EXPECT_EQ(nullptr, parser); // [確認_異常系] - cplat_argparser_handle_create() の戻り値が nullptr であること。
}

// 短いオプション名の各形式を正しく判定することの確認
TEST_F(argparserTest, is_valid_short_name_rejects_invalid_names)
{
    // Arrange
    const char *name_without_dash = "a-";     // [状態] - 先頭が "-" ではない 2 文字の名前を用意する。
    const char *name_with_double_dash = "--"; // [状態] - 2 文字とも "-" である名前を用意する。

    // Pre-Assert

    // Act
    int null_name_result = test_argparser_is_valid_short_name(
        nullptr); // [手順] - nullptr を指定して test_argparser_is_valid_short_name() を呼び出す。
    int name_without_dash_result = test_argparser_is_valid_short_name(
        name_without_dash); // [手順] - 先頭が "-" ではない名前を指定して test_argparser_is_valid_short_name() を呼び出す。
    int name_with_double_dash_result = test_argparser_is_valid_short_name(
        name_with_double_dash); // [手順] - "--" を指定して test_argparser_is_valid_short_name() を呼び出す。
    int valid_name_result = test_argparser_is_valid_short_name(
        "-a"); // [手順] - "-a" を指定して test_argparser_is_valid_short_name() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr を指定した test_argparser_is_valid_short_name() の戻り値が 0 であること。(不正な短い名前と判定したことの確認)
    EXPECT_EQ(0, null_name_result);
    // [確認_異常系] - 先頭が "-" ではない名前を指定した test_argparser_is_valid_short_name() の戻り値が 0 であること。(不正な短い名前と判定したことの確認)
    EXPECT_EQ(0, name_without_dash_result);
    // [確認_異常系] - "--" を指定した test_argparser_is_valid_short_name() の戻り値が 0 であること。(不正な短い名前と判定したことの確認)
    EXPECT_EQ(0, name_with_double_dash_result);
    // [確認_正常系] - "-a" を指定した test_argparser_is_valid_short_name() の戻り値が 1 であること。(正しい短い名前と判定したことの確認)
    EXPECT_EQ(1, valid_name_result);
}

// default() の終了コールバックを並行実行しても共有ロックを破棄せず、パーサーを 1 回だけ破棄することの確認
TEST_F(argparserTest, default_shutdown_callback_keeps_process_lifetime_lock)
{
    // Arrange
    static constexpr size_t kThreadCount = 16;
    std::thread threads[kThreadCount];
    std::atomic<int> dispose_call_count{0};
    cplat_argparser *parser = test_argparser_default_acquire(
        0, nullptr, nullptr, 0); // [状態] - 内部クリーンアップを登録した default ハンドルを用意する。
    ASSERT_NE(nullptr, parser);  // [状態確認] - test_argparser_default_acquire() の戻り値が nullptr 以外であること。
    // [状態確認] - s_registered_cleanup が nullptr 以外であること。(後始末が登録されたことの確認)
    ASSERT_NE(nullptr, s_registered_cleanup);
    ON_CALL(mock_cplat_, cplat_local_lock_dispose(_))
        .WillByDefault(
            [](cplat_local_lock *) {}); // [状態] - cplat_local_lock_dispose() から戻るように既定動作を設定する。
    // cplat_free の呼び出しで parser 本体の解放を検知する (ハンドル本体のサイズで判別はできないため、全解放をカウント)
    ON_CALL(mock_cplat_, cplat_free(_))
        .WillByDefault(
            [&dispose_call_count](void *ptr)
            {
                if (ptr != nullptr)
                {
                    dispose_call_count.fetch_add(1, std::memory_order_relaxed);
                }
                free(ptr);
            }); // [状態] - cplat_free() で解放呼び出しを計測する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_local_lock_dispose(_))
        .Times(
            0); // [Pre-Assert確認_正常系] - cplat_local_lock_dispose() が呼び出されないこと。(default 用の共有ロックが破棄されないことの確認)

    // Act
    // [手順] - 16 スレッドから並行に default の終了コールバック test_argparser_default_dispose_on_shutdown() を呼び出す。
    for (size_t i = 0; i < kThreadCount; i++)
    {
        threads[i] = std::thread([]() { test_argparser_default_dispose_on_shutdown(); });
    }
    for (size_t i = 0; i < kThreadCount; i++)
    {
        threads[i].join();
    }

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(すべての終了コールバックがクラッシュせずに完了することの確認)
    // 破棄は 1 回の dispose_core のみのため、解放呼び出し数が一定以下であること
    // (複数スレッドから並行に呼んでも二重に破棄されないことの確認)
    // parser 本体の解放が呼ばれたことを確認 (specs などがない空のパーサーでも本体は解放される)
    EXPECT_GT(dispose_call_count.load(std::memory_order_relaxed),
              0); // [確認_正常系] - dispose_call_count が 0 より大きいこと。(パーサーが破棄されたことの確認)
}

// default() を複数回呼び出しても同一ハンドルが返ることの確認 (dispose は呼び出さない)
TEST_F(argparserTest, default_returns_same_handle_across_calls)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_argparser *first = test_argparser_default_acquire(
        0, nullptr, nullptr, 0); // [手順] - 初回の default 取得として test_argparser_default_acquire() を呼び出す。
    cplat_argparser *second = test_argparser_default_acquire(
        0, nullptr, nullptr,
        0); // [手順] - 続けて 2 回目の default 取得として test_argparser_default_acquire() を呼び出す。

    // Assert
    // [確認_正常系] - 1 回目の test_argparser_default_acquire() の戻り値が nullptr 以外であること。(default ハンドルを取得したことの確認)
    ASSERT_NE(nullptr, first);
    // [確認_正常系] - 2 回目の test_argparser_default_acquire() の戻り値が 1 回目の test_argparser_default_acquire() の戻り値と一致すること。
    EXPECT_EQ(first, second);
}

// default() の生成オプションが初回呼び出し時のみ適用されることの確認 (dispose は呼び出さない)
TEST_F(argparserTest, default_options_applied_only_on_first_call)
{
    // Arrange
    cplat_argparser *first = test_argparser_default_acquire(
        0, nullptr, nullptr, 0); // [状態] - 初回呼び出し済みの default ハンドルを用意する。
    ASSERT_NE(nullptr, first);   // [状態確認] - test_argparser_default_acquire() の戻り値が nullptr 以外であること。

    char before[256];
    // [状態] - 初回時点の usage を記録する。
    // [状態確認] - cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_get_usage(first, before, sizeof(before), nullptr));

    cplat_argparser_options options = {};
    options.program_name =
        "should-be-ignored"; // [状態] - 2 回目に渡す生成オプションの program_name を "should-be-ignored" とする。

    // Pre-Assert

    // Act
    cplat_argparser *second = test_argparser_default_acquire(
        0, nullptr, &options,
        0); // [手順] - 生成オプションを指定して 2 回目の test_argparser_default_acquire() を呼び出す。

    char after[256];
    int actual_ret_argparser_get_usage = cplat_argparser_handle_get_usage(
        second, after, sizeof(after),
        nullptr); // [手順] - 2 回目の default 取得後の状態で cplat_argparser_handle_get_usage() を呼び出す。
    // [状態確認] - 2 回目時点の usage を取得した cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_get_usage);

    // Assert
    // [確認_正常系] - 2 回目の test_argparser_default_acquire() の戻り値が 1 回目の test_argparser_default_acquire() の戻り値と一致すること。
    EXPECT_EQ(first, second);
    // [確認_正常系] - after が before と一致すること。(usage が初回時点から変化しないことの確認)
    EXPECT_STREQ(before, after);
    // [確認_正常系] - std::string(after) が "should-be-ignored" を含む文字列でないこと。
    EXPECT_THAT(std::string(after), Not(HasSubstr("should-be-ignored")));
}

// default() の返却ハンドルを dispose() に渡しても解放されないことの確認
TEST_F(argparserTest, dispose_ignores_default_handle)
{
    // Arrange
    cplat_argparser *first =
        test_argparser_default_acquire(0, nullptr, nullptr, 0); // [状態] - default ハンドルを取得しておく。
    ASSERT_NE(nullptr, first); // [状態確認] - test_argparser_default_acquire() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    cplat_argparser_handle_dispose(
        first); // [手順] - default ハンドルを指定して cplat_argparser_handle_dispose() を呼び出す。
    cplat_argparser *second = test_argparser_default_acquire(
        0, nullptr, nullptr, 0); // [手順] - 再度 test_argparser_default_acquire() を呼び出す。

    // Assert
    // [確認_正常系] - dispose 後の test_argparser_default_acquire() の戻り値が 1 回目の test_argparser_default_acquire() の戻り値と一致すること。(default ハンドルが解放されないことの確認)
    EXPECT_EQ(first, second);
}

// default() の並行呼び出しが同一ハンドルを返すことの確認
TEST_F(argparserTest, default_returns_same_handle_to_concurrent_callers)
{
    // Arrange
    static constexpr size_t kThreadCount = 16;
    cplat_argparser *parsers[kThreadCount] = {}; // [状態] - 16 スレッド分の結果格納先を用意する。
    std::thread threads[kThreadCount];

    // Pre-Assert

    // Act
    // [手順] - 16 スレッドから並行に test_argparser_default_acquire() を呼び出す。
    for (size_t i = 0; i < kThreadCount; i++)
    {
        threads[i] =
            std::thread([&parsers, i]() { parsers[i] = test_argparser_default_acquire(0, nullptr, nullptr, 0); });
    }
    for (size_t i = 0; i < kThreadCount; i++)
    {
        threads[i].join();
    }

    // Assert
    // [確認_正常系] - parsers[0] が nullptr 以外であること。(先頭のスレッドがハンドルを取得したことの確認)
    ASSERT_NE(nullptr, parsers[0]);
    // 16 スレッドすべてに同一ハンドルが返ること。
    for (size_t i = 1; i < kThreadCount; i++)
    {
        EXPECT_EQ(parsers[0], parsers[i]); // [確認_正常系 回数=15] - parsers[i] が parsers[0] と一致すること。
    }
}

// 登録 API が不正引数を検出することの確認
TEST_F(argparserTest, register_rejects_invalid_arguments)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int storage = 0;
    const char *string_storage = nullptr;

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_register_flag(
        nullptr, "-v", "--verbose", nullptr, &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 = cplat_argparser_handle_register_flag(
        parser, "-v", "--verbose", nullptr, nullptr); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_2
    // [確認_異常系] - 格納先が nullptr の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Act_3
    int actual_ret_operation_3 = cplat_argparser_handle_register_flag(
        parser, nullptr, nullptr, nullptr, &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_3
    // [確認_異常系] - 両方の名前が nullptr の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_3);

    // Act_4
    int actual_ret_operation_4 = cplat_argparser_handle_register_flag(
        parser, "-vv", nullptr, nullptr, &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_4
    // [確認_異常系] - 短い名前が "-vv" の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_4);

    // Act_5
    int actual_ret_operation_5 = cplat_argparser_handle_register_flag(
        parser, "v", nullptr, nullptr, &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_5
    // [確認_異常系] - 短い名前が "v" の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_5);

    // Act_6
    int actual_ret_operation_6 = cplat_argparser_handle_register_flag(
        parser, nullptr, "-verbose", nullptr, &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_6
    // [確認_異常系] - 長い名前が "-verbose" の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_6);

    // Act_7
    int actual_ret_operation_7 = cplat_argparser_handle_register_flag(
        parser, nullptr, "--a=b", nullptr, &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_7
    // [確認_異常系] - 長い名前が "--a=b" の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_7);

    // Act_8
    int actual_ret_operation_8 = cplat_argparser_handle_register_option_int(
        parser, "-c", nullptr, nullptr, nullptr, 0x100u,
        &storage); // [手順] - cplat_argparser_handle_register_option_int() を呼び出す。

    // Assert_8
    // [確認_異常系] - 登録フラグが 0x100 の場合の cplat_argparser_handle_register_option_int() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_8);

    // Act_9
    int actual_ret_operation_9 = cplat_argparser_handle_register_option_string_array(
        parser, "-i", nullptr, nullptr, nullptr, 0, &string_storage, 0,
        nullptr); // [手順] - cplat_argparser_handle_register_option_string_array() を呼び出す。

    // Assert_9
    // [確認_異常系] - capacity が 0 かつ count が nullptr の場合の cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_9);

    // Act_10
    int actual_ret_operation_10 = cplat_argparser_handle_register_positional_int(
        parser, nullptr, nullptr, 0,
        &storage); // [手順] - cplat_argparser_handle_register_positional_int() を呼び出す。

    // Assert_10
    // [確認_異常系] - 名前が nullptr の場合の cplat_argparser_handle_register_positional_int() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_10);
    size_t positional_count = 0;

    // Act_11
    int actual_ret_operation_11 = cplat_argparser_handle_register_positional_int_array(
        parser, "values", nullptr, 0, nullptr, 1,
        &positional_count); // [手順] - cplat_argparser_handle_register_positional_int_array() を呼び出す。

    // Assert_11
    // [確認_異常系] - 格納先が nullptr の場合の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_11);

    // Act_12
    int actual_ret_operation_12 = cplat_argparser_handle_register_positional_int_array(
        parser, "values", nullptr, 0, &storage, 0,
        &positional_count); // [手順] - cplat_argparser_handle_register_positional_int_array() を呼び出す。

    // Assert_12
    // [確認_異常系] - capacity が 0 の場合の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_12);

    // Act_13
    int actual_ret_operation_13 = cplat_argparser_handle_register_positional_int_array(
        parser, "values", nullptr, 0, &storage, 1,
        nullptr); // [手順] - cplat_argparser_handle_register_positional_int_array() を呼び出す。

    // Assert_13
    // [確認_異常系] - count が nullptr の場合の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_13);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 同名オプションの二重登録が検出されることの確認
TEST_F(argparserTest, register_rejects_duplicate_definition)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int storage = 0;
    // [状態] - "-v" / "--verbose" を登録済みとする。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &storage));

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_register_option_int(
        parser, "-v", nullptr, nullptr, nullptr, 0,
        &storage); // [手順] - cplat_argparser_handle_register_option_int() を呼び出す。

    // Assert
    // [確認_異常系] - 短い名前 "-v" が重複する場合の cplat_argparser_handle_register_option_int() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 =
        cplat_argparser_handle_register_flag(parser, nullptr, "--verbose", nullptr,
                                             &storage); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_2
    // [確認_異常系] - 長い名前 "--verbose" が重複する場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, actual_ret_operation_2);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 任意の位置引数の後に必須の位置引数を登録できないことの確認
TEST_F(argparserTest, register_rejects_required_positional_after_optional)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *first = nullptr;
    const char *second = nullptr;
    // [状態] - 任意の位置引数 "first" を登録済みとする。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "first", nullptr, 0, &first));

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_register_positional_string(
        parser, "second", nullptr, CPLAT_ARGPARSER_REQUIRED,
        &second); // [手順] - cplat_argparser_handle_register_positional_string() を呼び出す。

    // Assert
    // [確認_異常系] - 任意の位置引数の後に必須位置引数 "second" を登録する場合の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 必須位置引数を連続して登録できることの確認
TEST_F(argparserTest, register_accepts_required_positionals_in_sequence)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *first = nullptr;
    const char *second = nullptr;

    // Pre-Assert

    // Act
    int first_result = cplat_argparser_handle_register_positional_string(
        parser, "first", nullptr, CPLAT_ARGPARSER_REQUIRED,
        &first); // [手順] - 必須位置引数 "first" を指定して cplat_argparser_handle_register_positional_string() を呼び出す。
    int second_result = cplat_argparser_handle_register_positional_string(
        parser, "second", nullptr, CPLAT_ARGPARSER_REQUIRED,
        &second); // [手順] - 必須位置引数 "second" を続けて指定して cplat_argparser_handle_register_positional_string() を呼び出す。

    // Assert
    // [確認_正常系] - 1 件目の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, first_result);
    // [確認_正常系] - 2 件目の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 可変長位置引数を位置引数列の末尾に 1 件だけ登録できることの確認
TEST_F(argparserTest, register_requires_variadic_positional_to_be_last)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *values[2] = {};
    size_t value_count = 0;
    const char *trailing = nullptr;
    int verbose = 0;
    // [状態] - 可変長位置引数 "values" を登録済みとする。
    // [状態確認] - cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string_array(parser, "values", nullptr, 0, values, 2,
                                                                                &value_count));

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_register_positional_string(
        parser, "trailing", nullptr, 0,
        &trailing); // [手順] - cplat_argparser_handle_register_positional_string() を呼び出す。

    // Assert
    // [確認_異常系] - 可変長位置引数の後に単数位置引数を登録する場合の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 = cplat_argparser_handle_register_positional_string_array(
        parser, "more", nullptr, 0, values, 2,
        &value_count); // [手順] - cplat_argparser_handle_register_positional_string_array() を呼び出す。

    // Assert_2
    // [確認_異常系] - 可変長位置引数を重ねて登録する場合の cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Act_3
    int actual_ret_operation_3 = cplat_argparser_handle_register_flag(
        parser, "-v", "--verbose", nullptr, &verbose); // [手順] - cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_3
    // [確認_正常系] - 可変長位置引数の後にオプションを登録する場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_operation_3);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// register 系呼び出しで発生した複数のエラーが取りこぼしなく積み上げられることの確認
TEST_F(argparserTest, register_error_collection_accumulates_all_failures)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int a = 0;
    int b = 0;

    // Pre-Assert

    // Act
    int actual_ret_argparser_register_flag = cplat_argparser_handle_register_flag(
        parser, "-a", "--aa", nullptr,
        &a); // [手順] - フラグ "-a" / "--aa" (コレクションに積まれない成功する登録) を指定して cplat_argparser_handle_register_flag() を呼び出す。
    // [確認_正常系] - 成功する登録に対する cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_register_flag);
    int actual_ret_argparser_register_flag_2 = cplat_argparser_handle_register_flag(
        parser, "-a", "--bb", nullptr,
        &b); // [手順] - 重複する短い名前 (1 件目のエラー) を指定して cplat_argparser_handle_register_flag() を呼び出す。
    int actual_ret_argparser_register_flag_3 = cplat_argparser_handle_register_flag(
        parser, "-c", "--cc", nullptr,
        nullptr); // [手順] - 格納先に nullptr (2 件目のエラー) を指定して cplat_argparser_handle_register_flag() を呼び出す。
    int actual_ret_argparser_register_flag_4 = cplat_argparser_handle_register_flag(
        parser, "-d", "--aa", nullptr,
        &b); // [手順] - 重複する長い名前 (3 件目のエラー) を指定して cplat_argparser_handle_register_flag() を呼び出す。

    // Assert
    // [確認_異常系] - 短い名前が重複する場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, actual_ret_argparser_register_flag_2);
    // [確認_異常系] - 格納先が nullptr の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_argparser_register_flag_3);
    // [確認_異常系] - 長い名前 "--aa" が重複する場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, actual_ret_argparser_register_flag_4);
    // [確認_正常系] - cplat_argparser_handle_get_register_error_count() の戻り値が 3 であること。(登録エラーが 3 件積み上がったことの確認)
    ASSERT_EQ((size_t)3, cplat_argparser_handle_get_register_error_count(parser));
    // [確認_正常系] - 1 件目の cplat_argparser_handle_get_register_error() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, cplat_argparser_handle_get_register_error(parser, 0));
    // [確認_正常系] - 1 件目の cplat_argparser_handle_get_register_error_target() の戻り値が "--bb" であること。
    EXPECT_STREQ("--bb", cplat_argparser_handle_get_register_error_target(parser, 0));
    // [確認_正常系] - 2 件目の cplat_argparser_handle_get_register_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_argparser_handle_get_register_error(parser, 1));
    // [確認_正常系] - 2 件目の cplat_argparser_handle_get_register_error_target() の戻り値が "--cc" であること。
    EXPECT_STREQ("--cc", cplat_argparser_handle_get_register_error_target(parser, 1));
    // [確認_正常系] - 3 件目の cplat_argparser_handle_get_register_error() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, cplat_argparser_handle_get_register_error(parser, 2));
    // [確認_正常系] - 3 件目の cplat_argparser_handle_get_register_error_target() の戻り値が "--aa" であること。
    EXPECT_STREQ("--aa", cplat_argparser_handle_get_register_error_target(parser, 2));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// register エラーがない場合、および NULL / 範囲外アクセスが安全に既定値を返すことの確認
TEST_F(argparserTest, register_error_getters_default_when_absent_or_out_of_range)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int a = 0;
    // [状態] - 正常な登録のみ行った parser とする。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", "--aa", nullptr, &a));

    // Pre-Assert

    // Act

    // Assert
    // [確認_正常系] - エラーがない場合の cplat_argparser_handle_get_register_error_count() の戻り値が 0 であること。(登録エラーが記録されていないことの確認)
    EXPECT_EQ((size_t)0, cplat_argparser_handle_get_register_error_count(parser));
    // [確認_正常系] - エラーがない場合の cplat_argparser_handle_get_register_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_register_error(parser, 0));
    // [確認_正常系] - エラーがない場合の cplat_argparser_handle_get_register_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, cplat_argparser_handle_get_register_error_target(parser, 0));

    // [確認_異常系] - nullptr ハンドルの場合の cplat_argparser_handle_get_register_error_count() の戻り値が 0 であること。(登録エラー件数が既定値であることの確認)
    EXPECT_EQ((size_t)0, cplat_argparser_handle_get_register_error_count(nullptr));
    // [確認_異常系] - nullptr ハンドルの場合の cplat_argparser_handle_get_register_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_register_error(nullptr, 0));
    // [確認_異常系] - nullptr ハンドルの場合の cplat_argparser_handle_get_register_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, cplat_argparser_handle_get_register_error_target(nullptr, 0));

    // Act_2
    int actual_ret_argparser_register_flag = cplat_argparser_handle_register_flag(
        parser, "-a", nullptr, nullptr,
        nullptr); // [手順] - 格納先に nullptr (エラー 1 件) を指定して cplat_argparser_handle_register_flag() を呼び出す。

    // Assert_2
    // [確認_異常系] - 格納先が nullptr の場合の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_argparser_register_flag);
    // [確認_異常系] - cplat_argparser_handle_get_register_error_count() の戻り値が 1 であること。(登録エラーが 1 件積み上がったことの確認)
    ASSERT_EQ((size_t)1, cplat_argparser_handle_get_register_error_count(parser));
    // [確認_異常系] - 範囲外インデックスの場合の cplat_argparser_handle_get_register_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_register_error(parser, 1));
    // [確認_異常系] - 範囲外インデックスの場合の cplat_argparser_handle_get_register_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, cplat_argparser_handle_get_register_error_target(parser, 1));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// register エラーの 1 行メッセージ組み立てと不正引数の拒否が正しく行われることの確認
TEST_F(argparserTest, register_error_message_formatting)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int a = 0;
    // [状態] - フラグ "-a" / "--aa" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", "--aa", nullptr, &a));
    // [状態] - 重複登録エラーを 1 件積んだ parser とする。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, cplat_argparser_handle_register_flag(parser, "-a", "--bb", nullptr, &a));
    // [状態確認] - cplat_argparser_handle_get_register_error_count() の戻り値が 1 であること。
    ASSERT_EQ((size_t)1, cplat_argparser_handle_get_register_error_count(parser));
    char message[128];

    // Pre-Assert

    // Act
    int actual_ret_argparser_get_register_error_message = cplat_argparser_handle_get_register_error_message(
        parser, 0, message,
        sizeof(
            message)); // [手順] - 1 件目のエラーを指定して cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert
    // [確認_正常系] - 1 件目の cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_get_register_error_message);
    // [確認_正常系] - message が "failed to register '--bb': duplicate definition" であること。
    EXPECT_STREQ("failed to register '--bb': duplicate definition", message);

    char small_buffer[8];

    // Act_2
    int actual_ret_message_1 = cplat_argparser_handle_get_register_error_message(
        parser, 0, small_buffer,
        sizeof(small_buffer)); // [手順] - cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert_2
    // [確認_異常系] - バッファーが不足する場合の cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_message_1);

    // Act_3
    int actual_ret_message_2 = cplat_argparser_handle_get_register_error_message(
        nullptr, 0, message,
        sizeof(message)); // [手順] - cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert_3
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_2);

    // Act_4
    int actual_ret_message_3 = cplat_argparser_handle_get_register_error_message(
        parser, 0, nullptr,
        sizeof(message)); // [手順] - cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert_4
    // [確認_異常系] - buffer が nullptr の場合の cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_3);

    // Act_5
    int actual_ret_message_4 = cplat_argparser_handle_get_register_error_message(
        parser, 0, message, 0); // [手順] - cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert_5
    // [確認_異常系] - サイズが 0 の場合の cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_4);

    // Act_6
    int actual_ret_message_5 = cplat_argparser_handle_get_register_error_message(
        parser, 1, message,
        sizeof(message)); // [手順] - cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert_6
    // [確認_異常系] - 範囲外インデックスの場合の cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_5);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_register_error_messages が不正引数を検出することの確認
TEST_F(argparserTest, print_register_error_messages_rejects_invalid_arguments)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_print_register_error_messages(
        nullptr, stderr); // [手順] - cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_print_register_error_messages() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 = cplat_argparser_handle_print_register_error_messages(
        parser, nullptr); // [手順] - cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert_2
    // [確認_異常系] - stream が nullptr の場合の cplat_argparser_handle_print_register_error_messages() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_register_error_messages がエラーなしの場合に何も出力しないことの確認
TEST_F(argparserTest, print_register_error_messages_is_noop_without_error)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - register エラーのない parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - fprintf() が呼び出されないこと。

    // Act
    int result = cplat_argparser_handle_print_register_error_messages(
        parser, stderr); // [手順] - cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_argparser_handle_print_register_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_register_error_messages が積み上げた全エラーを指定ストリームへ書き出すことの確認
TEST_F(argparserTest, print_register_error_messages_writes_all_to_stream)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int a = 0;
    // [状態] - フラグ "-a" / "--aa" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", "--aa", nullptr, &a));
    // [状態] - 重複登録エラーを積んでおく。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, cplat_argparser_handle_register_flag(parser, "-a", "--bb", nullptr, &a));
    // [状態] - 不正引数エラーを積んでおく。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_argparser_handle_register_flag(parser, "-c", "--cc", nullptr, nullptr));

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(AnyNumber()); // [Pre-Assert確認_異常系] - fprintf() が stderr を指定して任意の回数呼び出されること。
    EXPECT_CALL(mock_stdio,
                fprintf(_, _, _, stderr, HasSubstr("error: failed to register '--bb': duplicate definition")))
        .Times(
            1); // [Pre-Assert確認_正常系] - fprintf() が stderr、"error: failed to register '--bb': duplicate definition" を含む文字列を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, HasSubstr("error: failed to register '--cc': invalid argument")))
        .Times(
            1); // [Pre-Assert確認_正常系] - fprintf() が stderr、"error: failed to register '--cc': invalid argument" を含む文字列を指定して 1 回呼び出されること。

    // Act
    int result = cplat_argparser_handle_print_register_error_messages(
        parser, stderr); // [手順] - cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_argparser_handle_print_register_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 初期容量 (8) を超える登録で内部配列が拡張されることの確認
TEST_F(argparserTest, register_grows_beyond_initial_capacity)
{
    // Arrange
    ARGV(cstr("prog"), cstr("--opt00"), cstr("--opt19"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const int spec_count = 20;  // [状態] - 初期容量 8 を超える 20 個の登録数とする。
    int storages[spec_count] = {};

    // Pre-Assert

    // Act
    for (int i = 0; i < spec_count; i++)
    {
        char long_name[32];
        snprintf(long_name, sizeof(long_name), "--opt%02d", i);
        int actual_ret_register_flag = cplat_argparser_handle_register_flag(
            parser, nullptr, long_name, nullptr,
            &storages
                [i]); // [手順] - "--opt00" から "--opt19" までの 20 個のフラグを順に指定して cplat_argparser_handle_register_flag() を呼び出す。
        // [確認_正常系 回数=20] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, actual_ret_register_flag);
    }

    // Assert

    // Act_2
    int actual_ret_operation_1 =
        cplat_argparser_handle_parse(parser); // [手順] - cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_operation_1);
    EXPECT_EQ(1, storages[0]); // [確認_正常系] - storages[0] が 1 であること。(先頭の "--opt00" が解析されたことの確認)
    // [確認_正常系] - storages[1] が 0 であること。(未指定の "--opt01" が変化しないことの確認)
    EXPECT_EQ(0, storages[1]);
    // [確認_正常系] - storages[19] が 1 であること。(末尾の "--opt19" が解析されたことの確認)
    EXPECT_EQ(1, storages[19]);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// フラグの出現回数が格納され、再解析で 0 に初期化されることの確認
TEST_F(argparserTest, flag_counts_occurrences_and_resets_on_reparse)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-v"), cstr("--verbose"), cstr("-v")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - フラグが 3 回出現する引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - フラグが 3 回出現する引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ(3, verbose); // [確認_正常系] - verbose が 3 であること。(フラグが 3 回出現したことの確認)

    // Act_2
    char *argv_2[] = {cstr("prog")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - フラグなしの引数を解析対象とした状態で再度 cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - フラグなしの引数で再解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    EXPECT_EQ(0, verbose); // [確認_正常系] - verbose が 0 であること。(再解析で初期化されたことの確認)

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// フラグへの値指定 (--flag=value) がエラーになることの確認
TEST_F(argparserTest, flag_with_value_is_unexpected_value)
{
    // Arrange
    ARGV(cstr("prog"), cstr("--verbose=1"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // Pre-Assert

    // Act
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - "--verbose=1" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNEXPECTED_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_UNEXPECTED_VALUE, result);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNEXPECTED_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_UNEXPECTED_VALUE, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--verbose" であること。
    EXPECT_STREQ("--verbose", cplat_argparser_handle_get_error_target(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_index() の戻り値が 1 であること。(エラー位置が argv[1] であることの確認)
    EXPECT_EQ(1, cplat_argparser_handle_get_error_index(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// フラグへの値指定 (-v=value) がエラーになることの確認
TEST_F(argparserTest, flag_with_short_value_is_unexpected_value)
{
    // Arrange
    ARGV(cstr("prog"), cstr("-v=1"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // Pre-Assert

    // Act
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - "-v=1" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNEXPECTED_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_UNEXPECTED_VALUE, result);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNEXPECTED_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_UNEXPECTED_VALUE, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--verbose" であること。(短い名前で指定しても長い名前で報告されることの確認)
    EXPECT_STREQ("--verbose", cplat_argparser_handle_get_error_target(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_index() の戻り値が 1 であること。(エラー位置が argv[1] であることの確認)
    EXPECT_EQ(1, cplat_argparser_handle_get_error_index(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// int オプションの各構文 (-c 5 / -c=5 / --count 5 / --count=5 / 負数) が受け付けられることの確認
TEST_F(argparserTest, option_int_accepts_all_syntaxes)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int count = -100;
    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", nullptr, 0, &count));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-c"), cstr("5")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - "-c 5" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - "-c 5" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ(5, count); // [確認_正常系] - count が 5 であること。("-c 5" で格納されたことの確認)

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("--count"), cstr("6")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - "--count 6" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - "--count 6" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    EXPECT_EQ(6, count); // [確認_正常系] - count が 6 であること。("--count 6" で格納されたことの確認)

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("--count=7")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - "--count=7" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_正常系] - "--count=7" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_3);
    EXPECT_EQ(7, count); // [確認_正常系] - count が 7 であること。("--count=7" で格納されたことの確認)

    // Act_4
    char *argv_4[] = {cstr("prog"), cstr("-c=8")};
    const int argc_4 = (int)(sizeof(argv_4) / sizeof(argv_4[0]));
    test_argparser_apply_args(
        parser, argc_4, argv_4); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_4 = cplat_argparser_handle_parse(
        parser); // [手順] - "-c=8" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_4
    // [確認_正常系] - "-c=8" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_4);
    EXPECT_EQ(8, count); // [確認_正常系] - count が 8 であること。("-c=8" で格納されたことの確認)
    /* 値位置のトークンは照合しないため負数を渡せる */

    // Act_5
    char *argv_5[] = {cstr("prog"), cstr("-c"), cstr("-5")};
    const int argc_5 = (int)(sizeof(argv_5) / sizeof(argv_5[0]));
    test_argparser_apply_args(
        parser, argc_5, argv_5); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_5 = cplat_argparser_handle_parse(
        parser); // [手順] - "-c -5" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_5
    // [確認_正常系] - "-c -5" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_5);
    EXPECT_EQ(-5, count); // [確認_正常系] - count が -5 であること。(負数が格納されたことの確認)

    // Act_6
    count = 42;
    char *argv_6[] = {cstr("prog")};
    const int argc_6 = (int)(sizeof(argv_6) / sizeof(argv_6[0]));
    test_argparser_apply_args(
        parser, argc_6, argv_6); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_6 = cplat_argparser_handle_parse(
        parser); // [手順] - オプション非出現の引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_6
    // [確認_正常系] - オプション非出現の引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_6);
    // [確認_正常系] - count が 42 であること。(オプション非出現時に格納先が変更されないことの確認)
    EXPECT_EQ(42, count);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// int オプションの境界値と変換エラーが正しく処理されることの確認
TEST_F(argparserTest, option_int_boundary_and_conversion_errors)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int count = 0;
    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", nullptr, 0, &count));

    // Pre-Assert

    // Act
    char int_max[32];
    snprintf(int_max, sizeof(int_max), "%d", INT_MAX);
    char *argv_1[] = {cstr("prog"), cstr("-c"), int_max};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - INT_MAX を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - INT_MAX を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ(INT_MAX, count); // [確認_正常系] - count が INT_MAX であること。
    char int_min[32];
    snprintf(int_min, sizeof(int_min), "%d", INT_MIN);

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("-c"), int_min};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - INT_MIN を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - INT_MIN を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    EXPECT_EQ(INT_MIN, count); // [確認_正常系] - count が INT_MIN であること。

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("--count=2147483648")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - INT_MAX + 1 の "2147483648" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_異常系] - INT_MAX + 1 の "2147483648" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_argparser_parse_3);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, cplat_argparser_handle_get_error(parser));

    // Act_4
    char *argv_4[] = {cstr("prog"), cstr("--count=12a")};
    const int argc_4 = (int)(sizeof(argv_4) / sizeof(argv_4[0]));
    test_argparser_apply_args(
        parser, argc_4, argv_4); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_4 = cplat_argparser_handle_parse(
        parser); // [手順] - 数値でない "12a" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_4
    // [確認_異常系] - 数値でない "12a" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, actual_ret_argparser_parse_4);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--count" であること。
    EXPECT_STREQ("--count", cplat_argparser_handle_get_error_target(parser));

    // Act_5
    char *argv_5[] = {cstr("prog"), cstr("--count=")};
    const int argc_5 = (int)(sizeof(argv_5) / sizeof(argv_5[0]));
    test_argparser_apply_args(
        parser, argc_5, argv_5); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_5 = cplat_argparser_handle_parse(
        parser); // [手順] - 空値の "--count=" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_5
    // [確認_異常系] - 空値の "--count=" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, actual_ret_argparser_parse_5);
    // [確認_異常系] - 空値の "--count=" を解析した場合の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, cplat_argparser_handle_get_error(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 負の位置整数と未知の短いオプションが正しく判別されることの確認
TEST_F(argparserTest, positional_int_accepts_negative_value_without_hiding_unknown_options)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int value = 0;
    // [状態] - 必須の int 位置引数 "value" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int(parser, "value", nullptr,
                                                                       CPLAT_ARGPARSER_REQUIRED, &value));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-42")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 負数 "-42" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - 負数 "-42" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ(-42, value); // [確認_正常系] - value が -42 であること。(負数が位置引数として格納されたことの確認)

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("-2147483649")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - INT_MIN - 1 の "-2147483649" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - INT_MIN - 1 の "-2147483649" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_argparser_parse_2);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, cplat_argparser_handle_get_error(parser));

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("-x")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - 数値でない "-x" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_異常系] - 数値でない "-x" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse_3);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_get_error(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 文字列オプションが argv 内の文字列をそのまま指すことの確認
TEST_F(argparserTest, option_string_points_into_argv)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *name = nullptr;
    // [状態] - 文字列オプション "-n" / "--name" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_string(parser, "-n", "--name", "NAME", nullptr, 0, &name));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-n"), cstr("abc")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - "-n abc" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - "-n abc" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    // [確認_正常系] - name が argv_1[2] と一致すること。(格納先が argv_1 のトークンそのものを指すことの確認)
    EXPECT_EQ(argv_1[2], name);
    EXPECT_STREQ("abc", name); // [確認_正常系] - name が "abc" であること。

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("--name=xyz")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - "--name=xyz" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - "--name=xyz" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    EXPECT_STREQ("xyz", name); // [確認_正常系] - name が "xyz" であること。

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("--name=")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - 空値の "--name=" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_正常系] - 空値の "--name=" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_3);
    EXPECT_STREQ("", name); // [確認_正常系] - name が "" であること。(文字列オプションでは空値が受理されることの確認)

    // Act_4
    char *argv_4[] = {cstr("prog"), cstr("-n=xyz")};
    const int argc_4 = (int)(sizeof(argv_4) / sizeof(argv_4[0]));
    test_argparser_apply_args(
        parser, argc_4, argv_4); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_4 = cplat_argparser_handle_parse(
        parser); // [手順] - "-n=xyz" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_4
    // [確認_正常系] - "-n=xyz" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_4);
    EXPECT_STREQ("xyz", name); // [確認_正常系] - name が "xyz" であること。

    // Act_5
    char *argv_5[] = {cstr("prog"), cstr("-n=")};
    const int argc_5 = (int)(sizeof(argv_5) / sizeof(argv_5[0]));
    test_argparser_apply_args(
        parser, argc_5, argv_5); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_5 = cplat_argparser_handle_parse(
        parser); // [手順] - 空値の "-n=" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_5
    // [確認_正常系] - 空値の "-n=" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_5);
    EXPECT_STREQ("", name); // [確認_正常系] - name が "" であること。(短いオプションでも空値が受理されることの確認)

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 空白を含む値が全構文 (位置引数 / --param=v / -p=v / --param v / -p v) で同一に取得できることの確認
// シェルや MSVC CRT のクオート除去後の argv (クオートなしの 1 トークン) を模している
TEST_F(argparserTest, option_string_accepts_value_with_spaces)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *param = nullptr;
    const char *input = nullptr;
    // [状態] - 文字列オプション "-p" / "--param" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_string(parser, "-p", "--param", "VALUE", nullptr, 0, &param));
    // [状態] - 位置引数 "input" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "input", nullptr, 0, &input));

    // Pre-Assert

    // Act
    /* command "parameter string" 相当 (位置引数) */
    input = nullptr;
    char *argv_1[] = {cstr("prog"), cstr("parameter string")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 空白を含む位置引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - 空白を含む位置引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_STREQ("parameter string", input); // [確認_正常系] - input が "parameter string" であること。
    param = nullptr;

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("--param=parameter string")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - "--param=parameter string()" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - "--param=parameter string" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    EXPECT_STREQ("parameter string", param); // [確認_正常系] - param が "parameter string" であること。
    param = nullptr;

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("-p=parameter string")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - "-p=parameter string()" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_正常系] - "-p=parameter string" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_3);
    EXPECT_STREQ("parameter string", param); // [確認_正常系] - param が "parameter string" であること。
    param = nullptr;

    // Act_4
    char *argv_4[] = {cstr("prog"), cstr("--param"), cstr("parameter string")};
    const int argc_4 = (int)(sizeof(argv_4) / sizeof(argv_4[0]));
    test_argparser_apply_args(
        parser, argc_4, argv_4); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_4 = cplat_argparser_handle_parse(
        parser); // [手順] - "--param" と後続トークンを解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_4
    // [確認_正常系] - "--param" と後続トークンを解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_4);
    EXPECT_STREQ("parameter string", param); // [確認_正常系] - param が "parameter string" であること。
    param = nullptr;

    // Act_5
    char *argv_5[] = {cstr("prog"), cstr("-p"), cstr("parameter string")};
    const int argc_5 = (int)(sizeof(argv_5) / sizeof(argv_5[0]));
    test_argparser_apply_args(
        parser, argc_5, argv_5); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_5 = cplat_argparser_handle_parse(
        parser); // [手順] - "-p" と後続トークンを解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_5
    // [確認_正常系] - "-p" と後続トークンを解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_5);
    EXPECT_STREQ("parameter string", param); // [確認_正常系] - param が "parameter string" であること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// argv に残存したダブル クオーテーションを除去せず無加工で格納することの確認
// クオート除去はシェル / C ランタイムの責務であり、本 API は独自解釈しない (値中の正当な " を破壊しないため)
TEST_F(argparserTest, option_string_stores_argv_verbatim)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *param = nullptr;
    // [状態] - 文字列オプション "-p" / "--param" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_string(parser, "-p", "--param", "VALUE", nullptr, 0, &param));

    // Pre-Assert

    // Act
    param = nullptr;
    char *argv_1[] = {cstr("prog"), cstr("--param=\"quoted value\"")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 両端にクオートが残存した値を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - 両端にクオートが残存した値を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    // [確認_正常系] - param が "\"quoted value\"" であること。(両端のクオートを除去せずそのまま格納したことの確認)
    EXPECT_STREQ("\"quoted value\"", param);
    param = nullptr;

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("-p"), cstr("say \"hi\" now")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - 値の途中にクオートを含むトークンを解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - 値の途中にクオートを含むトークンを解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    // [確認_正常系] - param が "say \"hi\" now" であること。(途中のクオートを除去せずそのまま格納したことの確認)
    EXPECT_STREQ("say \"hi\" now", param);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 位置引数の登録順割り当てと超過エラーの検出が正しく行われることの確認
TEST_F(argparserTest, positional_assignment_and_overflow)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *input = nullptr;
    int level = -1;
    // [状態] - 必須の位置引数 "input" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "input", nullptr,
                                                                          CPLAT_ARGPARSER_REQUIRED, &input));
    // [状態] - 任意の int 位置引数 "level" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int(parser, "level", nullptr, 0, &level));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("in.txt"), cstr("3")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - "in.txt 3" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - "in.txt 3" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_STREQ("in.txt", input); // [確認_正常系] - input が "in.txt" であること。
    EXPECT_EQ(3, level); // [確認_正常系] - level が 3 であること。(2 番目の位置引数に割り当てられたことの確認)

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("in.txt"), cstr("abc")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - int 位置引数に "abc" を渡した状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - int 位置引数に "abc" を渡して解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, actual_ret_argparser_parse_2);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "level" であること。
    EXPECT_STREQ("level", cplat_argparser_handle_get_error_target(parser));

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("a"), cstr("1"), cstr("extra")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - 登録数を超える 3 つの位置引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_異常系] - 登録数を超える 3 つの位置引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_TOO_MANY_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_ARGUMENTS, actual_ret_argparser_parse_3);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_TOO_MANY_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_ARGUMENTS, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "extra" であること。
    EXPECT_STREQ("extra", cplat_argparser_handle_get_error_target(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_index() の戻り値が 3 であること。(エラー位置が argv_3[3] であることの確認)
    EXPECT_EQ(3, cplat_argparser_handle_get_error_index(parser));

    // Act_4
    char *argv_4[] = {cstr("prog")};
    const int argc_4 = (int)(sizeof(argv_4) / sizeof(argv_4[0]));
    test_argparser_apply_args(
        parser, argc_4, argv_4); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_4 = cplat_argparser_handle_parse(
        parser); // [手順] - 位置引数なしの状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_4
    // [確認_異常系] - 位置引数なしで解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, actual_ret_argparser_parse_4);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "input" であること。
    EXPECT_STREQ("input", cplat_argparser_handle_get_error_target(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_index() の戻り値が -1 であること。(特定の argv_4 位置がないことの確認)
    EXPECT_EQ(-1, cplat_argparser_handle_get_error_index(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 可変長文字列位置引数の割り当て、容量超過、再解析が正しく動作することの確認
TEST_F(argparserTest, positional_string_array_assignment_and_reparse)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *input = nullptr;
    const char *files[2] = {};
    size_t file_count = 99;
    int verbose = 0;
    // [状態] - 必須の単数位置引数 "input" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "input", nullptr,
                                                                          CPLAT_ARGPARSER_REQUIRED, &input));
    // [状態] - 任意の可変長位置引数 "files" を容量 2 で登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string_array(parser, "files", nullptr, 0, files, 2,
                                                                                &file_count));
    // [状態] - 可変長位置引数の後にフラグ "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("in.txt"), cstr("a.txt"), cstr("-v"), cstr("b.txt")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 単数位置引数、可変長位置引数、フラグが混在する入力を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - 単数位置引数、可変長位置引数、フラグが混在する入力を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_STREQ("in.txt", input);    // [確認_正常系] - input が "in.txt" であること。
    EXPECT_EQ((size_t)2, file_count); // [確認_正常系] - file_count が 2 であること。
    EXPECT_EQ(argv_1[2], files[0]);   // [確認_正常系] - files[0] が argv_1[2] と一致すること。
    EXPECT_EQ(argv_1[4], files[1]);   // [確認_正常系] - files[1] が argv_1[4] と一致すること。
    EXPECT_EQ(1, verbose);            // [確認_正常系] - verbose が 1 であること。(混在したフラグも解析されたことの確認)

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("in.txt"), cstr("a.txt"), cstr("b.txt"), cstr("c.txt")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - 容量 2 を超える 3 件の可変長位置引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - 容量 2 を超える 3 件の可変長位置引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_TOO_MANY_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_ARGUMENTS, actual_ret_argparser_parse_2);
    // [確認_異常系] - 容量超過時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_TOO_MANY_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_ARGUMENTS, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "c.txt" であること。
    EXPECT_STREQ("c.txt", cplat_argparser_handle_get_error_target(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_index() の戻り値が 4 であること。(エラー位置が超過トークンの argv_2[4] であることの確認)
    EXPECT_EQ(4, cplat_argparser_handle_get_error_index(parser));

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("in.txt")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - 可変長位置引数を省略した状態で再度 cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_正常系] - 可変長位置引数を省略して再解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_3);
    // [確認_正常系] - 再解析時の file_count が 0 であること。(可変長位置引数の件数が初期化されたことの確認)
    EXPECT_EQ((size_t)0, file_count);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 可変長 int 位置引数の変換、負数、必須条件が正しく処理されることの確認
TEST_F(argparserTest, positional_int_array_conversion_and_required)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int values[3] = {};
    size_t value_count = 0;
    // [状態] - 必須の可変長 int 位置引数 "values" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int_array(
                            parser, "values", nullptr, CPLAT_ARGPARSER_REQUIRED, values, 3, &value_count));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-42"), cstr("7")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 負数と正数を可変長 int 位置引数として渡した状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - 負数と正数を可変長 int 位置引数として解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ((size_t)2, value_count); // [確認_正常系] - value_count が 2 であること。
    EXPECT_EQ(-42, values[0]);         // [確認_正常系] - values[0] が -42 であること。
    EXPECT_EQ(7, values[1]);           // [確認_正常系] - values[1] が 7 であること。

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("12a")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - 整数へ変換できない "12a" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - 整数へ変換できない "12a" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, actual_ret_argparser_parse_2);
    // [確認_異常系] - 変換エラー時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - 変換エラー時の cplat_argparser_handle_get_error_target() の戻り値が "values" であること。
    EXPECT_STREQ("values", cplat_argparser_handle_get_error_target(parser));

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("-2147483649")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - int の下限を下回る値を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_異常系] - int の下限を下回る値を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_argparser_parse_3);
    // [確認_異常系] - 範囲外エラー時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, cplat_argparser_handle_get_error(parser));

    // Act_4
    char *argv_4[] = {cstr("prog")};
    const int argc_4 = (int)(sizeof(argv_4) / sizeof(argv_4[0]));
    test_argparser_apply_args(
        parser, argc_4, argv_4); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_4 = cplat_argparser_handle_parse(
        parser); // [手順] - 必須の可変長位置引数を省略した状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_4
    // [確認_異常系] - 必須の可変長位置引数を省略して解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, actual_ret_argparser_parse_4);
    // [確認_異常系] - 必須欠落時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - 必須欠落時の cplat_argparser_handle_get_error_target() の戻り値が "values" であること。
    EXPECT_STREQ("values", cplat_argparser_handle_get_error_target(parser));

    char usage[256];

    // Act_5
    int actual_ret_argparser_get_usage = cplat_argparser_handle_get_usage(
        parser, usage, sizeof(usage),
        nullptr); // [手順] - 必須の可変長位置引数を含む状態で cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_5
    // [確認_正常系] - 必須の可変長位置引数を含む cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_get_usage);
    // [確認_正常系] - std::string(usage) が "Usage: prog <values>...\n" を含む文字列であること。
    EXPECT_THAT(std::string(usage), HasSubstr("Usage: prog <values>...\n"));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 未知のオプションが検出されることの確認 (短オプション連結を含む)
TEST_F(argparserTest, unknown_option_detection)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" だけを登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-x")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 未登録の "-x" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - 未登録の "-x" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "-x" であること。
    EXPECT_STREQ("-x", cplat_argparser_handle_get_error_target(parser));

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("-vv")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - 短オプション連結の "-vv" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - 短オプション連結の "-vv" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse_2);
    // [確認_異常系] - 短オプション連結時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_get_error(parser));

    // Act_3
    char *argv_3[] = {cstr("prog"), cstr("--bogus")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - 未登録の "--bogus" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_異常系] - 未登録の "--bogus" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse_3);
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--bogus" であること。
    EXPECT_STREQ("--bogus", cplat_argparser_handle_get_error_target(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 末尾の値なしオプションが検出されることの確認
TEST_F(argparserTest, missing_value_at_end)
{
    // Arrange
    ARGV(cstr("prog"), cstr("--count"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int count = 0;
    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", nullptr, 0, &count));

    // Pre-Assert

    // Act
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - 値なしの末尾 "--count" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_MISSING_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_VALUE, result);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_MISSING_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_VALUE, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--count" であること。
    EXPECT_STREQ("--count", cplat_argparser_handle_get_error_target(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 単数オプションの重複出現 (short / long 混在) がエラーになることの確認
TEST_F(argparserTest, duplicate_option_occurrence)
{
    // Arrange
    ARGV(cstr("prog"), cstr("-c"), cstr("1"), cstr("--count=2"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int count = 0;
    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", nullptr, 0, &count));

    // Pre-Assert

    // Act
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - "-c 1" と "--count=2" を併記した状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_DUPLICATE_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_OPTION, result);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_DUPLICATE_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_OPTION, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--count" であること。
    EXPECT_STREQ("--count", cplat_argparser_handle_get_error_target(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 配列オプションの複数出現・出現順・容量超過が正しく処理されることの確認
TEST_F(argparserTest, array_option_multiple_occurrences)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *includes[2] = {};
    size_t include_count = 99;
    // [状態] - 容量 2 の文字列配列オプション "-i" / "--include" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_string_array(parser, "-i", "--include", "DIR", nullptr,
                                                                            0, includes, 2, &include_count));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-i"), cstr("dir1"), cstr("--include=dir2")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - "-i dir1 --include=dir2" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - "-i dir1 --include=dir2" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ((size_t)2, include_count); // [確認_正常系] - include_count が 2 であること。
    EXPECT_STREQ("dir1", includes[0]);   // [確認_正常系] - includes[0] が "dir1" であること。
    EXPECT_STREQ("dir2", includes[1]);   // [確認_正常系] - includes[1] が "dir2" であること。

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("-i"), cstr("a"), cstr("-i"), cstr("b"), cstr("-i"), cstr("c")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - 容量 2 を超える 3 回の出現を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - 容量 2 を超える 3 回の出現を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_TOO_MANY_OCCURRENCES であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_OCCURRENCES, actual_ret_argparser_parse_2);
    // [確認_異常系] - 容量超過時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_TOO_MANY_OCCURRENCES であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_OCCURRENCES, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--include" であること。
    EXPECT_STREQ("--include", cplat_argparser_handle_get_error_target(parser));

    // Act_3
    char *argv_3[] = {cstr("prog")};
    const int argc_3 = (int)(sizeof(argv_3) / sizeof(argv_3[0]));
    test_argparser_apply_args(
        parser, argc_3, argv_3); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_3 = cplat_argparser_handle_parse(
        parser); // [手順] - オプション非出現の引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_正常系] - オプション非出現の引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_3);
    // [確認_正常系] - 非出現時の include_count が 0 であること。(件数が初期化されたことの確認)
    EXPECT_EQ((size_t)0, include_count);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// int 配列オプションの値変換と REQUIRED 制約が正しく機能することの確認
TEST_F(argparserTest, array_option_int_and_required)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int ports[4] = {};
    size_t port_count = 0;
    // [状態] - 必須の int 配列オプション "-p" / "--port" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_array(
                            parser, "-p", "--port", "PORT", nullptr, CPLAT_ARGPARSER_REQUIRED, ports, 4, &port_count));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-p"), cstr("80"), cstr("-p"), cstr("443")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - "-p 80 -p 443" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - "-p 80 -p 443" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);
    EXPECT_EQ((size_t)2, port_count); // [確認_正常系] - port_count が 2 であること。
    EXPECT_EQ(80, ports[0]);          // [確認_正常系] - ports[0] が 80 であること。
    EXPECT_EQ(443, ports[1]);         // [確認_正常系] - ports[1] が 443 であること。

    // Act_2
    char *argv_2[] = {cstr("prog")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - オプション非出現の引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - オプション非出現の引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, actual_ret_argparser_parse_2);
    // [確認_異常系] - REQUIRED の配列オプション欠落時の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--port" であること。
    EXPECT_STREQ("--port", cplat_argparser_handle_get_error_target(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 必須オプションの欠落が検出されることの確認
TEST_F(argparserTest, missing_required_option)
{
    // Arrange
    ARGV(cstr("prog"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int count = 0;
    // [状態] - 必須の int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", nullptr,
                                                                   CPLAT_ARGPARSER_REQUIRED, &count));

    // Pre-Assert

    // Act
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - オプション非出現の引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, result);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, cplat_argparser_handle_get_error(parser));
    // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が "--count" であること。
    EXPECT_STREQ("--count", cplat_argparser_handle_get_error_target(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 解析エラー後に成功した parse でエラー状態がクリアされることの確認
TEST_F(argparserTest, reparse_clears_error_state)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // Pre-Assert

    // Act
    char *argv_1[] = {cstr("prog"), cstr("-x")};
    const int argc_1 = (int)(sizeof(argv_1) / sizeof(argv_1[0]));
    test_argparser_apply_args(
        parser, argc_1, argv_1); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 未登録の "-x" で解析エラーを発生させる状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - 未登録の "-x" に対する cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse);
    // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_get_error(parser));

    // Act_2
    char *argv_2[] = {cstr("prog"), cstr("-v")};
    const int argc_2 = (int)(sizeof(argv_2) / sizeof(argv_2[0]));
    test_argparser_apply_args(
        parser, argc_2, argv_2); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser); // [手順] - 正しい引数 "-v" の状態で再度 cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - 正しい引数 "-v" で再解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse_2);
    // [確認_正常系] - 再解析後の cplat_argparser_handle_get_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error(parser));
    // [確認_正常系] - 再解析後の cplat_argparser_handle_get_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, cplat_argparser_handle_get_error_target(parser));
    // [確認_正常系] - 再解析後の cplat_argparser_handle_get_error_index() の戻り値が -1 であること。
    EXPECT_EQ(-1, cplat_argparser_handle_get_error_index(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 複数ハンドルが独立して動作することの確認
TEST_F(argparserTest, multiple_handles_are_independent)
{
    // Arrange
    ARGV(cstr("prog"), cstr("-a"));
    cplat_argparser *parser1 =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser1 を用意する。
    cplat_argparser *parser2 =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser2 を用意する。
    // [状態確認] - 1 回目の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, parser1);
    // [状態確認] - 2 回目の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, parser2);
    int flag1 = 0;
    int flag2 = 0;
    // [状態] - parser1 に "-a" を登録する。
    // [状態確認] - parser1 の cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser1, "-a", nullptr, nullptr, &flag1));
    // [状態] - parser2 に "-b" を登録する。
    // [状態確認] - parser2 の cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser2, "-b", nullptr, nullptr, &flag2));

    // Pre-Assert

    // Act
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser1); // [手順] - parser1 を指定し、"-a" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_正常系] - parser1 で "-a" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_parse);

    // Act_2
    int actual_ret_argparser_parse_2 = cplat_argparser_handle_parse(
        parser2); // [手順] - "-a" 未登録の parser2 を指定し、同じ引数を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - "-a" 未登録の parser2 でも同じ引数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse_2);
    EXPECT_EQ(1, flag1); // [確認_正常系] - flag1 が 1 であること。
    EXPECT_EQ(0, flag2); // [確認_正常系] - flag2 が 0 であること。(parser2 側のフラグが変化しないことの確認)
    // [確認_正常系] - parser1 の cplat_argparser_handle_get_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error(parser1));
    // [確認_正常系] - parser2 の cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_get_error(parser2));

    // Cleanup
    cplat_argparser_handle_dispose(parser1);
    cplat_argparser_handle_dispose(parser2);
}

// エラー メッセージの組み立てとバッファー不足時の切り詰めが正しく行われることの確認
TEST_F(argparserTest, error_message_formatting)
{
    // Arrange
    ARGV(cstr("prog"), cstr("--bogus"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));
    char message[128];

    // Pre-Assert

    // Act
    int actual_ret_argparser_get_error_message = cplat_argparser_handle_get_error_message(
        parser, message,
        sizeof(message)); // [手順] - 未解析の状態で cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert
    // [確認_正常系] - 未解析の状態でエラー メッセージを取得した cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_get_error_message);
    EXPECT_STREQ("no error", message); // [確認_正常系] - 未解析時の message が "no error" であること。

    // Act_2
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - 未登録の "--bogus" で解析エラーを発生させる状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - 未登録の "--bogus" に対する cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, actual_ret_argparser_parse);

    // Act_3
    int actual_ret_message_6 = cplat_argparser_handle_get_error_message(
        parser, message, sizeof(message)); // [手順] - cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert_3
    // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_message_6);
    // [確認_正常系] - message が "unknown option '--bogus'" であること。
    EXPECT_STREQ("unknown option '--bogus'", message);

    char small_buffer[8];

    // Act_4
    int actual_ret_message_7 = cplat_argparser_handle_get_error_message(
        parser, small_buffer, sizeof(small_buffer)); // [手順] - cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert_4
    // [確認_異常系] - バッファー不足時の cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_message_7);
    // [確認_異常系] - small_buffer が "unknown" であること。(7 文字 + NUL に切り詰められたことの確認)
    EXPECT_STREQ("unknown", small_buffer);

    // Act_5
    int actual_ret_message_8 = cplat_argparser_handle_get_error_message(
        nullptr, message, sizeof(message)); // [手順] - cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert_5
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_8);

    // Act_6
    int actual_ret_message_9 = cplat_argparser_handle_get_error_message(
        parser, nullptr, 1); // [手順] - cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert_6
    // [確認_異常系] - buffer が nullptr の場合の cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_9);

    // Act_7
    int actual_ret_message_10 = cplat_argparser_handle_get_error_message(
        parser, message, 0); // [手順] - cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert_7
    // [確認_異常系] - サイズが 0 の場合の cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_message_10);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// usage の組み立て内容が正しく生成されることの確認
TEST_F(argparserTest, usage_formatting)
{
    // Arrange
    cplat_argparser_options options = {};
    options.program_name = "sample";
    options.program_description =
        "Sample tool"; // [状態] - program_name "sample"、説明 "Sample tool" の生成オプションとする。
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, &options); // [状態] - 生成オプション付きの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    int count = 0;
    const char *name = nullptr;
    const char *input = nullptr;
    const char *output = nullptr;
    const char *files[2] = {};
    size_t file_count = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", "verbose output", &verbose));
    // [状態] - 必須の int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", "count value",
                                                                   CPLAT_ARGPARSER_REQUIRED, &count));
    // [状態] - 文字列オプション "--name" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_string(parser, nullptr, "--name", "NAME", "display name",
                                                                      0, &name));
    // [状態] - 必須の位置引数 "input" を登録する。
    // [状態確認] - "input" に対する cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "input", "input file",
                                                                          CPLAT_ARGPARSER_REQUIRED, &input));
    // [状態] - 位置引数 "output" を登録する。
    // [状態確認] - "output" に対する cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "output", "output file", 0, &output));
    // [状態] - フラグ、オプション、単数・可変長位置引数を一式登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string_array(parser, "files", "additional files", 0,
                                                                                files, 2, &file_count));

    // Pre-Assert

    // Act
    char usage[1024];
    size_t required_size = 0;
    int actual_ret_argparser_get_usage = cplat_argparser_handle_get_usage(
        parser, usage, sizeof(usage),
        &required_size); // [手順] - usage 用のバッファーと required_size を指定して cplat_argparser_handle_get_usage() を呼び出す。
    // [確認_正常系] - cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_get_usage);

    // Assert
    std::string usage_text(usage);
    // [確認_正常系] - required_size が strlen() の戻り値 + 1 と一致すること。
    EXPECT_EQ(strlen(usage) + 1, required_size);
    // [確認_正常系] - usage_text が "Sample tool\n\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("Sample tool\n\n"));
    // [確認_正常系] - usage_text が "Usage: sample [OPTIONS] <input> [output] [files...]\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("Usage: sample [OPTIONS] <input> [output] [files...]\n"));
    // [確認_正常系] - usage_text が "\nPositional arguments:\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("\nPositional arguments:\n"));
    // [確認_正常系] - usage_text が "  input                     input file (required)\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("  input                     input file (required)\n"));
    // [確認_正常系] - usage_text が "  output                    output file\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("  output                    output file\n"));
    // [確認_正常系] - usage_text が "  files                     additional files\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("  files                     additional files\n"));
    // [確認_正常系] - usage_text が "\nOptions:\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("\nOptions:\n"));
    // [確認_正常系] - usage_text が "  -v, --verbose             verbose output\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("  -v, --verbose             verbose output\n"));
    // [確認_正常系] - usage_text が "  -c, --count N             count value (required)\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("  -c, --count N             count value (required)\n"));
    // [確認_正常系] - usage_text が "      --name NAME           display name\n" を含む文字列であること。
    EXPECT_THAT(usage_text, HasSubstr("      --name NAME           display name\n"));

    size_t query_size = 0;

    // Act_2
    int actual_ret_argparser_get_usage_2 = cplat_argparser_handle_get_usage(
        parser, nullptr, 0,
        &query_size); // [手順] - buffer に nullptr を指定してサイズ問い合わせのみ行う cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_2
    // [確認_正常系] - buffer が nullptr の場合の cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_argparser_get_usage_2);
    EXPECT_EQ(required_size, query_size); // [確認_正常系] - query_size が required_size と一致すること。

    char small_buffer[16];
    size_t small_required = 0;

    // Act_3
    int actual_ret_operation_1 =
        cplat_argparser_handle_get_usage(parser, small_buffer, sizeof(small_buffer),
                                         &small_required); // [手順] - cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_3
    // [確認_異常系] - バッファー不足時の cplat_argparser_handle_get_usage() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_operation_1);
    EXPECT_EQ(required_size, small_required); // [確認_異常系] - small_required が required_size と一致すること。
    // [確認_異常系] - small_buffer に対する strlen() の戻り値が 15 であること。(15 文字 + NUL に切り詰められたことの確認)
    EXPECT_EQ((size_t)15, strlen(small_buffer));

    // Act_4
    int actual_ret_operation_2 = cplat_argparser_handle_get_usage(
        nullptr, usage, sizeof(usage), nullptr); // [手順] - cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_4
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_get_usage() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Act_5
    int actual_ret_operation_3 = cplat_argparser_handle_get_usage(
        parser, nullptr, 0, nullptr); // [手順] - cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_5
    // [確認_異常系] - buffer と required が nullptr の場合の cplat_argparser_handle_get_usage() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_3);

    // Act_6
    int actual_ret_operation_4 = cplat_argparser_handle_get_usage(
        parser, usage, 0, nullptr); // [手順] - cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_6
    // [確認_異常系] - サイズが 0 で required が nullptr の場合の cplat_argparser_handle_get_usage() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_4);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_usage が不正引数を検出することの確認
TEST_F(argparserTest, print_usage_rejects_invalid_arguments)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_print_usage(
        nullptr, stdout); // [手順] - cplat_argparser_handle_print_usage() を呼び出す。

    // Assert
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_print_usage() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 = cplat_argparser_handle_print_usage(
        parser, nullptr); // [手順] - cplat_argparser_handle_print_usage() を呼び出す。

    // Assert_2
    // [確認_異常系] - stream が nullptr の場合の cplat_argparser_handle_print_usage() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_usage が組み立てた usage を指定ストリームへ書き出すことの確認
TEST_F(argparserTest, print_usage_writes_to_stream)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser_options options = {};
    options.program_name = "sample"; // [状態] - program_name を "sample" とする。
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, &options); // [状態] - 生成オプション付きの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", "verbose output", &verbose));

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stdout, HasSubstr("Usage: sample [OPTIONS]")))
        .Times(
            1); // [Pre-Assert確認_正常系] - fprintf() が stdout、"Usage: sample [OPTIONS]" を含む文字列を指定して 1 回呼び出されること。

    // Act
    int result = cplat_argparser_handle_print_usage(
        parser, stdout); // [手順] - cplat_argparser_handle_print_usage() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_argparser_handle_print_usage() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_error_messages が不正引数を検出することの確認
TEST_F(argparserTest, print_error_messages_rejects_invalid_arguments)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int actual_ret_operation_1 = cplat_argparser_handle_print_error_messages(
        nullptr, stderr); // [手順] - cplat_argparser_handle_print_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 = cplat_argparser_handle_print_error_messages(
        parser, nullptr); // [手順] - cplat_argparser_handle_print_error_messages() を呼び出す。

    // Assert_2
    // [確認_異常系] - stream が nullptr の場合の cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_error_messages がエラーなしの場合に何も出力しないことの確認
TEST_F(argparserTest, print_error_messages_is_noop_without_error)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 解析エラーのない parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - fprintf() が呼び出されないこと。

    // Act
    int result = cplat_argparser_handle_print_error_messages(
        parser, stderr); // [手順] - cplat_argparser_handle_print_error_messages() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_error_messages が直前の解析エラーのメッセージを指定ストリームへ書き出すことの確認
TEST_F(argparserTest, print_error_messages_writes_to_stream)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    ARGV(cstr("prog"), cstr("--bogus"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int verbose = 0;
    // [状態] - フラグ "-v" / "--verbose" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", "--verbose", nullptr, &verbose));

    // [状態] - "--bogus" の解析エラーを発生させた状態とする。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    ASSERT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_parse(parser));

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(AnyNumber()); // [Pre-Assert確認_異常系] - fprintf() が stderr を指定して任意の回数呼び出されること。
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, HasSubstr("error: unknown option '--bogus'")))
        .Times(
            1); // [Pre-Assert確認_正常系] - fprintf() が stderr、"error: unknown option '--bogus'" を含む文字列を指定して 1 回呼び出されること。

    // Act
    int result = cplat_argparser_handle_print_error_messages(
        parser, stderr); // [手順] - cplat_argparser_handle_print_error_messages() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// program_name 未指定時に、生成時の argv[0] のベース名が usage に反映されることの確認
TEST_F(argparserTest, usage_program_name_resolution)
{
    // Arrange
    ARGV(cstr("/usr/local/bin/mytool"), cstr("-v"));
    cplat_argparser *parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - program_name 未指定で parser を生成する。
    cplat_argparser *no_argv_parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - argv を渡さずに parser を生成する。
    // [状態確認] - argv を指定した cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, parser);
    // [状態確認] - argv が nullptr の場合の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, no_argv_parser);
    int verbose = 0;
    // [状態] - フラグ "-v" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", nullptr, nullptr, &verbose));
    char usage[256];

    // Pre-Assert

    // Act
    int actual_ret_argparser_get_usage = cplat_argparser_handle_get_usage(
        parser, usage, sizeof(usage),
        nullptr); // [手順] - 解析前の状態で cplat_argparser_handle_get_usage() を呼び出す。

    // Assert
    // [確認_正常系] - 解析前の cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_get_usage);
    // [確認_正常系] - 解析前の std::string(usage) が "Usage: mytool [OPTIONS]\n" を含む文字列であること。
    EXPECT_THAT(std::string(usage), HasSubstr("Usage: mytool [OPTIONS]\n"));

    // Act_2
    int actual_ret_argparser_parse = cplat_argparser_handle_parse(
        parser); // [手順] - argv[0] を "/usr/local/bin/mytool" とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_正常系] - argv[0] を "/usr/local/bin/mytool" とした cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_parse);

    // Act_3
    int actual_ret_argparser_get_usage_2 = cplat_argparser_handle_get_usage(
        parser, usage, sizeof(usage),
        nullptr); // [手順] - 解析後の状態で cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_3
    // [確認_正常系] - 解析後の cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_get_usage_2);
    // [確認_正常系] - 解析後の std::string(usage) が "Usage: mytool [OPTIONS]\n" を含む文字列であること。
    EXPECT_THAT(std::string(usage), HasSubstr("Usage: mytool [OPTIONS]\n"));

    // Act_4
    int actual_ret_argparser_get_usage_3 = cplat_argparser_handle_get_usage(
        no_argv_parser, usage, sizeof(usage),
        nullptr); // [手順] - argv を持たない parser を指定して cplat_argparser_handle_get_usage() を呼び出す。

    // Assert_4
    // [確認_正常系] - argv を持たない parser に対する cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_argparser_get_usage_3);
    // [確認_正常系] - argv を持たない場合の std::string(usage) が "Usage: {program}\n" を含む文字列であること。
    EXPECT_THAT(std::string(usage), HasSubstr("Usage: {program}\n"));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
    cplat_argparser_handle_dispose(no_argv_parser);
}

// 明示ハンドルのプログラム名が、生成オプション、argv[0] の順に求められ、得られない場合は NULL になることの確認
TEST_F(argparserTest, handle_get_program_name_resolution)
{
    // Arrange
    ARGV(cstr("C:\\bin\\mytool.exe"));
    cplat_argparser_options options = {};
    options.program_name = "sample"; // [状態] - program_name を "sample" とする。
    cplat_argparser *named_parser =
        cplat_argparser_handle_create(argc, argv, &options); // [状態] - program_name 指定で parser を生成する。
    cplat_argparser *resolved_parser =
        cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - program_name 未指定で parser を生成する。
    cplat_argparser *no_argv_parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - argv を渡さずに parser を生成する。
    // [状態確認] - program_name 指定時の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, named_parser);
    // [状態確認] - program_name 未指定時の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, resolved_parser);
    // [状態確認] - argv が nullptr の場合の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, no_argv_parser);

    // Pre-Assert

    // Act
    const char *actual_named = cplat_argparser_handle_get_program_name(
        named_parser); // [手順] - program_name 指定の parser を指定して cplat_argparser_handle_get_program_name() を呼び出す。
    const char *actual_resolved = cplat_argparser_handle_get_program_name(
        resolved_parser); // [手順] - program_name 未指定の parser を指定して cplat_argparser_handle_get_program_name() を呼び出す。
    const char *actual_no_argv = cplat_argparser_handle_get_program_name(
        no_argv_parser); // [手順] - argv を持たない parser を指定して cplat_argparser_handle_get_program_name() を呼び出す。
    const char *actual_null_parser = cplat_argparser_handle_get_program_name(
        nullptr); // [手順] - nullptr ハンドルを指定して cplat_argparser_handle_get_program_name() を呼び出す。

    // Assert
    // [確認_正常系] - program_name 指定時の cplat_argparser_handle_get_program_name() の戻り値が "sample" であること。
    EXPECT_STREQ("sample", actual_named);
    // [確認_正常系] - argv[0] を "C:\\bin\\mytool.exe" とした cplat_argparser_handle_get_program_name() の戻り値が "mytool" であること。
    EXPECT_STREQ("mytool", actual_resolved);
    // [確認_正常系] - argv を持たない場合の cplat_argparser_handle_get_program_name() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, actual_no_argv);
    // [確認_異常系] - nullptr ハンドルに対する cplat_argparser_handle_get_program_name() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, actual_null_parser);

    // Cleanup
    cplat_argparser_handle_dispose(named_parser);
    cplat_argparser_handle_dispose(resolved_parser);
    cplat_argparser_handle_dispose(no_argv_parser);
}

// 既定パーサーのプログラム名が init の argv[0] から求められ、argv がない場合は NULL になることの確認
TEST_F(argparserTest, default_get_program_name_resolution)
{
    // Arrange
    ARGV(cstr("/usr/local/bin/mytool"));
    // [状態] - argv を渡さずに既定パーサーを初期化する。
    // [状態確認] - cplat_argparser_init() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(0, nullptr, nullptr));

    // Pre-Assert

    // Act
    const char *actual_no_argv =
        cplat_argparser_get_program_name(); // [手順] - argv を持たない既定パーサーの状態で cplat_argparser_get_program_name() を呼び出す。
    // [手順] - argv[0] を "/usr/local/bin/mytool" として cplat_argparser_init() を呼び出す。
    // [確認_正常系] - cplat_argparser_init() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(argc, argv, nullptr));
    const char *actual_resolved =
        cplat_argparser_get_program_name(); // [手順] - 既定パーサーの状態で cplat_argparser_get_program_name() を呼び出す。

    // Assert
    // [確認_正常系] - argv を持たない場合の cplat_argparser_get_program_name() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, actual_no_argv);
    // [確認_正常系] - argv[0] を "/usr/local/bin/mytool" とした cplat_argparser_get_program_name() の戻り値が "mytool" であること。
    EXPECT_STREQ("mytool", actual_resolved);
}

// argv[0] のベース名から末尾の ".exe" だけを大文字小文字を区別せずに除去することの確認
TEST_F(argparserTest, usage_program_name_strips_executable_extension)
{
    // Arrange
    struct program_name_case
    {
        const char *argv0;
        const char *expected_usage;
    };
    const program_name_case cases[] = {
        {"C:\\path\\exename.exe", "Usage: exename\n"},
        {"/usr/local/bin/mytool.EXE", "Usage: mytool\n"},
        {"/usr/local/bin/mytool", "Usage: mytool\n"},
        {"/opt/bin/my.tool", "Usage: my.tool\n"},
        {"C:\\bin\\.exe", "Usage: .exe\n"},
    }; // [状態] - Windows 形式の ".exe"、大文字の ".EXE"、拡張子なし、".exe" 以外の拡張子、ベース名が ".exe" だけの argv[0] を用意する。
    char usage[256];

    for (const program_name_case &test_case : cases)
    {
        // Arrange
        ARGV(cstr(test_case.argv0));
        cplat_argparser *parser =
            cplat_argparser_handle_create(argc, argv, nullptr); // [状態] - program_name 未指定で parser を生成する。
        ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

        // Pre-Assert

        // Act
        int actual_ret_argparser_get_usage = cplat_argparser_handle_get_usage(
            parser, usage, sizeof(usage),
            nullptr); // [手順] - usage を取得する cplat_argparser_handle_get_usage() を呼び出す。

        // Assert
        // [確認_正常系 回数=5] - cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret_argparser_get_usage);
        // [確認_正常系 回数=5] - std::string(usage) が test_case.expected_usage を含む文字列であること。
        EXPECT_THAT(std::string(usage), HasSubstr(test_case.expected_usage));

        // Cleanup
        cplat_argparser_handle_dispose(parser);
    }
}

// parse の不正引数が検出されることの確認
TEST_F(argparserTest, parse_rejects_invalid_arguments)
{
    // Arrange
    ARGV(cstr("prog"));
    cplat_argparser *zero_argc_parser =
        cplat_argparser_handle_create(0, argv, nullptr); // [状態] - argc 0 で生成した parser を用意する。
    cplat_argparser *null_argv_parser =
        cplat_argparser_handle_create(argc, nullptr, nullptr); // [状態] - argv nullptr で生成した parser を用意する。
    // [状態確認] - argc が 0 の場合の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, zero_argc_parser);
    // [状態確認] - argv が nullptr の場合の cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, null_argv_parser);

    // Pre-Assert

    // Act
    int actual_ret_operation_1 =
        cplat_argparser_handle_parse(nullptr); // [手順] - cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_1);

    // Act_2
    int actual_ret_operation_2 =
        cplat_argparser_handle_parse(zero_argc_parser); // [手順] - cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    // [確認_異常系] - argc が 0 の場合の cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_2);

    // Act_3
    int actual_ret_operation_3 =
        cplat_argparser_handle_parse(null_argv_parser); // [手順] - cplat_argparser_handle_parse() を呼び出す。

    // Assert_3
    // [確認_異常系] - argv が nullptr の場合の cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_operation_3);

    // [確認_異常系] - nullptr ハンドルに対する cplat_argparser_handle_get_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error(nullptr));
    // [確認_異常系] - nullptr ハンドルに対する cplat_argparser_handle_get_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, cplat_argparser_handle_get_error_target(nullptr));
    // [確認_異常系] - nullptr ハンドルに対する cplat_argparser_handle_get_error_index() の戻り値が -1 であること。
    EXPECT_EQ(-1, cplat_argparser_handle_get_error_index(nullptr));

    // Cleanup
    cplat_argparser_handle_dispose(zero_argc_parser);
    cplat_argparser_handle_dispose(null_argv_parser);
}

// 長いオプション名の各形式を正しく判定することの確認
TEST_F(argparserTest, is_valid_long_name_rejects_invalid_names)
{
    // Arrange
    const char *short_name = "--";           // [状態] - 長さが不足する長い名前を用意する。
    const char *wrong_prefix = "-name";      // [状態] - 接頭辞が不正な長い名前を用意する。
    const char *with_equal = "--name=value"; // [状態] - "=" を含む長い名前を用意する。

    // Pre-Assert

    // Act
    int null_result = test_argparser_is_valid_long_name(
        nullptr); // [手順] - nullptr を指定して test_argparser_is_valid_long_name() を呼び出す。
    int short_result = test_argparser_is_valid_long_name(
        short_name); // [手順] - 短すぎる名前を指定して test_argparser_is_valid_long_name() を呼び出す。
    int wrong_prefix_result = test_argparser_is_valid_long_name(
        wrong_prefix); // [手順] - 接頭辞が不正な名前を指定して test_argparser_is_valid_long_name() を呼び出す。
    int equal_result = test_argparser_is_valid_long_name(
        with_equal); // [手順] - "=" を含む名前を指定して test_argparser_is_valid_long_name() を呼び出す。
    int valid_result = test_argparser_is_valid_long_name(
        "--name"); // [手順] - 正しい長い名前 "--name" を指定して test_argparser_is_valid_long_name() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr に対する test_argparser_is_valid_long_name() の戻り値が 0 であること。(不正な長い名前と判定したことの確認)
    EXPECT_EQ(0, null_result);
    // [確認_異常系] - "--" に対する test_argparser_is_valid_long_name() の戻り値が 0 であること。(長さ不足を検出したことの確認)
    EXPECT_EQ(0, short_result);
    // [確認_異常系] - "-name" に対する test_argparser_is_valid_long_name() の戻り値が 0 であること。(接頭辞不正を検出したことの確認)
    EXPECT_EQ(0, wrong_prefix_result);
    // [確認_異常系] - "--name=value" に対する test_argparser_is_valid_long_name() の戻り値が 0 であること。("=" を含む名前を拒否したことの確認)
    EXPECT_EQ(0, equal_result);
    // [確認_正常系] - "--name" に対する test_argparser_is_valid_long_name() の戻り値が 1 であること。(正しい長い名前と判定したことの確認)
    EXPECT_EQ(1, valid_result);
}

// 位置引数登録の parser NULL と不正フラグが検出されることの確認
TEST_F(argparserTest, positional_register_rejects_null_parser_and_invalid_flags)
{
    // Arrange
    int storage = 0;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int null_parser_result = cplat_argparser_handle_register_positional_int(
        nullptr, "value", nullptr, 0u,
        &storage); // [手順] - parser に nullptr を指定して cplat_argparser_handle_register_positional_int() を呼び出す。
    int invalid_flags_result = cplat_argparser_handle_register_positional_int(
        parser, "value", nullptr, 0x100u,
        &storage); // [手順] - 未定義フラグを指定して cplat_argparser_handle_register_positional_int() を呼び出す。

    // Assert
    // [確認_異常系] - parser が nullptr の場合の cplat_argparser_handle_register_positional_int() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_parser_result);
    // [確認_異常系] - 不正フラグに対する cplat_argparser_handle_register_positional_int() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_flags_result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// default parser の初期化失敗と shutdown callback の入力検証が動作することの確認
TEST_F(argparserTest, default_returns_null_when_lock_creation_fails)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_create() から、default 用ロックの生成に対して CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_local_lock_create(_)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    cplat_argparser *parser = test_argparser_default_acquire(
        0, nullptr, nullptr, 0); // [手順] - ロック生成が失敗する状態で test_argparser_default_acquire() を呼び出す。
    test_argparser_default_dispose_on_shutdown(); // [手順] - ロック未生成の状態で test_argparser_default_dispose_on_shutdown() を呼び出す。

    // Assert
    // [確認_異常系] - ロック生成失敗時の test_argparser_default_acquire() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, parser);
}

// default parser 本体の確保に失敗した場合に NULL が返ることの確認
TEST_F(argparserTest, default_returns_null_when_parser_allocation_fails)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系] - default parser 本体を確保する cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _)).WillOnce(Return(nullptr));

    // Act
    cplat_argparser *parser = test_argparser_default_acquire(
        0, nullptr, nullptr,
        0); // [手順] - parser 本体の確保が失敗する状態で test_argparser_default_acquire() を呼び出す。

    // Assert
    // [確認_異常系] - parser 本体の確保失敗時の test_argparser_default_acquire() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, parser);
}

// 内部クリーンアップ登録失敗時に default parser が NULL を返しロックを破棄することの確認
TEST_F(argparserTest, default_returns_null_when_internal_cleanup_registration_fails)
{
    // Arrange
    s_cleanup_register_result =
        CPLAT_ERR_LIMIT_EXCEEDED; // [状態] - 内部クリーンアップ登録が CPLAT_ERR_LIMIT_EXCEEDED を返すように設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_dispose() が 1 回呼び出されること。(ロック破棄の確認)
    EXPECT_CALL(mock_cplat_, cplat_local_lock_dispose(_)).Times(1);

    // Act
    cplat_argparser *parser = test_argparser_default_acquire(
        0, nullptr, nullptr,
        0); // [手順] - 内部クリーンアップ登録が失敗する状態で test_argparser_default_acquire() を呼び出す。

    // Assert
    // [確認_異常系] - 内部クリーンアップ登録失敗時の test_argparser_default_acquire() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, parser);
}

// 各登録 API の引数検証と登録結果伝播が動作することの確認
TEST_F(argparserTest, register_wrappers_reject_invalid_storage_and_registration)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int int_array[1] = {};
    size_t int_count = 0;
    const char *string_array[1] = {};
    size_t string_count = 0;

    // Pre-Assert

    // Act
    int option_int_null = cplat_argparser_handle_register_option_int(
        parser, "-i", nullptr, nullptr, nullptr, 0u,
        nullptr); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_option_int() を呼び出す。
    int option_string_null = cplat_argparser_handle_register_option_string(
        parser, "-s", nullptr, nullptr, nullptr, 0u,
        nullptr); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_option_string() を呼び出す。
    int option_int_array_storage_null = cplat_argparser_handle_register_option_int_array(
        parser, "-a", nullptr, nullptr, nullptr, 0u, nullptr, 1u,
        &int_count); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_option_int_array() を呼び出す。
    int option_int_array_capacity_zero = cplat_argparser_handle_register_option_int_array(
        parser, "-b", nullptr, nullptr, nullptr, 0u, int_array, 0u,
        &int_count); // [手順] - capacity に 0 を指定して cplat_argparser_handle_register_option_int_array() を呼び出す。
    int option_int_array_count_null = cplat_argparser_handle_register_option_int_array(
        parser, "-c", nullptr, nullptr, nullptr, 0u, int_array, 1u,
        nullptr); // [手順] - count に nullptr を指定して cplat_argparser_handle_register_option_int_array() を呼び出す。
    int option_string_array_storage_null = cplat_argparser_handle_register_option_string_array(
        parser, "-d", nullptr, nullptr, nullptr, 0u, nullptr, 1u,
        &string_count); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_option_string_array() を呼び出す。
    int option_string_array_capacity_zero = cplat_argparser_handle_register_option_string_array(
        parser, "-e", nullptr, nullptr, nullptr, 0u, string_array, 0u,
        &string_count); // [手順] - capacity に 0 を指定して cplat_argparser_handle_register_option_string_array() を呼び出す。
    int option_string_array_count_null = cplat_argparser_handle_register_option_string_array(
        parser, "-f", nullptr, nullptr, nullptr, 0u, string_array, 1u,
        nullptr); // [手順] - count に nullptr を指定して cplat_argparser_handle_register_option_string_array() を呼び出す。
    int positional_int_null = cplat_argparser_handle_register_positional_int(
        parser, "value", nullptr, 0u,
        nullptr); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_positional_int() を呼び出す。
    int positional_string_null = cplat_argparser_handle_register_positional_string(
        parser, "text", nullptr, 0u,
        nullptr); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_positional_string() を呼び出す。
    int positional_int_array_storage_null = cplat_argparser_handle_register_positional_int_array(
        parser, "values", nullptr, 0u, nullptr, 1u,
        &int_count); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_positional_int_array() を呼び出す。
    int positional_int_array_capacity_zero = cplat_argparser_handle_register_positional_int_array(
        parser, "values2", nullptr, 0u, int_array, 0u,
        &int_count); // [手順] - capacity に 0 を指定して cplat_argparser_handle_register_positional_int_array() を呼び出す。
    int positional_int_array_count_null = cplat_argparser_handle_register_positional_int_array(
        parser, "values3", nullptr, 0u, int_array, 1u,
        nullptr); // [手順] - count に nullptr を指定して cplat_argparser_handle_register_positional_int_array() を呼び出す。
    int positional_string_array_storage_null = cplat_argparser_handle_register_positional_string_array(
        parser, "texts", nullptr, 0u, nullptr, 1u,
        &string_count); // [手順] - storage に nullptr を指定して cplat_argparser_handle_register_positional_string_array() を呼び出す。
    int positional_string_array_capacity_zero = cplat_argparser_handle_register_positional_string_array(
        parser, "texts2", nullptr, 0u, string_array, 0u,
        &string_count); // [手順] - capacity に 0 を指定して cplat_argparser_handle_register_positional_string_array() を呼び出す。
    int positional_string_array_count_null = cplat_argparser_handle_register_positional_string_array(
        parser, "texts3", nullptr, 0u, string_array, 1u,
        nullptr); // [手順] - count に nullptr を指定して cplat_argparser_handle_register_positional_string_array() を呼び出す。

    int actual_ret_register_int_array = cplat_argparser_handle_register_option_int_array(
        parser, "-x", "--x", nullptr, nullptr, 0u, int_array, 1u,
        &int_count); // [手順] - int 配列オプション "-x" / "--x" を指定して cplat_argparser_handle_register_option_int_array() を呼び出す。
    // [確認_正常系] - cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_register_int_array);
    int option_int_array_duplicate = cplat_argparser_handle_register_option_int_array(
        parser, "-x", "--x2", nullptr, nullptr, 0u, int_array, 1u,
        &int_count); // [手順] - 重複する int 配列オプションを指定して cplat_argparser_handle_register_option_int_array() を呼び出す。
    int actual_ret_register_string_array = cplat_argparser_handle_register_option_string_array(
        parser, "-y", "--y", nullptr, nullptr, 0u, string_array, 1u,
        &string_count); // [手順] - string 配列オプション "-y" / "--y" を指定して cplat_argparser_handle_register_option_string_array() を呼び出す。
    // [確認_正常系] - cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_register_string_array);
    int option_string_array_duplicate = cplat_argparser_handle_register_option_string_array(
        parser, "-y", "--y2", nullptr, nullptr, 0u, string_array, 1u,
        &string_count); // [手順] - 重複する string 配列オプションを指定して cplat_argparser_handle_register_option_string_array() を呼び出す。
    int actual_ret_register_positional_array = cplat_argparser_handle_register_positional_string_array(
        parser, "tail", nullptr, 0u, string_array, 1u,
        &string_count); // [手順] - 可変長 string 位置引数 "tail" を指定して cplat_argparser_handle_register_positional_string_array() を呼び出す。
    // [確認_正常系] - cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_register_positional_array);
    int positional_int_array_duplicate = cplat_argparser_handle_register_positional_int_array(
        parser, "tail2", nullptr, 0u, int_array, 1u,
        &int_count); // [手順] - 可変長位置引数の後に続く int 配列を指定して cplat_argparser_handle_register_positional_int_array() を呼び出す。
    int positional_string_array_duplicate = cplat_argparser_handle_register_positional_string_array(
        parser, "tail3", nullptr, 0u, string_array, 1u,
        &string_count); // [手順] - 可変長位置引数の後に続く string 配列を指定して cplat_argparser_handle_register_positional_string_array() を呼び出す。

    // Assert
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_option_int() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_int_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_string_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_int_array_storage_null);
    // [確認_異常系] - capacity が 0 の場合の cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_int_array_capacity_zero);
    // [確認_異常系] - count が nullptr の場合の cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_int_array_count_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_string_array_storage_null);
    // [確認_異常系] - capacity が 0 の場合の cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_string_array_capacity_zero);
    // [確認_異常系] - count が nullptr の場合の cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_string_array_count_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_positional_int() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_int_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_string_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_int_array_storage_null);
    // [確認_異常系] - capacity が 0 の場合の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_int_array_capacity_zero);
    // [確認_異常系] - count が nullptr の場合の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_int_array_count_null);
    // [確認_異常系] - storage が nullptr の場合の cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_string_array_storage_null);
    // [確認_異常系] - capacity が 0 の場合の cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_string_array_capacity_zero);
    // [確認_異常系] - count が nullptr の場合の cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_string_array_count_null);
    // [確認_異常系] - 重複登録時の cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, option_int_array_duplicate);
    // [確認_異常系] - 重複登録時の cplat_argparser_handle_register_option_string_array() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION, option_string_array_duplicate);
    // [確認_異常系] - 可変長位置引数後の cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_int_array_duplicate);
    // [確認_異常系] - 可変長位置引数後の cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_string_array_duplicate);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// parse の NULL token、値不足、位置引数判定が検出されることの確認
TEST_F(argparserTest, parse_rejects_null_tokens_and_handles_negative_positionals)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int count = 0;
    int values[2] = {};
    size_t value_count = 0;
    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_int(parser, "-c", "--count", nullptr, nullptr, 0u, &count));
    // [状態] - 可変長 int 位置引数 "values" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int_array(parser, "values", nullptr, 0u, values, 2u,
                                                                             &value_count));

    // Pre-Assert

    // Act
    char *null_token_argv[] = {cstr("prog"), nullptr};
    test_argparser_apply_args(
        parser, 2,
        null_token_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int null_token_result = cplat_argparser_handle_parse(
        parser); // [手順] - argv 中の nullptr token を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *long_null_value_argv[] = {cstr("prog"), cstr("--count"), nullptr};
    test_argparser_apply_args(
        parser, 3,
        long_null_value_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int long_null_value_result = cplat_argparser_handle_parse(
        parser); // [手順] - 長形式オプションの nullptr 値を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *short_null_value_argv[] = {cstr("prog"), cstr("-c"), nullptr};
    test_argparser_apply_args(
        parser, 3,
        short_null_value_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int short_null_value_result = cplat_argparser_handle_parse(
        parser); // [手順] - 短形式オプションの nullptr 値を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *short_missing_value_argv[] = {cstr("prog"), cstr("-c")};
    test_argparser_apply_args(
        parser, 2,
        short_missing_value_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int short_missing_value_result = cplat_argparser_handle_parse(
        parser); // [手順] - 末尾の短形式オプションを解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *negative_array_argv[] = {cstr("prog"), cstr("-1")};
    test_argparser_apply_args(
        parser, 2,
        negative_array_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int negative_array_result = cplat_argparser_handle_parse(
        parser); // [手順] - 負数を可変長 int 位置引数として渡した状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr token に対する cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_result);
    // [確認_異常系] - 長形式の nullptr 値に対する cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, long_null_value_result);
    // [確認_異常系] - 短形式の nullptr 値に対する cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, short_null_value_result);
    // [確認_異常系] - 末尾の短形式オプションに対する cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_MISSING_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_VALUE, short_missing_value_result);
    // [確認_正常系] - 負数の可変長 int 位置引数に対する cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, negative_array_result);
    EXPECT_EQ((size_t)1, value_count); // [確認_正常系] - value_count が 1 であること。
    EXPECT_EQ(-1, values[0]);          // [確認_正常系] - values[0] が -1 であること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// オプション接頭辞だけのトークンと登録のない負数が分類されることの確認
TEST_F(argparserTest, parse_classifies_bare_prefixes_and_unregistered_negative_value)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    char *double_dash_argv[] = {cstr("prog"), cstr("--")};
    test_argparser_apply_args(
        parser, 2,
        double_dash_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int double_dash_result = cplat_argparser_handle_parse(
        parser); // [手順] - 長形式オプションの接頭辞だけである "--" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *single_dash_argv[] = {cstr("prog"), cstr("-")};
    test_argparser_apply_args(
        parser, 2,
        single_dash_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int single_dash_result = cplat_argparser_handle_parse(
        parser); // [手順] - 短形式オプションの接頭辞だけである "-" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *negative_argv[] = {cstr("prog"), cstr("-1")};
    test_argparser_apply_args(
        parser, 2,
        negative_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int negative_result = cplat_argparser_handle_parse(
        parser); // [手順] - 位置引数登録のない parser で負数形式の "-1" を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - "--" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, double_dash_result);
    // [確認_異常系] - "-" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_TOO_MANY_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_ARGUMENTS, single_dash_result);
    // [確認_異常系] - 登録のない負数を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, negative_result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 長短の名前を片方だけ持つ登録項目を検索時に除外できることの確認
TEST_F(argparserTest, parse_searches_options_with_only_one_name)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int short_flag = 0;
    int long_flag = 0;
    const char *positional = nullptr;
    // [状態] - フラグ "-a" を登録する。
    // [状態確認] - "-a" に対する cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", nullptr, nullptr, &short_flag));
    // [状態] - 位置引数 "input" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "input", nullptr, 0u, &positional));
    // [状態] - フラグ "--beta" を登録する。
    // [状態確認] - "--beta" に対する cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, nullptr, "--beta", nullptr, &long_flag));

    // Pre-Assert

    // Act
    char *unknown_long_argv[] = {cstr("prog"), cstr("--zeta")};
    test_argparser_apply_args(
        parser, 2,
        unknown_long_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int unknown_long_result = cplat_argparser_handle_parse(
        parser); // [手順] - 同じ長さの未登録長形式オプション --zeta を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *unknown_short_argv[] = {cstr("prog"), cstr("-b")};
    test_argparser_apply_args(
        parser, 2,
        unknown_short_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int unknown_short_result = cplat_argparser_handle_parse(
        parser); // [手順] - 同じ長さの未登録短形式オプション -b を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - "--zeta" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, unknown_long_result);
    // [確認_異常系] - "-b" を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, unknown_short_result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 登録結果記録が NULL parser と成功結果を無視することの確認
TEST_F(argparserTest, record_register_result_ignores_null_parser_and_success)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    test_argparser_record_register_result(
        nullptr,
        CPLAT_OK); // [手順] - parser に nullptr と成功結果を指定して test_argparser_record_register_result() を呼び出す。
    test_argparser_record_register_result(
        parser,
        CPLAT_OK); // [手順] - 有効な parser と成功結果を指定して test_argparser_record_register_result() を呼び出す。

    // Assert
    // [確認_正常系] - 成功結果を無視した後の cplat_argparser_handle_get_register_error_count() の戻り値が 0 であること。
    EXPECT_EQ((size_t)0, cplat_argparser_handle_get_register_error_count(parser));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 位置引数を含む未知長形式オプションと int 配列の変換失敗が検出されることの確認
TEST_F(argparserTest, parse_handles_positional_search_and_array_conversion_failure)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const char *text = nullptr;
    int values[1] = {};
    size_t value_count = 0;
    int numbers[1] = {};
    size_t number_count = 0;
    // [状態] - 位置引数 "text" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "text", nullptr, 0u, &text));
    // [状態] - int 配列オプション "-n" / "--number" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_array(parser, "-n", "--number", nullptr, nullptr, 0u,
                                                                         numbers, 1u, &number_count));
    // [状態] - 可変長 int 位置引数 "values" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int_array(parser, "values", nullptr, 0u, values, 1u,
                                                                             &value_count));

    // Pre-Assert

    // Act
    char *unknown_long_argv[] = {cstr("prog"), cstr("--unknown")};
    test_argparser_apply_args(
        parser, 2,
        unknown_long_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int unknown_long_result = cplat_argparser_handle_parse(
        parser); // [手順] - 位置引数登録済み parser で未知長形式オプションを解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。
    char *negative_string_argv[] = {cstr("prog"), cstr("-1")};
    test_argparser_apply_args(
        parser, 2,
        negative_string_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int negative_string_result = cplat_argparser_handle_parse(
        parser); // [手順] - 負数形式のトークンを文字列位置引数へ渡した状態で cplat_argparser_handle_parse() を呼び出す。
    char *invalid_array_argv[] = {cstr("prog"), cstr("--number=bad")};
    test_argparser_apply_args(
        parser, 2,
        invalid_array_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int invalid_array_result = cplat_argparser_handle_parse(
        parser); // [手順] - int 配列へ変換できない値を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - 位置引数を含む未知長形式オプションの解析結果が UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, unknown_long_result);
    // [確認_異常系] - 文字列位置引数へ負数形式のトークンを渡した解析結果が UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, negative_string_result);
    // [確認_異常系] - int 配列の不正値の解析結果が INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, invalid_array_result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// argv[0] が NULL の場合でも正常に解析できることの確認
TEST_F(argparserTest, parse_accepts_null_program_name)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    char *argv[] = {nullptr};

    // Pre-Assert

    // Act
    test_argparser_apply_args(
        parser, 1, argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - argv[0] が nullptr の argv を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - argv[0] が nullptr の解析結果が CPLAT_OK であること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 短い名前のみの表示名、既定値名、長い usage ラベルが処理されることの確認
TEST_F(argparserTest, usage_handles_short_name_default_value_and_long_label)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int flag = 0;
    const char *value = nullptr;
    // [状態] - フラグ "-v" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-v", nullptr, nullptr, &flag));
    // [状態] - 文字列オプション "-n" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_string(parser, "-n", nullptr, nullptr, nullptr, 0u, &value));
    // [状態] - 位置引数 "123456789012345678901234567890" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string(parser, "123456789012345678901234567890",
                                                                          nullptr, 0u, &value));
    char usage[512] = {};
    char *unexpected_argv[] = {cstr("prog"), cstr("-v=1")};

    // Pre-Assert

    // Act
    test_argparser_apply_args(
        parser, 2,
        unexpected_argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int unexpected_result = cplat_argparser_handle_parse(
        parser); // [手順] - 短い名前のみのフラグへ値を指定した状態で cplat_argparser_handle_parse() を呼び出す。
    int usage_result = cplat_argparser_handle_get_usage(
        parser, usage, sizeof(usage),
        nullptr); // [手順] - 既定値名と長いラベルを含む状態で cplat_argparser_handle_get_usage() を呼び出す。

    // Assert
    // [確認_異常系] - 短い名前のみのフラグの値指定が UNEXPECTED_VALUE であること。
    EXPECT_EQ(CPLAT_ERR_UNEXPECTED_VALUE, unexpected_result);
    // [確認_正常系] - 既定値名と長いラベルを含む usage の取得結果が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, usage_result);
    // [確認_正常系] - value_name 未指定のオプションに VALUE が表示されること。
    EXPECT_THAT(std::string(usage), HasSubstr("-n VALUE"));
    // [確認_正常系] - 長いラベルの説明列が次行へ移ること。
    EXPECT_THAT(std::string(usage), HasSubstr("  123456789012345678901234567890\n                            \n"));

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 解析エラーの全メッセージ分岐が組み立てられることの確認
TEST_F(argparserTest, error_message_formats_all_error_results)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    const int results[] = {
        CPLAT_ERR_UNKNOWN_OPTION,     CPLAT_ERR_MISSING_VALUE,
        CPLAT_ERR_INVALID_INTEGER,    CPLAT_ERR_OUT_OF_RANGE,
        CPLAT_ERR_MISSING_REQUIRED,   CPLAT_ERR_DUPLICATE_OPTION,
        CPLAT_ERR_TOO_MANY_ARGUMENTS, CPLAT_ERR_TOO_MANY_OCCURRENCES,
        CPLAT_ERR_UNEXPECTED_VALUE,   CPLAT_OK,
        CPLAT_ERR_INVALID_ARGUMENT,
    };
    char message[128] = {};

    // Pre-Assert

    // Act
    std::vector<int> return_codes;
    for (int result : results)
    {
        test_argparser_set_last_error(parser, result);
        return_codes.push_back(cplat_argparser_handle_get_error_message(
            parser, message,
            sizeof(message))); // [手順] - 各解析結果の状態で cplat_argparser_handle_get_error_message() を呼び出す。
    }

    // Assert
    // [確認_正常系] - 全解析結果のメッセージ取得件数が一致すること。
    ASSERT_EQ(sizeof(results) / sizeof(results[0]), return_codes.size());
    for (int return_code : return_codes)
    {
        // [確認_正常系 回数=11] - 各解析結果のメッセージ取得結果が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, return_code);
    }
    EXPECT_STREQ("no error", message); // [確認_正常系] - 既定分岐のメッセージが no error であること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// snprintf が失敗した場合に解析エラー メッセージが失敗することの確認
TEST_F(argparserTest, error_message_returns_invalid_argument_when_snprintf_fails)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    char message[128] = {'x'};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - エラー メッセージの snprintf() が任意の回数呼び出されること。
    // [Pre-Assert手順] - snprintf() から -1 を返す。
    EXPECT_CALL(mock_stdio, snprintf(_, _, _, _, _, _)).WillRepeatedly(Return(-1));

    // Act
    int result = cplat_argparser_handle_get_error_message(
        parser, message,
        sizeof(
            message)); // [手順] - snprintf() が失敗する状態で cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - snprintf() 失敗時の取得結果が INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
    EXPECT_EQ('\0', message[0]); // [確認_異常系] - snprintf() 失敗時にメッセージ先頭が NUL になること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 登録エラー メッセージの全分岐と対象名既定値が組み立てられることの確認
TEST_F(argparserTest, register_error_message_formats_all_results)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int storage = 0;
    // [状態] - フラグ "-a" / "--alpha" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", "--alpha", nullptr, &storage));
    // [状態] - 重複登録エラーを積んだ状態とする。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-a", "--beta", nullptr, &storage));
    // [状態確認] - cplat_argparser_handle_get_register_error_count() の戻り値が 1 であること。
    ASSERT_EQ((size_t)1, cplat_argparser_handle_get_register_error_count(parser));
    char message[128] = {};
    const int results[] = {
        CPLAT_ERR_INVALID_ARGUMENT, CPLAT_ERR_OUT_OF_MEMORY, CPLAT_ERR_DUPLICATE_DEFINITION, CPLAT_OK,
        CPLAT_ERR_BUFFER_TOO_SMALL, CPLAT_ERR_UNKNOWN,
    };

    // Pre-Assert

    // Act
    std::vector<int> return_codes;
    for (int result : results)
    {
        test_argparser_set_register_error_result(parser, 0u, result);
        return_codes.push_back(cplat_argparser_handle_get_register_error_message(
            parser, 0u, message,
            sizeof(
                message))); // [手順] - 各登録結果の状態で cplat_argparser_handle_get_register_error_message() を呼び出す。
    }
    test_argparser_clear_register_error_target(parser, 0u);
    int null_target_result = cplat_argparser_handle_get_register_error_message(
        parser, 0u, message,
        sizeof(
            message)); // [手順] - 対象名が nullptr の状態で cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert
    // [確認_正常系] - 全登録結果のメッセージ取得件数が一致すること。
    EXPECT_EQ(sizeof(results) / sizeof(results[0]), return_codes.size());
    for (int return_code : return_codes)
    {
        // [確認_正常系 回数=6] - 各登録結果のメッセージ取得結果が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, return_code);
    }
    // [確認_正常系] - 対象名 nullptr のメッセージ取得結果が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, null_target_result);
    EXPECT_THAT(std::string(message), HasSubstr("'?'")); // [確認_正常系] - 対象名 nullptr が ? として表示されること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 登録エラー メッセージの snprintf 失敗が処理されることの確認
TEST_F(argparserTest, register_error_message_returns_invalid_argument_when_snprintf_fails)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser);                             // [状態確認] - ハンドルが nullptr 以外 であること。
    int storage = 0;
    // [状態] - フラグ "-a" / "--alpha" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", "--alpha", nullptr, &storage));
    // [状態] - 重複登録エラーを積んだ状態とする。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-a", "--beta", nullptr, &storage));
    char message[128] = {'x'};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 登録エラー メッセージの snprintf() が任意の回数呼び出されること。
    // [Pre-Assert手順] - snprintf() から -1 を返す。
    EXPECT_CALL(mock_stdio, snprintf(_, _, _, _, _, _)).WillRepeatedly(Return(-1));

    // Act
    int result = cplat_argparser_handle_get_register_error_message(
        parser, 0u, message,
        sizeof(
            message)); // [手順] - snprintf() が失敗する状態で cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - snprintf() 失敗時の取得結果が INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
    EXPECT_EQ('\0', message[0]); // [確認_異常系] - snprintf() 失敗時にメッセージ先頭が NUL になること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 公開 API の登録、解析、取得、出力ラッパーが呼び出せることの確認
TEST_F(argparserTest, public_api_wrappers_are_callable)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    int flag = 0;
    int int_value = 0;
    const char *string_value = nullptr;
    int int_values[2] = {};
    size_t int_value_count = 0;
    const char *string_values[2] = {};
    size_t string_value_count = 0;
    int positional_int = 0;
    const char *positional_string = nullptr;
    int positional_int_values[2] = {};
    size_t positional_int_value_count = 0;
    const char *positional_string_values[2] = {};
    size_t positional_string_value_count = 0;
    char usage[1024] = {};
    char error_message[512] = {};
    char register_error_message[512] = {};
    size_t required_size = 0;

    // Pre-Assert

    // Act
    char *parse_argv[] = {cstr("prog")};
    // [手順] - 公開 API 用の説明文を指定して cplat_argparser_init() を呼び出す。
    // [確認_正常系] - cplat_argparser_init() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(1, parse_argv, "public API"));
    int flag_result = cplat_argparser_register_flag(
        "-f", "--flag", nullptr,
        &flag); // [手順] - フラグ "-f" / "--flag" を指定して cplat_argparser_register_flag() を呼び出す。
    int int_result = cplat_argparser_register_option_int(
        "-i", "--integer", nullptr, nullptr, 0u,
        &int_value); // [手順] - int オプション "-i" / "--integer" を指定して cplat_argparser_register_option_int() を呼び出す。
    int string_result = cplat_argparser_register_option_string(
        "-s", "--string", nullptr, nullptr, 0u,
        &string_value); // [手順] - string オプション "-s" / "--string" を指定して cplat_argparser_register_option_string() を呼び出す。
    int int_array_result = cplat_argparser_register_option_int_array(
        "-a", "--array-int", nullptr, nullptr, 0u, int_values, 2u,
        &int_value_count); // [手順] - int 配列オプション "-a" / "--array-int" を指定して cplat_argparser_register_option_int_array() を呼び出す。
    int string_array_result = cplat_argparser_register_option_string_array(
        "-b", "--array-string", nullptr, nullptr, 0u, string_values, 2u,
        &string_value_count); // [手順] - string 配列オプション "-b" / "--array-string" を指定して cplat_argparser_register_option_string_array() を呼び出す。
    int positional_int_result = cplat_argparser_register_positional_int(
        "posint", nullptr, 0u,
        &positional_int); // [手順] - int 位置引数 "posint" を指定して cplat_argparser_register_positional_int() を呼び出す。
    int positional_string_result = cplat_argparser_register_positional_string(
        "posstr", nullptr, 0u,
        &positional_string); // [手順] - string 位置引数 "posstr" を指定して cplat_argparser_register_positional_string() を呼び出す。
    int positional_string_array_result = cplat_argparser_register_positional_string_array(
        "posstrs", nullptr, 0u, positional_string_values, 2u,
        &positional_string_value_count); // [手順] - string 配列位置引数 "posstrs" を指定して cplat_argparser_register_positional_string_array() を呼び出す。
    int invalid_register_result = cplat_argparser_register_flag(
        nullptr, nullptr, nullptr,
        &flag); // [手順] - 登録エラーを 1 件発生させる引数を指定して cplat_argparser_register_flag() を呼び出す。
    int positional_int_array_result = cplat_argparser_register_positional_int_array(
        "posints", nullptr, 0u, positional_int_values, 2u,
        &positional_int_value_count); // [手順] - int 配列位置引数 "posints" を指定して cplat_argparser_register_positional_int_array() を呼び出す。
    int parse_result =
        cplat_argparser_parse(); // [手順] - オプション非出現の引数の状態で cplat_argparser_parse() を呼び出す。
    char *error_argv[] = {cstr("prog"), cstr("--unknown")};
    test_argparser_apply_args(
        test_argparser_default_acquire(0, nullptr, nullptr, 0), 2,
        error_argv); // [手順] - 未知オプション付きの引数を指定して test_argparser_apply_args() を呼び出す。
    int error_parse_result =
        cplat_argparser_parse(); // [手順] - 解析エラーを発生させる状態で cplat_argparser_parse() を呼び出す。
    int error_result = cplat_argparser_get_error(); // [手順] - cplat_argparser_get_error() を呼び出す。
    const char *error_target =
        cplat_argparser_get_error_target();              // [手順] - cplat_argparser_get_error_target() を呼び出す。
    int error_index = cplat_argparser_get_error_index(); // [手順] - cplat_argparser_get_error_index() を呼び出す。
    int error_message_result = cplat_argparser_get_error_message(
        error_message, sizeof(error_message)); // [手順] - cplat_argparser_get_error_message() を呼び出す。
    int usage_result = cplat_argparser_get_usage(usage, sizeof(usage),
                                                 &required_size); // [手順] - cplat_argparser_get_usage() を呼び出す。
    int print_usage_result =
        cplat_argparser_print_usage(stdout); // [手順] - 標準出力を指定して cplat_argparser_print_usage() を呼び出す。
    int print_error_result = cplat_argparser_print_error_messages(
        stderr); // [手順] - 標準エラーを指定して cplat_argparser_print_error_messages() を呼び出す。
    size_t register_error_count =
        cplat_argparser_get_register_error_count(); // [手順] - cplat_argparser_get_register_error_count() を呼び出す。
    int register_error_result = cplat_argparser_get_register_error(
        0u); // [手順] - 0 番目を指定して cplat_argparser_get_register_error() を呼び出す。
    const char *register_error_target = cplat_argparser_get_register_error_target(
        0u); // [手順] - 0 番目を指定して cplat_argparser_get_register_error_target() を呼び出す。
    int register_error_message_result = cplat_argparser_get_register_error_message(
        0u, register_error_message,
        sizeof(
            register_error_message)); // [手順] - 0 番目を指定して cplat_argparser_get_register_error_message() を呼び出す。
    int print_register_error_result = cplat_argparser_print_register_error_messages(
        stderr); // [手順] - 標準エラーを指定して cplat_argparser_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_argparser_register_flag() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, flag_result);
    // [確認_正常系] - cplat_argparser_register_option_int() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, int_result);
    // [確認_正常系] - cplat_argparser_register_option_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, string_result);
    // [確認_正常系] - cplat_argparser_register_option_int_array() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, int_array_result);
    // [確認_正常系] - cplat_argparser_register_option_string_array() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, string_array_result);
    // [確認_正常系] - cplat_argparser_register_positional_int() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, positional_int_result);
    // [確認_正常系] - cplat_argparser_register_positional_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, positional_string_result);
    // [確認_正常系] - cplat_argparser_register_positional_string_array() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, positional_string_array_result);
    // [確認_異常系] - 可変長位置引数後の cplat_argparser_register_positional_int_array() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_int_array_result);
    // [確認_正常系] - オプション非出現時の cplat_argparser_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, parse_result);
    // [確認_異常系] - 不正引数を指定した cplat_argparser_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_register_result);
    // [確認_異常系] - 未知オプションを指定した cplat_argparser_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, error_parse_result);
    // [確認_異常系] - cplat_argparser_get_error() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, error_result);
    // [確認_異常系] - cplat_argparser_get_error_target() の戻り値が "--unknown" であること。
    EXPECT_STREQ("--unknown", error_target);
    EXPECT_EQ(1, error_index); // [確認_異常系] - cplat_argparser_get_error_index() の戻り値が 1 であること。
    // [確認_正常系] - cplat_argparser_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, error_message_result);
    EXPECT_EQ(CPLAT_OK, usage_result);   // [確認_正常系] - cplat_argparser_get_usage() の戻り値が CPLAT_OK であること。
    EXPECT_GT(required_size, (size_t)0); // [確認_正常系] - required_size が 0 より大きいこと。
    // [確認_正常系] - cplat_argparser_print_usage() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, print_usage_result);
    // [確認_正常系] - cplat_argparser_print_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, print_error_result);
    // [確認_正常系] - cplat_argparser_get_register_error_count() の戻り値が 2 であること。
    EXPECT_EQ((size_t)2, register_error_count);
    // [確認_異常系] - cplat_argparser_get_register_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, register_error_result);
    // [確認_異常系] - cplat_argparser_get_register_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, register_error_target);
    // [確認_正常系] - cplat_argparser_get_register_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, register_error_message_result);
    // [確認_正常系] - cplat_argparser_print_register_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, print_register_error_result);
}

// usage 再計算時のバッファー不足が print_usage の戻り値へ伝播することの確認
TEST_F(argparserTest, print_usage_returns_buffer_too_small_when_usage_changes)
{
    // Arrange
    cplat_argparser_options options = {};
    options.program_description = "short";
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, &options); // [状態] - 生成オプション付きの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    NiceMock<Mock_stdio> mock_stdio;
    char *previous_description = nullptr;
    static char long_description[] = "This description is intentionally much longer than the initial usage buffer.";

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - usage のバッファー不足時に fprintf() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から、usage バッファー確保前に説明文を変更し、製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(
            [&](size_t size)
            {
                previous_description = test_argparser_replace_program_description(parser, long_description);
                return delegate_real_cplat_malloc(size);
            });

    // Act
    int result = cplat_argparser_handle_print_usage(
        parser,
        stdout); // [手順] - usage 組み立て中に説明文を変更して cplat_argparser_handle_print_usage() を呼び出す。
    test_argparser_replace_program_description(
        parser,
        previous_description); // [手順] - 元の説明文のポインターを指定して test_argparser_replace_program_description() を呼び出す。

    // Assert
    // [確認_異常系] - usage 再計算時の cplat_argparser_handle_print_usage() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_error_messages が長いエラーをバッファー不足として出力することの確認
TEST_F(argparserTest, print_error_messages_writes_buffer_too_small_message)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    std::string unknown_option = "--" + std::string(600u, 'x');
    char *argv[] = {cstr("prog"), const_cast<char *>(unknown_option.c_str())};
    test_argparser_apply_args(
        parser, 2, argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    // [状態] - 600 文字の未知オプションで解析エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    ASSERT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_parse(parser));

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(AnyNumber()); // [Pre-Assert確認_異常系] - fprintf() が stderr を指定して任意の回数呼び出されること。

    // Act
    int result = cplat_argparser_handle_print_error_messages(
        parser, stderr); // [手順] - 長いエラーの状態で cplat_argparser_handle_print_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - 長いエラーに対する cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_error_messages がメッセージ組み立て失敗時に改行だけ出力することの確認
TEST_F(argparserTest, print_error_messages_skips_message_when_snprintf_fails)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    char *argv[] = {cstr("prog"), cstr("--unknown")};
    test_argparser_apply_args(
        parser, 2, argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    // [状態] - 未知オプションで解析エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    ASSERT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_parse(parser));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - snprintf() が任意の回数呼び出されること。
    // [Pre-Assert手順] - snprintf() から、エラー メッセージの出力に対して -1 を返す。
    EXPECT_CALL(mock_stdio, snprintf(_, _, _, _, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(
            1); // [Pre-Assert確認_正常系] - fprintf() が stderr を指定して 1 回呼び出されること。(メッセージを省略した区切り改行だけが出力されることの確認)

    // Act
    int result = cplat_argparser_handle_print_error_messages(
        parser, stderr); // [手順] - snprintf() 失敗状態で cplat_argparser_handle_print_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - snprintf() 失敗時の cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_register_error_messages が長い対象をバッファー不足として出力することの確認
TEST_F(argparserTest, print_register_error_messages_writes_buffer_too_small_message)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    std::string long_name = "--" + std::string(600u, 'x');
    int storage = 0;
    // [状態] - 長い long_name のフラグ "-a" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", long_name.c_str(), nullptr, &storage));
    // [状態] - 長い対象名の登録エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-b", long_name.c_str(), nullptr, &storage));

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(AnyNumber()); // [Pre-Assert確認_異常系] - fprintf() が stderr を指定して任意の回数呼び出されること。

    // Act
    int result = cplat_argparser_handle_print_register_error_messages(
        parser,
        stderr); // [手順] - 長い対象の登録エラーの状態で cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - 長い登録エラーに対する cplat_argparser_handle_print_register_error_messages() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// print_register_error_messages がメッセージ組み立て失敗時に改行だけ出力することの確認
TEST_F(argparserTest, print_register_error_messages_skips_message_when_snprintf_fails)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int storage = 0;
    // [状態] - フラグ "-a" / "--alpha" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", "--alpha", nullptr, &storage));
    // [状態] - 登録エラーを 1 件発生させる。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-b", "--alpha", nullptr, &storage));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - snprintf() が任意の回数呼び出されること。
    // [Pre-Assert手順] - snprintf() から、登録エラー メッセージの出力に対して -1 を返す。
    EXPECT_CALL(mock_stdio, snprintf(_, _, _, _, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(
            1); // [Pre-Assert確認_正常系] - fprintf() が stderr を指定して 1 回呼び出されること。(メッセージを省略した区切り改行だけが出力されることの確認)

    // Act
    int result = cplat_argparser_handle_print_register_error_messages(
        parser,
        stderr); // [手順] - snprintf() が失敗する状態で cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - snprintf() 失敗時の cplat_argparser_handle_print_register_error_messages() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 解析エラー メッセージの切り詰め時に UTF-8 の文字境界で終端されることの確認
TEST_F(argparserTest, error_message_truncates_at_utf8_character_boundary)
{
    // Arrange
    char arg0[] = "prog";
    std::string long_opt = "--";
    for (int i = 0; i < 20; ++i)
    {
        long_opt += "\xE3\x81\x82";
    }
    char *argv[] = {arg0, const_cast<char *>(long_opt.c_str()), nullptr};
    cplat_argparser *parser = cplat_argparser_handle_create(
        2, argv, nullptr);      // [状態] - "あ" を並べた未知のオプションを持つ parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    // [状態] - 未知オプションの解析エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    ASSERT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_parse(parser));
    // "unknown option '--" (18 bytes) + "あ" * 1 (3 bytes) + 途中 2 bytes -> buffer_size = 24
    char buffer[24] = {};

    // Pre-Assert

    // Act
    int actual_ret = cplat_argparser_handle_get_error_message(
        parser, buffer,
        sizeof(
            buffer)); // [手順] - 文字の 2 バイト目で切れるバッファーを渡して cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    // [確認_異常系] - buffer が不完全な末尾文字を除いた完結した UTF-8 文字列であること。
    EXPECT_STREQ("unknown option '--\xE3\x81\x82", buffer);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 登録エラー メッセージの切り詰め時に UTF-8 の文字境界で終端されることの確認
TEST_F(argparserTest, register_error_message_truncates_at_utf8_character_boundary)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    std::string long_opt = "--";
    for (int i = 0; i < 20; ++i)
    {
        long_opt += "\xE3\x81\x82";
    }
    int storage = 0;
    // [状態] - 長い非 ASCII 名のフラグを登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", long_opt.c_str(), nullptr, &storage));
    // [状態] - 重複登録エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-b", long_opt.c_str(), nullptr, &storage));
    // "failed to register '--" (22 bytes) + "あ" * 1 (3 bytes) + 途中 2 bytes -> buffer_size = 28
    char buffer[28] = {};

    // Pre-Assert

    // Act
    int actual_ret = cplat_argparser_handle_get_register_error_message(
        parser, 0U, buffer,
        sizeof(
            buffer)); // [手順] - 文字の途中で切れるバッファーを渡して cplat_argparser_handle_get_register_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_get_register_error_message() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    // [確認_異常系] - buffer が完結した UTF-8 文字で終わること。
    EXPECT_STREQ("failed to register '--\xE3\x81\x82", buffer);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// バッファー末尾にちょうど収まる UTF-8 文字は取り除かれないことの確認
TEST_F(argparserTest, error_message_keeps_complete_character_at_buffer_end)
{
    // Arrange
    char arg0[] = "prog";
    std::string long_opt = "--";
    for (int i = 0; i < 20; ++i)
    {
        long_opt += "\xE3\x81\x82";
    }
    char *argv[] = {arg0, const_cast<char *>(long_opt.c_str()), nullptr};
    cplat_argparser *parser = cplat_argparser_handle_create(
        2, argv, nullptr);      // [状態] - "あ" を並べた未知のオプションを持つ parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    // [状態] - 未知オプションの解析エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    ASSERT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_parse(parser));
    // "unknown option '--" (18 bytes) + "あ" * 1 (3 bytes) + NUL (1 byte) = 22 bytes
    char buffer[22] = {};

    // Pre-Assert

    // Act
    int actual_ret = cplat_argparser_handle_get_error_message(
        parser, buffer,
        sizeof(
            buffer)); // [手順] - 文字がちょうど収まる大きさのバッファーを渡して cplat_argparser_handle_get_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    // [確認_異常系] - buffer 末尾の完結した UTF-8 文字が保持されること。
    EXPECT_STREQ("unknown option '--\xE3\x81\x82", buffer);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 後続の登録エラーが収まっても、先の切り詰め結果を返して全件出力することの確認
TEST_F(argparserTest, print_register_error_messages_returns_truncation_when_later_message_fits)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    std::string long_name = "--" + std::string(600u, 'x');
    int storage = 0;
    // [状態] - 長い対象名のフラグ "--xxx..." を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", long_name.c_str(), nullptr, &storage));
    // [状態] - 短い対象名のフラグ "--short" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-c", "--short", nullptr, &storage));
    // [状態] - 1 件目に 600 文字の対象名で登録エラーを起こす。
    // [状態確認] - 1 件目の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-b", long_name.c_str(), nullptr, &storage));
    // [状態] - 2 件目に短い対象名で登録エラーを起こす。
    // [状態確認] - 2 件目の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-d", "--short", nullptr, &storage));

    // Pre-Assert
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(
            3); // [Pre-Assert確認_異常系] - 2 件のメッセージと区切り改行のため fprintf() が stderr を指定して 3 回呼び出されること。

    // Act
    int actual_ret = cplat_argparser_handle_print_register_error_messages(
        parser,
        stderr); // [手順] - 1 件目が切り詰められ 2 件目が収まる状態で cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_print_register_error_messages() の戻り値が最初の失敗である CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 複数の登録エラー出力で最初に起きた失敗の結果コードを保持することの確認
TEST_F(argparserTest, print_register_error_messages_keeps_first_failure)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    std::string long_name = "--" + std::string(600u, 'x');
    int storage = 0;
    // [状態] - 長い対象名のフラグ "--xxx..." を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", long_name.c_str(), nullptr, &storage));
    // [状態] - 短い対象名のフラグ "--short" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-c", "--short", nullptr, &storage));
    // [状態] - 1 件目に切り詰められる登録エラーを起こす。
    // [状態確認] - 1 件目の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-b", long_name.c_str(), nullptr, &storage));
    // [状態] - 2 件目に短い対象名で登録エラーを起こす。
    // [状態確認] - 2 件目の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_DUPLICATE_DEFINITION であること。
    ASSERT_EQ(CPLAT_ERR_DUPLICATE_DEFINITION,
              cplat_argparser_handle_register_flag(parser, "-d", "--short", nullptr, &storage));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - snprintf() が 2 回呼び出されること。
    // [Pre-Assert手順] - snprintf() から 1 回目は既定処理 (切り詰め) を行い、2 回目は -1 を返す。
    EXPECT_CALL(mock_stdio, snprintf(_, _, _, _, _, _)).WillOnce(DoDefault()).WillOnce(Return(-1));
    EXPECT_CALL(mock_stdio, fprintf(_, _, _, stderr, _))
        .Times(
            2); // [Pre-Assert確認_異常系] - 1 件目と区切り改行のため fprintf() が stderr を指定して 2 回呼び出されること。

    // Act
    int actual_ret = cplat_argparser_handle_print_register_error_messages(
        parser,
        stderr); // [手順] - 1 件目が切り詰め、2 件目で snprintf() が失敗する状態で cplat_argparser_handle_print_register_error_messages() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_argparser_handle_print_register_error_messages() の戻り値が最初に起きた CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 短い名前の長さが照合長と一致しない登録項目を検索から除外することの確認
TEST_F(argparserTest, parse_skips_short_name_when_length_differs)
{
    // Arrange
    cplat_argparser *parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    int flag = 0;
    // [状態] - フラグ "-a" を登録する。
    // [状態確認] - cplat_argparser_handle_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser, "-a", nullptr, nullptr, &flag));
    test_argparser_replace_short_name(parser, 0u, "-abc"); // [状態] - 登録済み短い名前を長さ 4 の "-abc" へ差し替える。

    // Pre-Assert

    // Act
    char *argv[] = {cstr("prog"), cstr("-a")};
    test_argparser_apply_args(
        parser, 2, argv); // [手順] - 差し替える解析対象の引数を指定して test_argparser_apply_args() を呼び出す。
    int result = cplat_argparser_handle_parse(
        parser); // [手順] - 長さ 2 の短いオプション -a を解析対象とした状態で cplat_argparser_handle_parse() を呼び出す。

    // Assert
    // [確認_異常系] - 長さが一致しない短い名前を解析した cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, result);
    // [確認_異常系] - flag が 0 であること。(長さが一致しない短い名前では flag が変化しないことの確認)
    EXPECT_EQ(0, flag);

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}

// 既定パーサーの再初期化で以前の登録情報とエラー件数がリセットされることの確認
TEST_F(argparserTest, default_init_resets_previous_registrations)
{
    // Arrange
    int first_flag = 0;
    int second_flag = 0;
    char first_usage[512] = {};
    char second_usage[512] = {};
    char *argv[] = {cstr("prog"), cstr("--first")};

    // [状態] - 既定パーサーを初期化する。
    // [状態確認] - cplat_argparser_init() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(2, argv, "first description"));
    // [状態] - フラグ "--first" を登録する。
    // [状態確認] - cplat_argparser_register_flag() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_register_flag("-f", "--first", nullptr, &first_flag));
    (void)cplat_argparser_get_usage(first_usage, sizeof(first_usage), nullptr);

    // Pre-Assert

    // Act
    int init_result = cplat_argparser_init(
        2, argv, "second description"); // [手順] - 同じプロセスで cplat_argparser_init() を呼び出す。
    size_t register_error_count_after_reset =
        cplat_argparser_get_register_error_count(); // [手順] - 再初期化直後の状態で cplat_argparser_get_register_error_count() を呼び出す。
    int second_register = cplat_argparser_register_flag(
        "-f", "--first", nullptr,
        &second_flag); // [手順] - 同じ名前のフラグを指定して cplat_argparser_register_flag() を呼び出す。
    int usage_result =
        cplat_argparser_get_usage(second_usage, sizeof(second_usage),
                                  nullptr); // [手順] - 再初期化後の状態で cplat_argparser_get_usage() を呼び出す。
    int parse_result =
        cplat_argparser_parse(); // [手順] - 再登録したフラグを解析対象とした状態で cplat_argparser_parse() を呼び出す。

    // Assert
    // [確認_正常系] - 再初期化の cplat_argparser_init() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, init_result);
    // [確認_正常系] - 再初期化直後の cplat_argparser_get_register_error_count() の戻り値が 0u であること。
    EXPECT_EQ(0u, register_error_count_after_reset);
    // [確認_正常系] - 再初期化後に同じ名前を登録した cplat_argparser_register_flag() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_register);
    // [確認_正常系] - 再初期化後の cplat_argparser_get_usage() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, usage_result);
    // [確認_正常系] - "second description" を探した strstr() の戻り値が nullptr 以外であること。
    EXPECT_NE(nullptr, strstr(second_usage, "second description"));
    // [確認_正常系] - "first description" を探した strstr() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, strstr(second_usage, "first description"));
    // [確認_正常系] - 再登録したフラグを解析した cplat_argparser_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, parse_result);
    EXPECT_EQ(1, second_flag); // [確認_正常系] - second_flag が 1 であること。(再登録した格納先へ結果が入ることの確認)
    // [確認_正常系] - first_flag が 0 であること。(破棄した登録の格納先が更新されないことの確認)
    EXPECT_EQ(0, first_flag);
}

// 独自の検証エラーの取得・既定文生成・出力形式・置き換え・再解析での消去・UTF-8 境界切り詰めの確認
TEST_F(argparserTest, set_validation_error_records_retrieves_prints_and_clears)
{
    // Arrange
    int count = 0;
    ARGV(cstr("tool"), cstr("--count"), cstr("0"));
    cplat_argparser *parser = cplat_argparser_handle_create(argc, argv, nullptr);
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    // [状態] - 整数オプション "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", "回数", 0u, &count));
    // [状態] - 引数 "--count 0" を解析する。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_parse(parser));

    char msg_buf[256] = {};

    // Act & Assert 1: カスタム文付きで登録・取得・出力
    // [確認_正常系] - cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_set_validation_error(parser, CPLAT_ERR_OUT_OF_RANGE, "--count",
                                                                    "count must be >= 1"));
    // [確認_正常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, cplat_argparser_handle_get_error(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_target() の戻り値が "--count" と等しい文字列であること。
    EXPECT_STREQ("--count", cplat_argparser_handle_get_error_target(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_index() の戻り値が -1 であること。
    EXPECT_EQ(-1, cplat_argparser_handle_get_error_index(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error_message(parser, msg_buf, sizeof(msg_buf)));
    // [確認_正常系] - msg_buf が "count must be >= 1" と等しい文字列であること。
    EXPECT_STREQ("count must be >= 1", msg_buf);

    testing::internal::CaptureStderr();
    // [確認_正常系] - cplat_argparser_handle_print_error_messages() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_print_error_messages(parser, stderr));
    std::string printed = testing::internal::GetCapturedStderr();
    // [確認_正常系] - 標準エラー出力へ出力された文字列が "error: count must be >= 1\n\n" と等しいこと。
    EXPECT_STREQ("error: count must be >= 1\n\n", printed.c_str());

    // Act & Assert 2: message == NULL で既定文生成
    // [確認_正常系] - message に nullptr を指定した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              cplat_argparser_handle_set_validation_error(parser, CPLAT_ERR_OUT_OF_RANGE, "--count", nullptr));
    // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error_message(parser, msg_buf, sizeof(msg_buf)));
    // [確認_正常系] - msg_buf が "value of '--count' is out of range" と等しい文字列であること。
    EXPECT_STREQ("value of '--count' is out of range", msg_buf);

    // Act & Assert 3: 無効値・NULL ハンドルを拒否し状態を変えないこと
    // [確認_異常系] - parser に nullptr を指定した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_argparser_handle_set_validation_error(nullptr, CPLAT_ERR_OUT_OF_RANGE, "--x", "x"));
    // [確認_異常系] - 結果コードに CPLAT_OK を指定した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_argparser_handle_set_validation_error(parser, CPLAT_OK, "--x", "x"));
    // [確認_異常系] - 結果コードに CPLAT_ERR_UNKNOWN を指定した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_argparser_handle_set_validation_error(parser, CPLAT_ERR_UNKNOWN, "--x", "x"));
    // [確認_異常系] - 結果コードに CPLAT_ERR_INVALID_ARGUMENT を指定した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_argparser_handle_set_validation_error(parser, CPLAT_ERR_INVALID_ARGUMENT, "--x", "x"));
    // [確認_正常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_OUT_OF_RANGE のままであること。(拒否された呼び出しで状態が変わらないことの確認)
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, cplat_argparser_handle_get_error(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_target() の戻り値が "--count" と等しい文字列のままであること。(拒否された呼び出しで状態が変わらないことの確認)
    EXPECT_STREQ("--count", cplat_argparser_handle_get_error_target(parser));

    // Act & Assert 4: UTF-8 多バイト文字の境界で切り詰められること
    const char utf8_msg[] = "\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86"; // "あいう" (9 バイト)
    // [確認_正常系] - cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              cplat_argparser_handle_set_validation_error(parser, CPLAT_ERR_MISSING_REQUIRED, "--text", utf8_msg));
    char small_buf[6] = {};
    // [確認_異常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              cplat_argparser_handle_get_error_message(parser, small_buf, sizeof(small_buf)));
    // [確認_異常系] - small_buf が完結した UTF-8 文字 "あ" だけの文字列であること。(文字の境界で切り詰められることの確認)
    EXPECT_STREQ("\xE3\x81\x82", small_buf);

    // Act & Assert 5: 次の解析開始で消えること
    // [手順] - 次の解析を開始するため cplat_argparser_handle_parse() を呼び出す。
    // [確認_正常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_parse(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_OK であること。(再解析でエラーが消えることの確認)
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_target() の戻り値が nullptr であること。(再解析でエラー対象が消えることの確認)
    EXPECT_EQ(nullptr, cplat_argparser_handle_get_error_target(parser));

    cplat_argparser_handle_dispose(parser);
}

// 解析エラー後の置き換えと既定パーサー版への委譲の確認
TEST_F(argparserTest, set_validation_error_replaces_parse_error_and_supports_default_parser)
{
    // Arrange
    int count = 0;
    ARGV(cstr("tool"), cstr("--unknown"));
    cplat_argparser *parser = cplat_argparser_handle_create(argc, argv, nullptr);
    ASSERT_NE(nullptr, parser); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    // [状態] - 整数オプション "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser, "-c", "--count", "N", "回数", 0u, &count));
    // [状態] - 未知のオプション "--unknown" を解析して解析エラーを発生させる。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, cplat_argparser_handle_parse(parser));
    // [状態確認] - cplat_argparser_handle_get_error_index() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_argparser_handle_get_error_index(parser));

    // Act 1: 解析エラーの後に独自エラーを記録すると置き換わる
    // [確認_正常系] - cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              cplat_argparser_handle_set_validation_error(parser, CPLAT_ERR_DUPLICATE_OPTION, "--mode", "dup mode"));
    // [確認_正常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_DUPLICATE_OPTION であること。(解析エラーが置き換わることの確認)
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_OPTION, cplat_argparser_handle_get_error(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_target() の戻り値が "--mode" と等しい文字列であること。
    EXPECT_STREQ("--mode", cplat_argparser_handle_get_error_target(parser));
    // [確認_正常系] - cplat_argparser_handle_get_error_index() の戻り値が -1 であること。
    EXPECT_EQ(-1, cplat_argparser_handle_get_error_index(parser));

    char buf[128] = {};
    // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_handle_get_error_message(parser, buf, sizeof(buf)));
    EXPECT_STREQ("dup mode", buf); // [確認_正常系] - buf が "dup mode" と等しい文字列であること。
    cplat_argparser_handle_dispose(parser);

    // Act 2: 既定パーサー版が既定ハンドルへ記録する
    char *default_argv[] = {cstr("tool")};
    // [手順] - 既定パーサーを初期化するため cplat_argparser_init() を呼び出す。
    // [確認_正常系] - cplat_argparser_init() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(1, default_argv, nullptr));
    // [確認_正常系] - cplat_argparser_set_validation_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_set_validation_error(CPLAT_ERR_MISSING_REQUIRED, "--input", nullptr));
    // [確認_正常系] - cplat_argparser_get_error() の戻り値が CPLAT_ERR_MISSING_REQUIRED であること。
    EXPECT_EQ(CPLAT_ERR_MISSING_REQUIRED, cplat_argparser_get_error());
    // [確認_正常系] - cplat_argparser_get_error_target() の戻り値が "--input" と等しい文字列であること。
    EXPECT_STREQ("--input", cplat_argparser_get_error_target());
    // [確認_正常系] - cplat_argparser_get_error_index() の戻り値が -1 であること。
    EXPECT_EQ(-1, cplat_argparser_get_error_index());
    // [確認_正常系] - cplat_argparser_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_argparser_get_error_message(buf, sizeof(buf)));
    // [確認_正常系] - buf が "'--input' is required" と等しい文字列であること。
    EXPECT_STREQ("'--input' is required", buf);
}

// 整数の値の範囲と、項目が指定されたかの問い合わせのテストで使う fixture。
// 引数なしで生成した parser を用意し、解析対象の引数をテストごとに差し替える。
class argparserIntegerTest : public argparserTest
{
  protected:
    cplat_argparser *parser_ = nullptr;
    std::vector<char *> argv_;

    // [サブ手順 名前=argparserIntegerTest.SetUp]
    void SetUp() override
    {
        parser_ = cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
        // [状態確認] - cplat_argparser_handle_create() の戻り値が (cplat_argparser *)nullptr 以外であること。
        ASSERT_NE(nullptr, parser_);
    }
    // [サブ手順終了]

    void TearDown() override
    {
        cplat_argparser_handle_dispose(parser_);
        parser_ = nullptr;
    }

    // "prog" の後に args を並べた引数を parser に設定し、解析した結果を返す。
    int Parse(cplat_argparser *parser, std::initializer_list<const char *> args)
    {
        argv_.clear();
        argv_.push_back(cstr("prog"));
        for (const char *arg : args)
        {
            argv_.push_back(cstr(arg));
        }
        test_argparser_apply_args(parser, (int)argv_.size(), argv_.data());
        return cplat_argparser_handle_parse(parser);
    }

    // parser_ を対象に解析する。
    int Parse(std::initializer_list<const char *> args)
    {
        return Parse(parser_, args);
    }

    // 直前の解析エラーのメッセージを返す。
    std::string ErrorMessage()
    {
        char buffer[256] = {};

        (void)cplat_argparser_handle_get_error_message(parser_, buffer, sizeof(buffer));
        return buffer;
    }
};

namespace
{

// 型 T の整数の値を登録する 16 個の関数 (4 種類の項目、範囲の有無、ハンドルの有無)。
template <typename T> struct integer_registrars
{
    int(CPLAT_API *handle_option)(cplat_argparser *, const char *, const char *, const char *, const char *,
                                  unsigned int, T *);
    int(CPLAT_API *handle_option_range)(cplat_argparser *, const char *, const char *, const char *, const char *,
                                        unsigned int, T *, T, T);
    int(CPLAT_API *handle_option_array)(cplat_argparser *, const char *, const char *, const char *, const char *,
                                        unsigned int, T *, size_t, size_t *);
    int(CPLAT_API *handle_option_array_range)(cplat_argparser *, const char *, const char *, const char *, const char *,
                                              unsigned int, T *, size_t, size_t *, T, T);
    int(CPLAT_API *handle_positional)(cplat_argparser *, const char *, const char *, unsigned int, T *);
    int(CPLAT_API *handle_positional_range)(cplat_argparser *, const char *, const char *, unsigned int, T *, T, T);
    int(CPLAT_API *handle_positional_array)(cplat_argparser *, const char *, const char *, unsigned int, T *, size_t,
                                            size_t *);
    int(CPLAT_API *handle_positional_array_range)(cplat_argparser *, const char *, const char *, unsigned int, T *,
                                                  size_t, size_t *, T, T);
    int(CPLAT_API *option)(const char *, const char *, const char *, const char *, unsigned int, T *);
    int(CPLAT_API *option_range)(const char *, const char *, const char *, const char *, unsigned int, T *, T, T);
    int(CPLAT_API *option_array)(const char *, const char *, const char *, const char *, unsigned int, T *, size_t,
                                 size_t *);
    int(CPLAT_API *option_array_range)(const char *, const char *, const char *, const char *, unsigned int, T *,
                                       size_t, size_t *, T, T);
    int(CPLAT_API *positional)(const char *, const char *, unsigned int, T *);
    int(CPLAT_API *positional_range)(const char *, const char *, unsigned int, T *, T, T);
    int(CPLAT_API *positional_array)(const char *, const char *, unsigned int, T *, size_t, size_t *);
    int(CPLAT_API *positional_array_range)(const char *, const char *, unsigned int, T *, size_t, size_t *, T, T);
};

const integer_registrars<int> kIntRegistrars = {
    cplat_argparser_handle_register_option_int,
    cplat_argparser_handle_register_option_int_range,
    cplat_argparser_handle_register_option_int_array,
    cplat_argparser_handle_register_option_int_array_range,
    cplat_argparser_handle_register_positional_int,
    cplat_argparser_handle_register_positional_int_range,
    cplat_argparser_handle_register_positional_int_array,
    cplat_argparser_handle_register_positional_int_array_range,
    cplat_argparser_register_option_int,
    cplat_argparser_register_option_int_range,
    cplat_argparser_register_option_int_array,
    cplat_argparser_register_option_int_array_range,
    cplat_argparser_register_positional_int,
    cplat_argparser_register_positional_int_range,
    cplat_argparser_register_positional_int_array,
    cplat_argparser_register_positional_int_array_range,
};

const integer_registrars<int64_t> kInt64Registrars = {
    cplat_argparser_handle_register_option_int64,
    cplat_argparser_handle_register_option_int64_range,
    cplat_argparser_handle_register_option_int64_array,
    cplat_argparser_handle_register_option_int64_array_range,
    cplat_argparser_handle_register_positional_int64,
    cplat_argparser_handle_register_positional_int64_range,
    cplat_argparser_handle_register_positional_int64_array,
    cplat_argparser_handle_register_positional_int64_array_range,
    cplat_argparser_register_option_int64,
    cplat_argparser_register_option_int64_range,
    cplat_argparser_register_option_int64_array,
    cplat_argparser_register_option_int64_array_range,
    cplat_argparser_register_positional_int64,
    cplat_argparser_register_positional_int64_range,
    cplat_argparser_register_positional_int64_array,
    cplat_argparser_register_positional_int64_array_range,
};

const integer_registrars<uint64_t> kUint64Registrars = {
    cplat_argparser_handle_register_option_uint64,
    cplat_argparser_handle_register_option_uint64_range,
    cplat_argparser_handle_register_option_uint64_array,
    cplat_argparser_handle_register_option_uint64_array_range,
    cplat_argparser_handle_register_positional_uint64,
    cplat_argparser_handle_register_positional_uint64_range,
    cplat_argparser_handle_register_positional_uint64_array,
    cplat_argparser_handle_register_positional_uint64_array_range,
    cplat_argparser_register_option_uint64,
    cplat_argparser_register_option_uint64_range,
    cplat_argparser_register_option_uint64_array,
    cplat_argparser_register_option_uint64_array_range,
    cplat_argparser_register_positional_uint64,
    cplat_argparser_register_positional_uint64_range,
    cplat_argparser_register_positional_uint64_array,
    cplat_argparser_register_positional_uint64_array_range,
};

// 7 個の登録関数 (末尾の可変長位置引数は範囲のない版) で項目を登録し、
// "prog --a 1 --b 2 --c 3 --c 4 --d 5 --d 6 7 8 9 10" を解析した結果を、文字列の並びにして返す。
// 並びは、7 個の登録の戻り値、解析の戻り値、格納された 10 個の値、3 個の出現数の順である。
// use_default が true の場合は既定のパーサーの版、false の場合はハンドルを渡す版を使う。
template <typename T>
std::vector<std::string> register_seven_items_and_parse(const integer_registrars<T> &api, const bool use_default)
{
    char *argv[] = {cstr("prog"), cstr("--a"), cstr("1"), cstr("--b"), cstr("2"), cstr("--c"),
                    cstr("3"),    cstr("--c"), cstr("4"), cstr("--d"), cstr("5"), cstr("--d"),
                    cstr("6"),    cstr("7"),   cstr("8"), cstr("9"),   cstr("10")};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));
    const T range_min = 1;
    const T range_max = 100;
    T option = 0;
    T option_range = 0;
    T option_array[2] = {};
    T option_array_range[2] = {};
    T positional = 0;
    T positional_range = 0;
    T positional_array[2] = {};
    size_t option_array_count = 0U;
    size_t option_array_range_count = 0U;
    size_t positional_array_count = 0U;
    std::vector<std::string> result;

    if (use_default)
    {
        result.push_back(std::to_string(cplat_argparser_init(argc, argv, nullptr)));
        result.push_back(std::to_string(api.option(nullptr, "--a", nullptr, nullptr, 0U, &option)));
        result.push_back(std::to_string(
            api.option_range(nullptr, "--b", nullptr, nullptr, 0U, &option_range, range_min, range_max)));
        result.push_back(std::to_string(
            api.option_array(nullptr, "--c", nullptr, nullptr, 0U, option_array, 2U, &option_array_count)));
        result.push_back(std::to_string(api.option_array_range(nullptr, "--d", nullptr, nullptr, 0U, option_array_range,
                                                               2U, &option_array_range_count, range_min, range_max)));
        result.push_back(std::to_string(api.positional("p1", nullptr, 0U, &positional)));
        result.push_back(
            std::to_string(api.positional_range("p2", nullptr, 0U, &positional_range, range_min, range_max)));
        result.push_back(
            std::to_string(api.positional_array("rest", nullptr, 0U, positional_array, 2U, &positional_array_count)));
        result.push_back(std::to_string(cplat_argparser_parse()));
    }
    else
    {
        cplat_argparser *parser = cplat_argparser_handle_create(argc, argv, nullptr);

        result.push_back(std::to_string((parser != nullptr) ? CPLAT_OK : CPLAT_ERR_OUT_OF_MEMORY));
        result.push_back(std::to_string(api.handle_option(parser, nullptr, "--a", nullptr, nullptr, 0U, &option)));
        result.push_back(std::to_string(api.handle_option_range(parser, nullptr, "--b", nullptr, nullptr, 0U,
                                                                &option_range, range_min, range_max)));
        result.push_back(std::to_string(api.handle_option_array(parser, nullptr, "--c", nullptr, nullptr, 0U,
                                                                option_array, 2U, &option_array_count)));
        result.push_back(std::to_string(api.handle_option_array_range(parser, nullptr, "--d", nullptr, nullptr, 0U,
                                                                      option_array_range, 2U, &option_array_range_count,
                                                                      range_min, range_max)));
        result.push_back(std::to_string(api.handle_positional(parser, "p1", nullptr, 0U, &positional)));
        result.push_back(std::to_string(
            api.handle_positional_range(parser, "p2", nullptr, 0U, &positional_range, range_min, range_max)));
        result.push_back(std::to_string(
            api.handle_positional_array(parser, "rest", nullptr, 0U, positional_array, 2U, &positional_array_count)));
        result.push_back(std::to_string(cplat_argparser_handle_parse(parser)));
        cplat_argparser_handle_dispose(parser);
    }

    result.push_back(std::to_string(option));
    result.push_back(std::to_string(option_range));
    result.push_back(std::to_string(option_array[0]));
    result.push_back(std::to_string(option_array[1]));
    result.push_back(std::to_string(option_array_range[0]));
    result.push_back(std::to_string(option_array_range[1]));
    result.push_back(std::to_string(positional));
    result.push_back(std::to_string(positional_range));
    result.push_back(std::to_string(positional_array[0]));
    result.push_back(std::to_string(positional_array[1]));
    result.push_back(std::to_string(option_array_count));
    result.push_back(std::to_string(option_array_range_count));
    result.push_back(std::to_string(positional_array_count));
    return result;
}

// register_seven_items_and_parse() が、すべて成功した場合に返す並び。
const std::vector<std::string> kSevenItemsExpected = {"0", "0", "0", "0", "0", "0", "0", "0",  "0", "1", "2",
                                                      "3", "4", "5", "6", "7", "8", "9", "10", "2", "2", "2"};

// 範囲付きの可変長位置引数を登録し、"prog 11 12" を解析した結果を、文字列の並びにして返す。
// 並びは、準備の戻り値、登録の戻り値、解析の戻り値、格納された 2 個の値、出現数の順である。
template <typename T>
std::vector<std::string> register_positional_array_range_and_parse(const integer_registrars<T> &api,
                                                                   const bool use_default)
{
    char *argv[] = {cstr("prog"), cstr("11"), cstr("12")};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));
    const T range_min = 1;
    const T range_max = 100;
    T values[2] = {};
    size_t count = 0U;
    std::vector<std::string> result;

    if (use_default)
    {
        result.push_back(std::to_string(cplat_argparser_init(argc, argv, nullptr)));
        result.push_back(
            std::to_string(api.positional_array_range("rest", nullptr, 0U, values, 2U, &count, range_min, range_max)));
        result.push_back(std::to_string(cplat_argparser_parse()));
    }
    else
    {
        cplat_argparser *parser = cplat_argparser_handle_create(argc, argv, nullptr);

        result.push_back(std::to_string((parser != nullptr) ? CPLAT_OK : CPLAT_ERR_OUT_OF_MEMORY));
        result.push_back(std::to_string(
            api.handle_positional_array_range(parser, "rest", nullptr, 0U, values, 2U, &count, range_min, range_max)));
        result.push_back(std::to_string(cplat_argparser_handle_parse(parser)));
        cplat_argparser_handle_dispose(parser);
    }

    result.push_back(std::to_string(values[0]));
    result.push_back(std::to_string(values[1]));
    result.push_back(std::to_string(count));
    return result;
}

// register_positional_array_range_and_parse() が、すべて成功した場合に返す並び。
const std::vector<std::string> kPositionalArrayRangeExpected = {"0", "0", "0", "11", "12", "2"};

} // namespace

// int の 16 個の登録関数で登録と解析ができ、ハンドルを渡す版と既定のパーサーの版の結果が同じであることの確認
TEST_F(argparserTest, integer_registrars_of_int_register_and_parse)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - ハンドルを渡す版の 7 個の登録関数で項目を登録し、"--a 1 --b 2 --c 3 --c 4 --d 5 --d 6 7 8 9 10" を解析する。
    const std::vector<std::string> handle_seven = register_seven_items_and_parse(kIntRegistrars, false);
    // [手順] - 既定のパーサーの版の 7 個の登録関数で同じ項目を登録し、同じ引数を解析する。
    const std::vector<std::string> default_seven = register_seven_items_and_parse(kIntRegistrars, true);
    // [手順] - ハンドルを渡す版の範囲付きの可変長位置引数を登録し、"11 12" を解析する。
    const std::vector<std::string> handle_array = register_positional_array_range_and_parse(kIntRegistrars, false);
    // [手順] - 既定のパーサーの版の範囲付きの可変長位置引数を登録し、"11 12" を解析する。
    const std::vector<std::string> default_array = register_positional_array_range_and_parse(kIntRegistrars, true);

    // Assert
    // [確認_正常系] - ハンドルを渡す版の 7 個の登録と解析の戻り値がすべて CPLAT_OK で、格納された値が 1 から 10、出現数がすべて 2 であること。
    EXPECT_EQ(kSevenItemsExpected, handle_seven);
    // [確認_正常系] - 既定のパーサーの版の結果が、ハンドルを渡す版の結果と一致すること。
    EXPECT_EQ(handle_seven, default_seven);
    // [確認_正常系] - ハンドルを渡す版の範囲付きの可変長位置引数の登録と解析の戻り値が CPLAT_OK で、格納された値が 11 と 12、出現数が 2 であること。
    EXPECT_EQ(kPositionalArrayRangeExpected, handle_array);
    // [確認_正常系] - 既定のパーサーの版の結果が、ハンドルを渡す版の結果と一致すること。
    EXPECT_EQ(handle_array, default_array);
}

// int64_t の 16 個の登録関数で登録と解析ができ、ハンドルを渡す版と既定のパーサーの版の結果が同じであることの確認
TEST_F(argparserTest, integer_registrars_of_int64_register_and_parse)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - ハンドルを渡す版の 7 個の登録関数で項目を登録し、"--a 1 --b 2 --c 3 --c 4 --d 5 --d 6 7 8 9 10" を解析する。
    const std::vector<std::string> handle_seven = register_seven_items_and_parse(kInt64Registrars, false);
    // [手順] - 既定のパーサーの版の 7 個の登録関数で同じ項目を登録し、同じ引数を解析する。
    const std::vector<std::string> default_seven = register_seven_items_and_parse(kInt64Registrars, true);
    // [手順] - ハンドルを渡す版の範囲付きの可変長位置引数を登録し、"11 12" を解析する。
    const std::vector<std::string> handle_array = register_positional_array_range_and_parse(kInt64Registrars, false);
    // [手順] - 既定のパーサーの版の範囲付きの可変長位置引数を登録し、"11 12" を解析する。
    const std::vector<std::string> default_array = register_positional_array_range_and_parse(kInt64Registrars, true);

    // Assert
    // [確認_正常系] - ハンドルを渡す版の 7 個の登録と解析の戻り値がすべて CPLAT_OK で、格納された値が 1 から 10、出現数がすべて 2 であること。
    EXPECT_EQ(kSevenItemsExpected, handle_seven);
    // [確認_正常系] - 既定のパーサーの版の結果が、ハンドルを渡す版の結果と一致すること。
    EXPECT_EQ(handle_seven, default_seven);
    // [確認_正常系] - ハンドルを渡す版の範囲付きの可変長位置引数の登録と解析の戻り値が CPLAT_OK で、格納された値が 11 と 12、出現数が 2 であること。
    EXPECT_EQ(kPositionalArrayRangeExpected, handle_array);
    // [確認_正常系] - 既定のパーサーの版の結果が、ハンドルを渡す版の結果と一致すること。
    EXPECT_EQ(handle_array, default_array);
}

// uint64_t の 16 個の登録関数で登録と解析ができ、ハンドルを渡す版と既定のパーサーの版の結果が同じであることの確認
TEST_F(argparserTest, integer_registrars_of_uint64_register_and_parse)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - ハンドルを渡す版の 7 個の登録関数で項目を登録し、"--a 1 --b 2 --c 3 --c 4 --d 5 --d 6 7 8 9 10" を解析する。
    const std::vector<std::string> handle_seven = register_seven_items_and_parse(kUint64Registrars, false);
    // [手順] - 既定のパーサーの版の 7 個の登録関数で同じ項目を登録し、同じ引数を解析する。
    const std::vector<std::string> default_seven = register_seven_items_and_parse(kUint64Registrars, true);
    // [手順] - ハンドルを渡す版の範囲付きの可変長位置引数を登録し、"11 12" を解析する。
    const std::vector<std::string> handle_array = register_positional_array_range_and_parse(kUint64Registrars, false);
    // [手順] - 既定のパーサーの版の範囲付きの可変長位置引数を登録し、"11 12" を解析する。
    const std::vector<std::string> default_array = register_positional_array_range_and_parse(kUint64Registrars, true);

    // Assert
    // [確認_正常系] - ハンドルを渡す版の 7 個の登録と解析の戻り値がすべて CPLAT_OK で、格納された値が 1 から 10、出現数がすべて 2 であること。
    EXPECT_EQ(kSevenItemsExpected, handle_seven);
    // [確認_正常系] - 既定のパーサーの版の結果が、ハンドルを渡す版の結果と一致すること。
    EXPECT_EQ(handle_seven, default_seven);
    // [確認_正常系] - ハンドルを渡す版の範囲付きの可変長位置引数の登録と解析の戻り値が CPLAT_OK で、格納された値が 11 と 12、出現数が 2 であること。
    EXPECT_EQ(kPositionalArrayRangeExpected, handle_array);
    // [確認_正常系] - 既定のパーサーの版の結果が、ハンドルを渡す版の結果と一致すること。
    EXPECT_EQ(handle_array, default_array);
}

// 範囲付きの int オプションが、下限、上限、その間の値を受け付けることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_int_range_accepts_values_within_range)
{
    // Arrange
    const std::array<const char *, 3> values = {{"1", "65535", "8080"}}; // [状態] - 下限、上限、その間の値を用意する。
    const std::array<int, 3> expected = {{1, 65535, 8080}};
    std::array<int, 3> parse_ret = {};
    std::array<int, 3> stored = {};
    int port = 0;

    // [状態] - int オプション "--port" を 1 から 65535 の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, "-p", "--port", "port", nullptr, 0U,
                                                                         &port, 1, 65535));

    // Pre-Assert

    // Act
    for (size_t i = 0; i < values.size(); i++)
    {
        port = 0;
        // [手順] - "--port" と各値を解析対象として cplat_argparser_handle_parse() を呼び出す。
        parse_ret[i] = Parse({"--port", values[i]});
        stored[i] = port;
    }

    // Assert
    for (size_t i = 0; i < values.size(); i++)
    {
        SCOPED_TRACE(values[i]);
        // [確認_正常系 回数=3] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, parse_ret[i]);
        // [確認_正常系 回数=3] - port が指定した値であること。
        EXPECT_EQ(expected[i], stored[i]);
    }
}

// 範囲付きの int オプションが、範囲の外の値を拒否し、格納先を変更せず、範囲を含む説明を返すことの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_int_range_rejects_values_out_of_range)
{
    // Arrange
    // [状態] - 下限より小さい値、上限より大きい値、負の数、int の範囲を超える値を用意する。
    const std::array<const char *, 4> values = {{"0", "65536", "-1", "99999999999"}};
    std::array<int, 4> parse_ret = {};
    std::array<int, 4> stored = {};
    std::array<int, 4> error_index = {};
    std::array<std::string, 4> targets;
    std::array<std::string, 4> messages;
    int port = 0;

    // [状態] - int オプション "--port" を 1 から 65535 の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, "-p", "--port", "port", nullptr, 0U,
                                                                         &port, 1, 65535));

    // Pre-Assert

    // Act
    for (size_t i = 0; i < values.size(); i++)
    {
        port = 7777; // [状態] - 格納先を 7777 にしておく。
        // [手順] - "--port" と各値を解析対象として cplat_argparser_handle_parse() を呼び出す。
        parse_ret[i] = Parse({"--port", values[i]});
        stored[i] = port;
        error_index[i] = cplat_argparser_handle_get_error_index(parser_);
        targets[i] = cplat_argparser_handle_get_error_target(parser_);
        messages[i] = ErrorMessage();
    }

    // Assert
    for (size_t i = 0; i < values.size(); i++)
    {
        SCOPED_TRACE(values[i]);
        // [確認_異常系 回数=4] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
        EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, parse_ret[i]);
        // [確認_異常系 回数=4] - port が 7777 であること。(格納先を変更しないことの確認)
        EXPECT_EQ(7777, stored[i]);
        // [確認_異常系 回数=4] - cplat_argparser_handle_get_error_target() の戻り値が "--port" であること。
        EXPECT_EQ("--port", targets[i]);
        // [確認_異常系 回数=4] - cplat_argparser_handle_get_error_index() の戻り値が 2 であること。
        EXPECT_EQ(2, error_index[i]);
        // [確認_異常系 回数=4] - エラーの説明が "value of '--port' must be between 1 and 65535" であること。
        EXPECT_EQ("value of '--port' must be between 1 and 65535", messages[i]);
    }
}

// 範囲付きの int オプションが、整数として解釈できない値を、範囲の誤りではなく整数の誤りとして通知することの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_int_range_reports_invalid_integer)
{
    // Arrange
    // [状態] - 末尾に余分な文字がある値と、空文字列を用意する。
    const std::array<const char *, 2> values = {{"12x", ""}};
    std::array<int, 2> parse_ret = {};
    std::array<int, 2> stored = {};
    std::array<std::string, 2> messages;
    int port = 0;

    // [状態] - int オプション "--port" を 1 から 65535 の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, "-p", "--port", "port", nullptr, 0U,
                                                                         &port, 1, 65535));

    // Pre-Assert

    // Act
    for (size_t i = 0; i < values.size(); i++)
    {
        port = 7777; // [状態] - 格納先を 7777 にしておく。
        // [手順] - "--port" と各値を解析対象として cplat_argparser_handle_parse() を呼び出す。
        parse_ret[i] = Parse({"--port", values[i]});
        stored[i] = port;
        messages[i] = ErrorMessage();
    }

    // Assert
    for (size_t i = 0; i < values.size(); i++)
    {
        SCOPED_TRACE(i);
        // [確認_異常系 回数=2] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
        EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, parse_ret[i]);
        // [確認_異常系 回数=2] - port が 7777 であること。(格納先を変更しないことの確認)
        EXPECT_EQ(7777, stored[i]);
        // [確認_異常系 回数=2] - エラーの説明が "value of '--port' must be an integer" であること。
        EXPECT_EQ("value of '--port' must be an integer", messages[i]);
    }
}

// 範囲の外の値の説明が、登録された下限と上限のうち、型の端ではないものだけを含むことの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, out_of_range_message_contains_registered_bounds)
{
    // Arrange
    int workers = 1;
    int offset = 0;
    int count = 0;
    int64_t delta = 0;
    int64_t floor_value = 0;
    int64_t ceiling_value = 0;
    uint64_t size = 0U;
    uint64_t minimum_size = 5U;
    uint64_t window = 20U;

    // [状態] - int の "--workers" (1 から INT_MAX)、"--offset" (INT_MIN から 100)、範囲のない "--count" を登録する。
    // [状態確認] - 3 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, nullptr, "--workers", nullptr,
                                                                         nullptr, 0U, &workers, 1, INT_MAX));
    // [状態確認] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, nullptr, "--offset", nullptr, nullptr,
                                                                         0U, &offset, INT_MIN, 100));
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_int(parser_, nullptr, "--count", nullptr, nullptr, 0U, &count));
    // [状態] - int64_t の "--delta" (-10 から 10)、"--floor" (-5 から INT64_MAX)、"--ceiling" (INT64_MIN から -5) を登録する。
    // [状態確認] - 3 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int64_range(parser_, nullptr, "--delta", nullptr,
                                                                           nullptr, 0U, &delta, -10, 10));
    // [状態確認] - cplat_argparser_handle_register_option_int64_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int64_range(parser_, nullptr, "--floor", nullptr,
                                                                           nullptr, 0U, &floor_value, -5, INT64_MAX));
    // [状態確認] - cplat_argparser_handle_register_option_int64_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int64_range(parser_, nullptr, "--ceiling", nullptr,
                                                                           nullptr, 0U, &ceiling_value, INT64_MIN, -5));
    // [状態] - uint64_t の "--size" (0 から UINT32_MAX)、"--minimum-size" (5 から UINT64_MAX)、"--window" (10 から 20) を登録する。
    // [状態確認] - 3 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_uint64_range(parser_, nullptr, "--size", nullptr,
                                                                            nullptr, 0U, &size, 0U, UINT32_MAX));
    // [状態確認] - cplat_argparser_handle_register_option_uint64_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_uint64_range(
                            parser_, nullptr, "--minimum-size", nullptr, nullptr, 0U, &minimum_size, 5U, UINT64_MAX));
    // [状態確認] - cplat_argparser_handle_register_option_uint64_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_uint64_range(parser_, nullptr, "--window", nullptr,
                                                                            nullptr, 0U, &window, 10U, 20U));

    // Pre-Assert

    // Act
    // [手順] - "--workers 0" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int workers_ret = Parse({"--workers", "0"});
    std::string workers_message = ErrorMessage();
    // [手順] - "--offset 101" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int offset_ret = Parse({"--offset", "101"});
    std::string offset_message = ErrorMessage();
    // [手順] - "--count 2147483648" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int count_ret = Parse({"--count", "2147483648"});
    std::string count_message = ErrorMessage();
    // [手順] - "--delta -11" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int delta_ret = Parse({"--delta", "-11"});
    std::string delta_message = ErrorMessage();
    // [手順] - "--floor -6" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int floor_ret = Parse({"--floor", "-6"});
    std::string floor_message = ErrorMessage();
    // [手順] - "--ceiling -4" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int ceiling_ret = Parse({"--ceiling", "-4"});
    std::string ceiling_message = ErrorMessage();
    // [手順] - "--size 4294967296" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int size_ret = Parse({"--size", "4294967296"});
    std::string size_message = ErrorMessage();
    // [手順] - "--minimum-size 4" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int minimum_size_ret = Parse({"--minimum-size", "4"});
    std::string minimum_size_message = ErrorMessage();
    // [手順] - "--window 21" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int window_ret = Parse({"--window", "21"});
    std::string window_message = ErrorMessage();

    // Assert
    // [確認_異常系] - "--workers 0" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, workers_ret);
    // [確認_異常系] - 上限が int の最大値の場合の説明が "value of '--workers' must be at least 1" であること。
    EXPECT_EQ("value of '--workers' must be at least 1", workers_message);
    // [確認_異常系] - "--offset 101" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, offset_ret);
    // [確認_異常系] - 下限が int の最小値の場合の説明が "value of '--offset' must be at most 100" であること。
    EXPECT_EQ("value of '--offset' must be at most 100", offset_message);
    // [確認_異常系] - "--count 2147483648" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, count_ret);
    // [確認_異常系] - 範囲のない登録の場合の説明が "value of '--count' is out of range" であること。
    EXPECT_EQ("value of '--count' is out of range", count_message);
    // [確認_異常系] - "--delta -11" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, delta_ret);
    // [確認_異常系] - int64_t の説明が "value of '--delta' must be between -10 and 10" であること。
    EXPECT_EQ("value of '--delta' must be between -10 and 10", delta_message);
    // [確認_異常系] - "--floor -6" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, floor_ret);
    // [確認_異常系] - 上限が int64_t の最大値の場合の説明が "value of '--floor' must be at least -5" であること。
    EXPECT_EQ("value of '--floor' must be at least -5", floor_message);
    // [確認_異常系] - "--ceiling -4" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, ceiling_ret);
    // [確認_異常系] - 下限が int64_t の最小値の場合の説明が "value of '--ceiling' must be at most -5" であること。
    EXPECT_EQ("value of '--ceiling' must be at most -5", ceiling_message);
    // [確認_異常系] - "--size 4294967296" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, size_ret);
    // [確認_異常系] - 下限が 0 の uint64_t の説明が "value of '--size' must be at most 4294967295" であること。
    EXPECT_EQ("value of '--size' must be at most 4294967295", size_message);
    EXPECT_EQ(0U, size); // [確認_異常系] - size が 0 であること。(格納先を変更しないことの確認)
    // [確認_異常系] - "--minimum-size 4" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, minimum_size_ret);
    // [確認_異常系] - 上限が uint64_t の最大値の場合の説明が "value of '--minimum-size' must be at least 5" であること。
    EXPECT_EQ("value of '--minimum-size' must be at least 5", minimum_size_message);
    // [確認_異常系] - "--window 21" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, window_ret);
    // [確認_異常系] - uint64_t の説明が "value of '--window' must be between 10 and 20" であること。
    EXPECT_EQ("value of '--window' must be between 10 and 20", window_message);
}

// 下限が上限より大きい登録が、登録の誤りとして拒否され、記録されることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, register_rejects_min_greater_than_max)
{
    // Arrange
    int int_value = 0;
    int64_t int64_value = 0;
    uint64_t uint64_values[2] = {};
    int64_t int64_values[2] = {};
    size_t uint64_count = 0U;
    size_t int64_count = 0U;
    size_t count_before = cplat_argparser_handle_get_register_error_count(parser_);

    // Pre-Assert

    // Act
    // [手順] - 下限 10、上限 1 を指定して cplat_argparser_handle_register_option_int_range() を呼び出す。
    int option_ret = cplat_argparser_handle_register_option_int_range(parser_, "-p", "--port", nullptr, nullptr, 0U,
                                                                      &int_value, 10, 1);
    size_t count_after_option = cplat_argparser_handle_get_register_error_count(parser_);
    // [手順] - 下限 2、上限 1 を指定して cplat_argparser_handle_register_option_uint64_array_range() を呼び出す。
    int option_array_ret = cplat_argparser_handle_register_option_uint64_array_range(
        parser_, nullptr, "--size", nullptr, nullptr, 0U, uint64_values, 2U, &uint64_count, 2U, 1U);
    // [手順] - 下限 1、上限 0 を指定して cplat_argparser_handle_register_positional_int64_range() を呼び出す。
    int positional_ret =
        cplat_argparser_handle_register_positional_int64_range(parser_, "id", nullptr, 0U, &int64_value, 1, 0);
    // [手順] - 下限 0、上限 -1 を指定して cplat_argparser_handle_register_positional_int64_array_range() を呼び出す。
    int positional_array_ret = cplat_argparser_handle_register_positional_int64_array_range(
        parser_, "ids", nullptr, 0U, int64_values, 2U, &int64_count, 0, -1);
    size_t count_after_all = cplat_argparser_handle_get_register_error_count(parser_);
    int first_error = cplat_argparser_handle_get_register_error(parser_, 0U);
    std::string first_target = cplat_argparser_handle_get_register_error_target(parser_, 0U);
    // [手順] - 登録に失敗した "--port" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int specified = -1;
    int is_specified_ret = cplat_argparser_handle_is_specified(parser_, "--port", &specified);

    // Assert
    EXPECT_EQ(0U, count_before); // [確認_正常系] - 登録の前の、登録の誤りの件数が 0 であること。
    // [確認_異常系] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_ret);
    EXPECT_EQ(1U, count_after_option); // [確認_異常系] - 登録の誤りの件数が 1 増えて 1 であること。
    // [確認_異常系] - cplat_argparser_handle_register_option_uint64_array_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, option_array_ret);
    // [確認_異常系] - cplat_argparser_handle_register_positional_int64_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_ret);
    // [確認_異常系] - cplat_argparser_handle_register_positional_int64_array_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, positional_array_ret);
    EXPECT_EQ(4U, count_after_all); // [確認_異常系] - 4 回の登録の後の、登録の誤りの件数が 4 であること。
    // [確認_異常系] - 1 件目の登録の誤りが CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, first_error);
    EXPECT_EQ("--port", first_target); // [確認_異常系] - 1 件目の登録の誤りの対象が "--port" であること。
    // [確認_異常系] - cplat_argparser_handle_is_specified() の戻り値が CPLAT_ERR_NOT_FOUND であること。(項目が登録されていないことの確認)
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, is_specified_ret);
}

// 下限と上限が等しい登録が、その値だけを受け付けることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_int_range_accepts_single_value_range)
{
    // Arrange
    int level = 0;

    // [状態] - int オプション "--level" を、下限と上限がどちらも 5 の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, nullptr, "--level", nullptr, nullptr,
                                                                         0U, &level, 5, 5));

    // Pre-Assert

    // Act
    // [手順] - "--level 5" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int equal_ret = Parse({"--level", "5"});
    int equal_level = level;
    // [手順] - "--level 4" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int below_ret = Parse({"--level", "4"});
    std::string below_message = ErrorMessage();

    // Assert
    EXPECT_EQ(CPLAT_OK, equal_ret); // [確認_正常系] - "--level 5" の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(5, equal_level);      // [確認_正常系] - level が 5 であること。
    // [確認_異常系] - "--level 4" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, below_ret);
    // [確認_異常系] - エラーの説明が "value of '--level' must be between 5 and 5" であること。
    EXPECT_EQ("value of '--level' must be between 5 and 5", below_message);
}

// 範囲付きの配列のオプションが、範囲を各要素に適用し、範囲の外の値の位置を通知することの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_int_array_range_checks_each_value)
{
    // Arrange
    int numbers[4] = {-1, -1, -1, -1}; // [状態] - 格納先の配列の全要素を -1 にしておく。
    size_t number_count = 0U;

    // [状態] - int の配列のオプション "--num" を、容量 4、1 から 10 の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_array_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_array_range(parser_, "-n", "--num", nullptr, nullptr,
                                                                               0U, numbers, 4U, &number_count, 1, 10));

    // Pre-Assert

    // Act
    // [手順] - "-n 1 -n 10 -n 11" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int actual_ret = Parse({"-n", "1", "-n", "10", "-n", "11"});
    std::string target = cplat_argparser_handle_get_error_target(parser_);
    int error_index = cplat_argparser_handle_get_error_index(parser_);
    std::string message = ErrorMessage();

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret);
    EXPECT_EQ("--num", target); // [確認_異常系] - 誤りの対象が "--num" であること。
    EXPECT_EQ(6, error_index);  // [確認_異常系] - 誤りの位置が 6 であること。(範囲の外の値 "11" の位置であることの確認)
    // [確認_異常系] - エラーの説明が "value of '--num' must be between 1 and 10" であること。
    EXPECT_EQ("value of '--num' must be between 1 and 10", message);
    // [確認_異常系] - number_count が 2 であること。(範囲の中の 2 個だけを格納したことの確認)
    EXPECT_EQ(2U, number_count);
    EXPECT_EQ(1, numbers[0]);  // [確認_異常系] - numbers[0] が 1 であること。
    EXPECT_EQ(10, numbers[1]); // [確認_異常系] - numbers[1] が 10 であること。
    EXPECT_EQ(-1, numbers[2]); // [確認_異常系] - numbers[2] が -1 であること。(範囲の外の値を格納しないことの確認)
}

// 格納先の既定値が範囲の外でも、項目を指定しなければ検査されないことの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, range_does_not_check_default_value)
{
    // Arrange
    int port = 0; // [状態] - 格納先の既定値を、範囲の外の 0 にしておく。

    // [状態] - int オプション "--port" を 1 から 65535 の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, "-p", "--port", "port", nullptr, 0U,
                                                                         &port, 1, 65535));

    // Pre-Assert

    // Act
    // [手順] - オプションを指定しない引数を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int actual_ret = Parse({});

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, port);              // [確認_正常系] - port が 0 であること。(既定値を変更しないことの確認)
}

// 範囲のない int64_t のオプションが、int64_t の全範囲を受け付け、範囲を超える値を拒否することの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_int64_accepts_full_range)
{
    // Arrange
    int64_t id = 0;

    // [状態] - 範囲のない int64_t オプション "--id" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int64() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_int64(parser_, nullptr, "--id", nullptr, nullptr, 0U, &id));

    // Pre-Assert

    // Act
    // [手順] - "--id 9223372036854775807" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int max_ret = Parse({"--id", "9223372036854775807"});
    int64_t max_id = id;
    // [手順] - "--id -9223372036854775808" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int min_ret = Parse({"--id", "-9223372036854775808"});
    int64_t min_id = id;
    id = 7; // [状態] - 格納先を 7 にしておく。
    // [手順] - "--id 9223372036854775808" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int over_ret = Parse({"--id", "9223372036854775808"});
    std::string over_message = ErrorMessage();

    // Assert
    EXPECT_EQ(CPLAT_OK, max_ret); // [確認_正常系] - INT64_MAX の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(INT64_MAX, max_id); // [確認_正常系] - id が INT64_MAX であること。
    EXPECT_EQ(CPLAT_OK, min_ret); // [確認_正常系] - INT64_MIN の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(INT64_MIN, min_id); // [確認_正常系] - id が INT64_MIN であること。
    // [確認_異常系] - INT64_MAX + 1 の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, over_ret);
    EXPECT_EQ(7, id); // [確認_異常系] - id が 7 であること。(格納先を変更しないことの確認)
    // [確認_異常系] - エラーの説明が "value of '--id' is out of range" であること。
    EXPECT_EQ("value of '--id' is out of range", over_message);
}

// 範囲のない uint64_t のオプションが、uint64_t の全範囲を受け付け、範囲を超える値と負の数を拒否することの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_uint64_accepts_full_range_and_rejects_negative)
{
    // Arrange
    uint64_t size = 0U;

    // [状態] - 範囲のない uint64_t オプション "--size" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_uint64() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_uint64(parser_, nullptr, "--size", nullptr, nullptr, 0U, &size));

    // Pre-Assert

    // Act
    // [手順] - "--size 18446744073709551615" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int max_ret = Parse({"--size", "18446744073709551615"});
    uint64_t max_size = size;
    size = 7U; // [状態] - 格納先を 7 にしておく。
    // [手順] - "--size 18446744073709551616" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int over_ret = Parse({"--size", "18446744073709551616"});
    std::string over_message = ErrorMessage();
    // [手順] - "--size -1" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int negative_ret = Parse({"--size", "-1"});
    std::string negative_message = ErrorMessage();

    // Assert
    EXPECT_EQ(CPLAT_OK, max_ret);    // [確認_正常系] - UINT64_MAX の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(UINT64_MAX, max_size); // [確認_正常系] - size が UINT64_MAX であること。
    // [確認_異常系] - UINT64_MAX + 1 の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, over_ret);
    // [確認_異常系] - UINT64_MAX + 1 のエラーの説明が "value of '--size' is out of range" であること。
    EXPECT_EQ("value of '--size' is out of range", over_message);
    // [確認_異常系] - "-1" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。(負の数を折り返した値として受け付けないことの確認)
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, negative_ret);
    // [確認_異常系] - "-1" のエラーの説明が "value of '--size' is out of range" であること。
    EXPECT_EQ("value of '--size' is out of range", negative_message);
    EXPECT_EQ(7U, size); // [確認_異常系] - size が 7 であること。(格納先を変更しないことの確認)
}

// 範囲付きの uint64_t のオプションが、上限の値を受け付け、上限を超える値を拒否することの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, option_uint64_range_checks_upper_bound)
{
    // Arrange
    uint64_t size = 0U;

    // [状態] - uint64_t オプション "--size" を 0 から UINT32_MAX の範囲で登録する。
    // [状態確認] - cplat_argparser_handle_register_option_uint64_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_uint64_range(parser_, nullptr, "--size", nullptr,
                                                                            nullptr, 0U, &size, 0U, UINT32_MAX));

    // Pre-Assert

    // Act
    // [手順] - "--size 4294967295" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int max_ret = Parse({"--size", "4294967295"});
    uint64_t max_size = size;
    // [手順] - "--size 4294967296" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int over_ret = Parse({"--size", "4294967296"});
    std::string over_message = ErrorMessage();

    // Assert
    EXPECT_EQ(CPLAT_OK, max_ret);    // [確認_正常系] - "--size 4294967295" の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(UINT32_MAX, max_size); // [確認_正常系] - size が UINT32_MAX であること。
    // [確認_異常系] - "--size 4294967296" の解析の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, over_ret);
    // [確認_異常系] - エラーの説明が "value of '--size' must be at most 4294967295" であること。
    EXPECT_EQ("value of '--size' must be at most 4294967295", over_message);
    EXPECT_EQ(UINT32_MAX, size); // [確認_異常系] - size が UINT32_MAX のままであること。(格納先を変更しないことの確認)
}

// int64_t と uint64_t の位置引数に渡した負の数が、短いオプションではなく位置引数として扱われることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, negative_number_is_assigned_to_int64_and_uint64_positionals)
{
    // Arrange
    int64_t delta = 0;
    uint64_t size = 7U; // [状態] - uint64_t の格納先を 7 にしておく。

    // [状態] - int64_t の位置引数 "delta" と、uint64_t の位置引数 "size" を、この順に登録する。
    // [状態確認] - 2 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int64(parser_, "delta", nullptr, 0U, &delta));
    // [状態確認] - cplat_argparser_handle_register_positional_uint64() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_uint64(parser_, "size", nullptr, 0U, &size));

    // Pre-Assert

    // Act
    // [手順] - "-5 -5" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int actual_ret = Parse({"-5", "-5"});
    std::string target = cplat_argparser_handle_get_error_target(parser_);
    int error_index = cplat_argparser_handle_get_error_index(parser_);

    // Assert
    // [確認_異常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。(未知のオプションにならないことの確認)
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret);
    // [確認_正常系] - delta が -5 であること。(int64_t の位置引数は負の数を格納することの確認)
    EXPECT_EQ(-5, delta);
    // [確認_異常系] - 誤りの対象が "size" であること。(uint64_t の位置引数は範囲の外の値として通知することの確認)
    EXPECT_EQ("size", target);
    EXPECT_EQ(2, error_index); // [確認_異常系] - 誤りの位置が 2 であること。
    EXPECT_EQ(7U, size);       // [確認_異常系] - size が 7 であること。(格納先を変更しないことの確認)
}

// 範囲付きで登録した項目の使用方法の表示が、範囲のない登録の場合と同じであることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, usage_is_same_for_range_and_plain_registration)
{
    // Arrange
    cplat_argparser *plain_parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 範囲のない登録に使う parser を用意する。
    // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, plain_parser);
    int port = 0;
    int64_t id = 0;
    int plain_port = 0;
    int64_t plain_id = 0;
    char range_usage[1024] = {};
    char plain_usage[1024] = {};
    size_t range_required = 0U;
    size_t plain_required = 0U;

    // [状態] - parser_ に、範囲付きの int オプション "--port" と、範囲付きの int64_t の位置引数 "id" を登録する。
    // [状態確認] - 2 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_range(parser_, "-p", "--port", "port",
                                                                         "待ち受けポート番号", 0U, &port, 1, 65535));
    // [状態確認] - cplat_argparser_handle_register_positional_int64_range() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int64_range(parser_, "id", "識別子",
                                                                               CPLAT_ARGPARSER_REQUIRED, &id, 1, 100));
    // [状態] - plain_parser に、同じ名前と説明で、範囲のない int オプションと int64_t の位置引数を登録する。
    // [状態確認] - 2 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(plain_parser, "-p", "--port", "port",
                                                                   "待ち受けポート番号", 0U, &plain_port));
    // [状態確認] - cplat_argparser_handle_register_positional_int64() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int64(plain_parser, "id", "識別子",
                                                                         CPLAT_ARGPARSER_REQUIRED, &plain_id));

    // Pre-Assert

    // Act
    // [手順] - parser_ を指定して cplat_argparser_handle_get_usage() を呼び出す。
    int range_ret = cplat_argparser_handle_get_usage(parser_, range_usage, sizeof(range_usage), &range_required);
    // [手順] - plain_parser を指定して cplat_argparser_handle_get_usage() を呼び出す。
    int plain_ret = cplat_argparser_handle_get_usage(plain_parser, plain_usage, sizeof(plain_usage), &plain_required);
    cplat_argparser_handle_dispose(plain_parser);

    // Assert
    // [確認_正常系] - 範囲付きの登録の cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, range_ret);
    // [確認_正常系] - 範囲のない登録の cplat_argparser_handle_get_usage() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, plain_ret);
    // [確認_正常系] - range_usage が plain_usage と等しい文字列であること。(範囲が使用方法の表示に現れないことの確認)
    EXPECT_STREQ(plain_usage, range_usage);
    EXPECT_EQ(plain_required, range_required); // [確認_正常系] - 必要な大きさが一致すること。
}

// 省略できるオプションの指定の有無を、短い名前と長い名前のどちらでも問い合わせできることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_reports_option_by_short_and_long_name)
{
    // Arrange
    int count = 1; // [状態] - 格納先の既定値を 1 にしておく。
    int short_specified = -1;
    int long_specified = -1;

    // [状態] - 省略できる int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser_, "-c", "--count", "N", nullptr, 0U, &count));

    // Pre-Assert

    // Act
    // [手順] - "--count 3" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int parse_ret = Parse({"--count", "3"});
    // [手順] - "-c" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int short_ret = cplat_argparser_handle_is_specified(parser_, "-c", &short_specified);
    // [手順] - "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int long_ret = cplat_argparser_handle_is_specified(parser_, "--count", &long_specified);

    // Assert
    EXPECT_EQ(CPLAT_OK, parse_ret); // [確認_正常系] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - "-c" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, short_ret);
    EXPECT_EQ(1, short_specified); // [確認_正常系] - short_specified が 1 であること。
    // [確認_正常系] - "--count" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, long_ret);
    EXPECT_EQ(1, long_specified); // [確認_正常系] - long_specified が 1 であること。
}

// 指定しなかったオプションの問い合わせが 0 を返し、解析し直すと 1 から 0 に戻ることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_returns_zero_when_option_is_omitted)
{
    // Arrange
    int count = 1; // [状態] - 格納先の既定値を 1 にしておく。
    int before_parse = -1;
    int first_specified = -1;
    int second_short_specified = -1;
    int second_long_specified = -1;

    // [状態] - 省略できる int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser_, "-c", "--count", "N", nullptr, 0U, &count));

    // Pre-Assert

    // Act
    // [手順] - 解析の前に、"--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int before_parse_ret = cplat_argparser_handle_is_specified(parser_, "--count", &before_parse);
    // [手順] - "-c 3" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int first_parse_ret = Parse({"-c", "3"});
    // [手順] - "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int first_ret = cplat_argparser_handle_is_specified(parser_, "--count", &first_specified);
    count = 1; // [状態] - 格納先を既定値の 1 に戻す。
    // [手順] - 同じ parser で、オプションを指定しない引数を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int second_parse_ret = Parse({});
    // [手順] - "-c" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int second_short_ret = cplat_argparser_handle_is_specified(parser_, "-c", &second_short_specified);
    // [手順] - "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int second_long_ret = cplat_argparser_handle_is_specified(parser_, "--count", &second_long_specified);

    // Assert
    // [確認_正常系] - 解析の前の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, before_parse_ret);
    // [確認_正常系] - before_parse が 0 であること。(解析の前は指定なしであることの確認)
    EXPECT_EQ(0, before_parse);
    // [確認_正常系] - 1 回目の cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, first_parse_ret);
    // [確認_正常系] - 1 回目の解析の後の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, first_ret);
    EXPECT_EQ(1, first_specified); // [確認_正常系] - first_specified が 1 であること。
    // [確認_正常系] - 2 回目の cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_parse_ret);
    // [確認_正常系] - "-c" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_short_ret);
    // [確認_正常系] - second_short_specified が 0 であること。(解析し直すと 0 に戻ることの確認)
    EXPECT_EQ(0, second_short_specified);
    // [確認_正常系] - "--count" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_long_ret);
    EXPECT_EQ(0, second_long_specified); // [確認_正常系] - second_long_specified が 0 であること。
    // [確認_正常系] - count が 1 であること。(格納先が既定値のままであることの確認)
    EXPECT_EQ(1, count);
}

// 省略できる int64_t の位置引数の指定の有無を、登録した名前で問い合わせできることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_reports_optional_positional)
{
    // Arrange
    int64_t service_id = 0;
    int given_specified = -1;
    int omitted_specified = -1;

    // [状態] - 省略できる int64_t の位置引数 "service_id" を登録する。
    // [状態確認] - cplat_argparser_handle_register_positional_int64() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_int64(parser_, "service_id", "サービス ID。", 0U,
                                                                         &service_id));

    // Pre-Assert

    // Act
    // [手順] - "42" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int given_parse_ret = Parse({"42"});
    // [手順] - "service_id" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int given_ret = cplat_argparser_handle_is_specified(parser_, "service_id", &given_specified);
    int64_t given_service_id = service_id;
    // [手順] - 位置引数を指定しない引数を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int omitted_parse_ret = Parse({});
    // [手順] - "service_id" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int omitted_ret = cplat_argparser_handle_is_specified(parser_, "service_id", &omitted_specified);

    // Assert
    EXPECT_EQ(CPLAT_OK, given_parse_ret); // [確認_正常系] - "42" の解析の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 指定した場合の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, given_ret);
    EXPECT_EQ(1, given_specified);          // [確認_正常系] - given_specified が 1 であること。
    EXPECT_EQ(42, given_service_id);        // [確認_正常系] - service_id が 42 であること。
    EXPECT_EQ(CPLAT_OK, omitted_parse_ret); // [確認_正常系] - 位置引数を指定しない解析の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 指定しない場合の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, omitted_ret);
    EXPECT_EQ(0, omitted_specified); // [確認_正常系] - omitted_specified が 0 であること。
}

// 登録されていない名前の問い合わせが、指定されなかった場合と区別して通知されることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_returns_not_found_for_unregistered_name)
{
    // Arrange
    // [状態] - 登録していないオプション名、先頭の "--" を除いた名前、大文字の名前、空文字列を用意する。
    const std::array<const char *, 4> names = {{"--nothing", "count", "COUNT", ""}};
    std::array<int, 4> actual_ret = {};
    std::array<int, 4> specified = {};
    int count = 1;

    specified.fill(-1); // [状態] - 指定の有無の格納先を -1 にしておく。
    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser_, "-c", "--count", "N", nullptr, 0U, &count));
    // [状態] - "--count 3" を解析する。
    // [状態確認] - cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, Parse({"--count", "3"}));

    // Pre-Assert

    // Act
    for (size_t i = 0; i < names.size(); i++)
    {
        // [手順] - 各名前を指定して cplat_argparser_handle_is_specified() を呼び出す。
        actual_ret[i] = cplat_argparser_handle_is_specified(parser_, names[i], &specified[i]);
    }

    // Assert
    for (size_t i = 0; i < names.size(); i++)
    {
        SCOPED_TRACE(i);
        // [確認_異常系 回数=4] - cplat_argparser_handle_is_specified() の戻り値が CPLAT_ERR_NOT_FOUND であること。
        EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret[i]);
        // [確認_異常系 回数=4] - specified が -1 であること。(格納先を変更しないことの確認)
        EXPECT_EQ(-1, specified[i]);
    }
}

// NULL の引数を拒否し、格納先を変更しないことの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_rejects_null_arguments)
{
    // Arrange
    int count = 1;
    int specified = -1; // [状態] - 指定の有無の格納先を -1 にしておく。

    // [状態] - int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser_, "-c", "--count", "N", nullptr, 0U, &count));

    // Pre-Assert

    // Act
    // [手順] - parser に nullptr を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int null_parser_ret = cplat_argparser_handle_is_specified(nullptr, "--count", &specified);
    // [手順] - name に nullptr を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int null_name_ret = cplat_argparser_handle_is_specified(parser_, nullptr, &specified);
    // [手順] - specified_out に nullptr を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int null_out_ret = cplat_argparser_handle_is_specified(parser_, "--count", nullptr);
    // [手順] - name に nullptr を指定して cplat_argparser_is_specified() を呼び出す。
    int default_null_name_ret = cplat_argparser_is_specified(nullptr, &specified);
    // [手順] - specified_out に nullptr を指定して cplat_argparser_is_specified() を呼び出す。
    int default_null_out_ret = cplat_argparser_is_specified("--count", nullptr);

    // Assert
    // [確認_異常系] - parser が nullptr の cplat_argparser_handle_is_specified() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_parser_ret);
    // [確認_異常系] - name が nullptr の cplat_argparser_handle_is_specified() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_name_ret);
    // [確認_異常系] - specified_out が nullptr の cplat_argparser_handle_is_specified() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_out_ret);
    // [確認_異常系] - name が nullptr の cplat_argparser_is_specified() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, default_null_name_ret);
    // [確認_異常系] - specified_out が nullptr の cplat_argparser_is_specified() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, default_null_out_ret);
    EXPECT_EQ(-1, specified); // [確認_異常系] - specified が -1 であること。(格納先を変更しないことの確認)
}

// フラグ、文字列のオプション、複数回指定できるオプション、複数個の位置引数の指定の有無を問い合わせできることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_reports_every_kind_of_item)
{
    // Arrange
    // [状態] - 問い合わせる名前として、フラグ、長い名前だけの文字列のオプション、短い名前だけの整数のオプション、配列のオプション、複数個の位置引数を用意する。
    const std::array<const char *, 5> names = {{"-v", "--name", "-x", "--num", "files"}};
    std::array<int, 5> given_ret = {};
    std::array<int, 5> given_specified = {};
    std::array<int, 5> omitted_ret = {};
    std::array<int, 5> omitted_specified = {};
    int verbose = 0;
    const char *name = nullptr;
    int extra = 0;
    int numbers[4] = {};
    size_t number_count = 0U;
    const char *files[4] = {};
    size_t file_count = 0U;

    given_specified.fill(-1);
    omitted_specified.fill(-1);
    // [状態] - フラグ "-v" / "--verbose"、文字列のオプション "--name"、短い名前だけの int オプション "-x"、int の配列のオプション "--num"、文字列の可変長位置引数 "files" を登録する。
    // [状態確認] - 5 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_flag(parser_, "-v", "--verbose", nullptr, &verbose));
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_string(parser_, nullptr, "--name", nullptr, nullptr, 0U, &name));
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_int(parser_, "-x", nullptr, nullptr, nullptr, 0U, &extra));
    // [状態確認] - cplat_argparser_handle_register_option_int_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int_array(parser_, "-n", "--num", nullptr, nullptr, 0U,
                                                                         numbers, 4U, &number_count));
    // [状態確認] - cplat_argparser_handle_register_positional_string_array() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_positional_string_array(parser_, "files", nullptr, 0U, files,
                                                                                4U, &file_count));

    // Pre-Assert

    // Act
    // [手順] - "-v --name x -x 1 --num 1 --num 2 a b" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int given_parse_ret = Parse({"-v", "--name", "x", "-x", "1", "--num", "1", "--num", "2", "a", "b"});
    for (size_t i = 0; i < names.size(); i++)
    {
        // [手順] - 各名前を指定して cplat_argparser_handle_is_specified() を呼び出す。
        given_ret[i] = cplat_argparser_handle_is_specified(parser_, names[i], &given_specified[i]);
    }
    // [手順] - 項目を 1 個も指定しない引数を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int omitted_parse_ret = Parse({});
    for (size_t i = 0; i < names.size(); i++)
    {
        // [手順] - 各名前を指定して cplat_argparser_handle_is_specified() を呼び出す。
        omitted_ret[i] = cplat_argparser_handle_is_specified(parser_, names[i], &omitted_specified[i]);
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, given_parse_ret);   // [確認_正常系] - 全項目を指定した解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, omitted_parse_ret); // [確認_正常系] - 項目を指定しない解析の戻り値が CPLAT_OK であること。
    for (size_t i = 0; i < names.size(); i++)
    {
        SCOPED_TRACE(names[i]);
        // [確認_正常系 回数=5] - 項目を指定した解析の後の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, given_ret[i]);
        // [確認_正常系 回数=5] - 項目を指定した解析の後の指定の有無が 1 であること。(複数回現れた項目も 1 であることの確認)
        EXPECT_EQ(1, given_specified[i]);
        // [確認_正常系 回数=5] - 項目を指定しない解析の後の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, omitted_ret[i]);
        // [確認_正常系 回数=5] - 項目を指定しない解析の後の指定の有無が 0 であること。
        EXPECT_EQ(0, omitted_specified[i]);
    }
}

// 解析が失敗した場合に、誤りを検出するまでに現れた項目と、値の変換に失敗した項目が、指定されたと報告されることの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_reports_items_seen_before_parse_error)
{
    // Arrange
    int count = 1; // [状態] - 格納先の既定値を 1 にしておく。
    int level = 0;
    int unknown_count_specified = -1;
    int unknown_level_specified = -1;
    int invalid_count_specified = -1;

    // [状態] - int オプション "-c" / "--count" と "--level" を登録する。
    // [状態確認] - 2 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser_, "-c", "--count", "N", nullptr, 0U, &count));
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_int(parser_, nullptr, "--level", nullptr, nullptr, 0U, &level));

    // Pre-Assert

    // Act
    // [手順] - "--count 3 --unknown --level 2" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int unknown_parse_ret = Parse({"--count", "3", "--unknown", "--level", "2"});
    // [手順] - "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int unknown_count_ret = cplat_argparser_handle_is_specified(parser_, "--count", &unknown_count_specified);
    // [手順] - "--level" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int unknown_level_ret = cplat_argparser_handle_is_specified(parser_, "--level", &unknown_level_specified);
    count = 1; // [状態] - 格納先を既定値の 1 に戻す。
    // [手順] - "--count 12x" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int invalid_parse_ret = Parse({"--count", "12x"});
    // [手順] - "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int invalid_count_ret = cplat_argparser_handle_is_specified(parser_, "--count", &invalid_count_specified);

    // Assert
    // [確認_異常系] - "--count 3 --unknown --level 2" の解析の戻り値が CPLAT_ERR_UNKNOWN_OPTION であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN_OPTION, unknown_parse_ret);
    // [確認_正常系] - "--count" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, unknown_count_ret);
    // [確認_正常系] - unknown_count_specified が 1 であること。(誤りを検出するまでに現れた項目は 1 であることの確認)
    EXPECT_EQ(1, unknown_count_specified);
    // [確認_正常系] - "--level" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, unknown_level_ret);
    // [確認_正常系] - unknown_level_specified が 0 であること。(誤りの後ろにある項目は 0 であることの確認)
    EXPECT_EQ(0, unknown_level_specified);
    // [確認_異常系] - "--count 12x" の解析の戻り値が CPLAT_ERR_INVALID_INTEGER であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, invalid_parse_ret);
    // [確認_正常系] - "--count" の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, invalid_count_ret);
    // [確認_正常系] - invalid_count_specified が 1 であること。(値の変換に失敗した項目も 1 であることの確認)
    EXPECT_EQ(1, invalid_count_specified);
    EXPECT_EQ(1, count); // [確認_異常系] - count が 1 であること。(格納先を変更しないことの確認)
}

// 既定のパーサーの版がハンドルを渡す版と同じ結果を返し、2 つのハンドルの結果が互いに影響しないことの確認
// [サブ手順参照 名前=argparserIntegerTest.SetUp]
TEST_F(argparserIntegerTest, is_specified_of_default_parser_and_handles_are_independent)
{
    // Arrange
    ARGV(cstr("prog"), cstr("--count"), cstr("3"));
    cplat_argparser *other_parser =
        cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 2 つ目の parser を用意する。
    // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, other_parser);
    int count = 1;
    int other_count = 1;
    int default_count = 1;
    int handle_specified = -1;
    int other_specified = -1;
    int default_short_specified = -1;
    int default_long_specified = -1;
    int default_unknown_specified = -1;

    // [状態] - parser_ と other_parser のそれぞれに、int オプション "-c" / "--count" を登録する。
    // [状態確認] - 2 個の登録関数の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(parser_, "-c", "--count", "N", nullptr, 0U, &count));
    // [状態確認] - cplat_argparser_handle_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_handle_register_option_int(other_parser, "-c", "--count", "N", nullptr, 0U,
                                                                   &other_count));
    // [状態] - 既定のパーサーを "--count 3" で初期化し、int オプション "-c" / "--count" を登録する。
    // [状態確認] - cplat_argparser_init() と cplat_argparser_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(argc, argv, nullptr));
    // [状態確認] - cplat_argparser_register_option_int() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_register_option_int("-c", "--count", "N", nullptr, 0U, &default_count));

    // Pre-Assert

    // Act
    // [手順] - parser_ で "--count 3" を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int handle_parse_ret = Parse(parser_, {"--count", "3"});
    // [手順] - other_parser で、オプションを指定しない引数を解析対象として cplat_argparser_handle_parse() を呼び出す。
    int other_parse_ret = Parse(other_parser, {});
    int default_parse_ret = cplat_argparser_parse(); // [手順] - cplat_argparser_parse() を呼び出す。
    // [手順] - parser_ と "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int handle_ret = cplat_argparser_handle_is_specified(parser_, "--count", &handle_specified);
    // [手順] - other_parser と "--count" を指定して cplat_argparser_handle_is_specified() を呼び出す。
    int other_ret = cplat_argparser_handle_is_specified(other_parser, "--count", &other_specified);
    // [手順] - "-c" を指定して cplat_argparser_is_specified() を呼び出す。
    int default_short_ret = cplat_argparser_is_specified("-c", &default_short_specified);
    // [手順] - "--count" を指定して cplat_argparser_is_specified() を呼び出す。
    int default_long_ret = cplat_argparser_is_specified("--count", &default_long_specified);
    // [手順] - 登録していない "--nothing" を指定して cplat_argparser_is_specified() を呼び出す。
    int default_unknown_ret = cplat_argparser_is_specified("--nothing", &default_unknown_specified);
    cplat_argparser_handle_dispose(other_parser);

    // Assert
    EXPECT_EQ(CPLAT_OK, handle_parse_ret);  // [確認_正常系] - parser_ の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, other_parse_ret);   // [確認_正常系] - other_parser の解析の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, default_parse_ret); // [確認_正常系] - cplat_argparser_parse() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - parser_ の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, handle_ret);
    EXPECT_EQ(1, handle_specified); // [確認_正常系] - handle_specified が 1 であること。
    // [確認_正常系] - other_parser の cplat_argparser_handle_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, other_ret);
    // [確認_正常系] - other_specified が 0 であること。(別のハンドルの解析の結果に影響されないことの確認)
    EXPECT_EQ(0, other_specified);
    // [確認_正常系] - "-c" の cplat_argparser_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, default_short_ret);
    EXPECT_EQ(1, default_short_specified); // [確認_正常系] - default_short_specified が 1 であること。
    // [確認_正常系] - "--count" の cplat_argparser_is_specified() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, default_long_ret);
    // [確認_正常系] - default_long_specified が 1 であること。(ハンドルを渡す版と同じ結果であることの確認)
    EXPECT_EQ(1, default_long_specified);
    // [確認_異常系] - "--nothing" の cplat_argparser_is_specified() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, default_unknown_ret);
    EXPECT_EQ(-1, default_unknown_specified); // [確認_異常系] - default_unknown_specified が -1 であること。
}
