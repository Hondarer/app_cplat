#include <testfw.h>

#include "hashtable_arena_test_helper.h"

#include <cstring>
#include <string>

// アリーナの格納、解放、結合、固定長およびバイナリの分岐が正しく動作することの確認
TEST(hashtableArenaTest, store_and_release_cover_variable_fixed_and_binary)
{
    // Arrange
    test_arena_table var_tbl;
    test_arena_table_init(&var_tbl, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 8, 8,
                          32, 32);
    size_t off0 = 0;
    size_t off1 = 0;
    size_t off2 = 0;

    // Pre-Assert

    // Act
    int find_k0 = test_arena_key_find_free(&var_tbl, 0, 0, "abc", &off0);  // [手順] - 空きキー領域を検索する。
    test_arena_key_store(&var_tbl, 0, "abc", 0, off0);                     // [手順] - 可変長キー 0 を格納する。
    int find_k1 = test_arena_key_find_free(&var_tbl, 1, 0, "defg", &off1); // [手順] - 2 件目のキー領域を検索する。
    test_arena_key_store(&var_tbl, 1, "defg", 0, off1);                    // [手順] - 可変長キー 1 を格納する。
    int find_k2 = test_arena_key_find_free(&var_tbl, 2, 0, "hi", &off2);   // [手順] - 3 件目のキー領域を検索する。
    test_arena_key_store(&var_tbl, 2, "hi", 0, off2);                      // [手順] - 可変長キー 2 を格納する。
    test_arena_release_key(&var_tbl, 0);                                   // [手順] - 先頭キーを解放する。
    test_arena_release_key(&var_tbl, 1);                                   // [手順] - 前方結合するキー 1 を解放する。
    test_arena_release_key(&var_tbl, 2);                                   // [手順] - 後方結合するキー 2 を解放する。

    int find_v0 = test_arena_value_find_free(&var_tbl, 0, 0, "val0", &off0); // [手順] - 可変長値 0 の領域を検索する。
    test_arena_value_store(&var_tbl, 0, "val0", off0);                       // [手順] - 可変長値 0 を格納する。
    test_arena_release_value(&var_tbl, 0);                                   // [手順] - 可変長値 0 を解放する。

    test_arena_table fix_tbl;
    test_arena_table_init(&fix_tbl, CPLAT_HASHTABLE_FIELD_FIXED_STRING, CPLAT_HASHTABLE_FIELD_FIXED_STRING, 8, 8, 0, 0);
    int fix_fk = test_arena_key_find_free(&fix_tbl, 0, 0, "ab", &off0);   // [手順] - 固定長キーの領域検索を呼ぶ。
    int fix_fv = test_arena_value_find_free(&fix_tbl, 0, 0, "cd", &off1); // [手順] - 固定長値の領域検索を呼ぶ。
    test_arena_key_store(&fix_tbl, 0, "ab", 0, 0);                        // [手順] - 固定長文字列キーを格納する。
    test_arena_value_store(&fix_tbl, 0, "cd", 0);                         // [手順] - 固定長文字列値を格納する。
    test_arena_release_key(&fix_tbl, 0);                                  // [手順] - 固定長文字列キーを解放する。
    test_arena_release_value(&fix_tbl, 0);                                // [手順] - 固定長文字列値を解放する。

    test_arena_table bin_tbl;
    test_arena_table_init(&bin_tbl, CPLAT_HASHTABLE_FIELD_BINARY, CPLAT_HASHTABLE_FIELD_BINARY, 8, 8, 0, 0);
    test_arena_key_store(&bin_tbl, 0, "xy", 2, 0);      // [手順] - バイナリ キーを格納する。
    test_arena_value_store(&bin_tbl, 0, "12345678", 0); // [手順] - バイナリ値を格納する。
    test_arena_release_key(&bin_tbl, 0);                // [手順] - バイナリ キーを解放する。
    test_arena_release_value(&bin_tbl, 0);              // [手順] - バイナリ値を解放する。

    // Assert
    EXPECT_EQ(1, find_k0); // [確認_正常系] - キー 0 の空き領域が見つかること。
    EXPECT_EQ(1, find_k1); // [確認_正常系] - キー 1 の空き領域が見つかること。
    EXPECT_EQ(1, find_k2); // [確認_正常系] - キー 2 の空き領域が見つかること。
    EXPECT_EQ(
        1U, test_arena_key_free_count(&var_tbl)); // [確認_正常系] - 全キー解放後に空きブロックが 1 個に結合されること。
    EXPECT_EQ(0U, test_arena_key_storage_used(&var_tbl)); // [確認_正常系] - 全キー解放後に使用量が 0 になること。
    EXPECT_EQ(1, find_v0);                                // [確認_正常系] - 値 0 の空き領域が見つかること。
    EXPECT_EQ(
        1U, test_arena_value_free_count(&var_tbl)); // [確認_正常系] - 全値解放後に空きブロックが 1 個に結合されること。
    EXPECT_EQ(1, fix_fk);                           // [確認_正常系] - 固定長キーで常に 1 を返すこと。
    EXPECT_EQ(1, fix_fv);                           // [確認_正常系] - 固定長値で常に 1 を返すこと。
    // [確認_正常系] - バイナリ キー解放後に有効長が 0 になること。
    EXPECT_EQ(0U, test_arena_entry_key_size(&bin_tbl, 0));
}

