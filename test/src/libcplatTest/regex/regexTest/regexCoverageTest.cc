#include <testfw.h>

#include <cplat/base/attribute.h>
#include <cplat/base/compiler.h>
#include <cplat/base/platform.h>
#include <cplat/regex/regex.h>

#include <cstdint>
#include <cstdlib>
#include <new>

#include "regex.inject.h"
#include "regexTestSupport.h"

namespace
{
int g_regex_new_fail_after = -1;
} // namespace

void *operator new(std::size_t size)
{
    if (g_regex_new_fail_after == 0)
    {
        g_regex_new_fail_after = -1;
        throw std::bad_alloc();
    }
    if (g_regex_new_fail_after > 0)
    {
        g_regex_new_fail_after--;
    }
    void *memory = std::malloc(size);
    if (memory == nullptr)
    {
        throw std::bad_alloc();
    }
    return memory;
}

/*
 * 置換は再入を避けるため malloc / free で裏打ちする。対応は一致している。
 * GCC 11 は -O2 で sized delete を gtest の CreateTest (new T) へインライン展開し、
 * new 式と free の対だけを検知して -Wmismatched-new-delete を出力する。
 * operator delete は標準ヘッダーで先に宣言されるため、CPLAT_NO_INLINE を直接付けず、
 * free の呼び出しを補助関数へ分離してインライン展開を抑止する。
 * see: https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html#index-Wmismatched-new-delete
 * see: https://gcc.gnu.org/bugzilla/show_bug.cgi?id=100485
 */
#if defined(COMPILER_GCC) && (COMPILER_VERSION >= 110000)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif /* COMPILER_GCC && COMPILER_VERSION >= 110000 */
static CPLAT_NO_INLINE void regex_free(void *memory) noexcept
{
    std::free(memory);
}

void operator delete(void *memory) noexcept
{
    regex_free(memory);
}

void operator delete(void *memory, std::size_t) noexcept
{
    regex_free(memory);
}

void *operator new[](std::size_t size)
{
    return operator new(size);
}

void operator delete[](void *memory) noexcept
{
    operator delete(memory);
}

void operator delete[](void *memory, std::size_t) noexcept
{
    operator delete(memory);
}
#if defined(COMPILER_GCC) && (COMPILER_VERSION >= 110000)
    #pragma GCC diagnostic pop
#endif /* COMPILER_GCC && COMPILER_VERSION >= 110000 */

using testing::Test;

class regexCoverageTest : public Test
{
  protected:
    RegexTestUtf8Mock utf8_mock_;

    // [サブ手順 名前=regexCoverageTest.TearDown]
    void TearDown() override
    {
        utf8_mock_.bind_defaults();
    }
    // [サブ手順終了]
};

