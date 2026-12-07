#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include <cplat/locale/ui_language.h>
#include <cplat/locale/ui_language_internal.h>

#include <stddef.h>
#include <string.h>

#if defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>

using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
#endif /* PLATFORM_WINDOWS */

// 言語タグの正規化を、環境変数を介さずに確認する
class uiLanguageTagTest : public Test
{
};

// 区切り文字と大文字小文字を正規化することの確認
TEST_F(uiLanguageTagTest, NormalizesSeparatorAndLetterCase)
{
    // Arrange
    char tag_underscore[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_upper[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_script[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_digit_region[CPLAT_UI_LANGUAGE_TAG_MAX];

    // Pre-Assert

    // Act
    int actual_ret_underscore = cplat_internal_ui_language_normalize(
        "zh_TW", tag_underscore,
        sizeof(
            tag_underscore)); // [手順] - 下線区切りの値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_upper = cplat_internal_ui_language_normalize(
        "JA_jp", tag_upper,
        sizeof(
            tag_upper)); // [手順] - 大文字小文字が規則と異なる値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_script = cplat_internal_ui_language_normalize(
        "zh-hans-cn", tag_script,
        sizeof(tag_script)); // [手順] - 表記体系を含む値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_digit_region = cplat_internal_ui_language_normalize(
        "es-419", tag_digit_region,
        sizeof(
            tag_digit_region)); // [手順] - 数字の地域を含む値を指定して cplat_internal_ui_language_normalize() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_underscore); // [確認_正常系] - 下線区切りの指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("zh-TW", tag_underscore); // [確認_正常系] - tag_underscore が "zh-TW" であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_upper); // [確認_正常系] - 大文字小文字が異なる指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ja-JP", tag_upper); // [確認_正常系] - tag_upper が "ja-JP" であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_script); // [確認_正常系] - 表記体系を含む指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("zh-Hans-CN", tag_script); // [確認_正常系] - tag_script が "zh-Hans-CN" であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_digit_region); // [確認_正常系] - 数字の地域を含む指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("es-419", tag_digit_region); // [確認_正常系] - tag_digit_region が "es-419" であること。
}

// 文字コードと修飾子を取り除くことの確認
TEST_F(uiLanguageTagTest, RemovesCodesetAndModifier)
{
    // Arrange
    char tag_codeset[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_modifier[CPLAT_UI_LANGUAGE_TAG_MAX];

    // Pre-Assert

    // Act
    int actual_ret_codeset = cplat_internal_ui_language_normalize(
        "ja_JP.UTF-8", tag_codeset,
        sizeof(
            tag_codeset)); // [手順] - 文字コードを含む値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_modifier = cplat_internal_ui_language_normalize(
        "ca_ES@valencia", tag_modifier,
        sizeof(tag_modifier)); // [手順] - 修飾子を含む値を指定して cplat_internal_ui_language_normalize() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_codeset); // [確認_正常系] - 文字コードを含む指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ja-JP", tag_codeset); // [確認_正常系] - tag_codeset が "ja-JP" であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_modifier); // [確認_正常系] - 修飾子を含む指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ca-ES", tag_modifier); // [確認_正常系] - tag_modifier が "ca-ES" であること。
}

// 表記体系と地域として解釈できない区別を取り込まないことの確認
TEST_F(uiLanguageTagTest, IgnoresSubtagsAfterRegion)
{
    // Arrange
    char tag[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_mixed[CPLAT_UI_LANGUAGE_TAG_MAX];

    // Pre-Assert

    // Act
    int actual_ret = cplat_internal_ui_language_normalize(
        "ja-JP-u-ca-japanese", tag,
        sizeof(tag)); // [手順] - 地域の後ろに区別が続く値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_mixed = cplat_internal_ui_language_normalize(
        "es-4a9", tag_mixed,
        sizeof(
            tag_mixed)); // [手順] - 英字と数字が混在する区別を含む値を指定して cplat_internal_ui_language_normalize() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - 地域の後ろに区別が続く指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ja-JP", tag); // [確認_正常系] - tag が "ja-JP" であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_mixed); // [確認_正常系] - 英字と数字が混在する区別を含む指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        "es",
        tag_mixed); // [確認_正常系] - tag_mixed が "es" であること。(地域として解釈できない区別を取り込まないことの確認)
}

// 解釈できない指定を通知することの確認
TEST_F(uiLanguageTagTest, RejectsUninterpretableValue)
{
    // Arrange
    char tag_symbol[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_short[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_trailing[CPLAT_UI_LANGUAGE_TAG_MAX];
    char tag_codeset_only[CPLAT_UI_LANGUAGE_TAG_MAX];

    // Pre-Assert

    // Act
    int actual_ret_symbol = cplat_internal_ui_language_normalize(
        "!!!", tag_symbol,
        sizeof(tag_symbol)); // [手順] - 英字以外の値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_short = cplat_internal_ui_language_normalize(
        "j", tag_short,
        sizeof(tag_short)); // [手順] - 言語が 1 文字の値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_trailing = cplat_internal_ui_language_normalize(
        "ja_", tag_trailing,
        sizeof(
            tag_trailing)); // [手順] - 区切り文字で終わる値を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_codeset_only = cplat_internal_ui_language_normalize(
        ".UTF-8", tag_codeset_only,
        sizeof(
            tag_codeset_only)); // [手順] - 文字コードだけの値を指定して cplat_internal_ui_language_normalize() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_symbol); // [確認_異常系] - 英字以外の指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_STREQ("", tag_symbol); // [確認_異常系] - tag_symbol が "" であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_short); // [確認_異常系] - 言語が 1 文字の指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_trailing); // [確認_異常系] - 区切り文字で終わる指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_codeset_only); // [確認_異常系] - 文字コードだけの指定に対する cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 不正な引数を拒否することの確認
TEST_F(uiLanguageTagTest, RejectsInvalidArguments)
{
    // Arrange
    char tag[CPLAT_UI_LANGUAGE_TAG_MAX] = {'x', '\0'};

    // Pre-Assert

    // Act
    int actual_ret_null_value = cplat_internal_ui_language_normalize(
        nullptr, tag,
        sizeof(tag)); // [手順] - 正規化する値に nullptr を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_null_tag = cplat_internal_ui_language_normalize(
        "ja", nullptr,
        sizeof(tag)); // [手順] - 出力先に nullptr を指定して cplat_internal_ui_language_normalize() を呼び出す。
    int actual_ret_zero = cplat_internal_ui_language_normalize(
        "ja", tag, 0); // [手順] - 出力先サイズに 0 を指定して cplat_internal_ui_language_normalize() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_value); // [確認_異常系] - 値が nullptr の cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_tag); // [確認_異常系] - 出力先が nullptr の cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_zero); // [確認_異常系] - 出力先サイズが 0 の cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 出力先の容量が不足する場合に、容量不足を通知することの確認
TEST_F(uiLanguageTagTest, ReportsSmallBuffer)
{
    // Arrange
    char tag[3];

    // Pre-Assert

    // Act
    int actual_ret = cplat_internal_ui_language_normalize(
        "ja_JP", tag,
        sizeof(tag)); // [手順] - ja-JP が収まらない出力先を指定して cplat_internal_ui_language_normalize() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        actual_ret); // [確認_異常系] - cplat_internal_ui_language_normalize() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
}
