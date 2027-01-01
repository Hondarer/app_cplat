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

void fill_value(std::vector<unsigned char> *buf, const char *text)
{
    buf->assign(buf->size(), 0);

    if (text != nullptr)
    {
        std::memcpy(buf->data(), text, std::strlen(text));
    }
}

void set_timestamp(cplat_utc_time *ts, time_t sec, int64_t nsec)
{
    ts->tv_sec = sec;
    ts->tv_nsec = nsec;
}

} // namespace

class hashtableTimestampTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    time_t next_sec_ = 1000;

    // [サブ手順 名前=hashtableTimestampTest.SetUp]
    void SetUp() override
    {
        ON_CALL(mock_cplat_, cplat_utc_time_now(_))
            .WillByDefault(
                [this](cplat_utc_time *ts)
                {
                    set_timestamp(ts, next_sec_, 0);
                    next_sec_ += 10;
                    return CPLAT_OK;
                }); // [状態] - cplat_utc_time_now() が呼び出された際に 10 秒ずつ進む時刻を返すようにモックを設定する。
    }

    // [サブ手順終了]
};

// 空スロットおよび完全削除・パージ後のスロットのタイムスタンプ取得が NOT_FOUND を返すことの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, empty_slot_time_is_not_found_and_zeroed)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time ts = {};
    ts.tv_sec = 9;
    cplat_utc_time insert_timestamp = {};
    set_timestamp(&insert_timestamp, 50, 0);

    fill_config(&config, 2, 8, 8, 2, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 削除で直ちに空へ戻る設定を用意する。
    fill_value(&value, "gone");

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);

    // [手順] - 空のレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    int actual_ret_empty = cplat_hashtable_get_timestamp_val(ht, 1, &ts);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);

    // [手順] - lifetime 2 の状態でキーを指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_delete = cplat_hashtable_delete(ht, "a");

    // [手順] - 空へ戻したレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    int actual_ret_after = cplat_hashtable_get_timestamp_val(ht, 1, &ts);
    int actual_ret_insert = cplat_hashtable_insert_direct(ht, 1, "b", 1, value.data(), &insert_timestamp, 1);
    int actual_ret_direct_time = cplat_hashtable_get_timestamp_val(ht, 1, &ts);
    (void)cplat_hashtable_delete(ht, "b");
    (void)cplat_hashtable_insert_direct(ht, 2, "c", 3, value.data(), &insert_timestamp, 2);

    // [手順] - 削除済みのレコードがある状態で cplat_hashtable_purge_deleted() を呼び出す。
    int actual_ret_purge = cplat_hashtable_purge_deleted(ht);
    int actual_ret_purged = cplat_hashtable_get_timestamp_val(ht, 2, &ts);

    // Assert
    // [確認_異常系] - 空スロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_empty);

    // [確認_正常系] - 直ちに空へ戻る cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_delete);

    // [確認_異常系] - 空へ戻したスロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_after);

    // [確認_正常系] - cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_insert);

    // [確認_正常系] - 直接挿入したスロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_direct_time);

    // [確認_正常系] - ts.tv_sec が 50 であること。(cplat_hashtable_insert_direct() が渡した時刻を保持したことの確認)
    EXPECT_EQ(50, ts.tv_sec);

    // [確認_正常系] - cplat_hashtable_purge_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_purge);

    // [確認_異常系] - 回収後のスロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_purged);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// タイムスタンプ取得 API 群に不正な引数や範囲外キーを渡した場合のエラー返却の確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, accessors_reject_invalid_arguments)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    cplat_utc_time ts = {};
    const cplat_utc_time *ref = nullptr;
    std::vector<unsigned char> value(8, 0);
    char too_long[16];

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。
    fill_value(&value, "a");
    std::memset(too_long, 'x', sizeof(too_long)); // [状態] - NUL が無いキーを用意する。

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_get_null_ht = cplat_hashtable_get_timestamp_ref(nullptr, 1, &ref);
    int actual_ret_get_null_out = cplat_hashtable_get_timestamp_ref(ht, 1, nullptr);
    int actual_ret_get_rec0 = cplat_hashtable_get_timestamp_val(ht, 0, &ts);
    int actual_ret_get_rec_hi = cplat_hashtable_get_timestamp_val(ht, 3, &ts);
    int actual_ret_get_val_null = cplat_hashtable_get_timestamp_val(ht, 1, nullptr);
    int actual_ret_find_null_ht = cplat_hashtable_find_timestamp_ref(nullptr, "a", &ref);
    int actual_ret_find_null_key = cplat_hashtable_find_timestamp_ref(ht, nullptr, &ref);
    int actual_ret_find_null_out = cplat_hashtable_find_timestamp_ref(ht, "a", nullptr);
    int actual_ret_find_long = cplat_hashtable_find_timestamp_val(ht, too_long, &ts);
    int actual_ret_find_val_null = cplat_hashtable_find_timestamp_val(ht, "a", nullptr);
    int actual_ret_find_missing = cplat_hashtable_find_timestamp_val(ht, "b", &ts);

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_null_ht);

    // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_null_out);

    // [確認_異常系] - レコード番号 0 を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_rec0);

    // [確認_異常系] - 範囲外のレコード番号を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_rec_hi);

    // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_val_null);

    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_ht);

    // [確認_異常系] - key に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_key);

    // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_out);

    // [確認_異常系] - 長すぎるキーを渡した cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_find_long);

    // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_val_null);

    // [確認_異常系] - 無いキーに対する cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_find_missing);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// テーブル全体のタイムスタンプがコンテンツの変更操作や直接挿入に追従して更新されることの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, table_timestamp_tracks_content_changes)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time table = {};
    cplat_utc_time older = {};
    cplat_utc_time newer = {};
    const cplat_utc_time *table_ref = nullptr;

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - lifetime 5 の設定を用意する。
    fill_value(&value, "v");
    set_timestamp(&older, 50, 0);
    set_timestamp(&newer, 2000, 0);

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);

    // [手順] - 構築直後の状態で cplat_hashtable_get_table_timestamp_val() を呼び出す。
    int actual_ret_create = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t created_sec = table.tv_sec;
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_delete(ht, "a");

    // [手順] - 削除後の状態で cplat_hashtable_get_table_timestamp_val() を呼び出す。
    (void)cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_delete = table.tv_sec;
    int actual_ret_push = cplat_hashtable_push_deleted(ht); // [手順] - cplat_hashtable_push_deleted() を呼び出す。
    int actual_ret_after_push = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_push = table.tv_sec;

    // [手順] - 削除済みのレコードがある状態で cplat_hashtable_purge_deleted() を呼び出す。
    int actual_ret_purge = cplat_hashtable_purge_deleted(ht);
    int actual_ret_after_purge = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_purge = table.tv_sec;
    int actual_ret_old = cplat_hashtable_insert_direct(ht, 1, "b", 1, value.data(), &older, 1);
    int actual_ret_after_old = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_old = table.tv_sec;
    int actual_ret_new = cplat_hashtable_insert_direct(ht, 2, "c", 1, value.data(), &newer, 2);
    int actual_ret_after_new = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_new = table.tv_sec;
    int actual_ret_ref = cplat_hashtable_get_table_timestamp_ref(ht, &table_ref);
    time_t ref_sec = (table_ref == nullptr) ? 0 : table_ref->tv_sec;
    int actual_ret_clear = cplat_hashtable_clear(ht); // [手順] - cplat_hashtable_clear() を呼び出す。
    int actual_ret_after_clear = cplat_hashtable_get_table_timestamp_val(ht, &table);
    int actual_ret_null_ht = cplat_hashtable_get_table_timestamp_ref(nullptr, &table_ref);
    int actual_ret_null_out = cplat_hashtable_get_table_timestamp_ref(ht, nullptr);
    int actual_ret_val_null = cplat_hashtable_get_table_timestamp_val(ht, nullptr);
    int actual_ret_val_null_ht = cplat_hashtable_get_table_timestamp_val(nullptr, &table);

    // Assert
    // [確認_正常系] - 構築直後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);

    // [確認_正常系] - created_sec が 0 であること。(構築直後のテーブル時刻が 0 であることの確認)
    EXPECT_EQ(0, created_sec);

    // [確認_正常系] - cplat_hashtable_push_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_push);

    // [確認_正常系] - 加齢後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_after_push);

    // [確認_正常系] - after_push が after_delete と一致すること。(加齢ではテーブル時刻が変わらないことの確認)
    EXPECT_EQ(after_delete, after_push);

    // [確認_正常系] - cplat_hashtable_purge_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_purge);

    // [確認_正常系] - 回収後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_after_purge);

    // [確認_正常系] - after_purge が after_delete と一致すること。(回収ではテーブル時刻が変わらないことの確認)
    EXPECT_EQ(after_delete, after_purge);

    // [確認_正常系] - 古い時刻を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_old);

    // [確認_正常系] - 古い時刻の書き込み後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_after_old);

    // [確認_正常系] - after_old が after_delete と一致すること。(古い時刻ではテーブル時刻が進まないことの確認)
    EXPECT_EQ(after_delete, after_old);

    // [確認_正常系] - 新しい時刻を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_new);

    // [確認_正常系] - 新しい時刻の書き込み後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_after_new);

    // [確認_正常系] - after_new が 2000 であること。(新しい時刻でテーブル時刻が進んだことの確認)
    EXPECT_EQ(2000, after_new);

    // [確認_正常系] - cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_ref);

    // [確認_正常系] - ref_sec が 2000 であること。(参照の秒がテーブル時刻と一致することの確認)
    EXPECT_EQ(2000, ref_sec);
    EXPECT_EQ(CPLAT_OK, actual_ret_clear); // [確認_正常系] - cplat_hashtable_clear() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - clear 後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_after_clear);

    // [確認_正常系] - table.tv_sec が 1020 であること。(clear でテーブル時刻が進んだことの確認)
    EXPECT_EQ(1020, table.tv_sec);

    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ht);

    // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_out);

    // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_val_null);

    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_val_null_ht);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// テーブル粒度設定時にレコード単位のタイムスタンプ API が UNSUPPORTED を返すことの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, scope_table_record_timestamp_apis_are_unsupported)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable_config read_config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time ts = {};
    cplat_utc_time table = {};
    const cplat_utc_time *ref = nullptr;
    const cplat_utc_time *table_ref = nullptr;

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE; // [状態] - テーブル横断のみの粒度にする。
    fill_value(&value, "v");

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_get_ref = cplat_hashtable_get_timestamp_ref(ht, 1, &ref);
    int actual_ret_get_val = cplat_hashtable_get_timestamp_val(ht, 1, &ts);
    int actual_ret_find_ref = cplat_hashtable_find_timestamp_ref(ht, "a", &ref);
    int actual_ret_find_val = cplat_hashtable_find_timestamp_val(ht, "a", &ts);
    int actual_ret_get_null_ht = cplat_hashtable_get_timestamp_ref(nullptr, 1, &ref);
    int actual_ret_get_null_out = cplat_hashtable_get_timestamp_ref(ht, 1, nullptr);
    int actual_ret_get_val_null = cplat_hashtable_get_timestamp_val(ht, 1, nullptr);
    int actual_ret_find_null_ht = cplat_hashtable_find_timestamp_ref(nullptr, "a", &ref);
    int actual_ret_find_null_key = cplat_hashtable_find_timestamp_ref(ht, nullptr, &ref);
    int actual_ret_find_null_out = cplat_hashtable_find_timestamp_ref(ht, "a", nullptr);
    int actual_ret_find_val_null = cplat_hashtable_find_timestamp_val(ht, "a", nullptr);
    int actual_ret_table_ref = cplat_hashtable_get_table_timestamp_ref(ht, &table_ref);
    int actual_ret_table_val = cplat_hashtable_get_table_timestamp_val(ht, &table);
    int actual_ret_config = cplat_hashtable_get_config_val(ht, &read_config);

    // Assert
    // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret_get_ref);

    // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret_get_val);

    // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret_find_ref);

    // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret_find_val);

    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(CPLAT_ERR_UNSUPPORTED より引数検査が優先されたことの確認)
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_null_ht);

    // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(CPLAT_ERR_UNSUPPORTED より引数検査が優先されたことの確認)
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_null_out);

    // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(CPLAT_ERR_UNSUPPORTED より引数検査が優先されたことの確認)
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_val_null);

    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_ht);

    // [確認_異常系] - key に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_key);

    // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_out);

    // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_val_null);

    // [確認_正常系] - SCOPE_TABLE での cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_table_ref);

    // [確認_正常系] - SCOPE_TABLE での cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_table_val);

    // [確認_正常系] - table.tv_sec が 1000 であること。(add でテーブル時刻が進んだことの確認)
    EXPECT_EQ(1000, table.tv_sec);

    // [確認_正常系] - cplat_hashtable_get_config_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_config);

    // [確認_正常系] - read_config.timestamp_scope が CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE であること。(構築時の粒度が設定へ残ったことの確認)
    EXPECT_EQ(CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE, read_config.timestamp_scope);

    // Cleanup
    cplat_hashtable_dispose(ht);
}
