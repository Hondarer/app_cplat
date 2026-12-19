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

int read_int_value(const cplat_hashtable *ht, const void *key, size_t key_size)
{
    int value = -1;
    size_t required = 0;

    (void)cplat_hashtable_find_value_copy_with_key_size(ht, key, key_size, &value, sizeof(value), &required);
    return value;
}

} // namespace

class hashtableKeyLengthTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// 有効長を記録したテーブルを再接続と拡大の後も同じ有効長で検索できることの確認
TEST_F(hashtableKeyLengthTest, key_length_survives_attach_and_resize)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable_config grown = {};
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *attached = nullptr;
    const int value = 7;
    size_t mgmt_size = 0;
    size_t data_size = 0;
    const void *mgmt = nullptr;
    const void *data = nullptr;

    fill_binary_config(&config, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE);
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [状態] - バイナリ キーのテーブルを構築しておく。
    (void)cplat_hashtable_add_with_key_size(ht, k_short_key, sizeof(k_short_key), &value,
                                            CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [状態] - 短いキーを追加しておく。
    (void)cplat_hashtable_buffer_size(ht, &mgmt_size, &data_size);
    (void)cplat_hashtable_buffer_ref(ht, &mgmt, &data);
    std::vector<uint64_t> mgmt_copy((mgmt_size + sizeof(uint64_t) - 1) / sizeof(uint64_t));
    std::vector<uint64_t> data_copy((data_size + sizeof(uint64_t) - 1) / sizeof(uint64_t) + 1);
    std::memcpy(mgmt_copy.data(), mgmt, mgmt_size);
    std::memcpy(data_copy.data(), data, data_size);
    grown = config;
    grown.capacity = 16;

    // Act
    int actual_ret_attach =
        cplat_hashtable_attach(mgmt_copy.data(), mgmt_size, data_copy.data(), data_size,
                               &attached); // [手順] - 複製した領域を指定して cplat_hashtable_attach() を呼び出す。
    int actual_value_attached = read_int_value(attached, k_short_key, sizeof(k_short_key));
    int actual_ret_resize = cplat_hashtable_resize(ht, &grown); // [手順] - cplat_hashtable_resize() を呼び出す。
    int actual_value_resized = read_int_value(ht, k_short_key, sizeof(k_short_key));
    int actual_ret_validate = cplat_hashtable_validate(ht);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_attach); // [確認_正常系] - cplat_hashtable_attach() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 再接続したテーブルを短いキーで読んだ値が value であること。
    EXPECT_EQ(value, actual_value_attached);
    EXPECT_EQ(CPLAT_OK, actual_ret_resize); // [確認_正常系] - cplat_hashtable_resize() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 拡大したテーブルを短いキーで読んだ値が value であること。(移行で有効長が引き継がれたことの確認)
    EXPECT_EQ(value, actual_value_resized);
    // [確認_正常系] - 拡大後の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(attached);
    cplat_hashtable_dispose(ht);
}

