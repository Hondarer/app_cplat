#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>

#include <cstdint>
#include <cstring>

// 分割により別ディレクトリへ移った *_with_key_size 照会 API の各分岐を補う確認
TEST(hashtableQueryTestSupplement, with_key_size_queries_and_guards)
{
    // Arrange
    cplat_hashtable_config bin_cfg = {};
    bin_cfg.capacity = 8;
    bin_cfg.key_type = CPLAT_HASHTABLE_FIELD_BINARY;
    bin_cfg.key_size = 8;
    bin_cfg.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    bin_cfg.value_size = 4;
    bin_cfg.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    bin_cfg.lifetime = 5;

    cplat_hashtable_config str_cfg = bin_cfg;
    str_cfg.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;

    cplat_hashtable *ht = nullptr;
    cplat_hashtable *ht_str = nullptr;
    // [状態] - バイナリ キーのテーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&bin_cfg, nullptr, 0, nullptr, 0, &ht));
    // [状態] - 固定長文字列キーのテーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&str_cfg, nullptr, 0, nullptr, 0, &ht_str));

    const uint32_t val = 0x12345678U;
    // [状態] - キー「ab\0cd」の長さを指定して登録する。
    // [状態確認] - cplat_hashtable_add_with_key_size() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK,
              cplat_hashtable_add_with_key_size(ht, "ab\0cd", 5, &val, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));

    const void *val_ref = nullptr;
    uint32_t val_copy = 0U;
    size_t req_sz = 0U;
    uint64_t recno = 0U;
    uint64_t gen = 0U;
    cplat_utc_time ts = {};

    // Pre-Assert

    // Act
    int r_vref = cplat_hashtable_find_value_ref_with_key_size(
        ht, "ab\0cd", 5, &val_ref); // [手順] - find_value_ref_with_key_size() を呼ぶ。
    int r_vref_str = cplat_hashtable_find_value_ref_with_key_size(
        ht_str, "abc", 3, &val_ref); // [手順] - 文字列テーブルで find_value_ref_with_key_size() を呼ぶ。
    int r_vref_null = cplat_hashtable_find_value_ref_with_key_size(
        nullptr, "a", 1, &val_ref); // [手順] - NULL ハンドルで find_value_ref_with_key_size() を呼ぶ。

    int r_vcpy = cplat_hashtable_find_value_copy_with_key_size(
        ht, "ab\0cd", 5, &val_copy, sizeof(val_copy), &req_sz); // [手順] - find_value_copy_with_key_size() を呼ぶ。
    int r_vcpy_str = cplat_hashtable_find_value_copy_with_key_size(
        ht_str, "abc", 3, &val_copy, sizeof(val_copy),
        &req_sz); // [手順] - 文字列テーブルで find_value_copy_with_key_size() を呼ぶ。
    int r_vcpy_null = cplat_hashtable_find_value_copy_with_key_size(
        nullptr, "a", 1, &val_copy, sizeof(val_copy),
        &req_sz); // [手順] - NULL ハンドルで find_value_copy_with_key_size() を呼ぶ。

    int r_rec = cplat_hashtable_find_recno_with_key_size(ht, "ab\0cd", 5,
                                                         &recno); // [手順] - find_recno_with_key_size() を呼ぶ。
    int r_rec_str = cplat_hashtable_find_recno_with_key_size(
        ht_str, "abc", 3, &recno); // [手順] - 文字列テーブルで find_recno_with_key_size() を呼ぶ。
    int r_rec_null = cplat_hashtable_find_recno_with_key_size(
        nullptr, "a", 1, &recno); // [手順] - NULL ハンドルで find_recno_with_key_size() を呼ぶ。

    int r_gen = cplat_hashtable_find_generation_with_key_size(
        ht, "ab\0cd", 5, &gen); // [手順] - find_generation_with_key_size() を呼ぶ。
    int r_gen_str = cplat_hashtable_find_generation_with_key_size(
        ht_str, "abc", 3, &gen); // [手順] - 文字列テーブルで find_generation_with_key_size() を呼ぶ。
    int r_gen_null = cplat_hashtable_find_generation_with_key_size(
        nullptr, "a", 1, &gen); // [手順] - NULL ハンドルで find_generation_with_key_size() を呼ぶ。

    int r_tsv = cplat_hashtable_find_timestamp_val_with_key_size(
        ht, "ab\0cd", 5, &ts); // [手順] - find_timestamp_val_with_key_size() を呼ぶ。
    int r_tsv_str = cplat_hashtable_find_timestamp_val_with_key_size(
        ht_str, "abc", 3, &ts); // [手順] - 文字列テーブルで find_timestamp_val_with_key_size() を呼ぶ。
    int r_tsv_null = cplat_hashtable_find_timestamp_val_with_key_size(
        nullptr, "a", 1, &ts); // [手順] - NULL ハンドルで find_timestamp_val_with_key_size() を呼ぶ。

    const cplat_utc_time *timestamp = nullptr;
    // [手順] - 途中にヌル文字を含む 5 バイトのキーで時刻を参照する。
    int timestamp_result = cplat_hashtable_find_timestamp_ref_with_key_size(ht, "ab\0cd", 5, &timestamp);

    // 存在しないキー、範囲外・未定義レコードへのアクセス
    uint64_t missing_record = 0;
    int r_rec_nf = cplat_hashtable_find_recno_with_key_size(ht, "zz", 2, &missing_record);

    size_t out_sz = 0U;
    char kbuf[8] = {};
    uint32_t vbuf = 0U;
    int r_kref_oob = cplat_hashtable_get_key_ref(ht, 99, &val_ref, &out_sz);
    int r_kcpy_oob = cplat_hashtable_get_key_copy(ht, 99, kbuf, sizeof(kbuf), &out_sz);
    int r_vref_oob = cplat_hashtable_get_value_ref(ht, 99, &val_ref);
    int r_vcpy_oob = cplat_hashtable_get_value_copy(ht, 99, &vbuf, sizeof(vbuf), &out_sz);
    int st = 0;
    int r_st_oob = cplat_hashtable_get_status(ht, 99, &st);
    int r_kcpy_short = cplat_hashtable_get_key_copy(ht, recno, kbuf, 1, &out_sz);

    // Assert
    EXPECT_EQ(CPLAT_OK, timestamp_result); // [確認_正常系] - 時刻の参照に成功すること。
    EXPECT_NE(nullptr, timestamp);         // [確認_正常系] - 登録したレコードの時刻を参照できること。
    EXPECT_EQ(CPLAT_OK, r_vref);           // [確認_正常系] - find_value_ref_with_key_size() が成功すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_vref_str);  // [確認_異常系] - 文字列テーブルでは拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_vref_null); // [確認_異常系] - NULL ハンドルでは拒否されること。
    EXPECT_EQ(CPLAT_OK, r_vcpy); // [確認_正常系] - find_value_copy_with_key_size() が成功すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_vcpy_str);  // [確認_異常系] - 文字列テーブルでは拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_vcpy_null); // [確認_異常系] - NULL ハンドルでは拒否されること。
    EXPECT_EQ(CPLAT_OK, r_rec);                         // [確認_正常系] - find_recno_with_key_size() が成功すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_rec_str);   // [確認_異常系] - 文字列テーブルでは拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_rec_null);  // [確認_異常系] - NULL ハンドルでは拒否されること。
    EXPECT_EQ(CPLAT_OK, r_gen); // [確認_正常系] - find_generation_with_key_size() が成功すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_gen_str);  // [確認_異常系] - 文字列テーブルでは拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_gen_null); // [確認_異常系] - NULL ハンドルでは拒否されること。
    EXPECT_EQ(CPLAT_OK, r_tsv); // [確認_正常系] - find_timestamp_val_with_key_size() が成功すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_tsv_str);  // [確認_異常系] - 文字列テーブルでは拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_tsv_null); // [確認_異常系] - NULL ハンドルでは拒否されること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, r_rec_nf);          // [確認_異常系] - 未登録キーで NOT_FOUND を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_kref_oob); // [確認_異常系] - 範囲外の get_key_ref() を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_kcpy_oob); // [確認_異常系] - 範囲外の get_key_copy() を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_vref_oob); // [確認_異常系] - 範囲外の get_value_ref() を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_vcpy_oob); // [確認_異常系] - 範囲外の get_value_copy() を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, r_st_oob);   // [確認_異常系] - 範囲外の get_status() を拒否すること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              r_kcpy_short); // [確認_異常系] - 短いバッファーの get_key_copy() を拒否すること。

    // Cleanup
    cplat_hashtable_dispose(ht);
    cplat_hashtable_dispose(ht_str);
}