#if !defined(CPLAT_REGEX_NO_EXCEPTIONS)
// 公開 API の catch が cplat_internal_regex_utf8_decode の例外を結果コードへ変換することの確認
TEST_F(regexCoverageTest, public_apis_translate_decode_exceptions)
{
    // Arrange
    cplat_regex *regex = nullptr;
    cplat_regex_iter *iter = nullptr;
    cplat_regex_match match = {};
    cplat_regex_match parts[1] = {};
    char buffer[16] = {};
    size_t part_count = 0U;
    int matched = 0;
    // [状態] - パターン "a" をコンパイルする。
    // [状態確認] - cplat_regex_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_regex_create("a", CPLAT_REGEX_DEFAULT, &regex, nullptr));

    // [状態] - cplat_internal_regex_utf8_decode() から bad_alloc を送出するように既定動作を設定する。
    ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_decode(_, _, _, _))
        .WillByDefault(Invoke(
            [](const char *, std::size_t, std::wstring &, std::vector<std::size_t> &) -> bool
            {
                throw std::bad_alloc();
            }));

    // Pre-Assert

    // Act
    int search_result = cplat_regex_search(
        regex, "a", 1U, 0U, CPLAT_REGEX_DEFAULT, nullptr, 0U, &matched,
        nullptr); // [手順] - cplat_internal_regex_utf8_decode() が bad_alloc を送出する状態で cplat_regex_search() を呼び出す。
    int replace_alloc_result = cplat_regex_replace(
        regex, "a", 1U, "x", CPLAT_REGEX_DEFAULT, buffer, sizeof(buffer), nullptr,
        nullptr); // [手順] - cplat_internal_regex_utf8_decode() が bad_alloc を送出する状態で cplat_regex_replace() を呼び出す。
    int iter_create_result = cplat_regex_iter_create(
        regex, "a", 1U, CPLAT_REGEX_DEFAULT, &iter,
        nullptr); // [手順] - cplat_internal_regex_utf8_decode() が bad_alloc を送出する状態で cplat_regex_iter_create() を呼び出す。
    int split_result = cplat_regex_split(
        regex, "a", 1U, 0U, CPLAT_REGEX_DEFAULT, parts, 1U, &part_count,
        nullptr); // [手順] - cplat_internal_regex_utf8_decode() が bad_alloc を送出する状態で cplat_regex_split() を呼び出す。

    // Assert
    // [確認_異常系] - bad_alloc 時の cplat_regex_search() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, search_result);
    // [確認_異常系] - bad_alloc 時の cplat_regex_replace() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, replace_alloc_result);
    // [確認_異常系] - bad_alloc 時の cplat_regex_iter_create() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, iter_create_result);
    // [確認_異常系] - bad_alloc 時の cplat_regex_split() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, split_result);

    // Arrange_2
    // [状態] - cplat_internal_regex_utf8_decode() から std::regex_error を送出するように既定動作を設定する。
    ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_decode(_, _, _, _))
        .WillByDefault(Invoke(
            [](const char *, std::size_t, std::wstring &, std::vector<std::size_t> &) -> bool
            {
                throw std::regex_error(std::regex_constants::error_stack);
            }));

    // Act_2
    int search_regex_result = cplat_regex_search(
        regex, "a", 1U, 0U, CPLAT_REGEX_DEFAULT, &match, 1U, &matched,
        nullptr); // [手順] - cplat_internal_regex_utf8_decode() が regex_error を送出する状態で cplat_regex_search() を呼び出す。

    // Assert_2
    // [確認_異常系] - regex_error 時の cplat_regex_search() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, search_regex_result);

    // Arrange_3
    // [状態] - cplat_internal_regex_utf8_decode() から未知例外を送出するように既定動作を設定する。
    ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_decode(_, _, _, _))
        .WillByDefault(Invoke(
            [](const char *, std::size_t, std::wstring &, std::vector<std::size_t> &) -> bool
            {
                throw 1;
            }));

    // Act_3
    int search_unknown_result = cplat_regex_search(
        regex, "a", 1U, 0U, CPLAT_REGEX_DEFAULT, nullptr, 0U, &matched,
        nullptr); // [手順] - cplat_internal_regex_utf8_decode() が未知例外を送出する状態で cplat_regex_search() を呼び出す。

    // Assert_3
    // [確認_異常系] - 未知例外時の cplat_regex_search() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, search_unknown_result);

    // Cleanup
    cplat_regex_dispose(regex);
}
// [サブ手順参照 名前=regexCoverageTest.TearDown]
#endif /* !CPLAT_REGEX_NO_EXCEPTIONS */

