#include <testfw.h>

#include "filterTestSupport.h"

#include "gen/filter_test_trace.h"

#include <cplat/base/macro.h>
#include <cplat/base/result.h>

#include <cstdint>

using namespace filter_test;

namespace
{
/** 分類値をトレース レベルとして扱う場合の名前です。 */
const char *const s_level_names[] = {"CRITICAL", "ERROR", "WARNING", "INFO", "VERBOSE", "DEBUG", "NONE"};

const cplat_string_catalog_filter_category_names s_level_category_names = {
    s_level_names,
    CPLAT_COUNTOF(s_level_names),
    "レベル",
    "the level",
};
} // namespace

class stringCatalogFilterCategoryTest : public Test
{
  protected:
    // [サブ手順 名前=stringCatalogFilterCategoryTest.SetUp]
    void SetUp() override
    {
        // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(
                                filter_test_trace_catalog(), filter_test_trace_key_names(),
                                filter_test_trace_key_name_count(), nullptr, kLineCapacity, kLineSize, &slot_));
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterCategoryTest.TearDown]
    void TearDown() override
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
    }
    // [サブ手順終了]

    /** 分類値の名前を指定して、スロットを作り直します。分類値の名前は作成時にだけ指定できるためです。 */
    int recreate_slot_with_category_names(const cplat_string_catalog_filter_category_names *category_names)
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
        return cplat_string_catalog_filter_slot_create(filter_test_trace_catalog(), filter_test_trace_key_names(),
                                                       filter_test_trace_key_name_count(), category_names,
                                                       kLineCapacity, kLineSize, &slot_);
    }

    /** 1 行の条件式を適用し、無効にした原因を返します。有効な場合は CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE です。 */
    cplat_string_catalog_filter_line_error apply_line(const char *expression)
    {
        static unsigned char image[kImageSize];
        cplat_string_catalog_filter_diagnostic diagnostic = {};
        std::size_t invalid_count = 0U;

        if (compile_single_line(expression, image) != CPLAT_OK)
        {
            return CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_SYNTAX;
        }
        if (cplat_string_catalog_filter_slot_apply(slot_, image, kImageSize, &diagnostic, 1U, &invalid_count) !=
            CPLAT_OK)
        {
            return CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_SYNTAX;
        }
        if (invalid_count == 0U)
        {
            return CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE;
        }
        return diagnostic.error;
    }

    cplat_string_catalog_filter_state state_of(const int string_key)
    {
        cplat_string_catalog_filter_state state = CPLAT_STRING_CATALOG_FILTER_STATE_NEVER_MATCH;

        (void)cplat_string_catalog_filter_slot_test(slot_, string_key, &state);
        return state;
    }

    cplat_string_catalog_filter_slot *slot_ = nullptr;
};

// 分類値の名前を設定すると、レベル名と数値のどちらでも同じ判定になることの確認
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.SetUp]
TEST_F(stringCatalogFilterCategoryTest, level_name_and_number_give_same_result)
{
    // Arrange
    cplat_string_catalog_filter_line_error actual_error_name;
    cplat_string_catalog_filter_state actual_failed_name;
    cplat_string_catalog_filter_state actual_started_name;
    cplat_string_catalog_filter_line_error actual_error_number;
    cplat_string_catalog_filter_state actual_failed_number;
    cplat_string_catalog_filter_state actual_started_number;

    // [状態] - レベルの名前を設定する。
    // [状態確認] - recreate_slot_with_category_names() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, recreate_slot_with_category_names(&s_level_category_names));

    // Pre-Assert

    // Act_1
    actual_error_name =
        apply_line("category <= WARNING"); // [手順] - レベル名で書いた条件式を指定して apply_line() を呼び出す。
    actual_failed_name = state_of(FILTER_TEST_TRACE_KEY_JOB_FAILED);
    actual_started_name = state_of(FILTER_TEST_TRACE_KEY_WORKER_STARTED);

    // Assert_1
    // [確認_正常系] - レベル名の条件式に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE, actual_error_name);
    // [確認_正常系] - レベル名の条件式の JOB_FAILED に対する state_of() の戻り値が CPLAT_STRING_CATALOG_FILTER_STATE_ALWAYS_MATCH であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_STATE_ALWAYS_MATCH, actual_failed_name);
    // [確認_正常系] - レベル名の条件式の WORKER_STARTED に対する state_of() の戻り値が CPLAT_STRING_CATALOG_FILTER_STATE_NEVER_MATCH であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_STATE_NEVER_MATCH, actual_started_name);

    // Act_2
    actual_error_number =
        apply_line("category <= 2"); // [手順] - 数値で書いた条件式を指定して apply_line() を呼び出す。
    actual_failed_number = state_of(FILTER_TEST_TRACE_KEY_JOB_FAILED);
    actual_started_number = state_of(FILTER_TEST_TRACE_KEY_WORKER_STARTED);

    // Assert_2
    // [確認_正常系] - 数値の条件式に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE, actual_error_number);
    // [確認_正常系] - 数値の条件式の JOB_FAILED に対する state_of() の戻り値がレベル名の条件式の JOB_FAILED に対する state_of() の戻り値と一致すること。
    EXPECT_EQ(actual_failed_name, actual_failed_number);
    // [確認_正常系] - 数値の条件式の WORKER_STARTED に対する state_of() の戻り値がレベル名の条件式の WORKER_STARTED に対する state_of() の戻り値と一致すること。
    EXPECT_EQ(actual_started_name, actual_started_number);
}
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.TearDown]

