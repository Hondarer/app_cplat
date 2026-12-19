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

} // namespace

class hashtableTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// ハッシュ テーブルの生成から追加・検索・ステータス取得までのラウンド トリップ確認
TEST_F(hashtableTest, create_and_add_find_round_trip)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(16, 0);
    const void *found = nullptr;
    uint64_t rec = 0;
    int status = -1;
    size_t in_use = 0;
    size_t deleted = 0;
    size_t empty = 0;

    fill_config(&config, 4, 16, 16, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - 文字列モードの小さなテーブル設定を用意する。
    fill_value(&value, "apple-value");       // [状態] - 追加する値を用意する。

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 内部確保を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_add = cplat_hashtable_add(
        ht, "apple", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - apple を指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(
        ht, "apple", &found); // [手順] - apple を指定して cplat_hashtable_find_value_ref() を呼び出す。
    int actual_ret_rec = cplat_hashtable_find_recno(
        ht, "apple", &rec); // [手順] - apple を指定して cplat_hashtable_find_recno() を呼び出す。
    int actual_ret_status = cplat_hashtable_get_status(
        ht, rec, &status); // [手順] - apple のレコード番号を指定して cplat_hashtable_get_status() を呼び出す。
    int actual_ret_counts = cplat_hashtable_count_status(
        ht, &in_use, &deleted, &empty); // [手順] - cplat_hashtable_count_status() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add);    // [確認_正常系] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_find);
    // [確認_正常系] - found が "apple-value" であること。(取得した値が追加した文字列であることの確認)
    EXPECT_STREQ("apple-value", static_cast<const char *>(found));
    // [確認_正常系] - cplat_hashtable_find_recno() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_rec);
    EXPECT_EQ(1u, rec); // [確認_正常系] - rec が 1 であること。(最初の追加のレコード番号が 1 であることの確認)
    // [確認_正常系] - cplat_hashtable_get_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_status);
    EXPECT_EQ(1, status); // [確認_正常系] - status が 1 であること。(状態が実装中であることの確認)
    // [確認_正常系] - cplat_hashtable_count_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_counts);
    EXPECT_EQ(1u, in_use);  // [確認_正常系] - in_use が 1 であること。(実装中が 1 件であることの確認)
    EXPECT_EQ(0u, deleted); // [確認_正常系] - deleted が 0 であること。(削除済みが 0 件であることの確認)
    EXPECT_EQ(3u, empty);   // [確認_正常系] - empty が 3 であること。(空が 3 件であることの確認)

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - 検証後にテーブルを破棄する。
}

// cplat_hashtable_add が重複キーや長すぎるキーを拒否し空文字列キーを受け付けることの確認
TEST_F(hashtableTest, add_rejects_duplicate_and_too_long_key)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 1);
    char too_long[9];

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - key_size 8 のテーブル設定を用意する。
    std::memset(too_long, 'x', sizeof(too_long));                 // [状態] - NUL が 8 バイト以内に無いキーを用意する。

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_add = cplat_hashtable_add(
        ht, "k", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 短いキーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_dup = cplat_hashtable_add(
        ht, "k", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 同じキーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_long = cplat_hashtable_add(
        ht, too_long, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 長すぎるキーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_empty = cplat_hashtable_add(
        ht, "", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 空文字列キーを指定して cplat_hashtable_add() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 最初の cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add);
    // [確認_異常系] - 重複キーを渡した cplat_hashtable_add() の戻り値が CPLAT_ERR_DUPLICATE_KEY であること。
    EXPECT_EQ(CPLAT_ERR_DUPLICATE_KEY, actual_ret_dup);
    // [確認_異常系] - 長すぎるキーを渡した cplat_hashtable_add() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_long);
    // [確認_正常系] - 空文字列キーを渡した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_empty);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - テーブルを破棄する。
}

// cplat_hashtable_add が不正な deleted_policy を拒否することの確認
TEST_F(hashtableTest, add_rejects_invalid_deleted_policy)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 1);
    cplat_hashtable_add_deleted_policy invalid_policy = CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。
    {
        int invalid_value = 2;
        std::memcpy(&invalid_policy, &invalid_value,
                    sizeof(invalid_policy)); // [状態] - 範囲外の deleted_policy を用意する。
    }

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_add = cplat_hashtable_add(
        ht, "a", value.data(),
        invalid_policy); // [手順] - 不正な deleted_policy を指定して cplat_hashtable_add() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    // [確認_異常系] - 不正な deleted_policy を渡した cplat_hashtable_add() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_add);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - テーブルを破棄する。
}