// 置き換え時の隣接空き結合、分割、圧縮、および検証の正常経路が動くことの確認
TEST(hashtableArenaTest, compact_replace_and_validate_branches)
{
    // Arrange
    test_arena_table tbl;
    test_arena_table_init(&tbl, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 8, 8, 24,
                          24);
    size_t off0 = 0;
    size_t off1 = 0;
    size_t off2 = 0;
    size_t off3 = 0;
    size_t rep_off = 0;

    // Pre-Assert

    // Act
    test_arena_key_find_free(&tbl, 0, 0, "aaaa", &off0); // [手順] - 先頭ブロックを確保する。
    test_arena_key_store(&tbl, 0, "aaaa", 0, off0);
    test_arena_key_find_free(&tbl, 1, 0, "bbbb", &off1); // [手順] - 中央ブロックを確保する。
    test_arena_key_store(&tbl, 1, "bbbb", 0, off1);
    test_arena_key_find_free(&tbl, 2, 0, "cccc", &off2); // [手順] - 末尾側ブロックを確保する。
    test_arena_key_store(&tbl, 2, "cccc", 0, off2);

    // 解放して左右の隣接ブロックを作り、置き換えの結合探索を通す。
    test_arena_release_key(&tbl, 0); // [手順] - 先頭ブロックを解放して空きを作る。
    test_arena_release_key(&tbl, 2); // [手順] - 末尾側ブロックを解放して空きを作る。
    int rep_fit =
        test_arena_key_find_free(&tbl, 1, 1, "1234567890", &rep_off); // [手順] - 隣接結合で収まる置き換えを検索する。
    int rep_full = test_arena_key_find_free(&tbl, 1, 1, "1234567890123456789012345",
                                            &off3); // [手順] - 収まらない置き換えを検索する。
    // 非隣接の空きブロックがある状態で置き換え検索し、非隣接判定 (0 返却) を通す。
    int rep_non_adj = test_arena_key_find_free(&tbl, 0, 0, "ab", &off3);
    test_arena_key_store(&tbl, 0, "ab", 0, off3);
    test_arena_key_store(&tbl, 3, "xy", 0, 15);
    test_arena_release_key(&tbl, 0);
    int rep_gap =
        test_arena_key_find_free(&tbl, 3, 1, "12345", &off3); // [手順] - 非隣接空きを含む状態で置き換えを検索する。
    (void)rep_non_adj;
    (void)rep_gap;
    test_arena_release_key(&tbl, 3);

    test_arena_key_store(&tbl, 0, "dd", 0, 0);
    test_arena_compact_keys(&tbl); // [手順] - キー アリーナを圧縮する。

    test_arena_value_find_free(&tbl, 0, 0, "vv", &off0);
    test_arena_value_store(&tbl, 0, "vv", off0);
    test_arena_value_find_free(&tbl, 1, 0, "ww", &off1);
    test_arena_value_store(&tbl, 1, "ww", off1);
    test_arena_release_value(&tbl, 0);
    int v_rep = test_arena_value_find_free(&tbl, 1, 1, "zzzz", &rep_off); // [手順] - 値アリーナの隣接結合検索を呼ぶ。
    test_arena_compact_values(&tbl);                                      // [手順] - 値アリーナを圧縮する。

    // Assert
    EXPECT_EQ(1, rep_fit);                          // [確認_正常系] - 隣接空きと結合して収まること。
    EXPECT_EQ(0, rep_full);                         // [確認_異常系] - 容量超過の置き換えで 0 を返すこと。
    EXPECT_EQ(1, v_rep);                            // [確認_正常系] - 値アリーナで隣接結合が成立すること。
    EXPECT_EQ(0, test_arena_validate_keys(&tbl));   // [確認_正常系] - 圧縮後のキー アリーナ検証が成功すること。
    EXPECT_EQ(0, test_arena_validate_values(&tbl)); // [確認_正常系] - 圧縮後の値アリーナ検証が成功すること。
}