// 分類値の名前の範囲外の定数を、行を無効にして拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.SetUp]
TEST_F(stringCatalogFilterCategoryTest, out_of_range_values_are_rejected)
{
    // Arrange
    // [状態] - レベルの名前を設定する。
    // [状態確認] - recreate_slot_with_category_names() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, recreate_slot_with_category_names(&s_level_category_names));

    // Pre-Assert

    // Act
    cplat_string_catalog_filter_line_error actual_upper =
        apply_line("category <= 7"); // [手順] - 上限を超える値を指定して apply_line() を呼び出す。
    cplat_string_catalog_filter_line_error actual_negative =
        apply_line("category == -1"); // [手順] - 負の値を指定して apply_line() を呼び出す。
    cplat_string_catalog_filter_line_error actual_fraction =
        apply_line("category between 1 and 2.5"); // [手順] - 整数でない値を指定して apply_line() を呼び出す。
    cplat_string_catalog_filter_line_error actual_list =
        apply_line("category in [0, 9]"); // [手順] - 列挙の一部が範囲外の値を指定して apply_line() を呼び出す。
    cplat_string_catalog_filter_line_error actual_boundary =
        apply_line("category in [0, 6, 2.0]"); // [手順] - 範囲の両端と整数値の実数を指定して apply_line() を呼び出す。

    // Assert
    // [確認_異常系] - 上限を超える値に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE, actual_upper);
    // [確認_異常系] - 負の値に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE, actual_negative);
    // [確認_異常系] - 整数でない値に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE, actual_fraction);
    // [確認_異常系] - 範囲外の値を含む列挙に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_CATEGORY_OUT_OF_RANGE, actual_list);
    // [確認_正常系] - 範囲内の値に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE, actual_boundary);
}
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.TearDown]

// 分類値の名前にない識別子を、行を無効にして拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.SetUp]
TEST_F(stringCatalogFilterCategoryTest, unknown_level_name_is_rejected)
{
    // Arrange
    // [状態] - レベルの名前を設定する。
    // [状態確認] - recreate_slot_with_category_names() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, recreate_slot_with_category_names(&s_level_category_names));

    // Pre-Assert

    // Act
    cplat_string_catalog_filter_line_error actual_error = apply_line(
        "category in [INFO, FOO]"); // [手順] - 未知のレベル名を含む条件式を指定して apply_line() を呼び出す。

    // Assert
    // [確認_異常系] - 未知のレベル名に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_UNRESOLVED_CATEGORY_NAME であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_UNRESOLVED_CATEGORY_NAME, actual_error);
}
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.TearDown]

// 分類値の名前を設定しない場合は、分類値を匿名のまま扱うことの確認
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.SetUp]
TEST_F(stringCatalogFilterCategoryTest, without_category_names_category_is_anonymous)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_string_catalog_filter_line_error actual_large =
        apply_line("category <= 99"); // [手順] - 大きな値を指定して apply_line() を呼び出す。
    cplat_string_catalog_filter_line_error actual_name =
        apply_line("category <= WARNING"); // [手順] - レベル名を指定して apply_line() を呼び出す。

    // Assert
    // [確認_正常系] - 大きな分類値に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE, actual_large);
    // [確認_異常系] - レベル名に対する apply_line() の戻り値が CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_UNRESOLVED_KEY_NAME であること。(分類値の名前を設定しない場合は WARNING を文字列キーの名前として解決することの確認)
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_UNRESOLVED_KEY_NAME, actual_name);
}
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.TearDown]

// 分類名を設定したときも、キーの論理和で両方の条件に該当しない項目を除外することの確認
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.SetUp]
TEST_F(stringCatalogFilterCategoryTest, category_names_preserve_key_disjunction)
{
    // Arrange
    // [状態] - 分類値にレベル名を設定する。
    // [状態確認] - レベル名を指定したスロットの作成が成功すること。
    ASSERT_EQ(CPLAT_OK, recreate_slot_with_category_names(&s_level_category_names));

    // Pre-Assert

    // Act
    // [手順] - 存在しないキーと JOB_FAILED のどちらかに一致する条件を適用する。
    auto error = apply_line("key == 99 || key == FILTER_TEST_TRACE_KEY_JOB_FAILED");
    auto failed = state_of(FILTER_TEST_TRACE_KEY_JOB_FAILED);      // [手順] - JOB_FAILED の照合結果を取得する。
    auto started = state_of(FILTER_TEST_TRACE_KEY_WORKER_STARTED); // [手順] - WORKER_STARTED の照合結果を取得する。

    // Assert
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE, error);     // [確認_正常系] - 条件式にエラーがないこと。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_STATE_ALWAYS_MATCH, failed); // [確認_正常系] - JOB_FAILED が一致すること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_FILTER_STATE_NEVER_MATCH,
              started); // [確認_正常系] - WORKER_STARTED が一致しないこと。
}
// [サブ手順参照 名前=stringCatalogFilterCategoryTest.TearDown]