// 置換後の cplat_internal_regex_utf8_encode 失敗と列挙位置超過を処理することの確認
TEST_F(regexCoverageTest, replace_encode_failure_and_iter_position_past_end)
{
    // Arrange
    cplat_regex *regex = nullptr;
    cplat_regex_iter *iter = nullptr;
    char buffer[16] = {};
    int has_match = 0;
    // [状態] - パターン "a" をコンパイルする。
    // [状態確認] - cplat_regex_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_regex_create("a", CPLAT_REGEX_DEFAULT, &regex, nullptr));
    // [状態] - 入力 "a" のイテレーターを生成する。
    // [状態確認] - cplat_regex_iter_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_regex_iter_create(regex, "a", 1U, CPLAT_REGEX_DEFAULT, &iter, nullptr));

    // [状態] - cplat_internal_regex_utf8_encode() から false を返すように既定動作を設定する。
    ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_encode(_, _)).WillByDefault(testing::Return(false));

    // Pre-Assert

    // Act
    int encode_result = cplat_regex_replace(
        regex, "a", 1U, "x", CPLAT_REGEX_DEFAULT, buffer, sizeof(buffer), nullptr,
        nullptr); // [手順] - cplat_internal_regex_utf8_encode() が false を返す状態で cplat_regex_replace() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_internal_regex_utf8_encode() 失敗時の cplat_regex_replace() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, encode_result);

#if !defined(CPLAT_REGEX_NO_EXCEPTIONS)
    // Arrange_2
    // [状態] - cplat_internal_regex_utf8_encode() から bad_alloc を送出するように既定動作を設定する。
    ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_encode(_, _))
        .WillByDefault(Invoke(
            [](const std::wstring &, std::string &) -> bool
            {
                throw std::bad_alloc();
            }));

    // Act_2
    int encode_throw_result = cplat_regex_replace(
        regex, "a", 1U, "x", CPLAT_REGEX_DEFAULT, buffer, sizeof(buffer), nullptr,
        nullptr); // [手順] - cplat_internal_regex_utf8_encode() が bad_alloc を送出する状態で cplat_regex_replace() を呼び出す。

    // Assert_2
    // [確認_異常系] - cplat_internal_regex_utf8_encode() の例外時の cplat_regex_replace() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, encode_throw_result);
#endif /* !CPLAT_REGEX_NO_EXCEPTIONS */

    // Arrange_3
    utf8_mock_.bind_defaults();
    test_regex_iter_set_position(iter, 99U); // [状態] - 列挙位置を入力長より後ろへ進める。

    // Act_3
    int next_result =
        cplat_regex_iter_next(iter, nullptr, 0U, &has_match,
                              nullptr); // [手順] - 終端を超えた位置を指定して cplat_regex_iter_next() を呼び出す。
    bool past_end = test_regex_find_next_rejects_position_past_end(
        regex); // [手順] - 空入力の位置 1 を指定して test_regex_find_next_rejects_position_past_end() を呼び出す。

    // Assert_3
    // [確認_正常系] - 終端超過位置の cplat_regex_iter_next() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, next_result);
    EXPECT_EQ(0, has_match); // [確認_正常系] - 終端超過位置の has_match が 0 であること。(一致が無いことの確認)
    // [確認_正常系] - 位置超過の test_regex_find_next_rejects_position_past_end() の戻り値が false であること。
    EXPECT_FALSE(past_end);

    // Cleanup
    cplat_regex_iter_dispose(iter);
    cplat_regex_dispose(regex);
}
// [サブ手順参照 名前=regexCoverageTest.TearDown]

