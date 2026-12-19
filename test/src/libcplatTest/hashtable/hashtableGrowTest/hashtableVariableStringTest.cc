#include <testfw.h>

#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstring>
#include <string>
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

// cplat_hashtable_compact による明示的圧縮で断片化が解消され空き領域への追加が可能になることの確認
TEST_F(hashtableVariableStringTest, explicit_compaction_enables_fragmented_add_and_invalidates_moved_reference)
{
    // Arrange
    cplat_hashtable_config config = variable_config(32, 20);
    cplat_hashtable *ht = nullptr;
    const void *before_compact = nullptr;
    const void *after_compact = nullptr;
    const void *key_before_compact = nullptr;
    const void *key_after_compact = nullptr;
    const void *added = nullptr;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "a", "1111", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "b", "2222", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "c", "3333", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_find_value_ref(ht, "c", &before_compact);
    uint64_t c_record = 0;
    (void)cplat_hashtable_find_recno(ht, "c", &c_record);
    (void)cplat_hashtable_get_key_ref(ht, c_record, &key_before_compact, nullptr);
    (void)cplat_hashtable_delete(ht, "b");
    (void)cplat_hashtable_purge_deleted(ht);
    int actual_ret_fragmented = cplat_hashtable_add(
        ht, "d", "55555",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 断片化状態でキーを指定して cplat_hashtable_add() を呼び出す。
    const void *after_failed_add = nullptr;
    (void)cplat_hashtable_find_value_ref(ht, "c", &after_failed_add);
    int actual_ret_compact = cplat_hashtable_compact(ht); // [手順] - cplat_hashtable_compact() を呼び出す。
    (void)cplat_hashtable_find_value_ref(ht, "c", &after_compact);
    (void)cplat_hashtable_get_key_ref(ht, c_record, &key_after_compact, nullptr);
    bool vacated_key_zeroed = static_cast<const unsigned char *>(key_before_compact)[0] == 0 &&
                              static_cast<const unsigned char *>(key_before_compact)[1] == 0;
    bool vacated_value_zeroed = true;
    for (size_t i = 0; i < std::strlen("3333") + 1u; i++)
    {
        vacated_value_zeroed = vacated_value_zeroed && (static_cast<const unsigned char *>(before_compact)[i] == 0);
    }
    int actual_ret_retry = cplat_hashtable_add(
        ht, "d", "55555",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 圧縮後にキーを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(ht, "d", &added);
    int actual_ret_validate = cplat_hashtable_validate(ht);
    std::string compacted_text = static_cast<const char *>(after_compact);
    std::string added_text = static_cast<const char *>(added);

    // Assert
    // [確認_異常系] - 圧縮前の断片化状態での cplat_hashtable_add() の戻り値が CPLAT_ERR_STORAGE_FULL であること。
    EXPECT_EQ(CPLAT_ERR_STORAGE_FULL, actual_ret_fragmented);
    // [確認_正常系] - after_failed_add が before_compact と一致すること。(失敗した追加では既存参照が変わらないことの確認)
    EXPECT_EQ(before_compact, after_failed_add);
    // [確認_正常系] - cplat_hashtable_compact() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_compact);
    // [確認_正常系] - after_compact が before_compact 以外であること。(圧縮により値アドレスが移動したことの確認)
    EXPECT_NE(before_compact, after_compact);
    // [確認_正常系] - key_after_compact が key_before_compact 以外であること。(圧縮によりキーアドレスが移動したことの確認)
    EXPECT_NE(key_before_compact, key_after_compact);
    // [確認_正常系] - vacated_key_zeroed が true であること。(移動元のキー領域がゼロクリアされたことの確認)
    EXPECT_TRUE(vacated_key_zeroed);
    // [確認_正常系] - vacated_value_zeroed が true であること。(移動元の値領域がゼロクリアされたことの確認)
    EXPECT_TRUE(vacated_value_zeroed);
    // [確認_正常系] - compacted_text が "3333" であること。(移動後も値の内容が保たれていることの確認)
    EXPECT_EQ("3333", compacted_text);
    // [確認_正常系] - 圧縮後の cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_retry);
    // [確認_正常系] - 追加したキーに対する cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_find);
    // [確認_正常系] - added_text が "55555" であること。(追加された値が一致することの確認)
    EXPECT_EQ("55555", added_text);
    // [確認_正常系] - cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// cplat_hashtable_compact が NULL 引数でエラーとなり固定長テーブルでは no-op として成功することの確認
TEST_F(hashtableVariableStringTest, compact_accepts_null_and_is_noop_for_fixed_fields)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    const void *before = nullptr;
    const void *after = nullptr;

    config.capacity = 1;
    config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.value_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
    config.key_size = 8;
    config.value_size = 8;
    config.lifetime = 5;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0, &ht);
    (void)cplat_hashtable_add(ht, "key", "value", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_find_value_ref(ht, "key", &before);
    int actual_ret_null =
        cplat_hashtable_compact(nullptr); // [手順] - ht に nullptr を指定して cplat_hashtable_compact() を呼び出す。
    int actual_ret_compact =
        cplat_hashtable_compact(ht); // [手順] - 固定長テーブルに対して cplat_hashtable_compact() を呼び出す。
    (void)cplat_hashtable_find_value_ref(ht, "key", &after);
    std::string after_text = static_cast<const char *>(after);

    // Assert
    // [確認_異常系] - nullptr を渡した cplat_hashtable_compact() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null);
    // [確認_正常系] - 固定長テーブルでの cplat_hashtable_compact() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_compact);
    // [確認_正常系] - after が before と一致すること。(固定長では参照アドレスが変化しないことの確認)
    EXPECT_EQ(before, after);
    // [確認_正常系] - after_text が "value" であること。(値の内容が変化しないことの確認)
    EXPECT_EQ("value", after_text);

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

// 可変長ストレージ圧縮がブロックをオフセット順に隙間なく詰め直し末尾を解放することの確認
TEST_F(hashtableVariableStringTest, compaction_packs_blocks_in_offset_order_and_frees_the_tail)
{
    // Arrange
    cplat_hashtable_config config =
        variable_config_with_capacity(8, 64, 32); // [状態] - キー 64 バイト、値 32 バイトの可変長ストレージを用意する。
    cplat_hashtable *ht = nullptr;
    std::vector<long> actual_value_offsets;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    storage_origin origin(ht, config);
    (void)cplat_hashtable_add(ht, "k1", "aaaa", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k2", "bbbb", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k3", "cccc", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k4", "dddd", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_delete(ht, "k2");
    (void)cplat_hashtable_purge_deleted(ht);
    (void)cplat_hashtable_add(ht, "k5", "ee", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k6", "ffffff", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k7", "gg", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_update(ht, "k1", "hh");
    (void)cplat_hashtable_update(ht, "k3",
                                 "iiiiii"); // [手順] - 収まらない値を指定して cplat_hashtable_update() を呼び出す。
    int actual_ret_compact = cplat_hashtable_compact(ht); // [手順] - cplat_hashtable_compact() を呼び出す。
    for (const char *key : {"k1", "k5", "k3", "k4", "k6", "k7"})
    {
        actual_value_offsets.push_back(origin.value_offset(ht, key));
    }
    int actual_ret_add_after_compact = cplat_hashtable_add(
        ht, "k8", "jjj",
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 圧縮で空いた末尾にキーを指定して cplat_hashtable_add() を呼び出す。
    long actual_offset_after_compact = origin.value_offset(ht, "k8");
    int actual_ret_validate = cplat_hashtable_validate(ht);

    // Assert
    // [確認_正常系] - cplat_hashtable_compact() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_compact);
    // [確認_正常系] - actual_value_offsets が std::vector<long>({0, 3, 6, 13, 18, 25}) と一致すること。(compact がオフセット順に隙間なく詰め直したことの確認)
    EXPECT_EQ(std::vector<long>({0, 3, 6, 13, 18, 25}), actual_value_offsets);
    // [確認_正常系] - 圧縮後の cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add_after_compact);
    // [確認_正常系] - 圧縮後の追加後の origin.value_offset() の戻り値が 28 であること。(詰め直した末尾へ配置されたことの確認)
    EXPECT_EQ(28, actual_offset_after_compact);
    // [確認_正常系] - 圧縮と追加の後の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(ht);
}

// cplat_hashtable_resize 時に可変長ストレージが再パッキングされ参照が正しく移動することの確認
TEST_F(hashtableVariableStringTest, resize_repacks_variable_storage_and_moves_references)
{
    // Arrange
    cplat_hashtable_config config =
        variable_config_with_capacity(4, 64, 32); // [状態] - キー 64 バイト、値 32 バイトの可変長ストレージを用意する。
    cplat_hashtable_config grown =
        variable_config_with_capacity(8, 64, 32); // [状態] - capacity だけを 8 へ広げた設定を用意する。
    cplat_hashtable *ht = nullptr;
    const void *before_resize = nullptr;
    const void *after_resize = nullptr;
    std::vector<long> actual_offsets_before;
    std::vector<long> actual_offsets_after;

    // Pre-Assert

    // Act
    (void)cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                 &ht); // [手順] - 設定を指定して cplat_hashtable_create() を呼び出す。
    (void)cplat_hashtable_add(ht, "k1", "aaaa", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k2", "bbbb", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_add(ht, "k3", "cccc", CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    (void)cplat_hashtable_delete(ht, "k2");
    (void)cplat_hashtable_purge_deleted(ht); // [手順] - cplat_hashtable_purge_deleted() を呼び出す。
    {
        storage_origin origin(ht, config);

        for (const char *key : {"k1", "k3"})
        {
            actual_offsets_before.push_back(origin.value_offset(ht, key));
        }
        (void)cplat_hashtable_find_value_ref(ht, "k3", &before_resize);
    }
    int actual_ret_resize =
        cplat_hashtable_resize(ht, &grown); // [手順] - 広げた capacity を指定して cplat_hashtable_resize() を呼び出す。
    {
        storage_origin origin(ht, grown);

        for (const char *key : {"k1", "k3"})
        {
            actual_offsets_after.push_back(origin.value_offset(ht, key));
        }
        (void)cplat_hashtable_find_value_ref(ht, "k3", &after_resize);
    }
    std::string moved_text = static_cast<const char *>(after_resize);
    int actual_ret_validate = cplat_hashtable_validate(ht);

    // Assert
    // [確認_正常系] - actual_offsets_before が std::vector<long>({0, 10}) と一致すること。(resize 前は回収済みの空きブロックがそのまま残ることの確認)
    EXPECT_EQ(std::vector<long>({0, 10}), actual_offsets_before);
    EXPECT_EQ(CPLAT_OK, actual_ret_resize); // [確認_正常系] - cplat_hashtable_resize() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - actual_offsets_after が std::vector<long>({0, 5}) と一致すること。(resize が残すレコードをレコード番号順に隙間なく詰め直したことの確認)
    EXPECT_EQ(std::vector<long>({0, 5}), actual_offsets_after);
    // [確認_正常系] - after_resize が before_resize 以外であること。(resize が取得済みの可変長参照を移動させたことの確認)
    EXPECT_NE(before_resize, after_resize);
    // [確認_正常系] - moved_text が "cccc" であること。(詰め直した後も値の内容が変わらないことの確認)
    EXPECT_EQ("cccc", moved_text);
    // [確認_正常系] - resize 後の cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);

    // Cleanup
    cplat_hashtable_dispose(ht);
}
