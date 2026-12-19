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

// key_size が UINT32_MAX を超えるバイナリ キーの設定を拒否することの確認
TEST_F(hashtableKeyLengthTest, rejects_binary_key_size_over_uint32_max)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 0;
    size_t data_size = 0;

    fill_binary_config(&config, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE);
    config.key_size = static_cast<size_t>(UINT32_MAX) + 1u; // [状態] - UINT32_MAX を超える key_size を設定する。

    // Act
    int actual_ret = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - key_size が UINT32_MAX を超える設定を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}
