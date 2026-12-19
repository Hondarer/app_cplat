#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include "hashtable_inject.h"

#include <cstdint>
#include <vector>

namespace
{

void fill_config(cplat_hashtable_config *config, size_t capacity, size_t key_size, size_t value_size,
                 unsigned char lifetime, cplat_hashtable_key_type key_type)
{
    *config = {};
    config->capacity = capacity;
    config->key_type = key_type;
    config->timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    config->key_size = key_size;
    config->value_size = value_size;
    config->lifetime = lifetime;
}

} // namespace

class hashtableLayoutTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

/*
 * hashtable_mgmt_layout 内の align_up_checked 呼び出しのうち、次の 2 箇所は現行の実装では
 * 到達不能である (how-to-test.md「到達できない条件への対処」手順 3)。
 * - 先頭オフセットの整列: 入力が sizeof(struct cplat_hashtable) 固定の小さな値のため、
 *   uint64_t 境界への整列でオーバーフローする余地がない。
 * - バケット領域直後の整列: オフセットは header(8 バイト境界) + capacity * sizeof(uint64_t)
 *   の和であり、常に 8 の倍数になるため pad が 0 に固定され、加算は失敗しない。
 */

// cplat_hashtable_required_size がキーストライド計算のオーバーフロー時に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, rejects_entry_stride_overflow)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(&config, 1, SIZE_MAX, 8, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - entry_stride_checked 内の加算が破綻する key_size を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - キー ストライド計算がオーバーフローするときの cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// cplat_hashtable_required_size がバケット領域オフセット計算のオーバーフロー時に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, rejects_bucket_region_offset_overflow)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(
        &config, SIZE_MAX / sizeof(uint64_t), 8, 8, 5,
        CPLAT_HASHTABLE_KEY_STRING); // [状態] - バケット領域の乗算は成功するが加算が破綻する capacity を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - バケット領域オフセットの加算がオーバーフローするときの cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// cplat_hashtable_required_size がエントリ領域サイズ乗算のオーバーフロー時に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, rejects_entries_region_multiplication_overflow)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(
        &config, 3, SIZE_MAX / 2, 8, 5,
        CPLAT_HASHTABLE_KEY_STRING); // [状態] - entry_stride は算出できるが capacity 倍で破綻する組み合わせを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - エントリ領域サイズの計算がオーバーフローするときの cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// cplat_hashtable_required_size がエントリ領域オフセット加算のオーバーフロー時に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, rejects_entries_region_offset_overflow)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(
        &config, 1, SIZE_MAX - 50, 8, 5,
        CPLAT_HASHTABLE_KEY_STRING); // [状態] - entry_stride の乗算は成功するが加算が破綻する組み合わせを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - エントリ領域オフセットの加算がオーバーフローするときの cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// cplat_hashtable_required_size がデータ領域サイズ乗算のオーバーフロー時に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, rejects_data_region_multiplication_overflow)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(&config, 2, 8, SIZE_MAX, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - データ領域サイズの乗算が破綻する value_size を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - データ領域サイズの計算がオーバーフローするときの cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// value_align 指定時にデータ領域が必要幅へ切り上げられ値参照が境界に整列することの確認
