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

const unsigned char k_short_key[] = {0x01, 0x02};
const unsigned char k_short_key_with_zero[] = {0x01, 0x02, 0x00};
const unsigned char k_full_key[] = {0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

void fill_binary_config(cplat_hashtable_config *config, cplat_hashtable_timestamp_scope timestamp_scope)
{
    *config = {};
    config->capacity = 4;
    config->key_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config->value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config->timestamp_scope = timestamp_scope;
    config->key_size = sizeof(k_full_key);
    config->value_size = sizeof(int);
    config->lifetime = 5;
}

} // namespace

class hashtableKeyLengthTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// 格納済みの有効長が key_size を超える破損と、有効長の外が 0 でない破損を検出することの確認
TEST_F(hashtableKeyLengthTest, validate_detects_broken_key_length)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht_long = nullptr;
    cplat_hashtable *ht_padding = nullptr;
    const int value = 1;

    fill_binary_config(&config, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE);
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht_long); // [状態] - 有効長を壊すテーブルを構築しておく。
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht_padding); // [状態] - 0 埋めを壊すテーブルを構築しておく。
    (void)cplat_hashtable_add_with_key_size(ht_long, k_short_key, sizeof(k_short_key), &value,
                                            CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [状態] - 短いキーを追加しておく。
    (void)cplat_hashtable_add_with_key_size(ht_padding, k_short_key, sizeof(k_short_key), &value,
                                            CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [状態] - 短いキーを追加しておく。
    *test_hashtable_entry_key_length(ht_long, 0) =
        static_cast<uint32_t>(sizeof(k_full_key) + 1); // [状態] - 有効長へ key_size を超える値を書く。
    test_hashtable_entry_key(ht_padding, 0)[sizeof(k_short_key)] = 0x7F; // [状態] - 有効長の直後へ 0 以外を書く。

    // Act
    int actual_ret_long = cplat_hashtable_validate(
        ht_long); // [手順] - 有効長を壊したテーブルを指定して cplat_hashtable_validate() を呼び出す。
    int actual_ret_padding = cplat_hashtable_validate(
        ht_padding); // [手順] - 0 埋めを壊したテーブルを指定して cplat_hashtable_validate() を呼び出す。

    // Assert
    // [確認_異常系] - 有効長が key_size を超えるときの cplat_hashtable_validate() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_ret_long);
    // [確認_異常系] - 有効長の外が 0 でないときの cplat_hashtable_validate() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_ret_padding);

    // Cleanup
    cplat_hashtable_dispose(ht_long);
    cplat_hashtable_dispose(ht_padding);
}

