#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>

#include <cstdint>

using testing::_;
using testing::NiceMock;
using testing::Return;

// 分割により別ディレクトリへ移った clear() と自動拡張不要時の早期リターンを補う確認
TEST(hashtableGrowTestSupplement, clear_and_non_growth_update_error)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_hashtable_config config = {};
    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = 32;
    config.value_storage_size = 32;
    config.lifetime = 5;
    cplat_hashtable_growth_config growth = {};
    cplat_hashtable *ht = nullptr;
    // [状態] - 自動拡張テーブルを作成する。
    // [状態確認] - cplat_hashtable_create_growable() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create_growable(&config, &growth, &ht));
    // [状態] - キー「k1」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht, "k1", "v1", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // Pre-Assert

    // Act
    int ret_bad_rec = cplat_hashtable_update_rec(
        ht, 99, "v2"); // [手順] - 範囲外レコード番号で自動拡張テーブルの update_rec() を呼ぶ。
    int ret_clear_null = cplat_hashtable_clear(nullptr); // [手順] - nullptr で clear() を呼ぶ。
    int ret_clear = cplat_hashtable_clear(ht);           // [手順] - 格納済みテーブルで clear() を呼ぶ。
    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_utc_time_now() が 1 回呼ばれること。
    // [Pre-Assert手順] - cplat_utc_time_now() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    int ret_clear_clk = cplat_hashtable_clear(ht); // [手順] - 時計取得失敗時に clear() を呼ぶ。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              ret_bad_rec); // [確認_異常系] - 範囲外レコード番号で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, ret_clear_null); // [確認_異常系] - nullptr で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_OK, ret_clear);                        // [確認_正常系] - clear() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, ret_clear_clk); // [確認_異常系] - 時計取得失敗時に clear() が失敗を返すこと。

    // Cleanup
    cplat_hashtable_dispose(ht);
}