// 空きリストと使用中ブロックの各種破損を検証関数が検出することの確認
TEST(hashtableArenaTest, validate_detects_corrupt_free_lists_and_overlaps)
{
    // Arrange
    const uint64_t zero_off[1] = {0};
    const uint64_t zero_sz[1] = {0};
    const uint64_t oob_off[1] = {40};
    const uint64_t oob_sz[1] = {4};
    const uint64_t ovf_off[1] = {24};
    const uint64_t ovf_sz[1] = {16};
    const uint64_t adj_off[2] = {0, 8};
    const uint64_t adj_sz[2] = {8, 8};
    const uint64_t mismatch_sz[1] = {8};
    const uint64_t gap_off[2] = {0, 20};
    const uint64_t gap_sz[2] = {8, 12};

    // Pre-Assert

    // Act & Assert
    EXPECT_EQ(-1, test_arena_validate_free_list_case(
                      TEST_ARENA_CAP + 2U, nullptr, nullptr, 32, 0,
                      TEST_ARENA_CAP)); // [確認_異常系] - free_count が上限超過で -1 を返すこと。
    // [確認_異常系] - 大きさが 0 の空きブロックで -1 を返すこと。
    EXPECT_EQ(-1, test_arena_validate_free_list_case(1, zero_off, zero_sz, 32, 32, TEST_ARENA_CAP));
    // [確認_異常系] - オフセットが領域外で -1 を返すこと。
    EXPECT_EQ(-1, test_arena_validate_free_list_case(1, oob_off, oob_sz, 32, 28, TEST_ARENA_CAP));
    // [確認_異常系] - オフセットと大きさの和が領域外で -1 を返すこと。
    EXPECT_EQ(-1, test_arena_validate_free_list_case(1, ovf_off, ovf_sz, 32, 16, TEST_ARENA_CAP));
    EXPECT_EQ(-1, test_arena_validate_free_list_case(
                      2, adj_off, adj_sz, 32, 16,
                      TEST_ARENA_CAP)); // [確認_異常系] - 未結合の隣接空きブロックで -1 を返すこと。
    EXPECT_EQ(-1,
              test_arena_validate_free_list_case(1, zero_off, mismatch_sz, 32, 16,
                                                 TEST_ARENA_CAP)); // [確認_異常系] - 空き合計の不一致で -1 を返すこと。
    EXPECT_EQ(0,
              test_arena_validate_used_block_case(2, gap_off, gap_sz, 32, 8,
                                                  12)); // [確認_正常系] - 重なりのない使用中ブロックで 0 を返すこと。
    EXPECT_EQ(-1,
              test_arena_validate_used_block_case(2, gap_off, gap_sz, 32, 4,
                                                  8)); // [確認_異常系] - 直前の空きブロックとの重なりで -1 を返すこと。
    EXPECT_EQ(-1,
              test_arena_validate_used_block_case(2, gap_off, gap_sz, 32, 16,
                                                  8)); // [確認_異常系] - 直後の空きブロックとの重なりで -1 を返すこと。
}

