#include <testfw.h>

#include "hashtable_key_test_helper.h"

#include <cstring>

// 文字列キーとバイナリ キーでハッシュ計算の境界が異なることの確認
TEST(hashtableKeyTest, hash_key_handles_string_and_binary)
{
    // Arrange
    test_key_table tbl;
    test_key_table_init(&tbl, CPLAT_HASHTABLE_FIELD_FIXED_STRING, 16, 16, 0);
    const char str_a[] = "abc\0xxxx";
    const char str_b[] = "abc\0yyyy";

    // Pre-Assert

    // Act
    size_t hash_str_a = test_hashtable_hash_key(&tbl, str_a, 8); // [手順] - 固定長文字列キー A のハッシュを計算する。
    size_t hash_str_b = test_hashtable_hash_key(&tbl, str_b, 8); // [手順] - 固定長文字列キー B のハッシュを計算する。
    test_key_table_set_key_type(&tbl, CPLAT_HASHTABLE_FIELD_BINARY);
    size_t hash_bin_short =
        test_hashtable_hash_key(&tbl, str_a, 3); // [手順] - 有効長 3 のバイナリ キーのハッシュを計算する。
    size_t hash_bin_long_a =
        test_hashtable_hash_key(&tbl, str_a, 8); // [手順] - 有効長 8 のバイナリ キー A のハッシュを計算する。

    // Assert
    EXPECT_EQ(hash_str_a, hash_str_b);     // [確認_正常系] - 文字列キーは先頭 NUL までで同じハッシュになること。
    EXPECT_LT(hash_str_a, 16U);            // [確認_正常系] - ハッシュ値が容量未満に収まること。
    EXPECT_EQ(hash_str_a, hash_bin_short); // [確認_正常系] - 有効長 3 のバイナリ キーは同じ文字列と一致すること。
    EXPECT_LT(hash_bin_long_a, 16U); // [確認_正常系] - 有効長 8 のバイナリ キーのハッシュ値が容量未満に収まること。
}

// キー比較が文字列とバイナリ (有効長を含む) で正しく判定することの確認
TEST(hashtableKeyTest, key_equal_compares_string_and_binary_with_length)
{
    // Arrange
    test_key_table tbl;
    test_key_table_init(&tbl, CPLAT_HASHTABLE_FIELD_FIXED_STRING, 4, 16, 0);
    memcpy(test_key_table_entry_key(&tbl, 0), "hello", sizeof("hello"));

    // Pre-Assert

    // Act
    int eq_str = test_hashtable_key_equal(&tbl, 0, "hello", 0); // [手順] - 同じ文字列を比較する。
    int ne_str = test_hashtable_key_equal(&tbl, 0, "world", 0); // [手順] - 異なる文字列を比較する。
    test_key_table_set_key_type(&tbl, CPLAT_HASHTABLE_FIELD_BINARY);
    *test_key_table_entry_key_size(&tbl, 0) = 5U;
    memcpy(test_key_table_entry_key(&tbl, 0), "ab\0cd", 5);
    int eq_bin = test_hashtable_key_equal(&tbl, 0, "ab\0cd", 5); // [手順] - 同じ有効長と内容のバイナリ キーを比較する。
    int ne_len = test_hashtable_key_equal(&tbl, 0, "ab\0cd\0", 6); // [手順] - 有効長が異なるバイナリ キーを比較する。
    int ne_val = test_hashtable_key_equal(&tbl, 0, "ab\0ce", 5);   // [手順] - 内容が異なるバイナリ キーを比較する。

    // Assert
    EXPECT_EQ(1, eq_str); // [確認_正常系] - 同じ文字列で 1 を返すこと。
    EXPECT_EQ(0, ne_str); // [確認_正常系] - 異なる文字列で 0 を返すこと。
    EXPECT_EQ(1, eq_bin); // [確認_正常系] - 同じバイナリ キーで 1 を返すこと。
    EXPECT_EQ(0, ne_len); // [確認_異常系] - 有効長が異なる場合に 0 を返すこと。
    EXPECT_EQ(0, ne_val); // [確認_異常系] - 内容が異なる場合に 0 を返すこと。
}

