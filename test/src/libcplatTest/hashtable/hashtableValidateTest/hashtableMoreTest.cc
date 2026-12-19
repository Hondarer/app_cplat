#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstdint>
#include <cstring>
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

class hashtableMoreTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// cplat_hashtable_validate 内部でのメモリ確保失敗時に OUT_OF_MEMORY が返ることの確認
TEST_F(hashtableMoreTest, validate_returns_out_of_memory_when_calloc_fails)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 3);

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 3 回呼び出されること。(create の 2 回に加えて validate 用の確保が呼び出されたことの確認)
    // [Pre-Assert手順] - cplat_calloc() から 1 回目 (create の管理領域+データ領域) は製品 (prod) の処理へ委譲する。
    // [Pre-Assert手順] - cplat_calloc() から 2 回目 (create の内部管理データ) も製品 (prod) の処理へ委譲する。
    // [Pre-Assert手順] - cplat_calloc() から 3 回目は nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _)).WillOnce(DoDefault()).WillOnce(DoDefault()).WillOnce(Return(nullptr));

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret = cplat_hashtable_validate(ht); // [手順] - cplat_hashtable_validate() を呼び出す。

    // Assert
    // [確認_異常系] - 確保に失敗するときの cplat_hashtable_validate() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

