#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

namespace
{

cplat_hashtable_config fixed_config(size_t capacity)
{
    cplat_hashtable_config config = {};

    config.capacity = capacity;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 8;
    config.value_size = 16;
    config.lifetime = 5;
    return config;
}

} // namespace

class hashtableGrowableTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat;
};

// 通常の create で構築したテーブルが満杯時に自動拡張せず LIMIT_EXCEEDED を返すことの確認
TEST_F(hashtableGrowableTest, ordinary_create_remains_fixed_capacity)
{
    // Arrange
    cplat_hashtable_config config = fixed_config(1);
    cplat_hashtable *ht = nullptr;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", "one", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_add = cplat_hashtable_add(
        ht, "b", "two",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 通常の満杯テーブルに 2 件目のキーを指定して cplat_hashtable_add() を呼び出す。

    // Assert
    // [確認_異常系] - 通常の create で構築した満杯テーブルへの cplat_hashtable_add() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。(自動拡張せず固定長の結果コードを維持したことの確認)
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, actual_ret_add);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// 初期設定と矛盾する自動拡張上限の指定が INVALID_ARGUMENT で拒否されることの確認
TEST_F(hashtableGrowableTest, create_rejects_invalid_growth_config)
{
    // Arrange
    cplat_hashtable_config config = fixed_config(2);
    cplat_hashtable_growth_config growth = {};
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);

    growth.max_capacity = 1;
    growth.max_value_storage_size = 10;

    // Pre-Assert

    // Act
    int actual_ret = cplat_hashtable_create_growable(
        &config, &growth,
        &ht); // [手順] - 初期値未満かつ固定長値用の上限を指定して cplat_hashtable_create_growable() を呼び出す。

    // Assert
    // [確認_異常系] - 不正な拡張設定を渡した cplat_hashtable_create_growable() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - ht が nullptr であること。(失敗時に出力ハンドルが nullptr になったことの確認)
    EXPECT_EQ(nullptr, ht);
}

