#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>

#include <cstdint>

// 満杯のテーブルで値領域を拡張し、上限を超える更新を拒否することの確認
TEST(hashtableModifyTestSupplement, growable_value_storage_limit)
{
    // Arrange
    cplat_hashtable_config cfg = {};
    cfg.capacity = 2;
    cfg.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    cfg.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    cfg.key_storage_size = 16;
    cfg.value_storage_size = 16;
    cfg.lifetime = 5;

    cplat_hashtable_growth_config growth = {};
    growth.max_capacity = 8;
    growth.max_key_storage_size = 64;
    growth.max_value_storage_size = 64;

    cplat_hashtable *ht = nullptr;
    // [状態] - 自動拡張テーブルを作成する。
    // [状態確認] - cplat_hashtable_create_growable() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create_growable(&cfg, &growth, &ht));
    // [状態] - キー「k1」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht, "k1", "v1", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));
    // [状態] - キー「k2」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht, "k2", "v2", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    // Pre-Assert

    // Act
    // 容量満杯かつ値ストレージ超過の自動拡張
    int r_add = cplat_hashtable_add(
        ht, "k3", "very_long_value_string",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 満杯の自動拡張テーブルへ長い値で追加する。
    uint64_t rec = 0;
    // [確認_正常系] - 拡張後も k1 のレコード番号が取得できること。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_find_recno(ht, "k1", &rec));
    int r_upd = cplat_hashtable_update_rec(
        ht, rec,
        "another_very_long_value_string_that_needs_growth_beyond_64_bytes"); // [手順] - 上限を超える長い値で update_rec() を呼ぶ。

    // Assert
    EXPECT_EQ(CPLAT_OK, r_add);               // [確認_正常系] - 自動拡張により追加が成功すること。
    EXPECT_EQ(CPLAT_ERR_STORAGE_FULL, r_upd); // [確認_異常系] - 上限超過の update_rec() が STORAGE_FULL を返すこと。

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// 縮小時に破棄対象へ選んだ削除済みレコードを次の選択から除外することの確認
TEST(hashtableModifyTestSupplement, shrink_discards_two_distinct_deleted_records)
{
    // Arrange
    // 削除済みレコードを含む縮小 (keep != NULL の経路)
    cplat_hashtable_config fix_cfg = {};
    fix_cfg.capacity = 4;
    fix_cfg.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    fix_cfg.key_size = 8;
    fix_cfg.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    fix_cfg.value_size = 4;
    fix_cfg.lifetime = 5;
    fix_cfg.reuse_deleted = 1;
    cplat_hashtable *ht_fix = nullptr;
    // [状態] - テーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&fix_cfg, nullptr, 0, nullptr, 0, &ht_fix));
    const uint32_t v = 1U;
    // [状態] - キー「a」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht_fix, "a", &v, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));
    // [状態] - キー「b」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht_fix, "b", &v, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));
    // [状態] - キー「a」を削除する。
    // [状態確認] - cplat_hashtable_delete() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_delete(ht_fix, "a"));
    // [状態] - キー「b」を削除する。
    // [状態確認] - cplat_hashtable_delete() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_delete(ht_fix, "b"));
    // [状態] - キー「c」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht_fix, "c", &v, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));
    // [状態] - キー「c」を削除する。
    // [状態確認] - cplat_hashtable_delete() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_delete(ht_fix, "c"));
    cplat_hashtable_config shrink_cfg = fix_cfg;
    shrink_cfg.capacity = 1;

    // Pre-Assert

    // Act
    int r_shrink = cplat_hashtable_resize(ht_fix, &shrink_cfg); // [手順] - 削除済みレコードを含む縮小 resize() を呼ぶ。

    size_t deleted = 0;
    int count_result = cplat_hashtable_deleted_count(ht_fix, &deleted); // [手順] - 縮小後の削除済み件数を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, r_shrink);     // [確認_正常系] - 容量 1 への縮小が成功すること。
    EXPECT_EQ(CPLAT_OK, count_result); // [確認_正常系] - 削除済み件数を取得できること。
    EXPECT_EQ(1U, deleted);            // [確認_正常系] - 削除済みの 3 件のうち 1 件だけが残ること。

    // Cleanup
    cplat_hashtable_dispose(ht_fix);
}

// 初期のキー領域に収まらないキーを指定すると、領域が拡張されて新規登録できることの確認
TEST(hashtableModifyTestSupplement, upsert_expands_key_storage)
{
    // Arrange
    cplat_hashtable_config config = {};
    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = 8;
    config.value_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_size = 8;
    config.lifetime = 5;
    cplat_hashtable_growth_config growth = {};
    growth.max_key_storage_size = 32;
    cplat_hashtable *ht = nullptr;
    int inserted = 0;
    // [状態] - 自動拡張テーブルを作成する。
    // [状態確認] - cplat_hashtable_create_growable() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create_growable(&config, &growth, &ht));

    // Pre-Assert

    // Act
    // [手順] - 終端を含めて 9 バイトのキーを指定して upsert() を呼ぶ。
    int result = cplat_hashtable_upsert(ht, "12345678", "value", &inserted);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - キー領域を拡張して登録できること。
    EXPECT_EQ(1, inserted);      // [確認_正常系] - 新規登録として扱われること。

    // Cleanup
    cplat_hashtable_dispose(ht);
}