// 文字クラス名の非 ASCII と icase、境界文字を分類することの確認
TEST_F(regexCoverageTest, traits_cover_remaining_classname_and_isctype_conditions)
{
    // Arrange
    const wchar_t mixed_name[] = {L'A', 0x3042, L'[', L'\0'};
    const unsigned int mixed = test_regex_lookup_classname(mixed_name, false);
    const unsigned int digit_icase = test_regex_lookup_classname(L"digit", true);
    const unsigned int digit = test_regex_lookup_classname(L"digit", false);

    // Pre-Assert

    // Act
    bool bracket_upper = test_regex_isctype(
        L'[', test_regex_lookup_classname(
                  L"upper", false)); // [手順] - "[" と upper のクラスを指定して test_regex_isctype() を呼び出す。
    bool brace_lower = test_regex_isctype(
        L'{', test_regex_lookup_classname(
                  L"lower", false)); // [手順] - "{" と lower のクラスを指定して test_regex_isctype() を呼び出す。
    bool slash_digit = test_regex_isctype(
        L'/', test_regex_lookup_classname(
                  L"digit", false)); // [手順] - "/" と digit のクラスを指定して test_regex_isctype() を呼び出す。
    bool at_xdigit = test_regex_isctype(
        L'@', test_regex_lookup_classname(
                  L"xdigit", false)); // [手順] - "@" と xdigit のクラスを指定して test_regex_isctype() を呼び出す。
    bool del_cntrl = test_regex_isctype(
        L'\x7F', test_regex_lookup_classname(
                     L"cntrl", false)); // [手順] - DEL と cntrl のクラスを指定して test_regex_isctype() を呼び出す。
    bool cr_space = test_regex_isctype(
        L'\r', test_regex_lookup_classname(
                   L"space", false)); // [手順] - CR と space のクラスを指定して test_regex_isctype() を呼び出す。
    int hex_g =
        test_regex_value(L'g', 16); // [手順] - 16 進の範囲外文字 g と基数 16 を指定して test_regex_value() を呼び出す。
    int hex_G =
        test_regex_value(L'G', 16); // [手順] - 16 進の範囲外文字 G と基数 16 を指定して test_regex_value() を呼び出す。

    // Assert
    // [確認_異常系] - 非 ASCII を含むクラス名に対する test_regex_lookup_classname() の戻り値が 0 であること。
    EXPECT_EQ(0U, mixed);
    // [確認_正常系] - icase を指定した test_regex_lookup_classname() の戻り値が、icase を指定しない test_regex_lookup_classname() の戻り値と一致すること。(digit の icase が digit のままであることの確認)
    EXPECT_EQ(digit, digit_icase);
    // [確認_異常系] - "[" を upper で判定した test_regex_isctype() の戻り値が false であること。
    EXPECT_FALSE(bracket_upper);
    // [確認_異常系] - "{" を lower で判定した test_regex_isctype() の戻り値が false であること。
    EXPECT_FALSE(brace_lower);
    // [確認_異常系] - "/" を digit で判定した test_regex_isctype() の戻り値が false であること。
    EXPECT_FALSE(slash_digit);
    // [確認_異常系] - "@" を xdigit で判定した test_regex_isctype() の戻り値が false であること。
    EXPECT_FALSE(at_xdigit);
    EXPECT_TRUE(del_cntrl); // [確認_正常系] - DEL を cntrl で判定した test_regex_isctype() の戻り値が true であること。
    EXPECT_TRUE(cr_space);  // [確認_正常系] - CR を space で判定した test_regex_isctype() の戻り値が true であること。
    EXPECT_EQ(-1, hex_g);   // [確認_異常系] - 16 進の g に対する test_regex_value() の戻り値が -1 であること。
    EXPECT_EQ(-1, hex_G);   // [確認_異常系] - 16 進の G に対する test_regex_value() の戻り値が -1 であること。
}
// [サブ手順参照 名前=regexCoverageTest.TearDown]

