#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>

#include <cstdint>
#include <limits>
#include <vector>

#include "hashtable_inject.h"

// 分割により別ディレクトリへ移ったレイアウト境界とバイナリ キー オフセット計算を補う確認
TEST(hashtableLayoutTestSupplement, bucket_overflow_and_binary_table_scope)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 0;
    size_t data_size = 0;

    // Pre-Assert

    // Act
    config.capacity = (std::numeric_limits<size_t>::max() / sizeof(uint64_t)) + 1U;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 8;
    config.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config.value_size = 8;
    config.lifetime = 5;
    int ret_bucket_ovf = cplat_hashtable_required_size(
        &config, &mgmt_size,
        &data_size); // [手順] - バケット領域の乗算オーバーフローを起こす設定で required_size() を呼ぶ。

    config = {};
    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config.key_size = 8;
    config.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config.value_size = 8;
    config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE;
    config.lifetime = 5;
    int ret_bin_table = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - TABLE スコープのバイナリ キー設定で required_size() を呼ぶ。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              ret_bucket_ovf);          // [確認_異常系] - バケット乗算オーバーフローで INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_OK, ret_bin_table); // [確認_正常系] - TABLE スコープのバイナリ キー設定で CPLAT_OK を返すこと。
}

// 保存された容量から空きリストのサイズを算出できない場合に再接続を拒否することの確認
TEST(hashtableLayoutTestSupplement, rejects_overflow_when_refreshing_free_list_size)
{
    // Arrange
    cplat_hashtable_config config = {};
    config.capacity = 2;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 8;
    config.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config.value_size = 8;
    config.lifetime = 5;
    size_t mgmt_size = 0;
    size_t data_size = 0;
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *attached = nullptr;
    // [状態] - 外部バッファーの必要サイズを求める。
    // [状態確認] - 必要サイズの算出に成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_required_size(&config, &mgmt_size, &data_size));
    std::vector<unsigned char> mgmt(mgmt_size);
    std::vector<unsigned char> data(data_size);
    // [状態] - 外部バッファーにテーブルを作成する。
    // [状態確認] - テーブルの作成に成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&config, mgmt.data(), mgmt.size(), data.data(), data.size(), &ht));

    // Pre-Assert

    // Act
    // 空きブロックはオフセットとサイズの 2 語で、空きリストの要素数は容量より 1 多い。
    config.capacity = (std::numeric_limits<size_t>::max() / (2U * sizeof(uint64_t)));
    test_hashtable_set_config(ht, &config); // [手順] - 空きリストのサイズがあふれる容量に変更して配置を再計算する。
    // [手順] - 変更後の管理領域を使って再接続する。
    int result = cplat_hashtable_attach(mgmt.data(), mgmt.size(), data.data(), data.size(), &attached);

    // Assert
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, result); // [確認_異常系] - 破損した管理領域への接続を拒否すること。
    EXPECT_EQ(nullptr, attached);                    // [確認_異常系] - 新しいハンドルが返されないこと。

    // Cleanup
    cplat_hashtable_dispose(ht);
}
