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

// 格納済みキーの有効長を get_key_ref と get_key_copy で取得でき、有効長の外が 0 埋めされることの確認
TEST_F(hashtableKeyLengthTest, get_key_returns_effective_length)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    const int value = 1;
    const void *key_ref = nullptr;
    size_t key_length = 0;
    std::vector<unsigned char> copied(sizeof(k_full_key), 0xFF);
    size_t required = 0;
    uint64_t record = 0;

    fill_binary_config(&config, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE);
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [状態] - バイナリ キーのテーブルを構築しておく。
    (void)cplat_hashtable_add_with_key_size(ht, k_short_key, sizeof(k_short_key), &value,
                                            CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [状態] - 短いキーを追加しておく。
    (void)cplat_hashtable_find_recno_with_key_size(ht, k_short_key, sizeof(k_short_key),
                                                   &record); // [状態] - レコード番号を得ておく。

    // Act
    int actual_ret_ref = cplat_hashtable_get_key_ref(
        ht, record, &key_ref,
        &key_length); // [手順] - レコード番号を指定して cplat_hashtable_get_key_ref() を呼び出す。
    int actual_ret_copy = cplat_hashtable_get_key_copy(
        ht, record, copied.data(), copied.size(),
        &required); // [手順] - キーの複製先を指定して cplat_hashtable_get_key_copy() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_hashtable_get_key_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_ref);
    EXPECT_EQ(sizeof(k_short_key), key_length); // [確認_正常系] - key_length が 2 であること。
    ASSERT_NE(nullptr, key_ref);                // [確認_正常系] - key_ref が nullptr 以外であること。
    // [確認_正常系] - 参照先の key_size バイトが k_full_key と一致すること。(有効長の外が 0 埋めされたことの確認)
    EXPECT_EQ(0, std::memcmp(k_full_key, key_ref, sizeof(k_full_key)));
    // [確認_正常系] - cplat_hashtable_get_key_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_copy);
    EXPECT_EQ(sizeof(k_short_key), required); // [確認_正常系] - required が有効長の 2 であること。
    // [確認_正常系] - copied が {0x01, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF} と一致すること。(有効長だけを複製したことの確認)
    EXPECT_EQ(std::vector<unsigned char>({0x01, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}), copied);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