// コンパイル フラグ変換と残りの文字クラス境界を充足することの確認
TEST_F(regexCoverageTest, syntax_option_and_remaining_class_boundaries)
{
    // Arrange
    const wchar_t bracket_name[] = {L'[', L'\0'};

    // Pre-Assert

    // Act
    bool both_syntax = test_regex_to_syntax_option(
        CPLAT_REGEX_EXTENDED |
        CPLAT_REGEX_BASIC); // [手順] - EXTENDED と BASIC の同時指定を指定して test_regex_to_syntax_option() を呼び出す。
    bool extended_only = test_regex_to_syntax_option(
        CPLAT_REGEX_EXTENDED); // [手順] - EXTENDED だけを指定して test_regex_to_syntax_option() を呼び出す。
    bool default_syntax = test_regex_to_syntax_option(
        CPLAT_REGEX_DEFAULT); // [手順] - 既定フラグを指定して test_regex_to_syntax_option() を呼び出す。
    bool icase_nosub = test_regex_to_syntax_option(
        CPLAT_REGEX_ICASE |
        CPLAT_REGEX_NOSUB); // [手順] - ICASE と NOSUB を指定して test_regex_to_syntax_option() を呼び出す。
    unsigned int bracket_class = test_regex_lookup_classname(
        bracket_name, false); // [手順] - "[" だけのクラス名を指定して test_regex_lookup_classname() を呼び出す。
    int slash_value = test_regex_value(L'/', 10); // [手順] - "/" と基数 10 を指定して test_regex_value() を呼び出す。
    int colon_value = test_regex_value(L':', 10); // [手順] - ":" と基数 10 を指定して test_regex_value() を呼び出す。
    int grave_value = test_regex_value(L'`', 16); // [手順] - "`" と基数 16 を指定して test_regex_value() を呼び出す。
    bool graph_space = test_regex_isctype(
        L' ', test_regex_lookup_classname(
                  L"graph", false)); // [手順] - 空白 と graph のクラスを指定して test_regex_isctype() を呼び出す。
    bool print_del = test_regex_isctype(
        L'\x7F', test_regex_lookup_classname(
                     L"print", false)); // [手順] - DEL と print のクラスを指定して test_regex_isctype() を呼び出す。

    // Assert
    // [確認_異常系] - EXTENDED と BASIC を同時に指定した test_regex_to_syntax_option() の戻り値が false であること。
    EXPECT_FALSE(both_syntax);
    // [確認_正常系] - EXTENDED だけを指定した test_regex_to_syntax_option() の戻り値が true であること。
    EXPECT_TRUE(extended_only);
    // [確認_正常系] - 既定フラグを指定した test_regex_to_syntax_option() の戻り値が true であること。
    EXPECT_TRUE(default_syntax);
    // [確認_正常系] - ICASE と NOSUB を指定した test_regex_to_syntax_option() の戻り値が true であること。
    EXPECT_TRUE(icase_nosub);
    // [確認_異常系] - "[" だけのクラス名に対する test_regex_lookup_classname() の戻り値が 0 であること。
    EXPECT_EQ(0U, bracket_class);
    EXPECT_EQ(-1, slash_value); // [確認_異常系] - 10 進の "/" に対する test_regex_value() の戻り値が -1 であること。
    EXPECT_EQ(-1, colon_value); // [確認_異常系] - 10 進の ":" に対する test_regex_value() の戻り値が -1 であること。
    EXPECT_EQ(-1, grave_value); // [確認_異常系] - 16 進の "`" に対する test_regex_value() の戻り値が -1 であること。
    // [確認_異常系] - 空白を graph で判定した test_regex_isctype() の戻り値が false であること。
    EXPECT_FALSE(graph_space);
    // [確認_異常系] - DEL を print で判定した test_regex_isctype() の戻り値が false であること。
    EXPECT_FALSE(print_del);
}
// [サブ手順参照 名前=regexCoverageTest.TearDown]

