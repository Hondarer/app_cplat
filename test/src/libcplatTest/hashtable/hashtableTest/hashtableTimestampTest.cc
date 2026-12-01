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

/* hashtable.c の hash_key と同じ djb2。同一バケットの別キーを用意するために使う。 */
size_t hash_string_mod(const char *key, size_t capacity)
{
    uint64_t hash = 5381;
    const unsigned char *p = reinterpret_cast<const unsigned char *>(key);
    int c = 0;

    while ((c = *p++) != 0)
    {
        hash = ((hash << 5) + hash) + static_cast<uint64_t>(c);
    }
    return static_cast<size_t>(hash) % capacity;
}

const char *find_colliding_key(const char *base, size_t capacity)
{
    static const char *const candidates[] = {"b", "c", "d", "e", "f", "g", "h", "i", "j", "k", nullptr};
    const size_t target = hash_string_mod(base, capacity);
    size_t i = 0;

    for (i = 0; candidates[i] != nullptr; ++i)
    {
        if ((std::strcmp(candidates[i], base) != 0) && (hash_string_mod(candidates[i], capacity) == target))
        {
            return candidates[i];
        }
    }
    return nullptr;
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

// add/update/delete 操作時に実時刻が正しくタイムスタンプに記録されることの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, add_update_delete_stamp_realtime)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time added = {};
    cplat_utc_time added_copy = {};
    cplat_utc_time walked = {};
    cplat_utc_time updated = {};
    cplat_utc_time deleted = {};
    const cplat_utc_time *added_ref = nullptr;
    const char *peer = nullptr;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - lifetime 5 の設定を用意する。
    fill_value(&value, "v1");
    peer = find_colliding_key("a", 4); // [状態] - "a" と同じバケットの別キーを探す。

    ASSERT_NE(nullptr, peer); // [状態確認] - find_colliding_key() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    int actual_ret_add = cplat_hashtable_add(
        ht, "a", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - キーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_add_time = cplat_hashtable_get_timestamp_val(
        ht, 1, &added); // [手順] - 追加したレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    cplat_utc_time table_added = {};
    int actual_ret_table_add = cplat_hashtable_get_table_timestamp_val(
        ht, &table_added); // [手順] - cplat_hashtable_get_table_timestamp_val() を呼び出す。
    int actual_ret_find_ref = cplat_hashtable_find_timestamp_ref(
        ht, "a", &added_ref); // [手順] - キーを指定して cplat_hashtable_find_timestamp_ref() を呼び出す。
    int actual_ret_find_val = cplat_hashtable_find_timestamp_val(
        ht, "a", &added_copy); // [手順] - キーを指定して cplat_hashtable_find_timestamp_val() を呼び出す。
    time_t added_ref_sec = (added_ref == nullptr) ? 0 : added_ref->tv_sec;
    (void)cplat_hashtable_add(
        ht, peer, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 同一バケットの別キーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_walk = cplat_hashtable_find_timestamp_val(
        ht, "a",
        &walked); // [手順] - チェーン先頭ではないキーを指定して cplat_hashtable_find_timestamp_val() を呼び出す。
    fill_value(&value, "v2");
    int actual_ret_update =
        cplat_hashtable_update(ht, "a", value.data()); // [手順] - 値を指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_update_time = cplat_hashtable_get_timestamp_val(
        ht, 1, &updated); // [手順] - 更新したレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    cplat_utc_time table_updated = {};
    int actual_ret_table_update = cplat_hashtable_get_table_timestamp_val(ht, &table_updated);
    int actual_ret_delete =
        cplat_hashtable_delete(ht, "a"); // [手順] - キーを指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_deleted_time = cplat_hashtable_get_timestamp_val(
        ht, 1, &deleted); // [手順] - 削除したレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    cplat_utc_time table_deleted = {};
    int actual_ret_table_delete = cplat_hashtable_get_table_timestamp_val(ht, &table_deleted);
    int actual_ret_find_deleted = cplat_hashtable_find_timestamp_val(
        ht, "a", &added); // [手順] - 削除済みキーを指定して cplat_hashtable_find_timestamp_val() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_add); // [確認_正常系] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_add_time); // [確認_正常系] - 追加後の cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1000,
        added.tv_sec); // [確認_正常系] - added.tv_sec が 1000 であること。(追加時刻が最初の実時刻であることの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_table_add); // [確認_正常系] - 追加後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1000,
        table_added
            .tv_sec); // [確認_正常系] - table_added.tv_sec が 1000 であること。(テーブル時刻が追加時刻と一致することの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_find_ref); // [確認_正常系] - cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1000,
        added_ref_sec); // [確認_正常系] - added_ref_sec が 1000 であること。(参照の秒が追加時刻と一致することの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_find_val); // [確認_正常系] - cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1000,
        added_copy
            .tv_sec); // [確認_正常系] - added_copy.tv_sec が 1000 であること。(複製の秒が追加時刻と一致することの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_walk); // [確認_正常系] - チェーンを辿ったときの cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1000,
        walked
            .tv_sec); // [確認_正常系] - walked.tv_sec が 1000 であること。(チェーン走査後も追加時刻が保たれることの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_update); // [確認_正常系] - cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_update_time); // [確認_正常系] - 更新後の cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1020,
              updated.tv_sec); // [確認_正常系] - updated.tv_sec が 1020 であること。(更新で時刻が進んだことの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_table_update); // [確認_正常系] - 更新後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1020,
        table_updated
            .tv_sec); // [確認_正常系] - table_updated.tv_sec が 1020 であること。(テーブル時刻が更新時刻と一致することの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_delete); // [確認_正常系] - cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_deleted_time); // [確認_正常系] - 削除済みに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1030,
        deleted.tv_sec); // [確認_正常系] - deleted.tv_sec が 1030 であること。(削除時刻が更新されていることの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_table_delete); // [確認_正常系] - 削除後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1030,
        table_deleted
            .tv_sec); // [確認_正常系] - table_deleted.tv_sec が 1030 であること。(テーブル時刻が削除時刻と一致することの確認)
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        actual_ret_find_deleted); // [確認_異常系] - 削除済みキーに対する cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// CPLAT_HASHTABLE_ADD_DELETED_REVIVE による復活時に既存の値が維持されタイムスタンプが更新されることの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, add_revive_keeps_previous_value_and_stamps)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    const void *found = nullptr;
    std::string found_text;
    cplat_utc_time before_revive = {};
    cplat_utc_time after_revive = {};
    cplat_utc_time table_before = {};
    cplat_utc_time table_after = {};
    size_t in_use = 0;
    size_t deleted = 0;

    fill_config(&config, 2, 8, 8, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - lifetime 5 の設定を用意する (削除済みが残る)。
    fill_value(&value, "old");

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(
        ht, "a", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 元の値を指定して cplat_hashtable_add() を呼び出す。
    (void)cplat_hashtable_delete(
        ht,
        "a"); // [手順] - lifetime 5 のため削除済みのまま残る状態で、キーを指定して cplat_hashtable_delete() を呼び出す。
    (void)cplat_hashtable_get_timestamp_val(
        ht, 1,
        &before_revive); // [手順] - 削除直後のレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    (void)cplat_hashtable_get_table_timestamp_val(
        ht, &table_before);    // [手順] - 削除直後の状態で cplat_hashtable_get_table_timestamp_val() を呼び出す。
    fill_value(&value, "new"); // [状態] - REVIVE では無視されるはずの新しい値を用意する。
    int actual_ret_revive = cplat_hashtable_add(
        ht, "a", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_REVIVE); // [手順] - REVIVE を指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(
        ht, "a", &found); // [手順] - キーを指定して cplat_hashtable_find_value_ref() を呼び出す。
    found_text = (found == nullptr) ? "" : static_cast<const char *>(found);
    (void)cplat_hashtable_get_timestamp_val(
        ht, 1,
        &after_revive); // [手順] - 復活後のレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    (void)cplat_hashtable_get_table_timestamp_val(
        ht, &table_after); // [手順] - 復活後の状態で cplat_hashtable_get_table_timestamp_val() を呼び出す。
    int actual_ret_counts = cplat_hashtable_count_status(
        ht, &in_use, &deleted, nullptr); // [手順] - cplat_hashtable_count_status() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_revive); // [確認_正常系] - REVIVE を指定した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_find); // [確認_正常系] - 復活後の cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        "old",
        found_text); // [確認_正常系] - found_text が "old" であること。(復活した値が削除前のままで、new は無視されたことの確認)
    EXPECT_LT(
        before_revive.tv_sec,
        after_revive
            .tv_sec); // [確認_正常系] - before_revive.tv_sec が after_revive.tv_sec より小さいこと。(REVIVE でもレコード時刻が進んだことの確認)
    EXPECT_LT(
        table_before.tv_sec,
        table_after
            .tv_sec); // [確認_正常系] - table_before.tv_sec が table_after.tv_sec より小さいこと。(REVIVE でもテーブル時刻が進んだことの確認)
    EXPECT_EQ(CPLAT_OK,
              actual_ret_counts); // [確認_正常系] - cplat_hashtable_count_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1u, in_use);        // [確認_正常系] - in_use が 1 であること。(復活により実装中が 1 件に戻ったことの確認)
    EXPECT_EQ(0u, deleted); // [確認_正常系] - deleted が 0 であること。(復活により削除済みが 0 件に戻ったことの確認)

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// cplat_hashtable_push_deleted による削除済みレコード加齢ではタイムスタンプが更新されないことの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, push_deleted_does_not_stamp)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time before = {};
    cplat_utc_time after = {};

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - lifetime 5 の設定を用意する。
    fill_value(&value, "keep");

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_delete(ht, "a");
    (void)cplat_hashtable_get_timestamp_val(
        ht, 1, &before); // [手順] - 加齢前のレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    int actual_ret_push = cplat_hashtable_push_deleted(ht); // [手順] - cplat_hashtable_push_deleted() を呼び出す。
    int actual_ret_after = cplat_hashtable_get_timestamp_val(
        ht, 1, &after); // [手順] - 加齢後のレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    int actual_ret_status = 0;
    int status = -1;
    actual_ret_status = cplat_hashtable_get_status(ht, 1, &status);

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret_push); // [確認_正常系] - cplat_hashtable_push_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after); // [確認_正常系] - 加齢後の cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        before.tv_sec,
        after
            .tv_sec); // [確認_正常系] - after.tv_sec が before.tv_sec と一致すること。(加齢では時刻が変わらないことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_status);
    // [確認_正常系] - cplat_hashtable_get_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(3, status); // [確認_正常系] - status が 3 であること。(加齢で status が 3 になったことの確認)

    // Cleanup
    cplat_hashtable_dispose(ht);
}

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
    int actual_ret_empty = cplat_hashtable_get_timestamp_val(
        ht, 1, &ts); // [手順] - 空のレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_delete = cplat_hashtable_delete(
        ht, "a"); // [手順] - lifetime 2 の状態でキーを指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_after = cplat_hashtable_get_timestamp_val(
        ht, 1, &ts); // [手順] - 空へ戻したレコード 1 を指定して cplat_hashtable_get_timestamp_val() を呼び出す。
    int actual_ret_insert = cplat_hashtable_insert_direct(ht, 1, "b", 1, value.data(), &insert_timestamp, 1);
    int actual_ret_direct_time = cplat_hashtable_get_timestamp_val(ht, 1, &ts);
    (void)cplat_hashtable_delete(ht, "b");
    (void)cplat_hashtable_insert_direct(ht, 2, "c", 3, value.data(), &insert_timestamp, 2);
    int actual_ret_purge = cplat_hashtable_purge_deleted(
        ht); // [手順] - 削除済みのレコードがある状態で cplat_hashtable_purge_deleted() を呼び出す。
    int actual_ret_purged = cplat_hashtable_get_timestamp_val(ht, 2, &ts);

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        actual_ret_empty); // [確認_異常系] - 空スロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_delete); // [確認_正常系] - 直ちに空へ戻る cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        actual_ret_after); // [確認_異常系] - 空へ戻したスロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_OK,
              actual_ret_insert); // [確認_正常系] - cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_direct_time); // [確認_正常系] - 直接挿入したスロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        50,
        ts.tv_sec); // [確認_正常系] - ts.tv_sec が 50 であること。(cplat_hashtable_insert_direct() が渡した時刻を保持したことの確認)
    EXPECT_EQ(CPLAT_OK,
              actual_ret_purge); // [確認_正常系] - cplat_hashtable_purge_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        actual_ret_purged); // [確認_異常系] - 回収後のスロットに対する cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。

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
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_null_ht); // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_null_out); // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_rec0); // [確認_異常系] - レコード番号 0 を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_rec_hi); // [確認_異常系] - 範囲外のレコード番号を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_val_null); // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_null_ht); // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_null_key); // [確認_異常系] - key に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_null_out); // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_RANGE,
        actual_ret_find_long); // [確認_異常系] - 長すぎるキーを渡した cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_val_null); // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        actual_ret_find_missing); // [確認_異常系] - 無いキーに対する cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_NOT_FOUND であること。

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
    int actual_ret_create = cplat_hashtable_get_table_timestamp_val(
        ht, &table); // [手順] - 構築直後の状態で cplat_hashtable_get_table_timestamp_val() を呼び出す。
    time_t created_sec = table.tv_sec;
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_delete(ht, "a");
    (void)cplat_hashtable_get_table_timestamp_val(
        ht, &table); // [手順] - 削除後の状態で cplat_hashtable_get_table_timestamp_val() を呼び出す。
    time_t after_delete = table.tv_sec;
    int actual_ret_push = cplat_hashtable_push_deleted(ht); // [手順] - cplat_hashtable_push_deleted() を呼び出す。
    int actual_ret_after_push = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_push = table.tv_sec;
    int actual_ret_purge = cplat_hashtable_purge_deleted(
        ht); // [手順] - 削除済みのレコードがある状態で cplat_hashtable_purge_deleted() を呼び出す。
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
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_create); // [確認_正常系] - 構築直後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        0, created_sec); // [確認_正常系] - created_sec が 0 であること。(構築直後のテーブル時刻が 0 であることの確認)
    EXPECT_EQ(CPLAT_OK,
              actual_ret_push); // [確認_正常系] - cplat_hashtable_push_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_push); // [確認_正常系] - 加齢後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        after_delete,
        after_push); // [確認_正常系] - after_push が after_delete と一致すること。(加齢ではテーブル時刻が変わらないことの確認)
    EXPECT_EQ(CPLAT_OK,
              actual_ret_purge); // [確認_正常系] - cplat_hashtable_purge_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_purge); // [確認_正常系] - 回収後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        after_delete,
        after_purge); // [確認_正常系] - after_purge が after_delete と一致すること。(回収ではテーブル時刻が変わらないことの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_old); // [確認_正常系] - 古い時刻を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_old); // [確認_正常系] - 古い時刻の書き込み後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        after_delete,
        after_old); // [確認_正常系] - after_old が after_delete と一致すること。(古い時刻ではテーブル時刻が進まないことの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_new); // [確認_正常系] - 新しい時刻を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_new); // [確認_正常系] - 新しい時刻の書き込み後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(2000,
              after_new); // [確認_正常系] - after_new が 2000 であること。(新しい時刻でテーブル時刻が進んだことの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_ref); // [確認_正常系] - cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(2000,
              ref_sec); // [確認_正常系] - ref_sec が 2000 であること。(参照の秒がテーブル時刻と一致することの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_clear); // [確認_正常系] - cplat_hashtable_clear() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_clear); // [確認_正常系] - clear 後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1020,
        table.tv_sec); // [確認_正常系] - table.tv_sec が 1020 であること。(clear でテーブル時刻が進んだことの確認)
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_ht); // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_out); // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_val_null); // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_val_null_ht); // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。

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
    EXPECT_EQ(
        CPLAT_ERR_UNSUPPORTED,
        actual_ret_get_ref); // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(
        CPLAT_ERR_UNSUPPORTED,
        actual_ret_get_val); // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(
        CPLAT_ERR_UNSUPPORTED,
        actual_ret_find_ref); // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(
        CPLAT_ERR_UNSUPPORTED,
        actual_ret_find_val); // [確認_異常系] - SCOPE_TABLE での cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_null_ht); // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(CPLAT_ERR_UNSUPPORTED より引数検査が優先されたことの確認)
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_null_out); // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_get_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(CPLAT_ERR_UNSUPPORTED より引数検査が優先されたことの確認)
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_get_val_null); // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_get_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。(CPLAT_ERR_UNSUPPORTED より引数検査が優先されたことの確認)
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_null_ht); // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_null_key); // [確認_異常系] - key に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_null_out); // [確認_異常系] - 出力に nullptr を渡した cplat_hashtable_find_timestamp_ref() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_find_val_null); // [確認_異常系] - 複製先に nullptr を渡した cplat_hashtable_find_timestamp_val() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_table_ref); // [確認_正常系] - SCOPE_TABLE での cplat_hashtable_get_table_timestamp_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_table_val); // [確認_正常系] - SCOPE_TABLE での cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1000,
              table.tv_sec); // [確認_正常系] - table.tv_sec が 1000 であること。(add でテーブル時刻が進んだことの確認)
    EXPECT_EQ(CPLAT_OK,
              actual_ret_config); // [確認_正常系] - cplat_hashtable_get_config_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE,
        read_config
            .timestamp_scope); // [確認_正常系] - read_config.timestamp_scope が CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE であること。(構築時の粒度が設定へ残ったことの確認)

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// テーブル粒度設定における insert_direct の引数制約およびテーブル タイムスタンプの挙動の確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, scope_table_insert_direct_and_table_timestamp)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time supplied = {};
    cplat_utc_time table = {};

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE; // [状態] - テーブル横断のみの粒度にする。
    fill_value(&value, "v");
    set_timestamp(&supplied, 50, 0);

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    int actual_ret_add = cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_add = table.tv_sec;
    int actual_ret_update = cplat_hashtable_update(ht, "a", value.data());
    (void)cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_update = table.tv_sec;
    int actual_ret_delete = cplat_hashtable_delete(ht, "a");
    (void)cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_delete = table.tv_sec;
    int actual_ret_nonnull = cplat_hashtable_insert_direct(
        ht, 2, "b", 1, value.data(), &supplied,
        0); // [手順] - SCOPE_TABLE で時刻を指定して cplat_hashtable_insert_direct() を呼び出す。
    int actual_ret_null = cplat_hashtable_insert_direct(
        ht, 2, "b", 1, value.data(), nullptr,
        0); // [手順] - SCOPE_TABLE で時刻を省略して cplat_hashtable_insert_direct() を呼び出す。
    int actual_ret_after_direct = cplat_hashtable_get_table_timestamp_val(ht, &table);
    time_t after_direct = table.tv_sec;
    int actual_ret_clear = cplat_hashtable_clear(ht);
    int actual_ret_after_clear = cplat_hashtable_get_table_timestamp_val(ht, &table);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_add); // [確認_正常系] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1000, after_add); // [確認_正常系] - after_add が 1000 であること。(add でテーブル時刻が進んだことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_update); // [確認_正常系] - cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1010,
        after_update); // [確認_正常系] - after_update が 1010 であること。(update でテーブル時刻が進んだことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_delete); // [確認_正常系] - cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1020,
        after_delete); // [確認_正常系] - after_delete が 1020 であること。(delete でテーブル時刻が進んだことの確認)
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_nonnull); // [確認_異常系] - SCOPE_TABLE で時刻を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_null); // [確認_正常系] - SCOPE_TABLE で時刻を省略した cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_direct); // [確認_正常系] - insert_direct 後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        after_delete,
        after_direct); // [確認_正常系] - after_direct が after_delete と一致すること。(SCOPE_TABLE の insert_direct ではテーブル時刻が進まないことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_clear); // [確認_正常系] - cplat_hashtable_clear() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_after_clear); // [確認_正常系] - clear 後の cplat_hashtable_get_table_timestamp_val() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        1030,
        table.tv_sec); // [確認_正常系] - table.tv_sec が 1030 であること。(clear でテーブル時刻が進んだことの確認)

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// 時刻取得失敗による変更操作が管理領域とデータ領域を更新しないことの確認
// [サブ手順参照 名前=hashtableTimestampTest.SetUp]
TEST_F(hashtableTimestampTest, clock_failure_keeps_table_image_unchanged)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    const unsigned char value[8] = {1};
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                               &ht)); // [状態] - テーブルを生成する。
    // [状態確認] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_hashtable_add(ht, "a", value,
                                  CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE)); // [状態] - 初期レコードを登録する。
    // [状態確認] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    const void *management = nullptr;
    const void *data = nullptr;
    size_t management_size = 0;
    size_t data_size = 0;
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_buffer_size(ht, &management_size,
                                                    &data_size)); // [状態] - 領域サイズを取得する。
    // [状態確認] - cplat_hashtable_buffer_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_hashtable_buffer_ref(ht, &management,
                                                   &data)); // [状態] - 領域への参照を取得する。
    // [状態確認] - cplat_hashtable_buffer_ref() の戻り値が CPLAT_OK であること。
    const auto *management_bytes = static_cast<const unsigned char *>(management);
    const auto *data_bytes = static_cast<const unsigned char *>(data);
    const std::vector<unsigned char> before_management(management_bytes, management_bytes + management_size);
    const std::vector<unsigned char> before_data(data_bytes, data_bytes + data_size);

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_utc_time_now(_))
        .Times(4)
        .WillRepeatedly(
            Return(CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_utc_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_utc_time_now() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int add_ret = cplat_hashtable_add(ht, "b", value,
                                      CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 追加前の時刻取得を失敗させる。
    int update_ret = cplat_hashtable_update(ht, "a", value);                  // [手順] - 更新前の時刻取得を失敗させる。
    int delete_ret = cplat_hashtable_delete(ht, "a");                         // [手順] - 削除前の時刻取得を失敗させる。
    int clear_ret = cplat_hashtable_clear(ht); // [手順] - 全件消去前の時刻取得を失敗させる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, add_ret);    // [確認_異常系] - 追加を失敗として返すこと。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, update_ret); // [確認_異常系] - 更新を失敗として返すこと。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, delete_ret); // [確認_異常系] - 削除を失敗として返すこと。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, clear_ret);  // [確認_異常系] - 全件消去を失敗として返すこと。
    EXPECT_EQ(0, std::memcmp(before_management.data(), management,
                             management_size)); // [確認_異常系] - 管理領域が更新前と一致すること。
    EXPECT_EQ(0,
              std::memcmp(before_data.data(), data, data_size)); // [確認_異常系] - データ領域が更新前と一致すること。

    // Cleanup
    cplat_hashtable_dispose(ht);
}
