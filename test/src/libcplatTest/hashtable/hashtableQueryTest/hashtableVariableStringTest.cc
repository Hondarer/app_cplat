#include <testfw.h>

#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstring>
#include <string>
#include <vector>

class hashtableVariableStringTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat;
};

// キーおよび値の全フィールド型組み合わせ (固定長バイナリ・固定長文字列・可変長文字列) が正常に動作することの確認
TEST_F(hashtableVariableStringTest, supports_all_key_and_value_field_type_combinations)
{
    const cplat_hashtable_field_type field_types[] = {CPLAT_HASHTABLE_FIELD_BINARY, CPLAT_HASHTABLE_FIELD_FIXED_STRING,
                                                      CPLAT_HASHTABLE_FIELD_VARIABLE_STRING};
    const unsigned char binary_key[] = {'k', 'e', 'y', 0};
    const unsigned char binary_value[] = {'v', 'a', 'l', 0};

    for (cplat_hashtable_field_type key_type : field_types)
    {
        for (cplat_hashtable_field_type value_type : field_types)
        {
            // Arrange
            cplat_hashtable_config config = {};
            cplat_hashtable *ht = nullptr;
            unsigned char copied[16] = {};
            size_t required_size = 0;
            const void *key = key_type == CPLAT_HASHTABLE_FIELD_BINARY ? static_cast<const void *>(binary_key)
                                                                       : static_cast<const void *>("key");
            const void *value = value_type == CPLAT_HASHTABLE_FIELD_BINARY ? static_cast<const void *>(binary_value)
                                                                           : static_cast<const void *>("val");

            config.capacity = 2;
            config.key_type = key_type;
            config.value_type = value_type;
            config.key_size = key_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING ? 0 : sizeof(binary_key);
            config.value_size = value_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING ? 0 : sizeof(binary_value);
            config.key_storage_size = key_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING ? 16 : 0;
            config.value_storage_size = value_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING ? 16 : 0;
            config.lifetime = 5;

            // Pre-Assert

            // Act
            int actual_ret_create = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
            int actual_ret_add = cplat_hashtable_add(ht, key, value, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
            int actual_ret_query = cplat_hashtable_find_value_copy(ht, key, nullptr, 0, &required_size);
            int actual_ret_too_small =
                cplat_hashtable_find_value_copy(ht, key, copied, required_size - 1, &required_size);
            bool too_small_unchanged = true;

            for (unsigned char byte : copied)
            {
                too_small_unchanged = too_small_unchanged && (byte == 0);
            }

            int actual_ret_copy = cplat_hashtable_find_value_copy(ht, key, copied, sizeof(copied), &required_size);

            // Assert
            // [確認_正常系 回数=3*3] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
            EXPECT_EQ(CPLAT_OK, actual_ret_create);

            // [確認_正常系 回数=3*3] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
            EXPECT_EQ(CPLAT_OK, actual_ret_add);

            // [確認_正常系 回数=3*3] - 必要サイズを問い合わせた cplat_hashtable_find_value_copy() の戻り値が CPLAT_OK であること。
            EXPECT_EQ(CPLAT_OK, actual_ret_query);

            // [確認_正常系 回数=3*3] - required_size が sizeof(binary_value) と一致すること。(必要サイズが値の長さと一致することの確認)
            EXPECT_EQ(sizeof(binary_value), required_size);

            // [確認_異常系 回数=3*3] - 短いバッファーを渡した cplat_hashtable_find_value_copy() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
            EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_too_small);

            // [確認_正常系 回数=3*3] - too_small_unchanged が true であること。(短いバッファーでは内容が変更されないことの確認)
            EXPECT_TRUE(too_small_unchanged);

            // [確認_正常系 回数=3*3] - 十分なバッファーを渡した cplat_hashtable_find_value_copy() の戻り値が CPLAT_OK であること。
            EXPECT_EQ(CPLAT_OK, actual_ret_copy);

            // [確認_正常系 回数=3*3] - std::memcmp() の戻り値が 0 であること。(複製内容が binary_value と一致したことの確認)
            EXPECT_EQ(0, std::memcmp(binary_value, copied, sizeof(binary_value)));

            // Cleanup
            cplat_hashtable_dispose(ht);
        }
    }
}