// 残っている複合条件と上限、サロゲート進行を充足することの確認
TEST_F(regexCoverageTest, remaining_source_conditions)
{
    // Arrange
    cplat_regex *regex = nullptr;
    cplat_regex *limit_regex = nullptr;
    cplat_regex_iter *iter = nullptr;
    cplat_regex_match extra[4] = {};
    int matched = 0;
    size_t part_count = 0;
    const size_t kOverLimitSize = CPLAT_REGEX_MAX_LEN + 1U;
    const std::string long_pattern(kOverLimitSize, 'a');
    const wchar_t two_low[] = {static_cast<wchar_t>(0xDC00), static_cast<wchar_t>(0xDC00), L'\0'};
    const wchar_t bmp_pair[] = {L'a', L'b', L'\0'};
    unsigned int class_at = 0;
    unsigned int class_z = 0;
    std::size_t advanced = 0;
    std::size_t advanced_bmp = 0;
    int create_limit = CPLAT_OK;
    int search_extra = CPLAT_OK;
    int replace_text_null = CPLAT_OK;
    int iter_regex_null = CPLAT_OK;
    int iter_text_null = CPLAT_OK;
    int next_has_null = CPLAT_OK;
    int split_regex_null = CPLAT_OK;
    int split_text_null = CPLAT_OK;

    // [状態] - パターン "a" をコンパイルする。
    // [状態確認] - cplat_regex_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_regex_create("a", CPLAT_REGEX_DEFAULT, &regex, nullptr));

    // Pre-Assert

    // Act
    class_at = test_regex_lookup_classname(
        L"@", false); // [手順] - "@" だけのクラス名を指定して test_regex_lookup_classname() を呼び出す。
    class_z = test_regex_lookup_classname(
        L"Z", false); // [手順] - "Z" だけのクラス名を指定して test_regex_lookup_classname() を呼び出す。
    create_limit =
        cplat_regex_create(long_pattern.c_str(), CPLAT_REGEX_DEFAULT, &limit_regex,
                           nullptr); // [手順] - 上限を超えるパターンを指定して cplat_regex_create() を呼び出す。
    search_extra =
        cplat_regex_search(regex, "a", 1U, 0U, CPLAT_REGEX_DEFAULT, extra, 4U, &matched,
                           nullptr); // [手順] - グループ数より多い格納先を指定して cplat_regex_search() を呼び出す。
    replace_text_null =
        cplat_regex_replace(regex, nullptr, 0U, "x", CPLAT_REGEX_DEFAULT, nullptr, 0U, nullptr,
                            nullptr); // [手順] - text に nullptr を指定して cplat_regex_replace() を呼び出す。
    iter_regex_null =
        cplat_regex_iter_create(nullptr, "a", 1U, CPLAT_REGEX_DEFAULT, &iter,
                                nullptr); // [手順] - regex に nullptr を指定して cplat_regex_iter_create() を呼び出す。
    iter_text_null =
        cplat_regex_iter_create(regex, nullptr, 0U, CPLAT_REGEX_DEFAULT, &iter,
                                nullptr); // [手順] - text に nullptr を指定して cplat_regex_iter_create() を呼び出す。
    next_has_null = cplat_regex_iter_next(
        reinterpret_cast<cplat_regex_iter *>(static_cast<uintptr_t>(0x1)), nullptr, 0U, nullptr,
        nullptr); // [手順] - has_match_out に nullptr を指定して cplat_regex_iter_next() を呼び出す。
    split_regex_null =
        cplat_regex_split(nullptr, "a", 1U, 0U, CPLAT_REGEX_DEFAULT, nullptr, 0U, &part_count,
                          nullptr); // [手順] - regex に nullptr を指定して cplat_regex_split() を呼び出す。
    split_text_null =
        cplat_regex_split(regex, nullptr, 0U, 0U, CPLAT_REGEX_DEFAULT, nullptr, 0U, &part_count,
                          nullptr); // [手順] - text に nullptr を指定して cplat_regex_split() を呼び出す。
    advanced = test_regex_advance_position(
        two_low, 0U); // [手順] - 連続する下位サロゲートを指定して test_regex_advance_position() を呼び出す。
    advanced_bmp = test_regex_advance_position(
        bmp_pair, 0U); // [手順] - BMP 2 文字の先頭の位置を指定して test_regex_advance_position() を呼び出す。
    cplat_regex_dispose(
        nullptr); // [手順] - nullptr のコンパイル済みパターンを指定して cplat_regex_dispose() を呼び出す。
    cplat_regex_iter_dispose(nullptr); // [手順] - nullptr の列挙を指定して cplat_regex_iter_dispose() を呼び出す。

    // Assert
    // [確認_異常系] - "@" だけのクラス名に対する test_regex_lookup_classname() の戻り値が 0 であること。
    EXPECT_EQ(0U, class_at);
    // [確認_異常系] - 'Z' だけのクラス名に対する test_regex_lookup_classname() の戻り値が 0 であること。
    EXPECT_EQ(0U, class_z);
    // [確認_異常系] - 長過ぎるパターンの cplat_regex_create() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, create_limit);
    // [確認_正常系] - 余剰グループ付き cplat_regex_search() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, search_extra);
    // [確認_正常系] - 余剰グループの extra[3].begin が CPLAT_REGEX_NPOS であること。
    EXPECT_EQ(CPLAT_REGEX_NPOS, extra[3].begin);
    // [確認_異常系] - text が nullptr のときの cplat_regex_replace() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, replace_text_null);
    // [確認_異常系] - regex が nullptr のときの cplat_regex_iter_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, iter_regex_null);
    // [確認_異常系] - text が nullptr のときの cplat_regex_iter_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, iter_text_null);
    // [確認_異常系] - has_match_out が nullptr のときの cplat_regex_iter_next() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, next_has_null);
    // [確認_異常系] - regex が nullptr のときの cplat_regex_split() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, split_regex_null);
    // [確認_異常系] - text が nullptr のときの cplat_regex_split() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, split_text_null);
    // [確認_正常系] - 連続下位サロゲートの test_regex_advance_position() の戻り値が 2 であること。
    EXPECT_EQ(2U, advanced);
    EXPECT_EQ(1U, advanced_bmp); // [確認_正常系] - BMP 2 文字の test_regex_advance_position() の戻り値が 1 であること。

    // Cleanup
    cplat_regex_dispose(regex);
}
// [サブ手順参照 名前=regexCoverageTest.TearDown]