// 固定長文字列のレコードを番号で照会し、登録内容と状態別件数を取得できることの確認
TEST(hashtableQueryTestSupplement, reads_fixed_record_and_counts_slots)
{
    // Arrange
    cplat_hashtable_config config = {};
    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 8;
    config.value_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_size = 8;
    config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    config.lifetime = 5;
    cplat_hashtable *ht = nullptr;
    uint64_t record = 0;
    uint64_t generation = 0;
    int status = 0;
    char key[8] = {};
    char value[8] = {};
    const void *ref = nullptr;
    size_t key_size = 0;
    size_t value_size = 0;
    size_t used = 0;
    size_t deleted = 0;
    size_t empty = 0;
    // [状態] - テーブルを作成する。
    // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht));
    // [状態] - キー「key」を登録する。
    // [状態確認] - cplat_hashtable_add() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_add(ht, "key", "value", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE));
    // [状態] - キー「key」のレコード番号を取得する。
    // [状態確認] - cplat_hashtable_find_recno() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_find_recno(ht, "key", &record));

    // Pre-Assert

    // Act
    // [手順] - レコード番号を指定してキーをコピーし、必要なバイト数を取得する。
    int key_result = cplat_hashtable_get_key_copy(ht, record, key, sizeof(key), &key_size);
    int ref_result = cplat_hashtable_get_value_ref(ht, record, &ref); // [手順] - 値を参照する。
    // [手順] - 同じレコードの値をコピーし、必要なバイト数を取得する。
    int copy_result = cplat_hashtable_get_value_copy(ht, record, value, sizeof(value), &value_size);
    int status_result = cplat_hashtable_get_status(ht, record, &status);      // [手順] - 使用状態を取得する。
    int gen_result = cplat_hashtable_get_generation(ht, record, &generation); // [手順] - 世代番号を取得する。
    int used_result = cplat_hashtable_count(ht, &used);                       // [手順] - 使用中の件数を取得する。
    int deleted_result = cplat_hashtable_deleted_count(ht, &deleted);         // [手順] - 削除済みの件数を取得する。
    int empty_result = cplat_hashtable_empty_count(ht, &empty);               // [手順] - 空き件数を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, key_result);                       // [確認_正常系] - キーのコピーに成功すること。
    EXPECT_STREQ("key", key);                              // [確認_正常系] - キーが登録内容と一致すること。
    EXPECT_EQ(sizeof("key"), key_size);                    // [確認_正常系] - 必要サイズが終端文字を含むこと。
    EXPECT_EQ(CPLAT_OK, ref_result);                       // [確認_正常系] - 値の参照に成功すること。
    EXPECT_STREQ("value", static_cast<const char *>(ref)); // [確認_正常系] - 参照先が登録値と一致すること。
    EXPECT_EQ(CPLAT_OK, copy_result);                      // [確認_正常系] - 値のコピーに成功すること。
    EXPECT_STREQ("value", value);                          // [確認_正常系] - コピーした値が登録値と一致すること。
    EXPECT_EQ(sizeof("value"), value_size);                // [確認_正常系] - 値の必要サイズが終端文字を含むこと。
    EXPECT_EQ(CPLAT_OK, status_result);                    // [確認_正常系] - 使用状態を取得できること。
    EXPECT_EQ(1, status);                                  // [確認_正常系] - レコードが使用中であること。
    EXPECT_EQ(CPLAT_OK, gen_result);                       // [確認_正常系] - 世代番号を取得できること。
    EXPECT_GT(generation, 0U);                             // [確認_正常系] - 登録により世代番号が進むこと。
    EXPECT_EQ(CPLAT_OK, used_result);                      // [確認_正常系] - 使用件数を取得できること。
    EXPECT_EQ(1U, used);                                   // [確認_正常系] - 使用中が 1 件であること。
    EXPECT_EQ(CPLAT_OK, deleted_result);                   // [確認_正常系] - 削除済み件数を取得できること。
    EXPECT_EQ(0U, deleted);                                // [確認_正常系] - 削除済みが 0 件であること。
    EXPECT_EQ(CPLAT_OK, empty_result);                     // [確認_正常系] - 空き件数を取得できること。
    EXPECT_EQ(3U, empty);                                  // [確認_正常系] - 空きが 3 件であること。

    // Cleanup
    cplat_hashtable_dispose(ht);
}
