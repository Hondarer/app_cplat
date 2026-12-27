#include <testfw.h>

#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstring>
#include <string>
#include <tuple>
#include <vector>

class hashtableVariableStringTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat;
};

static cplat_hashtable_config variable_config(size_t key_storage_size, size_t value_storage_size)
{
    cplat_hashtable_config config = {};

    config.capacity = 4;
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = key_storage_size;
    config.value_storage_size = value_storage_size;
    config.lifetime = 5;
    return config;
}

// 可変長文字列キーおよび値の永続化、サイズ問い合わせ付き複製、再接続後の読み出しが正常に行われることの確認
TEST_F(hashtableVariableStringTest, persists_variable_key_and_value_and_copies_with_size_query)
{
    // Arrange
    cplat_hashtable_config config = variable_config(64, 64);
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *attached = nullptr;
    const void *mgmt = nullptr;
    const void *data = nullptr;
    const void *found = nullptr;
    size_t mgmt_size = 0;
    size_t data_size = 0;
    size_t required_size = 0;
    char copied[32] = {};

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 可変長の設定を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_add = cplat_hashtable_add(
        ht, "variable-key", "variable-value",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 可変長のキーと値を指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(ht, "variable-key", &found);
    int actual_ret_query = cplat_hashtable_find_value_copy(
        ht, "variable-key", nullptr, 0,
        &required_size); // [手順] - 複製先に nullptr、サイズに 0 を指定して cplat_hashtable_find_value_copy() を呼び出す。
    int actual_ret_copy = cplat_hashtable_find_value_copy(
        ht, "variable-key", copied, sizeof(copied),
        &required_size); // [手順] - 複製先のバッファーを指定して cplat_hashtable_find_value_copy() を呼び出す。
    (void)cplat_hashtable_buffer_size(ht, &mgmt_size, &data_size);
    (void)cplat_hashtable_buffer_ref(ht, &mgmt, &data);
    std::vector<unsigned char> mgmt_copy(static_cast<const unsigned char *>(mgmt),
                                         static_cast<const unsigned char *>(mgmt) + mgmt_size);
    std::vector<unsigned char> data_copy(static_cast<const unsigned char *>(data),
                                         static_cast<const unsigned char *>(data) + data_size);
    int actual_ret_attach =
        cplat_hashtable_attach(mgmt_copy.data(), mgmt_copy.size(), data_copy.data(), data_copy.size(),
                               &attached); // [手順] - 複製領域を指定して cplat_hashtable_attach() を呼び出す。
    const void *attached_value = nullptr;
    int actual_ret_attached_find = cplat_hashtable_find_value_ref(attached, "variable-key", &attached_value);
    std::string found_text = static_cast<const char *>(found);
    std::string attached_text = static_cast<const char *>(attached_value);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 可変長キーと値を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add);
    // [確認_正常系] - cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_find);
    // [確認_正常系] - found_text が "variable-value" であること。(取得した値が追加した値と一致することの確認)
    EXPECT_EQ("variable-value", found_text);
    // [確認_正常系] - 必要サイズを問い合わせた cplat_hashtable_find_value_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_query);
    // [確認_正常系] - required_size が "variable-value" に対する std::strlen() の戻り値 + 1 と一致すること。(必要サイズが終端文字を含んだ長さであることの確認)
    EXPECT_EQ(std::strlen("variable-value") + 1u, required_size);
    // [確認_正常系] - 値をバッファーへ複製した cplat_hashtable_find_value_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_copy);
    EXPECT_STREQ("variable-value", copied); // [確認_正常系] - copied が "variable-value" であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_attach); // [確認_正常系] - cplat_hashtable_attach() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 再接続後の cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_attached_find);
    // [確認_正常系] - attached_text が "variable-value" であること。(再接続後も値が一致することの確認)
    EXPECT_EQ("variable-value", attached_text);

    // Cleanup
    cplat_hashtable_dispose(attached);
    cplat_hashtable_dispose(ht);
}