// cplat_hashtable_delete 後に加齢を経てレコードが再利用可能になることの確認
TEST_F(hashtableTest, delete_ages_until_reuse)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 2);
    int status_after_delete = -1;
    int status_after_push = -1;
    int add_full = 0;
    int add_after_purge = 0;
    size_t empty = 99;

    fill_config(&config, 2, 16, 8, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - capacity 2、lifetime 5 の設定を用意する。

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    (void)cplat_hashtable_add(
        ht, "a", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 1 件目のキーを指定して cplat_hashtable_add() を呼び出す。
    (void)cplat_hashtable_add(
        ht, "b", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 2 件目のキーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_delete =
        cplat_hashtable_delete(ht, "a"); // [手順] - a を指定して cplat_hashtable_delete() を呼び出す。
    (void)cplat_hashtable_get_status(
        ht, 1,
        &status_after_delete); // [手順] - 削除したレコード 1 を指定して cplat_hashtable_get_status() を呼び出す。
    add_full = cplat_hashtable_add(
        ht, "c", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 満杯のまま別キーを指定して cplat_hashtable_add() を呼び出す。
    (void)cplat_hashtable_push_deleted(ht);     // [手順] - cplat_hashtable_push_deleted() を呼び出す。
    (void)cplat_hashtable_push_deleted(ht);
    (void)cplat_hashtable_push_deleted(ht);
    (void)cplat_hashtable_get_status(
        ht, 1,
        &status_after_push); // [手順] - 寿命到達後のレコード 1 を指定して cplat_hashtable_get_status() を呼び出す。
    add_after_purge = cplat_hashtable_add(
        ht, "c", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 空きが生じたあと別キーを指定して cplat_hashtable_add() を呼び出す。
    (void)cplat_hashtable_empty_count(ht, &empty); // [手順] - cplat_hashtable_empty_count() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_delete); // [確認_正常系] - cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - status_after_delete が 2 であること。(削除直後の状態が 2 であることの確認)
    EXPECT_EQ(2, status_after_delete);
    // [確認_異常系] - 削除直後の満杯のテーブルへ追加した cplat_hashtable_add() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。(削除直後は満杯のままであることの確認)
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, add_full);
    // [確認_正常系] - status_after_push が 0 であること。(寿命到達後に空へ戻ったことの確認)
    EXPECT_EQ(0, status_after_push);
    // [確認_正常系] - 空きが生じた後の cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, add_after_purge);
    EXPECT_EQ(0u, empty); // [確認_正常系] - empty が 0 であること。(再利用後は空が 0 件であることの確認)

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - テーブルを破棄する。
}

// バイナリ モードにおける全ゼロキー登録とキー・値のコピー API の確認
TEST_F(hashtableTest, binary_zero_key_and_copy_apis)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    unsigned char key1[8] = {0};
    unsigned char key2[8] = {0};
    unsigned char key3[8] = {0};
    std::vector<unsigned char> value(8, 0);
    std::vector<unsigned char> key_copy(8, 0);
    std::vector<unsigned char> value_copy(8, 0);
    size_t key_required_size = 0;
    size_t value_required_size = 0;
    uint64_t rec = 0;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_BINARY); // [状態] - バイナリ モードの設定を用意する。
    key1[0] = 1;
    key2[0] = 1;
    key2[1] = 2;
    key3[0] = 1;
    key3[7] = 0xFF;
    fill_value(&value, "bin"); // [状態] - 値を用意する。

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_add1 = cplat_hashtable_add(
        ht, key1, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - key1 を指定して cplat_hashtable_add() を呼び出す。
    unsigned char zero_key[8] = {0};
    int actual_ret_zero = cplat_hashtable_add(
        ht, zero_key, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 全ゼロ キーを指定して cplat_hashtable_add() を呼び出す。
    const void *found2 = nullptr;
    int actual_ret_miss = cplat_hashtable_find_value_ref(
        ht, key2, &found2); // [手順] - 異なるキーを指定して cplat_hashtable_find_value_ref() を呼び出す。
    int actual_ret_tail = cplat_hashtable_find_value_ref(
        ht, key3, &found2); // [手順] - 末尾だけ違うキーを指定して cplat_hashtable_find_value_ref() を呼び出す。
    (void)cplat_hashtable_find_recno(ht, key1, &rec);
    int actual_ret_key_copy = cplat_hashtable_get_key_copy(
        ht, rec, key_copy.data(), key_copy.size(),
        &key_required_size); // [手順] - キーの複製先を指定して cplat_hashtable_get_key_copy() を呼び出す。
    int actual_ret_value_copy = cplat_hashtable_get_value_copy(
        ht, rec, value_copy.data(), value_copy.size(),
        &value_required_size); // [手順] - 値の複製先を指定して cplat_hashtable_get_value_copy() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - key1 を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add1);
    // [確認_正常系] - 全ゼロ キーを追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_zero);
    // [確認_正常系] - 異なるキーに対する cplat_hashtable_find_value_ref() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_miss);
    // [確認_正常系] - 末尾だけ違うキーに対する cplat_hashtable_find_value_ref() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_tail);
    // [確認_正常系] - cplat_hashtable_get_key_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_key_copy);
    // [確認_正常系] - key_required_size が 8 であること。(バイナリ キーの必要量が固定幅であることの確認)
    EXPECT_EQ(8u, key_required_size);
    // [確認_正常系] - std::memcmp() の戻り値が 0 であること。(複製キーが key1 と一致したことの確認)
    EXPECT_EQ(0, std::memcmp(key_copy.data(), key1, 8));
    // [確認_正常系] - cplat_hashtable_get_value_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_value_copy);
    // [確認_正常系] - value_required_size が 8 であること。(バイナリ値の必要量が固定幅であることの確認)
    EXPECT_EQ(8u, value_required_size);
    // [確認_正常系] - value_copy.data() の戻り値が "bin" であること。(複製値が一致したことの確認)
    EXPECT_STREQ("bin", reinterpret_cast<char *>(value_copy.data()));

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - テーブルを破棄する。
}

// cplat_hashtable_update および cplat_hashtable_clear による値更新と全消去の確認
TEST_F(hashtableTest, update_and_clear)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    const void *found = nullptr;
    size_t in_use = 9;
    uint64_t rec = 0;

    fill_config(&config, 4, 16, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 文字列モードの設定を用意する。
    fill_value(&value, "one");                                     // [状態] - 初期値を用意する。

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    (void)cplat_hashtable_add(
        ht, "k", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - キーを指定して cplat_hashtable_add() を呼び出す。
    fill_value(&value, "two");
    int actual_ret_update =
        cplat_hashtable_update(ht, "k", value.data()); // [手順] - キーを指定して cplat_hashtable_update() を呼び出す。
    (void)cplat_hashtable_find_recno(ht, "k", &rec);
    fill_value(&value, "three");
    int actual_ret_update_rec = cplat_hashtable_update_rec(
        ht, rec, value.data()); // [手順] - レコード番号を指定して cplat_hashtable_update_rec() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(
        ht, "k", &found); // [手順] - キーを指定して cplat_hashtable_find_value_ref() を呼び出す。
    std::string found_text = (found == nullptr) ? "" : static_cast<const char *>(found);
    int actual_ret_clear = cplat_hashtable_clear(ht); // [手順] - cplat_hashtable_clear() を呼び出す。
    (void)cplat_hashtable_count(ht, &in_use);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_update); // [確認_正常系] - cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_hashtable_update_rec() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_update_rec);
    // [確認_正常系] - 更新後の cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_find);
    // [確認_正常系] - found_text が "three" であること。(最終値が three であることの確認)
    EXPECT_EQ("three", found_text);
    EXPECT_EQ(CPLAT_OK, actual_ret_clear); // [確認_正常系] - cplat_hashtable_clear() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0u, in_use); // [確認_正常系] - in_use が 0 であること。(clear 後の実装中が 0 件であることの確認)

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - テーブルを破棄する。
}