// 途中分割の取得と、前後結合、末尾満杯の圧縮を通すことの確認
TEST(hashtableArenaTest, arena_take_split_and_exact_full_compact)
{
    // Arrange
    test_arena_table tbl;
    test_arena_table_init(&tbl, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 8, 8, 16,
                          16);
    size_t off = 0;

    // Pre-Assert

    // Act
    test_arena_key_store(&tbl, 0, "abc", 0, 4);   // [手順] - 空きブロックの中央から切り出す (3 分割)。
    test_arena_key_store(&tbl, 1, "1234", 0, 11); // [手順] - 残り領域の途中から切り出す。
    test_arena_key_find_free(&tbl, 2, 0, "xyz", &off);
    test_arena_key_store(&tbl, 2, "xyz", 0, 0);
    test_arena_release_key(&tbl, 1); // [手順] - 中間ブロックを解放して独立した空きブロックを作る。
    test_arena_release_key(&tbl, 2); // [手順] - 先頭ブロックを解放して後方結合を通す。
    test_arena_release_key(&tbl, 0); // [手順] - 最後のブロックを解放する。

    test_arena_key_store(&tbl, 0, "123456789012345", 0, 0); // [手順] - 16 バイトすべてを使うキーを格納する。
    test_arena_compact_keys(&tbl);                          // [手順] - 末尾空き 0 で圧縮する。

    // Assert
    EXPECT_EQ(0U, test_arena_key_free_count(&tbl)); // [確認_正常系] - 満杯の圧縮後に空きブロック数が 0 になること。
    EXPECT_EQ(0, test_arena_validate_keys(&tbl));   // [確認_正常系] - 満杯の圧縮後の検証が成功すること。
}

// 値の置き換えが先着適合の位置へ置き、収まらない場合は表を変えずに拡張を要求することの確認
TEST(hashtableArenaTest, value_replace_places_by_first_fit_and_requests_growth)
{
    // Arrange
    test_arena_table tbl;
    test_arena_table_init(&tbl, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 8, 8, 16,
                          16);
    test_arena_value_store(&tbl, 0, "aaaa", 5); // [状態] - 手前に 5 バイトの空きがある位置へ、5 バイトの値を格納する。
    int growth_same = -1;
    int growth_full = -1;
    size_t min_same = 0;
    size_t min_full = 0;

    // Pre-Assert

    // Act
    int ret_same = test_arena_value_replace(&tbl, 0, "bbbb", &growth_same,
                                            &min_same); // [手順] - 同じ長さの値へ置き換える。
    uint64_t offset_same = test_arena_value_offset(&tbl, 0);
    uint64_t used_same = test_arena_value_storage_used(&tbl);
    int ret_full = test_arena_value_replace(&tbl, 0, "1234567890123456", &growth_full,
                                            &min_full); // [手順] - 収まらない 17 バイトの値へ置き換える。

    // Assert
    EXPECT_EQ(CPLAT_OK, ret_same); // [確認_正常系] - 同じ長さの置き換えが CPLAT_OK を返すこと。
    EXPECT_EQ(0U, offset_same);    // [確認_正常系] - 同じ長さの置き換えで、手前の空きの先頭へ配置されること。
    EXPECT_EQ(5U, used_same);      // [確認_正常系] - 同じ長さの置き換えで使用量が変わらないこと。
    EXPECT_EQ(0, growth_same);     // [確認_正常系] - 収まる置き換えが拡張を要求しないこと。
    EXPECT_EQ(CPLAT_ERR_STORAGE_FULL,
              ret_full);       // [確認_異常系] - 収まらない置き換えが CPLAT_ERR_STORAGE_FULL を返すこと。
    EXPECT_EQ(1, growth_full); // [確認_異常系] - 収まらない置き換えが値のストレージの拡張を要求すること。
    EXPECT_EQ(22U, min_full);  // [確認_異常系] - 要求する容量が、使用量 5 と新しい長さ 17 の合計であること。
    EXPECT_EQ(0U, test_arena_value_offset(&tbl, 0)); // [確認_異常系] - 収まらない置き換えで値の位置が変わらないこと。
    EXPECT_EQ(5U, test_arena_value_storage_used(&tbl)); // [確認_異常系] - 収まらない置き換えで使用量が変わらないこと。
    EXPECT_EQ(0, test_arena_validate_values(&tbl));     // [確認_正常系] - 一連の置き換えの後の検証が成功すること。
}

