#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstring>
#include <string>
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

class hashtableLifetimeInfiniteTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// lifetime に 255 (無限) を指定してハッシュ テーブルを作成でき、設定に反映されることの確認
TEST_F(hashtableLifetimeInfiniteTest, create_accepts_infinite_lifetime)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    const cplat_hashtable_config *got = nullptr;

    fill_config(&config, 2, 8, 8, CPLAT_HASHTABLE_LIFETIME_INFINITE,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - lifetime 255 の設定を用意する。

    // Pre-Assert

    // Act
    int actual_ret_create =
        cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                               &ht); // [手順] - 寿命無限の設定を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_config =
        cplat_hashtable_get_config_ref(ht, &got); // [手順] - cplat_hashtable_get_config_ref() を呼び出す。

    // Assert
    // [確認_正常系] - lifetime 255 に対する cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);
    // [確認_正常系] - cplat_hashtable_get_config_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_config);
    ASSERT_NE(nullptr, got); // [確認_正常系] - got が nullptr 以外であること。
    // [確認_正常系] - got->lifetime が CPLAT_HASHTABLE_LIFETIME_INFINITE であること。(lifetime が 255 であることの確認)
    EXPECT_EQ(CPLAT_HASHTABLE_LIFETIME_INFINITE, got->lifetime);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - テーブルを破棄する。
}

