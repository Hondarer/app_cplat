#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include "hashtable_inject.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace
{

cplat_hashtable_config variable_value_config(size_t capacity, size_t value_storage_size)
{
    cplat_hashtable_config config = {};

    config.capacity = capacity;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_size = 8;
    config.value_storage_size = value_storage_size;
    config.lifetime = 5;
    return config;
}

} // namespace

class hashtableValidateTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// cplat_hashtable_attach で空きブロック個数が上限を超過している領域への接続が CORRUPT_DESCRIPTOR で拒否されることの確認
TEST_F(hashtableValidateTest, attach_rejects_free_count_beyond_upper_bound)
{
    // Arrange
    cplat_hashtable_config config =
        variable_value_config(4, 32); // [状態] - capacity 4、値ストレージ 32 バイトの設定を用意する。
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *attached = nullptr;
    const void *mgmt = nullptr;
    const void *data = nullptr;
    size_t mgmt_size = 0;
    size_t data_size = 0;

    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht); // [状態] - テーブルを構築しておく。
    test_hashtable_set_value_free_count(ht,
                                        6); // [状態] - 空きブロックの個数を上限 capacity + 1 より大きい値へ書き換える。
    (void)cplat_hashtable_buffer_size(ht, &mgmt_size, &data_size);
    (void)cplat_hashtable_buffer_ref(ht, &mgmt, &data);
    std::vector<unsigned char> mgmt_copy(static_cast<const unsigned char *>(mgmt),
                                         static_cast<const unsigned char *>(mgmt) + mgmt_size);
    std::vector<unsigned char> data_copy(static_cast<const unsigned char *>(data),
                                         static_cast<const unsigned char *>(data) + data_size);

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_hashtable_attach(mgmt_copy.data(), mgmt_copy.size(), data_copy.data(), data_copy.size(),
                               &attached); // [手順] - 壊れた領域を指定して cplat_hashtable_attach() を呼び出す。

    // Assert
    // [確認_異常系] - 空きブロックの個数が上限を超えている領域に対する cplat_hashtable_attach() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_ret);
    // [確認_異常系] - attached が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
    EXPECT_EQ(nullptr, attached);

    // Cleanup
    cplat_hashtable_dispose(attached);
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}
