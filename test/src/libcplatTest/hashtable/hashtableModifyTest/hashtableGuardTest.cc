#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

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
    config->key_size = key_size;
    config->value_size = value_size;
    config->lifetime = lifetime;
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

class hashtableGuardTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// cplat_hashtable_add の NULL 引数 (ht, key, value) に対する INVALID_ARGUMENT 返却の確認
TEST_F(hashtableGuardTest, add_rejects_null_arguments)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);       // [状態] - 妥当な設定を用意する。
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht); // [状態] - テーブルを構築しておく。

    // Pre-Assert

    // Act
    int actual_ret_null_ht = cplat_hashtable_add(
        nullptr, "a", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - ht に nullptr を指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_null_key = cplat_hashtable_add(
        ht, nullptr, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - key に nullptr を指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_null_value = cplat_hashtable_add(
        ht, "a", nullptr,
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - value に nullptr を指定して cplat_hashtable_add() を呼び出す。

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_add() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ht);
    // [確認_異常系] - key に nullptr を渡した cplat_hashtable_add() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_key);
    // [確認_異常系] - value に nullptr を渡した cplat_hashtable_add() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_value);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// cplat_hashtable_update の引数不正時の拒否およびチェーン探索・削除済み時の動作確認
TEST_F(hashtableGuardTest, update_rejects_invalid_arguments_and_walks_chain)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    char too_long[9];
    const char *peer = nullptr;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - capacity 4 の設定を用意する。
    std::memset(too_long, 'x', sizeof(too_long));                 // [状態] - NUL が無いキーを用意する。
    peer = find_colliding_key("a", 4);                            // [状態] - "a" と同じバケットの別キーを探す。

    ASSERT_NE(nullptr, peer); // [状態確認] - find_colliding_key() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    int actual_ret_null_ht = cplat_hashtable_update(
        nullptr, "a", value.data()); // [手順] - ht に nullptr を指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_null_key = cplat_hashtable_update(
        ht, nullptr, value.data()); // [手順] - key に nullptr を指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_null_value = cplat_hashtable_update(
        ht, "a", nullptr); // [手順] - value に nullptr を指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_too_long = cplat_hashtable_update(
        ht, too_long, value.data()); // [手順] - 長すぎるキーを指定して cplat_hashtable_update() を呼び出す。
    (void)cplat_hashtable_add(
        ht, "a", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - "a" を指定して cplat_hashtable_add() を呼び出す。
    (void)cplat_hashtable_add(
        ht, peer, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 同一バケットの別キーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_walk = cplat_hashtable_update(
        ht, "a", value.data()); // [手順] - チェーン先頭ではないキーを指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_delete =
        cplat_hashtable_delete(ht, "a"); // [手順] - "a" を指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_deleted = cplat_hashtable_update(
        ht, "a", value.data()); // [手順] - 削除済みキーを指定して cplat_hashtable_update() を呼び出す。

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_update() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ht);
    // [確認_異常系] - key に nullptr を渡した cplat_hashtable_update() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_key);
    // [確認_異常系] - value に nullptr を渡した cplat_hashtable_update() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_value);
    // [確認_異常系] - 長すぎるキーを渡した cplat_hashtable_update() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_too_long);
    // [確認_正常系] - チェーン先頭ではないキーに対する cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_walk);
    EXPECT_EQ(CPLAT_OK, actual_ret_delete); // [確認_正常系] - cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    // [確認_異常系] - 削除済みキーに対する cplat_hashtable_update() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_deleted);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// cplat_hashtable_update_rec の引数不正時 (NULL, 範囲外, 空きレコード) の拒否確認
TEST_F(hashtableGuardTest, update_rec_rejects_invalid_arguments)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);       // [状態] - capacity 2 の設定を用意する。
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht); // [状態] - テーブルを構築しておく。

    // Pre-Assert

    // Act
    int actual_ret_null_ht = cplat_hashtable_update_rec(
        nullptr, 1, value.data()); // [手順] - ht に nullptr を指定して cplat_hashtable_update_rec() を呼び出す。
    int actual_ret_null_value = cplat_hashtable_update_rec(
        ht, 1, nullptr); // [手順] - value に nullptr を指定して cplat_hashtable_update_rec() を呼び出す。
    int actual_ret_rec0 = cplat_hashtable_update_rec(
        ht, 0, value.data()); // [手順] - レコード番号 0 を指定して cplat_hashtable_update_rec() を呼び出す。
    int actual_ret_rec_hi = cplat_hashtable_update_rec(
        ht, 3, value.data()); // [手順] - capacity 超のレコード番号を指定して cplat_hashtable_update_rec() を呼び出す。
    int actual_ret_empty = cplat_hashtable_update_rec(
        ht, 1, value.data()); // [手順] - 空きレコードを指定して cplat_hashtable_update_rec() を呼び出す。

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_update_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ht);
    // [確認_異常系] - value に nullptr を渡した cplat_hashtable_update_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_value);
    // [確認_異常系] - レコード番号 0 を渡した cplat_hashtable_update_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_rec0);
    // [確認_異常系] - capacity 超のレコード番号を渡した cplat_hashtable_update_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_rec_hi);
    // [確認_異常系] - 空きレコードに対する cplat_hashtable_update_rec() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_empty);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// cplat_hashtable_delete の引数不正時の拒否および削除済みキー再削除時の NOT_FOUND 返却の確認
