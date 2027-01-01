#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>

#include <cstdint>
#include <limits>

// 分割により別ディレクトリへ移ったデータ領域オーバーフローと自動拡張作成の検証経路を補う確認
TEST(hashtableCreateTestSupplement, data_overflow_and_growable_config_validation)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable_growth_config growth = {};
    cplat_hashtable *ht = nullptr;
    size_t mgmt_size = 0;
    size_t data_size = 0;

    // Pre-Assert

    // Act
    // データ領域の乗算オーバーフロー (管理領域は収まる容量と大きな value_size)
    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 8;
    config.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config.value_size = (std::numeric_limits<size_t>::max() / 4U) + 1U;
    config.lifetime = 5;
    int ret_data_ovf = cplat_hashtable_required_size(
        &config, &mgmt_size,
        &data_size); // [手順] - データ領域の乗算オーバーフローを起こす設定で required_size() を呼ぶ。

    // 自動拡張の作成 (正常系と固定長/可変長ストレージ上限の異常系)
    config = {};
    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = 32;
    config.value_storage_size = 32;
    config.lifetime = 5;

    growth = {};
    growth.max_capacity = 2; // capacity 未満
    int ret_bad_cap = cplat_hashtable_create_growable(
        &config, &growth, &ht); // [手順] - max_capacity < capacity で create_growable() を呼ぶ。

    growth = {};
    growth.max_key_storage_size = 16; // key_storage_size 未満
    int ret_bad_kstore = cplat_hashtable_create_growable(
        &config, &growth, &ht); // [手順] - max_key_storage_size < key_storage_size で create_growable() を呼ぶ。

    growth = {};
    growth.max_value_storage_size = 16; // value_storage_size 未満
    int ret_bad_vstore = cplat_hashtable_create_growable(
        &config, &growth, &ht); // [手順] - max_value_storage_size < value_storage_size で create_growable() を呼ぶ。

    growth = {};
    growth.max_capacity = 16;
    growth.max_key_storage_size = 64;
    growth.max_value_storage_size = 64;
    int ret_ok =
        cplat_hashtable_create_growable(&config, &growth, &ht); // [手順] - 有効な設定で create_growable() を呼ぶ。

    cplat_hashtable_config fixed_cfg = {};
    fixed_cfg.capacity = 4;
    fixed_cfg.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    fixed_cfg.key_size = 8;
    fixed_cfg.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    fixed_cfg.value_size = 8;
    fixed_cfg.lifetime = 5;
    cplat_hashtable *ht_fixed = nullptr;
    growth = {};
    growth.max_key_storage_size = 32;
    int ret_fix_k = cplat_hashtable_create_growable(
        &fixed_cfg, &growth,
        &ht_fixed); // [手順] - 固定長キーに max_key_storage_size を指定して create_growable() を呼ぶ。
    growth = {};
    growth.max_value_storage_size = 32;
    int ret_fix_v = cplat_hashtable_create_growable(
        &fixed_cfg, &growth,
        &ht_fixed); // [手順] - 固定長値に max_value_storage_size を指定して create_growable() を呼ぶ。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              ret_data_ovf); // [確認_異常系] - データ領域オーバーフローで INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              ret_bad_cap); // [確認_異常系] - max_capacity < capacity で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        ret_bad_kstore); // [確認_異常系] - max_key_storage_size < key_storage_size で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        ret_bad_vstore); // [確認_異常系] - max_value_storage_size < value_storage_size で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_OK, ret_ok); // [確認_正常系] - 有効な自動拡張設定で CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              ret_fix_k); // [確認_異常系] - 固定長キーへの max_key_storage_size 指定で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              ret_fix_v); // [確認_異常系] - 固定長値への max_value_storage_size 指定で INVALID_ARGUMENT を返すこと。

    // Cleanup
    cplat_hashtable_dispose(ht);
    cplat_hashtable_dispose(ht_fixed);
}