// 各キー種別で収容可否が正しく判定されることの確認
TEST(hashtableKeyTest, key_fits_checks_all_key_types)
{
    // Arrange
    test_key_table tbl;
    test_key_table_init(&tbl, CPLAT_HASHTABLE_FIELD_BINARY, 4, 4, 8);
    const char no_nul[4] = {'a', 'b', 'c', 'd'};

    // Pre-Assert

    // Act
    int bin_ok = test_hashtable_key_fits(&tbl, "abc", 4);   // [手順] - 収まるバイナリ キーを判定する。
    int bin_ng = test_hashtable_key_fits(&tbl, "abcde", 5); // [手順] - 上限を超えるバイナリ キーを判定する。
    test_key_table_set_key_type(&tbl, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING);
    int var_ok = test_hashtable_key_fits(&tbl, "1234567", 0); // [手順] - 収まる可変長文字列キーを判定する。
    int var_ng =
        test_hashtable_key_fits(&tbl, "12345678", 0); // [手順] - 終端を含めて収まらない可変長文字列キーを判定する。
    test_key_table_set_key_type(&tbl, CPLAT_HASHTABLE_FIELD_FIXED_STRING);
    int fix_ok = test_hashtable_key_fits(&tbl, "abc", 0);  // [手順] - 終端付きの固定長文字列キーを判定する。
    int fix_ng = test_hashtable_key_fits(&tbl, no_nul, 0); // [手順] - 終端なしの固定長文字列キーを判定する。

    // Assert
    EXPECT_EQ(1, bin_ok); // [確認_正常系] - バイナリ キーが上限以内なら 1 を返すこと。
    EXPECT_EQ(0, bin_ng); // [確認_異常系] - バイナリ キーが上限超過なら 0 を返すこと。
    EXPECT_EQ(1, var_ok); // [確認_正常系] - 可変長文字列キーが容量未満なら 1 を返すこと。
    EXPECT_EQ(0, var_ng); // [確認_異常系] - 可変長文字列キーが容量以上なら 0 を返すこと。
    EXPECT_EQ(1, fix_ok); // [確認_正常系] - 固定長文字列キーに終端があれば 1 を返すこと。
    EXPECT_EQ(0, fix_ng); // [確認_異常系] - 固定長文字列キーに終端がなければ 0 を返すこと。
}

// フィールド入力寸法と固定長文字列の終端検査が正しく動くことの確認
TEST(hashtableKeyTest, field_input_size_and_fixed_string_fits)
{
    // Arrange
    const char no_nul[4] = {'a', 'b', 'c', 'd'};

    // Pre-Assert

    // Act
    size_t var_sz = test_hashtable_field_input_size(CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 99,
                                                    "abcd"); // [手順] - 可変長文字列の入力寸法を取得する。
    size_t fix_sz = test_hashtable_field_input_size(CPLAT_HASHTABLE_FIELD_FIXED_STRING, 16,
                                                    "abcd"); // [手順] - 固定長文字列の入力寸法を取得する。
    size_t bin_sz = test_hashtable_field_input_size(CPLAT_HASHTABLE_FIELD_BINARY, 12,
                                                    "abcd"); // [手順] - バイナリの入力寸法を取得する。
    int non_fix = test_hashtable_fixed_string_fits(CPLAT_HASHTABLE_FIELD_BINARY, 4,
                                                   no_nul); // [手順] - 非固定長文字列で終端検査を呼ぶ。
    int fix_ok = test_hashtable_fixed_string_fits(CPLAT_HASHTABLE_FIELD_FIXED_STRING, 4,
                                                  "abc"); // [手順] - 終端付きの固定長文字列を検査する。
    int fix_ng = test_hashtable_fixed_string_fits(CPLAT_HASHTABLE_FIELD_FIXED_STRING, 4,
                                                  no_nul); // [手順] - 終端なしの固定長文字列を検査する。

    // Assert
    EXPECT_EQ(5U, var_sz);  // [確認_正常系] - 可変長文字列の寸法が strlen + 1 であること。
    EXPECT_EQ(16U, fix_sz); // [確認_正常系] - 固定長文字列の寸法が fixed_size であること。
    EXPECT_EQ(12U, bin_sz); // [確認_正常系] - バイナリの寸法が fixed_size であること。
    EXPECT_EQ(1, non_fix);  // [確認_正常系] - 固定長文字列以外では常に 1 を返すこと。
    EXPECT_EQ(1, fix_ok);   // [確認_正常系] - 終端ありの固定長文字列で 1 を返すこと。
    EXPECT_EQ(0, fix_ng);   // [確認_異常系] - 終端なしの固定長文字列で 0 を返すこと。
}