TEST_F(hashtableGuardTest, delete_rejects_invalid_arguments_and_already_deleted)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    char too_long[9];

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);       // [状態] - lifetime 5 の設定を用意する。
    std::memset(too_long, 'x', sizeof(too_long));                       // [状態] - NUL が無いキーを用意する。
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht); // [状態] - テーブルを構築しておく。

    // Pre-Assert

    // Act
    int actual_ret_null_ht =
        cplat_hashtable_delete(nullptr, "a"); // [手順] - ht に nullptr を指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_null_key =
        cplat_hashtable_delete(ht, nullptr); // [手順] - key に nullptr を指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_too_long =
        cplat_hashtable_delete(ht, too_long); // [手順] - 長すぎるキーを指定して cplat_hashtable_delete() を呼び出す。
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_first =
        cplat_hashtable_delete(ht, "a"); // [手順] - "a" を指定して cplat_hashtable_delete() を呼び出す。
    int actual_ret_second =
        cplat_hashtable_delete(ht, "a"); // [手順] - 削除済みの "a" を指定して cplat_hashtable_delete() を呼び出す。

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_delete() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ht);
    // [確認_異常系] - key に nullptr を渡した cplat_hashtable_delete() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_key);
    // [確認_異常系] - 長すぎるキーを渡した cplat_hashtable_delete() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_too_long);
    // [確認_正常系] - 1 回目の cplat_hashtable_delete() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_first);
    // [確認_異常系] - 削除済みキーへの 2 回目の cplat_hashtable_delete() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_second);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// cplat_hashtable_delete_rec の引数不正時 (NULL, 範囲外, 空きレコード) の拒否確認
TEST_F(hashtableGuardTest, delete_rec_rejects_invalid_arguments)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);       // [状態] - capacity 2 の設定を用意する。
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht); // [状態] - テーブルを構築しておく。

    // Pre-Assert

    // Act
    int actual_ret_null_ht = cplat_hashtable_delete_rec(
        nullptr, 1); // [手順] - ht に nullptr を指定して cplat_hashtable_delete_rec() を呼び出す。
    int actual_ret_rec0 = cplat_hashtable_delete_rec(
        ht, 0); // [手順] - レコード番号 0 を指定して cplat_hashtable_delete_rec() を呼び出す。
    int actual_ret_rec_hi = cplat_hashtable_delete_rec(
        ht, 3); // [手順] - capacity 超のレコード番号を指定して cplat_hashtable_delete_rec() を呼び出す。
    int actual_ret_empty =
        cplat_hashtable_delete_rec(ht, 1); // [手順] - 空きレコードを指定して cplat_hashtable_delete_rec() を呼び出す。

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_delete_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ht);
    // [確認_異常系] - レコード番号 0 を渡した cplat_hashtable_delete_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_rec0);
    // [確認_異常系] - capacity 超のレコード番号を渡した cplat_hashtable_delete_rec() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_rec_hi);
    // [確認_異常系] - 空きレコードに対する cplat_hashtable_delete_rec() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_empty);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// cplat_hashtable_push_deleted, purge_deleted, clear の NULL ハンドルに対する INVALID_ARGUMENT 返却の確認
TEST_F(hashtableGuardTest, lifecycle_wrappers_reject_null_handle)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret_push = cplat_hashtable_push_deleted(
        nullptr); // [手順] - nullptr を指定して cplat_hashtable_push_deleted() を呼び出す。
    int actual_ret_purge = cplat_hashtable_purge_deleted(
        nullptr); // [手順] - nullptr を指定して cplat_hashtable_purge_deleted() を呼び出す。
    int actual_ret_clear =
        cplat_hashtable_clear(nullptr); // [手順] - nullptr を指定して cplat_hashtable_clear() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr を渡した cplat_hashtable_push_deleted() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_push);
    // [確認_異常系] - nullptr を渡した cplat_hashtable_purge_deleted() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_purge);
    // [確認_異常系] - nullptr を渡した cplat_hashtable_clear() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_clear);
}