TEST_F(hashtableLayoutTest, value_align_rounds_up_data_region_and_aligns_references)
{
    // Arrange
    cplat_hashtable_config packed = {};
    cplat_hashtable_config aligned = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(5, 0);
    size_t packed_data_size = 0;
    size_t aligned_data_size = 0;
    const void *first_ref = nullptr;
    const void *second_ref = nullptr;

    fill_config(&packed, 4, 8, 5, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 5 バイトの値を詰めて並べる設定。
    fill_config(&aligned, 4, 8, 5, 5, CPLAT_HASHTABLE_KEY_STRING);
    aligned.value_align = 8; // [状態] - 5 バイトの値を 8 境界へ整列させる設定。

    // Pre-Assert

    // Act
    int actual_ret_packed_size = cplat_hashtable_required_size(&packed, nullptr, &packed_data_size);
    int actual_ret_aligned_size = cplat_hashtable_required_size(&aligned, nullptr, &aligned_data_size);
    int actual_ret_create = cplat_hashtable_create(&aligned, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "b", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_first = cplat_hashtable_get_value_ref(ht, 1, &first_ref);
    int actual_ret_second = cplat_hashtable_get_value_ref(ht, 2, &second_ref);
    uintptr_t first_addr = reinterpret_cast<uintptr_t>(first_ref);
    uintptr_t second_addr = reinterpret_cast<uintptr_t>(second_ref);

    // Assert
    // [確認_正常系] - 詰めて並べる設定に対する cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_packed_size);
    // [確認_正常系] - 整列させる設定に対する cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_aligned_size);
    // [確認_正常系] - packed_data_size が 4 * 5 と一致すること。(詰めた場合は value_size の総和になることの確認)
    EXPECT_EQ(static_cast<size_t>(4 * 5), packed_data_size);
    // [確認_正常系] - aligned_data_size が 4 * 8 と一致すること。(整列させた場合は境界へ切り上げた幅の総和になることの確認)
    EXPECT_EQ(static_cast<size_t>(4 * 8), aligned_data_size);
    // [確認_正常系] - 整列させる設定に対する cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);
    // [確認_正常系] - 1 件目に対する cplat_hashtable_get_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_first);
    // [確認_正常系] - 2 件目に対する cplat_hashtable_get_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_second);
    // [確認_正常系] - first_addr % 8u が 0 であること。(1 件目の値参照が指定した境界に整列していることの確認)
    EXPECT_EQ(0u, first_addr % 8u);
    // [確認_正常系] - second_addr % 8u が 0 であること。(2 件目の値参照が指定した境界に整列していることの確認)
    EXPECT_EQ(0u, second_addr % 8u);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// SCOPE_TABLE において可変長キーの記述子が uint64_t 境界に整列することの確認
TEST_F(hashtableLayoutTest, variable_key_descriptor_is_aligned_in_table_scope)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    uintptr_t first_addr = 0;
    uintptr_t second_addr = 0;

    fill_config(&config, 4, 0, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = 64;
    config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE; // [状態] - 可変長キーとテーブル粒度を組み合わせる。

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "alpha", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    first_addr = reinterpret_cast<uintptr_t>(test_hashtable_key_ref_at(ht, 0));
    second_addr = reinterpret_cast<uintptr_t>(test_hashtable_key_ref_at(ht, 1));

    // Assert
    // [確認_正常系] - 可変長キーとテーブル粒度に対する cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);
    // [確認_正常系] - first_addr % alignof(uint64_t) が 0 であること。(1 件目のキー descriptor が uint64_t 境界にあることの確認)
    EXPECT_EQ(0u, first_addr % alignof(uint64_t));
    // [確認_正常系] - second_addr % alignof(uint64_t) が 0 であること。(2 件目のキー descriptor が uint64_t 境界にあることの確認)
    EXPECT_EQ(0u, second_addr % alignof(uint64_t));

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// 8 の倍数でないキーストレージ容量指定時でも内部データ領域および値記述子が uint64_t 境界に整列することの確認
TEST_F(hashtableLayoutTest, internal_data_region_is_aligned_after_odd_key_storage)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    uintptr_t data_addr = 0;
    uintptr_t ref_addr = 0;

    fill_config(&config, 4, 0, 0, 5, CPLAT_HASHTABLE_KEY_STRING);
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = 61; // [状態] - 8 の倍数でないキー ストレージ容量にする。
    config.value_storage_size = 64;

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    const void *data_ref = nullptr;
    int actual_ret_buffer = cplat_hashtable_buffer_ref(ht, nullptr, &data_ref);
    (void)cplat_hashtable_add(ht, "alpha", "v1", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    data_addr = reinterpret_cast<uintptr_t>(data_ref);
    ref_addr = reinterpret_cast<uintptr_t>(test_hashtable_value_ref_at(ht, 0));

    // Assert
    // [確認_正常系] - 8 の倍数でないキー ストレージ容量に対する cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);
    // [確認_正常系] - cplat_hashtable_buffer_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_buffer);
    // [確認_正常系] - data_addr % alignof(uint64_t) が 0 であること。(データ領域の先頭が uint64_t 境界にあることの確認)
    EXPECT_EQ(0u, data_addr % alignof(uint64_t));
    // [確認_正常系] - ref_addr % alignof(uint64_t) が 0 であること。(値 descriptor が uint64_t 境界にあることの確認)
    EXPECT_EQ(0u, ref_addr % alignof(uint64_t));

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}
