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

// cplat_hashtable_required_size が capacity に 0 を指定した場合に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, required_size_rejects_zero_capacity)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 0;
    size_t data_size = 0;

    fill_config(&config, 0, 8, 8, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - capacity 0 の設定を用意する (create と同じ基準で拒否される)。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - capacity 0 に対する cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(create と同じ基準で拒否されたことの確認)
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// cplat_hashtable_create が未整列の外部管理バッファーを指定した場合に INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, create_rejects_misaligned_external_buffer)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);
    size_t mgmt_needed = 0;
    size_t data_needed = 0;

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。
    (void)cplat_hashtable_required_size(&config, &mgmt_needed, &data_needed);
    std::vector<unsigned char> buf_mgmt(mgmt_needed + 1, 0); // [状態] - 1 バイトずらして未整列にできる領域を用意する。
    std::vector<unsigned char> buf_data(data_needed, 0);

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_hashtable_create(&config, buf_mgmt.data() + 1, mgmt_needed, buf_data.data(), buf_data.size(),
                               &ht); // [手順] - 1 バイトずれた管理領域を指定して cplat_hashtable_create() を呼び出す。

    // Assert
    // [確認_異常系] - 未整列の外部バッファーを渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, ht); // [確認_異常系] - ht が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
}

// cplat_hashtable_create が内部確保時の管理領域とデータ領域の合計サイズ オーバーフローで INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, create_internal_alloc_rejects_combined_size_overflow)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);
    size_t mgmt_size = 0;
    size_t data_size = 0;

    fill_config(&config, 1, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    (void)cplat_hashtable_required_size(&config, &mgmt_size, &data_size); // [状態] - 管理領域サイズを求めておく。
    fill_config(&config, 1, 8, SIZE_MAX - mgmt_size + 1, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - 内部確保の mgmt_size + data_size 加算が破綻する value_size
                                             // を用意する (capacity 1 なので data_size 単体はあふれない)。

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                            &ht); // [手順] - 内部確保を指定して cplat_hashtable_create() を呼び出す。

    // Assert
    // [確認_異常系] - 管理領域とデータ領域の合計サイズがオーバーフローするときの cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, ht); // [確認_異常系] - ht が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
}

// SCOPE_TABLE 指定時の必要管理領域サイズが SCOPE_RECORD 指定時よりも小さくなることの確認
TEST_F(hashtableLayoutTest, required_size_table_scope_is_smaller_than_record_scope)
{
    // Arrange
    cplat_hashtable_config table_config = {};
    cplat_hashtable_config record_config = {};
    size_t table_mgmt = 0;
    size_t table_data = 0;
    size_t record_mgmt = 0;
    size_t record_data = 0;

    fill_config(&table_config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    table_config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE; // [状態] - テーブル横断のみの粒度にする。
    fill_config(&record_config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    record_config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD; // [状態] - レコード単位の粒度にする。

    // Pre-Assert

    // Act
    int actual_ret_table = cplat_hashtable_required_size(&table_config, &table_mgmt, &table_data);
    int actual_ret_record = cplat_hashtable_required_size(&record_config, &record_mgmt, &record_data);

    // Assert
    // [確認_正常系] - SCOPE_TABLE に対する cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_table);
    // [確認_正常系] - SCOPE_RECORD に対する cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_record);
    // [確認_正常系] - table_mgmt が record_mgmt より小さいこと。(SCOPE_TABLE の管理領域が厳密に小さいことの確認)
    EXPECT_LT(table_mgmt, record_mgmt);
    // [確認_正常系] - record_data が table_data と一致すること。(データ領域サイズは粒度で変わらないことの確認)
    EXPECT_EQ(table_data, record_data);
}

// 不正な value_align (非 2 冪、上限超過、可変長値指定) に対して INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, rejects_invalid_value_align)
{
    // Arrange
    cplat_hashtable_config not_power_of_two = {};
    cplat_hashtable_config too_large = {};
    cplat_hashtable_config variable_value = {};
    size_t mgmt_size = 0;
    size_t data_size = 0;

    fill_config(&not_power_of_two, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    not_power_of_two.value_align = 6; // [状態] - 2 の冪でない境界を指定する。
    fill_config(&too_large, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    too_large.value_align = CPLAT_HASHTABLE_VALUE_ALIGN_MAX * 2; // [状態] - 上限を超える境界を指定する。
    fill_config(&variable_value, 4, 8, 0, 5, CPLAT_HASHTABLE_KEY_STRING);
    variable_value.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    variable_value.value_storage_size = 64;
    variable_value.value_align = 8; // [状態] - 可変長値に 0 以外の境界を指定する。

    // Pre-Assert

    // Act
    int actual_ret_not_power_of_two = cplat_hashtable_required_size(&not_power_of_two, &mgmt_size, &data_size);
    int actual_ret_too_large = cplat_hashtable_required_size(&too_large, &mgmt_size, &data_size);
    int actual_ret_variable_value = cplat_hashtable_required_size(&variable_value, &mgmt_size, &data_size);

    // Assert
    // [確認_異常系] - 2 の冪でない境界に対する cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_not_power_of_two);
    // [確認_異常系] - 上限を超える境界に対する cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_too_large);
    // [確認_異常系] - 境界を指定した可変長値に対する cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_variable_value);
}

// cplat_hashtable_create が value_align の境界を満たさない外部データ バッファーで INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableLayoutTest, create_rejects_external_data_buffer_misaligned_for_value_align)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    size_t mgmt_size = 0;
    size_t data_size = 0;
    std::vector<uint64_t> mgmt_buf;
    std::vector<unsigned char> data_buf;

    fill_config(&config, 4, 8, 5, 5, CPLAT_HASHTABLE_KEY_STRING);
    config.value_align = 8; // [状態] - 8 境界を要求する設定を用意する。
    (void)cplat_hashtable_required_size(&config, &mgmt_size, &data_size);
    mgmt_buf.assign((mgmt_size / sizeof(uint64_t)) + 1u, 0);
    data_buf.assign(data_size + 8u, 0);

    ASSERT_NE(0u, data_size); // [状態確認] - data_size が 0 以外であること。

    // Pre-Assert

    // Act
    /* 8 境界から 1 バイトずらした位置をデータ領域として渡す。 */
    int actual_ret = cplat_hashtable_create(&config, mgmt_buf.data(), mgmt_size, data_buf.data() + 1, data_size, &ht);

    // Assert
    // [確認_異常系] - 境界を満たさないデータ領域を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - ht が nullptr であること。(失敗時にハンドルが nullptr のままであることの確認)
    EXPECT_EQ(nullptr, ht);
}

