#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstring>
#include <vector>

namespace
{

void fill_config(cplat_hashtable_config *config, size_t capacity, unsigned char lifetime,
                 cplat_hashtable_timestamp_scope scope)
{
    *config = {};
    config->capacity = capacity;
    config->key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config->value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config->timestamp_scope = scope;
    config->key_size = 8;
    config->value_size = 8;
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

cplat_utc_time make_timestamp(time_t sec)
{
    cplat_utc_time ts = {};

    ts.tv_sec = sec;
    ts.tv_nsec = 0;
    return ts;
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

class hashtableGenerationTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// テーブル粒度設定時にレコード世代関連 API が UNSUPPORTED または INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableGenerationTest, scope_table_has_no_record_generation)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    cplat_utc_time timestamp = make_timestamp(500);
    uint64_t table_generation = 0;
    uint64_t record_generation = 0;
    uint64_t found_generation = 0;

    fill_config(&config, 4, 5, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE); // [状態] - テーブル粒度の設定を用意する。
    fill_value(&value, "v");

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_table = cplat_hashtable_get_table_generation(ht, &table_generation);
    int actual_ret_record = cplat_hashtable_get_generation(ht, 1, &record_generation);
    int actual_ret_found = cplat_hashtable_find_generation(ht, "a", &found_generation);
    int actual_ret_direct_generation = cplat_hashtable_insert_direct(
        ht, 2, "b", 1, value.data(), nullptr,
        3); // [手順] - テーブル粒度で 0 以外の世代を指定して cplat_hashtable_insert_direct() を呼び出す。
    int actual_ret_direct_timestamp = cplat_hashtable_insert_direct(
        ht, 2, "b", 1, value.data(), &timestamp,
        0); // [手順] - テーブル粒度で nullptr 以外の時刻を指定して cplat_hashtable_insert_direct() を呼び出す。
    int actual_ret_direct_ok =
        cplat_hashtable_insert_direct(ht, 2, "b", 1, value.data(), nullptr,
                                      0); // [手順] - 世代と時刻を省略して cplat_hashtable_insert_direct() を呼び出す。

    // Assert
    // [確認_正常系] - テーブル粒度での cplat_hashtable_get_table_generation() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_table);
    // [確認_正常系] - table_generation が 1 であること。(テーブル粒度でもテーブル世代が進んだことの確認)
    EXPECT_EQ(1u, table_generation);
    // [確認_異常系] - テーブル粒度での cplat_hashtable_get_generation() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret_record);
    // [確認_異常系] - テーブル粒度での cplat_hashtable_find_generation() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret_found);
    // [確認_異常系] - テーブル粒度で 0 以外の世代を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_direct_generation);
    // [確認_異常系] - テーブル粒度で nullptr 以外の時刻を渡した cplat_hashtable_insert_direct() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_direct_timestamp);
    // [確認_正常系] - 世代と時刻を省いた cplat_hashtable_insert_direct() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_direct_ok);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// cplat_hashtable_find_generation が衝突チェーンを走査して正しくレコード世代を取得できることの確認
TEST_F(hashtableGenerationTest, find_generation_walks_chain)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    const char *peer = nullptr;
    uint64_t first_generation = 0;
    uint64_t walked_generation = 0;
    uint64_t missing_generation = 0;

    fill_config(&config, 4, 5, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD);
    fill_value(&value, "v");
    peer = find_colliding_key("a", 4); // [状態] - "a" と同じバケットの別キーを探す。

    ASSERT_NE(nullptr, peer); // [状態確認] - find_colliding_key() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_first = cplat_hashtable_find_generation(ht, "a", &first_generation);
    (void)cplat_hashtable_add(
        ht, peer, value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 同一バケットの別キーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_walked = cplat_hashtable_find_generation(
        ht, "a",
        &walked_generation); // [手順] - チェーン先頭ではないキーを指定して cplat_hashtable_find_generation() を呼び出す。
    int actual_ret_missing = cplat_hashtable_find_generation(
        ht, "zz",
        &missing_generation); // [手順] - 未登録のキーを指定して cplat_hashtable_find_generation() を呼び出す。

    // Assert
    // [確認_正常系] - チェーン先頭のキーに対する cplat_hashtable_find_generation() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_first);
    // [確認_正常系] - チェーンを辿ったときの cplat_hashtable_find_generation() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_walked);
    // [確認_正常系] - walked_generation が first_generation と一致すること。(辿っても同じ世代が得られることの確認)
    EXPECT_EQ(first_generation, walked_generation);
    // [確認_異常系] - 未登録のキーに対する cplat_hashtable_find_generation() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_missing);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// 世代関連 API に不正な引数や範囲外キーを渡した場合のエラー返却の確認
TEST_F(hashtableGenerationTest, generation_guards_reject_invalid_arguments)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    std::vector<unsigned char> value(8, 0);
    uint64_t generation = 0;

    fill_config(&config, 4, 5, CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD);
    fill_value(&value, "v");

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_table_null_ht = cplat_hashtable_get_table_generation(nullptr, &generation);
    int actual_ret_table_null_out = cplat_hashtable_get_table_generation(ht, nullptr);
    int actual_ret_record_null_ht = cplat_hashtable_get_generation(nullptr, 1, &generation);
    int actual_ret_record_null_out = cplat_hashtable_get_generation(ht, 1, nullptr);
    int actual_ret_record_zero = cplat_hashtable_get_generation(ht, 0, &generation);
    int actual_ret_record_over = cplat_hashtable_get_generation(ht, 5, &generation);
    int actual_ret_record_empty = cplat_hashtable_get_generation(
        ht, 2, &generation); // [手順] - 空のレコード 2 を指定して cplat_hashtable_get_generation() を呼び出す。
    int actual_ret_find_null_ht = cplat_hashtable_find_generation(nullptr, "a", &generation);
    int actual_ret_find_null_key = cplat_hashtable_find_generation(ht, nullptr, &generation);
    int actual_ret_find_null_out = cplat_hashtable_find_generation(ht, "a", nullptr);
    int actual_ret_find_long_key = cplat_hashtable_find_generation(
        ht, "0123456789",
        &generation); // [手順] - key_size に収まらないキーを指定して cplat_hashtable_find_generation() を呼び出す。

    // Assert
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_table_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_table_null_ht);
    // [確認_異常系] - 格納先に nullptr を渡した cplat_hashtable_get_table_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_table_null_out);
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_get_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_record_null_ht);
    // [確認_異常系] - 格納先に nullptr を渡した cplat_hashtable_get_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_record_null_out);
    // [確認_異常系] - レコード番号 0 を渡した cplat_hashtable_get_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_record_zero);
    // [確認_異常系] - capacity を超えるレコード番号を渡した cplat_hashtable_get_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_record_over);
    // [確認_異常系] - 空のレコードに対する cplat_hashtable_get_generation() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_record_empty);
    // [確認_異常系] - ht に nullptr を渡した cplat_hashtable_find_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_ht);
    // [確認_異常系] - キーに nullptr を渡した cplat_hashtable_find_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_key);
    // [確認_異常系] - 格納先に nullptr を渡した cplat_hashtable_find_generation() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_find_null_out);
    // [確認_異常系] - key_size に収まらないキーを渡した cplat_hashtable_find_generation() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret_find_long_key);

    // Cleanup
    cplat_hashtable_dispose(ht);
}
