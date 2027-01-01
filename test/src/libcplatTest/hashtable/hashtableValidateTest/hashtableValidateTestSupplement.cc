#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include "hashtable_inject.h"

#include <cstdint>
#include <cstring>

// 分割により別ディレクトリへ移った可変長・バイナリ・削除済みレコードの validate() 経路を補う確認
TEST(hashtableValidateTestSupplement, validates_deleted_binary_and_variable_fields)
{
    // Arrange
    cplat_hashtable_config bin_cfg = {};
    bin_cfg.capacity = 4;
    bin_cfg.key_type = CPLAT_HASHTABLE_FIELD_BINARY;
    bin_cfg.key_size = 8;
    bin_cfg.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    bin_cfg.value_size = 4;
    bin_cfg.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    bin_cfg.lifetime = 5;

    cplat_hashtable *ht_bin = nullptr;

    // [状態] - バイナリ キーのテーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&bin_cfg, nullptr, 0, nullptr, 0, &ht_bin));
    const uint32_t v = 7U;

    // [状態] - キー「abc」の長さを指定して登録する。
    // [状態確認] - cplat_hashtable_add_with_key_size() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add_with_key_size(ht_bin, "abc", 3, &v, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // [状態] - キー「def」の長さを指定して登録する。
    // [状態確認] - cplat_hashtable_add_with_key_size() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add_with_key_size(ht_bin, "def", 3, &v, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // [状態] - キー「def」の長さを指定して削除する。
    // [状態確認] - cplat_hashtable_delete_with_key_size() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_delete_with_key_size(ht_bin, "def", 3));

    cplat_hashtable_config var_cfg = {};
    var_cfg.capacity = 4;
    var_cfg.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    var_cfg.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    var_cfg.key_storage_size = 32;
    var_cfg.value_storage_size = 32;
    var_cfg.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE;
    var_cfg.lifetime = 5;

    cplat_hashtable *ht_var = nullptr;

    // [状態] - 可変長文字列のテーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&var_cfg, nullptr, 0, nullptr, 0, &ht_var));

    // [状態] - キー「k1」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht_var, "k1", "v1", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // [状態] - キー「k2」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht_var, "k2", "v2", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // [状態] - キー「k2」を削除する。
    // [状態確認] - cplat_hashtable_delete() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_delete(ht_var, "k2"));

    // Pre-Assert

    // Act
    int ret_bin_ok = cplat_hashtable_validate(ht_bin); // [手順] - 削除済みを含むバイナリ キー テーブルを検証する。
    int ret_var_ok = cplat_hashtable_validate(ht_var); // [手順] - 削除済みを含む可変長キー/値テーブルを検証する。

    // Assert
    EXPECT_EQ(CPLAT_OK, ret_bin_ok); // [確認_正常系] - 正常なバイナリ キー テーブルの検証が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, ret_var_ok); // [確認_正常系] - 正常な可変長テーブルの検証が CPLAT_OK を返すこと。

    // Cleanup
    cplat_hashtable_dispose(ht_bin);
    cplat_hashtable_dispose(ht_var);
}

// 固定長文字列の末尾に終端文字がある値を正常と判定することの確認
TEST(hashtableValidateTestSupplement, accepts_terminated_fixed_value)
{
    // Arrange
    cplat_hashtable_config config = {};
    config.capacity = 2;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 4;
    config.value_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_size = 4;
    config.lifetime = 5;
    cplat_hashtable *ht = nullptr;

    // [状態] - テーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht));

    // [状態] - キー「k」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht, "k", "abc", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // Pre-Assert

    // Act
    int result = cplat_hashtable_validate(ht); // [手順] - 固定長文字列の値を格納したテーブルを検証する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 終端を含めて 4 バイトの値が検証に通ること。

    // Cleanup
    cplat_hashtable_dispose(ht);
}
