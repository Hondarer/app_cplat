#include <testfw.h>

#include "filterTestSupport.h"

#include "gen/filter_test_trace.h"

#include <cplat/base/result.h>
#include <cplat/string_catalog/string_catalog.h>

#include <cstdint>
#include <cstring>
#include <string>

using namespace filter_test;

/** 組み立てた文字列の格納先の大きさ [byte] です。照合の上限を超える引数を含めて組み立てられる大きさにします。 */
constexpr size_t kDestSize = CPLAT_STRING_CATALOG_FILTER_PATTERN_SUBJECT_MAX_LEN * 4U;

class stringCatalogFilterPatternTest : public Test
{
  protected:
    unsigned char image_[kImageSize];
    /** 組み立てた文字列の格納先です。 */
    char dest_[kDestSize];
    cplat_string_catalog_filter_slot *slot_ = nullptr;
    cplat_string_catalog_language saved_language_ = CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL;
    unsigned int pad_ = 0U; /**< 明示的アラインメントです。 */

    // [サブ手順 名前=stringCatalogFilterPatternTest.SetUp]
    void SetUp() override
    {
        saved_language_ = cplat_string_catalog_get_language();
        std::memset(image_, 0, sizeof(image_));
        // [状態確認] - filter_test_trace_create_filter() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, filter_test_trace_create_filter(nullptr, kLineCapacity, kLineSize, &slot_));
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterPatternTest.TearDown]
    void TearDown() override
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
        (void)cplat_string_catalog_set_language(saved_language_);
    }
    // [サブ手順終了]

    /** 条件式 1 行をコンパイルしてスロットへ適用し、無効にした行の数を返します。 */
    // [サブ手順 名前=stringCatalogFilterPatternTest.apply_line]
    std::size_t apply_line(const char *text)
    {
        std::size_t invalid_count = 99U;

        // [確認_正常系] - compile_single_line() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, compile_single_line(text, image_));
        // [確認_正常系] - cplat_string_catalog_filter_slot_apply() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK,
                  cplat_string_catalog_filter_slot_apply(slot_, image_, sizeof(image_), nullptr, 0U, &invalid_count));
        return invalid_count;
    }
    // [サブ手順終了]

    /** ジョブ名を指定して JOB_RECEIVED を判定付きで組み立て、一致結果を返します。 */
    // [サブ手順 名前=stringCatalogFilterPatternTest.job_received_matched]
    int job_received_matched(const char *job_name)
    {
        int matched = -1;

        // [確認_正常系] - cplat_string_catalog_filter_slot_format() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_format(
                                slot_, dest_, sizeof(dest_), &matched, FILTER_TEST_TRACE_KEY_JOB_RECEIVED, (uint32_t)0U,
                                (uint64_t)1U, job_name, (int32_t)3, FILTER_TEST_CONTEXT_ARGS(7)));
        return matched;
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterPatternTest.state_of]
    cplat_string_catalog_filter_state state_of(const int string_key)
    {
        cplat_string_catalog_filter_state state = CPLAT_STRING_CATALOG_FILTER_STATE_NEVER_MATCH;

        // [確認_正常系] - cplat_string_catalog_filter_slot_test() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_test(slot_, string_key, &state));
        return state;
    }
    // [サブ手順終了]
};

// パターンの条件を、日本語とニュートラル言語の文で説明することの確認
// [サブ手順参照 名前=stringCatalogFilterPatternTest.SetUp]
TEST_F(stringCatalogFilterPatternTest, pattern_is_described_in_both_languages)
{
    // Arrange
    char actual_japanese[512];
    char actual_neutral[512];
    // [サブ手順参照 名前=stringCatalogFilterPatternTest.apply_line]
    // [状態] - パターンを適用する。
    // 条件式のコンパイルと適用が成功すること。
    // [状態確認] - apply_line() の戻り値が 0U であること。
    ASSERT_EQ(0U, apply_line("arg.job_name matches_i \"^imp\""));

    // Pre-Assert

    // Act
    (void)cplat_string_catalog_set_language(CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE);
    int actual_ret_japanese = cplat_string_catalog_filter_slot_describe_line(
        slot_, 0U, actual_japanese,
        sizeof(
            actual_japanese)); // [手順] - 日本語を設定した状態で cplat_string_catalog_filter_slot_describe_line() を呼び出す。
    (void)cplat_string_catalog_set_language(CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL);
    int actual_ret_neutral = cplat_string_catalog_filter_slot_describe_line(
        slot_, 0U, actual_neutral,
        sizeof(
            actual_neutral)); // [手順] - ニュートラル言語を設定した状態で cplat_string_catalog_filter_slot_describe_line() を呼び出す。

    // Assert
    // [確認_正常系] - 日本語で説明した cplat_string_catalog_filter_slot_describe_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_japanese);
    // [確認_正常系] - ニュートラル言語で説明した cplat_string_catalog_filter_slot_describe_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_neutral);
    EXPECT_NE(nullptr,
              std::strstr(actual_japanese, "が 正規表現 \"^imp\" に一致する部分を含む (大文字と小文字を区別しない)"))
        << actual_japanese; // [確認_正常系] - 日本語の文型で説明すること。
    EXPECT_NE(nullptr,
              std::strstr(actual_neutral, " contains a match for the regular expression \"^imp\" (case-insensitive)"))
        << actual_neutral; // [確認_正常系] - ニュートラル言語の文型で説明すること。
}
// [サブ手順参照 名前=stringCatalogFilterPatternTest.TearDown]