// 値の置き換えの結果が、検索、解放、格納を順に行った場合と、長さと空きの並びによらず一致することの確認
TEST(hashtableArenaTest, value_replace_matches_find_release_and_store)
{
    // Arrange
    test_arena_table actual;
    test_arena_table expected;
    uint32_t state = 1U; // [状態] - 決まった順の操作を作る、線形合同法の初期値を 1 にする。
    int mismatches = 0;
    int same_length_kept = 0;
    int same_length_moved = 0;
    int full = 0;

    test_arena_table_init(&actual, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 8, 8,
                          16, 24);
    test_arena_table_init(&expected, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, CPLAT_HASHTABLE_FIELD_VARIABLE_STRING, 8, 8,
                          16, 24);
    for (size_t rec = 0; rec < TEST_ARENA_CAP; rec++)
    {
        test_arena_value_store(&actual, rec, "aaa", rec * 4U);
        test_arena_value_store(&expected, rec, "aaa", rec * 4U); // [状態] - 2 つの表に、同じ 4 件の値を格納する。
    }

    // Pre-Assert

    // Act
    for (int i = 0; i < 2000; i++)
    {
        state = (state * 1103515245U) + 12345U;
        size_t rec = (state >> 16) % TEST_ARENA_CAP;
        std::string value((state >> 20) % 8U, static_cast<char>('a' + (i % 26)));
        uint64_t offset_before = test_arena_value_offset(&expected, rec);
        size_t length_before = std::strlen(test_arena_value_text(&expected, rec));
        size_t offset = 0;
        int growth = 0;
        size_t minimum = 0;
        int expected_ret = CPLAT_ERR_STORAGE_FULL;

        // [手順] - 一方の表の値を、検索、解放、格納の順に置き換える。
        if (test_arena_value_find_free(&expected, rec, 1, value.c_str(), &offset) != 0)
        {
            test_arena_release_value(&expected, rec);
            test_arena_value_store(&expected, rec, value.c_str(), offset);
            expected_ret = CPLAT_OK;
        }
        // [手順] - もう一方の表の値を、同じ値へ hashtable_value_replace() で置き換える。
        int actual_ret = test_arena_value_replace(&actual, rec, value.c_str(), &growth, &minimum);

        if ((actual_ret != expected_ret) || (test_arena_same_values(&actual, &expected) == 0))
        {
            mismatches++;
        }
        if (expected_ret != CPLAT_OK)
        {
            full++;
        }
        else if (length_before == value.size())
        {
            if (offset == offset_before)
            {
                same_length_kept++;
            }
            else
            {
                same_length_moved++;
            }
        }
    }

    // Assert
    EXPECT_EQ(0, mismatches); // [確認_正常系] - 戻り値、値の位置と中身、空きの並びが、すべての操作で一致すること。
    EXPECT_LT(0, same_length_kept);  // [確認_正常系] - 長さが同じで位置が変わらない置き換えを含むこと。
    EXPECT_LT(0, same_length_moved); // [確認_正常系] - 長さが同じで手前へ移る置き換えを含むこと。
    EXPECT_LT(0, full);              // [確認_異常系] - 収まらない置き換えを含むこと。
    EXPECT_EQ(0, test_arena_validate_values(&actual)); // [確認_正常系] - 一連の置き換えの後の検証が成功すること。
}