// 可変長値の更新時に断片化により領域不足となった場合に STORAGE_FULL が返り既存値が保持されることの確認
TEST_F(hashtableVariableStringTest, fragmented_update_returns_storage_full_and_preserves_value)
{
    // Arrange
    cplat_hashtable_config config = variable_config(32, 12);
    cplat_hashtable *ht = nullptr;
    const void *found = nullptr;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    int actual_ret_add_a = cplat_hashtable_add(ht, "a", "1111", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_add_b = cplat_hashtable_add(ht, "b", "2222", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_update = cplat_hashtable_update(
        ht, "a", "123456"); // [手順] - 収まらないサイズの値を指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(ht, "a", &found);
    int actual_ret_validate = cplat_hashtable_validate(ht);
    std::string found_text = static_cast<const char *>(found);

    // Assert
    // [確認_正常系] - キー a を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add_a);
    // [確認_正常系] - キー b を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add_b);
    // [確認_異常系] - ストレージ不足のときの cplat_hashtable_update() の戻り値が CPLAT_ERR_STORAGE_FULL であること。
    EXPECT_EQ(CPLAT_ERR_STORAGE_FULL, actual_ret_update);
    // [確認_正常系] - 既存値に対する cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_find);
    // [確認_正常系] - found_text が "1111" であること。(更新失敗後も既存値が保持されていることの確認)
    EXPECT_EQ("1111", found_text);
    // [確認_正常系] - cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// cplat_hashtable_purge_deleted 時に解放された可変長キーおよび値のストレージがゼロクリアされることの確認
TEST_F(hashtableVariableStringTest, purge_zero_fills_released_variable_key_and_value)
{
    // Arrange
    cplat_hashtable_config config = variable_config(32, 32);
    cplat_hashtable *ht = nullptr;
    const void *key_ref = nullptr;
    const void *value_ref = nullptr;
    uint64_t record = 0;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "secret-key", "secret-value", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_find_recno(ht, "secret-key", &record);
    (void)cplat_hashtable_get_key_ref(ht, record, &key_ref, nullptr);
    (void)cplat_hashtable_get_value_ref(ht, record, &value_ref);
    (void)cplat_hashtable_delete(ht, "secret-key");
    bool retained_while_deleted = std::strcmp(static_cast<const char *>(key_ref), "secret-key") == 0 &&
                                  std::strcmp(static_cast<const char *>(value_ref), "secret-value") == 0;
    int actual_ret_purge = cplat_hashtable_purge_deleted(ht); // [手順] - cplat_hashtable_purge_deleted() を呼び出す。
    bool key_zeroed = true;
    bool value_zeroed = true;
    for (size_t i = 0; i < std::strlen("secret-key") + 1u; i++)
    {
        key_zeroed = key_zeroed && (static_cast<const unsigned char *>(key_ref)[i] == 0);
    }
    for (size_t i = 0; i < std::strlen("secret-value") + 1u; i++)
    {
        value_zeroed = value_zeroed && (static_cast<const unsigned char *>(value_ref)[i] == 0);
    }

    // Assert
    // [確認_正常系] - retained_while_deleted が true であること。(パージ前は削除済みでも内容が残っていることの確認)
    EXPECT_TRUE(retained_while_deleted);
    // [確認_正常系] - cplat_hashtable_purge_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_purge);
    // [確認_正常系] - key_zeroed が true であること。(解放されたキー領域がゼロクリアされたことの確認)
    EXPECT_TRUE(key_zeroed);
    // [確認_正常系] - value_zeroed が true であること。(解放された値領域がゼロクリアされたことの確認)
    EXPECT_TRUE(value_zeroed);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// ライフタイム満了による削除レコード回収時に可変長ストレージ領域がゼロクリアされることの確認
TEST_F(hashtableVariableStringTest, lifetime_expiration_zero_fills_released_variable_storage)
{
    // Arrange
    cplat_hashtable_config config = variable_config(32, 32);
    cplat_hashtable *ht = nullptr;
    const void *key_ref = nullptr;
    const void *value_ref = nullptr;
    uint64_t record = 0;

    config.lifetime = 3;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "expired", "private", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_find_recno(ht, "expired", &record);
    (void)cplat_hashtable_get_key_ref(ht, record, &key_ref, nullptr);
    (void)cplat_hashtable_get_value_ref(ht, record, &value_ref);
    (void)cplat_hashtable_delete(ht, "expired");
    int actual_ret_push = cplat_hashtable_push_deleted(ht); // [手順] - cplat_hashtable_push_deleted() を呼び出す。
    bool key_zeroed = true;
    bool value_zeroed = true;
    for (size_t i = 0; i < std::strlen("expired") + 1u; i++)
    {
        key_zeroed = key_zeroed && (static_cast<const unsigned char *>(key_ref)[i] == 0);
    }
    for (size_t i = 0; i < std::strlen("private") + 1u; i++)
    {
        value_zeroed = value_zeroed && (static_cast<const unsigned char *>(value_ref)[i] == 0);
    }
    int status = -1;
    (void)cplat_hashtable_get_status(ht, record, &status);

    // Assert
    // [確認_正常系] - cplat_hashtable_push_deleted() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_push);
    EXPECT_EQ(0, status);      // [確認_正常系] - status が 0 であること。(満了によりステータスが空に戻ったことの確認)
    EXPECT_TRUE(key_zeroed);   // [確認_正常系] - key_zeroed が true であること。(キー領域がゼロクリアされたことの確認)
    EXPECT_TRUE(value_zeroed); // [確認_正常系] - value_zeroed が true であること。(値領域がゼロクリアされたことの確認)

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// 可変長文字列キーと固定長バイナリ値の組み合わせが正常に動作することの確認
TEST_F(hashtableVariableStringTest, supports_variable_key_with_fixed_binary_value)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    const unsigned char value[] = {0, 1, 2, 3};
    unsigned char copied[sizeof(value)] = {};
    size_t required_size = 0;

    config.capacity = 2;
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
    config.key_storage_size = 32;
    config.value_size = sizeof(value);
    config.lifetime = 5;

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    int actual_ret_add = cplat_hashtable_add(ht, "key", value, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_copy = cplat_hashtable_find_value_copy(ht, "key", copied, sizeof(copied), &required_size);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add);    // [確認_正常系] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_hashtable_find_value_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_copy);
    // [確認_正常系] - required_size が sizeof(value) と一致すること。(必要サイズが値の長さと一致することの確認)
    EXPECT_EQ(sizeof(value), required_size);
    // [確認_正常系] - std::memcmp() の戻り値が 0 であること。(複製内容が value と一致したことの確認)
    EXPECT_EQ(0, std::memcmp(value, copied, sizeof(value)));

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// 固定長文字列フィールドで文字列リテラルを受け入れ未使用ストレージ領域をゼロ埋めすることの確認
TEST_F(hashtableVariableStringTest, fixed_strings_accept_literals_and_zero_fill_unused_storage)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    const void *key_ref = nullptr;
    const void *value_ref = nullptr;
    char key_copy[8] = {};
    char value_copy[8] = {};
    unsigned char stored_key[8] = {};
    unsigned char stored_value[8] = {};
    size_t key_required_size = 0;
    size_t value_required_size = 0;
    uint64_t record = 0;
    const unsigned char expected_key[8] = {'k', 0, 0, 0, 0, 0, 0, 0};
    const unsigned char expected_value[8] = {'n', 'e', 'w', 0, 0, 0, 0, 0};

    config.capacity = 2;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = sizeof(key_copy);
    config.value_size = sizeof(value_copy);
    config.lifetime = 5;

    // Pre-Assert

    // Act
    int actual_ret_create = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    int actual_ret_add = cplat_hashtable_add(ht, "k", "old", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_update = cplat_hashtable_update(ht, "k", "new");
    (void)cplat_hashtable_find_recno(ht, "k", &record);
    (void)cplat_hashtable_get_key_ref(ht, record, &key_ref, nullptr);
    (void)cplat_hashtable_get_value_ref(ht, record, &value_ref);
    int actual_ret_key_copy = cplat_hashtable_get_key_copy(ht, record, key_copy, sizeof(key_copy), &key_required_size);
    int actual_ret_value_copy =
        cplat_hashtable_get_value_copy(ht, record, value_copy, sizeof(value_copy), &value_required_size);
    std::memcpy(stored_key, key_ref, sizeof(stored_key));
    std::memcpy(stored_value, value_ref, sizeof(stored_value));

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_create); // [確認_正常系] - cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add);    // [確認_正常系] - cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_update); // [確認_正常系] - cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 保存されたキーに対する std::memcmp() の戻り値が 0 であること。(キー未使用部がゼロ埋めされたことの確認)
    EXPECT_EQ(0, std::memcmp(expected_key, stored_key, sizeof(expected_key)));
    // [確認_正常系] - 保存された値に対する std::memcmp() の戻り値が 0 であること。(値未使用部がゼロ埋めされたことの確認)
    EXPECT_EQ(0, std::memcmp(expected_value, stored_value, sizeof(expected_value)));
    // [確認_正常系] - cplat_hashtable_get_key_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_key_copy);
    // [確認_正常系] - key_required_size が 2 であること。(キー必要サイズが終端文字を含んだ長さであることの確認)
    EXPECT_EQ(2u, key_required_size);
    EXPECT_STREQ("k", key_copy); // [確認_正常系] - key_copy が "k" であること。
    // [確認_正常系] - cplat_hashtable_get_value_copy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_value_copy);
    // [確認_正常系] - value_required_size が 4 であること。(値必要サイズが終端文字を含んだ長さであることの確認)
    EXPECT_EQ(4u, value_required_size);
    EXPECT_STREQ("new", value_copy); // [確認_正常系] - value_copy が "new" であること。

    // Cleanup
    cplat_hashtable_dispose(ht);
}

namespace
{

cplat_hashtable_config variable_config_with_capacity(size_t capacity, size_t key_storage_size,
                                                     size_t value_storage_size)
{
    cplat_hashtable_config config = {};

    config.capacity = capacity;
    config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
    config.key_storage_size = key_storage_size;
    config.value_storage_size = value_storage_size;
    config.lifetime = 5;
    return config;
}

class storage_origin
{
  public:
    storage_origin(const cplat_hashtable *ht, const cplat_hashtable_config &config)
    {
        const void *mgmt = nullptr;
        const void *data = nullptr;
        size_t mgmt_size = 0;
        size_t data_size = 0;

        (void)cplat_hashtable_buffer_ref(ht, &mgmt, &data);
        (void)cplat_hashtable_buffer_size(ht, &mgmt_size, &data_size);
        key_base_ = static_cast<const unsigned char *>(mgmt) + mgmt_size - config.key_storage_size;
        value_base_ = static_cast<const unsigned char *>(data) + data_size - config.value_storage_size;
    }

    long key_offset(const cplat_hashtable *ht, const char *key) const
    {
        const void *ref = nullptr;
        uint64_t record = 0;

        if (cplat_hashtable_find_recno(ht, key, &record) != CPLAT_OK)
        {
            return -1;
        }
        if (cplat_hashtable_get_key_ref(ht, record, &ref, nullptr) != CPLAT_OK)
        {
            return -1;
        }
        return static_cast<long>(static_cast<const unsigned char *>(ref) - key_base_);
    }

    long value_offset(const cplat_hashtable *ht, const char *key) const
    {
        const void *ref = nullptr;

        if (cplat_hashtable_find_value_ref(ht, key, &ref) != CPLAT_OK)
        {
            return -1;
        }
        return static_cast<long>(static_cast<const unsigned char *>(ref) - value_base_);
    }

  private:
    const unsigned char *key_base_;
    const unsigned char *value_base_;
};

} // namespace

// 可変長ストレージの先着適合配置が追加・パージ・更新を通じて決定論的に動作することの確認
TEST_F(hashtableVariableStringTest, first_fit_placement_is_stable_across_add_purge_and_update)
{
    // Arrange
    cplat_hashtable_config config =
        variable_config_with_capacity(8, 64, 32); // [状態] - キー 64 バイト、値 32 バイトの可変長ストレージを用意する。
    cplat_hashtable *ht = nullptr;
    std::vector<long> actual_value_offsets;
    std::vector<long> actual_key_offsets;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    storage_origin origin(ht, config);
    (void)cplat_hashtable_add(ht, "k1", "aaaa", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k2", "bbbb", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k3", "cccc", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(
        ht, "k4", "dddd",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 5 バイト値のキーを指定して cplat_hashtable_add() を呼び出す。
    (void)cplat_hashtable_delete(ht, "k2");
    (void)cplat_hashtable_purge_deleted(ht); // [手順] - cplat_hashtable_purge_deleted() を呼び出す。
    int actual_ret_reuse_free_block = cplat_hashtable_add(ht, "k5", "ee", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    long actual_offset_reuse_free_block = origin.value_offset(
        ht,
        "k5"); // [手順] - 空きブロックに収まる 3 バイト値を追加した k5 を指定して origin.value_offset() を呼び出す。
    int actual_ret_skip_free_block = cplat_hashtable_add(ht, "k6", "ffffff", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    long actual_offset_skip_free_block = origin.value_offset(
        ht,
        "k6"); // [手順] - 空きブロックに収まらない 7 バイト値を追加した k6 を指定して origin.value_offset() を呼び出す。
    (void)cplat_hashtable_add(ht, "k7", "gg", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_shrink = cplat_hashtable_update(ht, "k1", "hh");
    long actual_offset_shrink =
        origin.value_offset(ht, "k1"); // [手順] - 短い値へ更新した k1 を指定して origin.value_offset() を呼び出す。
    int actual_ret_merge_own = cplat_hashtable_update(ht, "k3", "iiiiii");
    long actual_offset_merge_own = origin.value_offset(
        ht,
        "k3"); // [手順] - 自ブロックと隣接する空きブロックの結合が要る更新をした k3 を指定して origin.value_offset() を呼び出す。
    for (const char *key : {"k1", "k3", "k4", "k5", "k6", "k7"})
    {
        actual_value_offsets.push_back(origin.value_offset(ht, key));
        actual_key_offsets.push_back(origin.key_offset(ht, key));
    }
    int actual_ret_validate = cplat_hashtable_validate(ht);

    // Assert
    // [確認_正常系] - 空きブロックに収まる値を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reuse_free_block);
    // [確認_正常系] - 空きブロックに収まる値を追加した後の origin.value_offset() の戻り値が 5 であること。(回収済みの空きブロックの先頭へ配置されたことの確認)
    EXPECT_EQ(5, actual_offset_reuse_free_block);
    // [確認_正常系] - 空きブロックに収まらない値を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_skip_free_block);
    // [確認_正常系] - 空きブロックに収まらない値を追加した後の origin.value_offset() の戻り値が 20 であること。(小さすぎる空きブロックを読み飛ばして末尾側へ配置されたことの確認)
    EXPECT_EQ(20, actual_offset_skip_free_block);
    // [確認_正常系] - 短い値へ更新した cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_shrink);
    // [確認_正常系] - 短い値へ更新した後の origin.value_offset() の戻り値が 0 であること。(自ブロックの先頭が維持されたことの確認)
    EXPECT_EQ(0, actual_offset_shrink);
    // [確認_正常系] - 自ブロックと隣接する空きブロックの結合が要る cplat_hashtable_update() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_merge_own);
    // [確認_正常系] - 結合が要る更新を行った後の origin.value_offset() の戻り値が 8 であること。(直前の空きブロックと自ブロックを結合した位置へ配置されたことの確認)
    EXPECT_EQ(8, actual_offset_merge_own);
    // [確認_正常系] - actual_value_offsets が std::vector<long>({0, 8, 15, 5, 20, 27}) と一致すること。(一連の操作後の値オフセットが記録どおりであることの確認)
    EXPECT_EQ(std::vector<long>({0, 8, 15, 5, 20, 27}), actual_value_offsets);
    // [確認_正常系] - actual_key_offsets が std::vector<long>({0, 6, 9, 3, 12, 15}) と一致すること。(一連の操作後のキー オフセットが記録どおりであることの確認)
    EXPECT_EQ(std::vector<long>({0, 6, 9, 3, 12, 15}), actual_key_offsets);
    // [確認_正常系] - 一連の操作後の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// ちょうど収まるサイズの追加で最後の空きブロックが消費され、次の追加で STORAGE_FULL となることの確認
TEST_F(hashtableVariableStringTest, exact_fit_consumes_the_last_free_block_and_the_next_add_reports_storage_full)
{
    // Arrange
    cplat_hashtable_config config =
        variable_config_with_capacity(8, 64, 16); // [状態] - 値ストレージを 16 バイトに絞る。
    cplat_hashtable *ht = nullptr;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    storage_origin origin(ht, config);
    (void)cplat_hashtable_add(ht, "k1", "aaaaaaa", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_exact_fit = cplat_hashtable_add(ht, "k2", "bbbbbbb", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    long actual_offset_exact_fit = origin.value_offset(
        ht, "k2"); // [手順] - 残り 8 バイトへ 8 バイト値を追加した k2 を指定して origin.value_offset() を呼び出す。
    int actual_ret_full = cplat_hashtable_add(
        ht, "k3", "c",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - さらに別のキーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_validate = cplat_hashtable_validate(ht);

    // Assert
    // [確認_正常系] - 残り容量ちょうどの値を追加した cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_exact_fit);
    // [確認_正常系] - 残り容量ちょうどの値を追加した後の origin.value_offset() の戻り値が 8 であること。(末尾の空きブロックの先頭へ配置されたことの確認)
    EXPECT_EQ(8, actual_offset_exact_fit);
    // [確認_異常系] - 空きが無くなった後の cplat_hashtable_add() の戻り値が CPLAT_ERR_STORAGE_FULL であること。
    EXPECT_EQ(CPLAT_ERR_STORAGE_FULL, actual_ret_full);
    // [確認_正常系] - 満杯状態の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

namespace
{

struct same_length_case
{
    const char *name;
    int (*write)(cplat_hashtable *ht, const char *key, const char *value);
    bool deleted;              /**< 書き込みの前にキーを削除しておくかです。 */
    unsigned char pad[7] = {}; /**< 8 byte 境界に揃える明示パディングです (-Wpadded 対策)。 */
};

struct leading_space_case
{
    const char *name;
    const char *first_value; /**< k0 に置く値です。 */
    size_t freed_count;      /**< 手前に空きを作るために回収する k0 の件数 (0 または 1) です。 */
    long offset_before;      /**< 書き込みの前の k1 の値の位置です。 */
    long offset_after;       /**< 書き込みの後の k1 の値の位置です。 */
};

int write_by_update(cplat_hashtable *ht, const char *key, const char *value)
{
    return cplat_hashtable_update(ht, key, value);
}

int write_by_update_rec(cplat_hashtable *ht, const char *key, const char *value)
{
    uint64_t record = 0;

    (void)cplat_hashtable_find_recno(ht, key, &record);
    return cplat_hashtable_update_rec(ht, record, value);
}

int write_by_upsert(cplat_hashtable *ht, const char *key, const char *value)
{
    return cplat_hashtable_upsert(ht, key, value, nullptr);
}

int write_by_add(cplat_hashtable *ht, const char *key, const char *value)
{
    return cplat_hashtable_add(ht, key, value, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
}

class hashtableSameLengthTest : public hashtableVariableStringTest,
                                public WithParamInterface<std::tuple<same_length_case, leading_space_case>>
{
};

} // namespace

// 長さが同じ可変長の値を書き込むと、先着適合の位置に置かれ、値、時刻、世代番号、件数が正しく変わることの確認
TEST_P(hashtableSameLengthTest, places_by_first_fit)
{
    // Arrange
    const same_length_case &param = std::get<0>(GetParam());
    const leading_space_case &space = std::get<1>(GetParam());
    cplat_hashtable_config config = variable_config_with_capacity(4, 32, 32);
    config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    cplat_hashtable *ht = nullptr;
    const cplat_utc_time write_time = {1234567, 89};
    cplat_utc_time actual_time = {};
    const void *actual_value = nullptr;
    const void *actual_neighbor = nullptr;
    uint64_t generation_before = 0;
    uint64_t generation_after = 0;
    size_t in_use = 0;
    size_t deleted = 0;
    size_t empty = 0;

    ASSERT_EQ(CPLAT_OK, cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                               &ht)); // [状態確認] - cplat_hashtable_create() が CPLAT_OK を返すこと。
    storage_origin origin(ht, config);
    (void)cplat_hashtable_add(ht, "k0", space.first_value, CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "ks", "s", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k1", "aaaa", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k2", "bbbb", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    if (space.freed_count != 0U)
    {
        (void)cplat_hashtable_delete(ht, "k0");
        (void)cplat_hashtable_purge_deleted(ht); // [状態] - 空きを作る場合は、k0 を回収する。
    }
    long offset_before = origin.value_offset(ht, "k1");
    if (param.deleted)
    {
        (void)cplat_hashtable_delete(ht, "k1"); // [状態] - 追加し直す場合は、k1 を削除済みにする。
    }
    (void)cplat_hashtable_get_table_generation(ht, &generation_before);

    ASSERT_EQ(space.offset_before, offset_before); // [状態確認] - k1 の値が、k0 と ks の値の直後にあること。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_utc_time_now() が 1 回呼ばれること。
    // [Pre-Assert手順] - cplat_utc_time_now() から決めた時刻を返す。
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_)).WillOnce(DoAll(SetArgPointee<0>(write_time), Return(CPLAT_OK)));

    // Act
    int actual_ret = param.write(ht, "k1", "cccc"); // [手順] - 長さが同じ値を k1 へ書き込む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 書き込みの戻り値が CPLAT_OK であること。
    // [確認_正常系] - 書き込みの後の origin.value_offset() の戻り値が、収まる空きが手前にあればその先頭、なければ書き込みの前の位置であること。
    EXPECT_EQ(space.offset_after, origin.value_offset(ht, "k1"));
    (void)cplat_hashtable_find_value_ref(ht, "k1", &actual_value);
    EXPECT_STREQ("cccc", static_cast<const char *>(actual_value)); // [確認_正常系] - 値が "cccc" であること。
    (void)cplat_hashtable_find_value_ref(ht, "k2", &actual_neighbor);
    // [確認_正常系] - 隣の値が "bbbb" のままであること。
    EXPECT_STREQ("bbbb", static_cast<const char *>(actual_neighbor));
    (void)cplat_hashtable_find_timestamp_val(ht, "k1", &actual_time);
    // [確認_正常系] - 更新時刻の秒が、cplat_utc_time_now() の返した値であること。
    EXPECT_EQ(write_time.tv_sec, actual_time.tv_sec);
    // [確認_正常系] - 更新時刻のナノ秒が、cplat_utc_time_now() の返した値であること。
    EXPECT_EQ(write_time.tv_nsec, actual_time.tv_nsec);
    (void)cplat_hashtable_get_table_generation(ht, &generation_after);
    EXPECT_EQ(generation_before + 1U, generation_after); // [確認_正常系] - 世代番号が 1 だけ進むこと。
    (void)cplat_hashtable_count_status(ht, &in_use, &deleted, &empty);
    EXPECT_EQ(4U - space.freed_count, in_use); // [確認_正常系] - 使用中の件数が、回収した k0 を除いた件数であること。
    EXPECT_EQ(0U, deleted); // [確認_正常系] - 削除済みの件数が 0 であること。
    EXPECT_EQ(space.freed_count, empty); // [確認_正常系] - 空の件数が、回収した件数であること。
    // [確認_正常系] - 書き込みの後の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_hashtable_validate(ht));

    // Cleanup
    cplat_hashtable_dispose(ht);
}

INSTANTIATE_TEST_SUITE_P(Operations, hashtableSameLengthTest,
                         Combine(Values(same_length_case{"update", write_by_update, false},
                                        same_length_case{"update_rec", write_by_update_rec, false},
                                        same_length_case{"upsert", write_by_upsert, false},
                                        same_length_case{"add_deleted", write_by_add, true},
                                        same_length_case{"upsert_deleted", write_by_upsert, true}),
                                 Values(leading_space_case{"no_space", "xxxx", 0, 7, 7},
                                        leading_space_case{"small_space", "x", 1, 4, 4},
                                        leading_space_case{"fitting_space", "xxxx", 1, 7, 0})),
                         [](const TestParamInfo<std::tuple<same_length_case, leading_space_case>> &param_info) {
                             return std::string(std::get<0>(param_info.param).name) + "_" +
                                    std::get<1>(param_info.param).name;
                         });

// 空きがない領域と空の文字列でも、長さが同じ値への更新が成功することの確認
TEST_F(hashtableVariableStringTest, same_length_update_succeeds_without_free_space)
{
    // Arrange
    cplat_hashtable_config config = variable_config_with_capacity(2, 16, 5);
    cplat_hashtable *ht = nullptr;
    const void *actual_full = nullptr;
    const void *actual_empty = nullptr;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", "xyz", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_add = cplat_hashtable_add(
        ht, "b", "",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 残りの 1 バイトに、空の文字列を追加して満杯にする。
    int actual_ret_full = cplat_hashtable_update(ht, "a", "XYZ"); // [手順] - 満杯のまま、同じ長さの値へ更新する。
    int actual_ret_empty = cplat_hashtable_update(ht, "b", ""); // [手順] - 空の文字列を空の文字列へ更新する。
    int actual_ret_longer = cplat_hashtable_update(ht, "a", "wxyz"); // [手順] - 満杯のまま、長い値へ更新する。
    (void)cplat_hashtable_find_value_ref(ht, "a", &actual_full);
    (void)cplat_hashtable_find_value_ref(ht, "b", &actual_empty);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_add); // [確認_正常系] - 満杯にする追加の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_full); // [確認_正常系] - 満杯での同じ長さの更新の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_empty); // [確認_正常系] - 空の文字列どうしの更新の戻り値が CPLAT_OK であること。
    // [確認_異常系] - 満杯での長い値への更新の戻り値が CPLAT_ERR_STORAGE_FULL であること。
    EXPECT_EQ(CPLAT_ERR_STORAGE_FULL, actual_ret_longer);
    // [確認_正常系] - 値が、最後に成功した更新の "XYZ" であること。
    EXPECT_STREQ("XYZ", static_cast<const char *>(actual_full));
    EXPECT_STREQ("", static_cast<const char *>(actual_empty)); // [確認_正常系] - 値が空の文字列であること。
    // [確認_正常系] - 更新の後の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_hashtable_validate(ht));

    // Cleanup
    cplat_hashtable_dispose(ht);
}