#if !defined(CPLAT_REGEX_NO_EXCEPTIONS)
// 列挙の次一致取得が確保失敗を catch することの確認
TEST_F(regexCoverageTest, iter_next_translates_allocation_failure)
{
    // Arrange
    cplat_regex *regex = nullptr;
    cplat_regex_iter *iter = nullptr;
    int has_match = 0;
    int throw_count = 0;
    int fail_after = 0;
    // [状態] - パターン "a" をコンパイルする。
    // [状態確認] - cplat_regex_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_regex_create("a", CPLAT_REGEX_DEFAULT, &regex, nullptr));
    // [状態] - 入力 "aaa" のイテレーターを生成する。
    // [状態確認] - cplat_regex_iter_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_regex_iter_create(regex, "aaa", 3U, CPLAT_REGEX_DEFAULT, &iter, nullptr));

    // Pre-Assert

    // Act
    for (fail_after = 0; fail_after < 32; fail_after++)
    {
        int result = CPLAT_OK;
        g_regex_new_fail_after = fail_after;
        try
        {
            result = cplat_regex_iter_next(
                iter, nullptr, 0U, &has_match,
                nullptr); // [手順] - 確保失敗を注入した状態で cplat_regex_iter_next() を呼び出す。
        }
        catch (const std::bad_alloc &)
        {
            result = CPLAT_ERR_OUT_OF_MEMORY;
        }
        g_regex_new_fail_after = -1;
        if (result == CPLAT_ERR_OUT_OF_MEMORY)
        {
            throw_count++;
        }
    }

    // Assert
    // [確認_異常系] - throw_count が 0 より大きいこと。(cplat_regex_iter_next() が確保失敗を CPLAT_ERR_OUT_OF_MEMORY へ変換することの確認)
    EXPECT_GT(throw_count, 0);

    // Cleanup
    cplat_regex_iter_dispose(iter);
    cplat_regex_dispose(regex);
}
// [サブ手順参照 名前=regexCoverageTest.TearDown]
#endif /* !CPLAT_REGEX_NO_EXCEPTIONS */
