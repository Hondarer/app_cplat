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

} // namespace

class hashtableTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// cplat_hashtable_required_size の不正な引数 (NULL config, 両方 NULL の出力先) の拒否確認
TEST_F(hashtableTest, required_size_rejects_null_arguments)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。

    // Pre-Assert

    // Act
    int actual_ret_null_config = cplat_hashtable_required_size(
        nullptr, &mgmt_size,
        &data_size); // [手順] - config に nullptr を指定して cplat_hashtable_required_size() を呼び出す。
    int actual_ret_null_both = cplat_hashtable_required_size(
        &config, nullptr,
        nullptr); // [手順] - 両方の出力先 に nullptr を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - config に nullptr を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_config);
    // [確認_異常系] - 両方の出力先に nullptr を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_both);
}

// cplat_hashtable_required_size で片側の出力先のみ NULL を指定した場合に正常取得できることの確認
TEST_F(hashtableTest, required_size_allows_partial_query)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 0;
    size_t data_size = 0;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。

    // Pre-Assert

    // Act
    int actual_ret_only_mgmt = cplat_hashtable_required_size(
        &config, &mgmt_size,
        nullptr); // [手順] - データ側だけに nullptr を指定して cplat_hashtable_required_size() を呼び出す。
    int actual_ret_only_data = cplat_hashtable_required_size(
        &config, nullptr,
        &data_size); // [手順] - 管理側だけに nullptr を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_正常系] - 管理側だけを問い合わせた cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_only_mgmt);
    EXPECT_GT(mgmt_size, 0u); // [確認_正常系] - mgmt_size が 0 より大きいこと。(管理領域サイズが取得できたことの確認)
    // [確認_正常系] - データ側だけを問い合わせた cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_only_data);
    EXPECT_GT(data_size, 0u); // [確認_正常系] - data_size が 0 より大きいこと。(データ領域サイズが取得できたことの確認)
}

// cplat_hashtable_create の不正な config パラメーター (capacity, key_size, value_size, lifetime 等) の拒否確認
TEST_F(hashtableTest, create_rejects_invalid_config)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);

    fill_config(&config, 0, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - capacity 0 の設定を用意する。

    // Pre-Assert

    // Act
    int actual_ret_null_out =
        cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                               nullptr); // [手順] - ht_out に nullptr を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_null_config =
        cplat_hashtable_create(nullptr, nullptr, 0, nullptr, 0,
                               &ht); // [手順] - config に nullptr を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_capacity = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - capacity 0 を指定して cplat_hashtable_create() を呼び出す。
    fill_config(&config, 4, 0, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    int actual_ret_key_size = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - key_size 0 を指定して cplat_hashtable_create() を呼び出す。
    fill_config(&config, 4, 8, 0, 5, CPLAT_HASHTABLE_KEY_STRING);
    int actual_ret_value_size = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - value_size 0 を指定して cplat_hashtable_create() を呼び出す。
    fill_config(&config, 4, 8, 8, 1, CPLAT_HASHTABLE_KEY_STRING);
    int actual_ret_lifetime = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - lifetime 1 を指定して cplat_hashtable_create() を呼び出す。
    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    {
        int invalid_key_type = 2;
        std::memcpy(&config.key_type, &invalid_key_type, sizeof(config.key_type));
    }
    int actual_ret_key_type =
        cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                               &ht); // [手順] - 不正な key_type を指定して cplat_hashtable_create() を呼び出す。
    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    {
        int invalid_scope = 2;
        std::memcpy(&config.timestamp_scope, &invalid_scope, sizeof(config.timestamp_scope));
    }
    int actual_ret_scope =
        cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                               &ht); // [手順] - 不正な timestamp_scope を指定して cplat_hashtable_create() を呼び出す。
    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定へ戻す。
    unsigned char mgmt_only[8];
    unsigned char data_only[8];
    int actual_ret_mgmt_only = cplat_hashtable_create(
        &config, mgmt_only, sizeof(mgmt_only), nullptr, 0,
        &ht); // [手順] - 管理領域だけ nullptr 以外を指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_data_only = cplat_hashtable_create(
        &config, nullptr, 0, data_only, sizeof(data_only),
        &ht); // [手順] - データ領域だけ nullptr 以外を指定して cplat_hashtable_create() を呼び出す。

    // Assert
    // [確認_異常系] - ht_out に nullptr を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_out);
    // [確認_異常系] - config に nullptr を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_config);
    // [確認_異常系] - capacity 0 を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_capacity);
    // [確認_異常系] - key_size 0 を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_key_size);
    // [確認_異常系] - value_size 0 を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_value_size);
    // [確認_異常系] - lifetime 1 を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_lifetime);
    // [確認_異常系] - 不正な key_type を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_key_type);
    // [確認_異常系] - 不正な timestamp_scope を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_scope);
    // [確認_異常系] - 管理領域だけ nullptr 以外を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_mgmt_only);
    // [確認_異常系] - データ領域だけ nullptr 以外を渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_data_only);
    EXPECT_EQ(nullptr, ht); // [確認_異常系] - ht が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
}

// cplat_hashtable_required_size の不正な config パラメーターの拒否確認
TEST_F(hashtableTest, required_size_rejects_invalid_config)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;

    fill_config(&config, 0, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - capacity 0 の設定を用意する。

    // Pre-Assert

    // Act
    int actual_ret_capacity = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - capacity 0 を指定して cplat_hashtable_required_size() を呼び出す。
    fill_config(&config, 4, 0, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    int actual_ret_key_size = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - key_size 0 を指定して cplat_hashtable_required_size() を呼び出す。
    fill_config(&config, 4, 8, 0, 5, CPLAT_HASHTABLE_KEY_STRING);
    int actual_ret_value_size = cplat_hashtable_required_size(
        &config, &mgmt_size,
        &data_size); // [手順] - value_size 0 を指定して cplat_hashtable_required_size() を呼び出す。
    fill_config(&config, 4, 8, 8, 1, CPLAT_HASHTABLE_KEY_STRING);
    int actual_ret_lifetime = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - lifetime 1 を指定して cplat_hashtable_required_size() を呼び出す。
    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    {
        int invalid_key_type = 2;
        std::memcpy(&config.key_type, &invalid_key_type, sizeof(config.key_type));
    }
    int actual_ret_key_type = cplat_hashtable_required_size(
        &config, &mgmt_size,
        &data_size); // [手順] - 不正な key_type を指定して cplat_hashtable_required_size() を呼び出す。
    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING);
    {
        int invalid_scope = 2;
        std::memcpy(&config.timestamp_scope, &invalid_scope, sizeof(config.timestamp_scope));
    }
    int actual_ret_scope = cplat_hashtable_required_size(
        &config, &mgmt_size,
        &data_size); // [手順] - 不正な timestamp_scope を指定して cplat_hashtable_required_size() を呼び出す。

    // Assert
    // [確認_異常系] - capacity 0 を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_capacity);
    // [確認_異常系] - key_size 0 を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_key_size);
    // [確認_異常系] - value_size 0 を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_value_size);
    // [確認_異常系] - lifetime 1 を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_lifetime);
    // [確認_異常系] - 不正な key_type を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_key_type);
    // [確認_異常系] - 不正な timestamp_scope を渡した cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_scope);
}

// 外部バッファーを用いたハッシュ テーブルの作成・アタッチ・検証・検索の確認
TEST_F(hashtableTest, external_buffer_attach_and_validate)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_needed = 0;
    size_t data_needed = 0;
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *reattached = nullptr;
    std::vector<unsigned char> value(8, 3);
    const void *found = nullptr;
    unsigned char small_mgmt[8];

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 外部バッファー用の設定を用意する。
    std::memset(small_mgmt, 0xAB, sizeof(small_mgmt));            // [状態] - 不足バッファーのセンチネルを埋める。

    // Pre-Assert

    // Act
    int actual_ret_size = cplat_hashtable_required_size(
        &config, &mgmt_needed, &data_needed); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。
    std::vector<unsigned char> buf_mgmt(mgmt_needed, 0);
    std::vector<unsigned char> buf_data(data_needed, 0);
    std::vector<unsigned char> small_data(1, 0);
    int actual_ret_small_mgmt = cplat_hashtable_create(
        &config, small_mgmt, sizeof(small_mgmt), buf_data.data(), buf_data.size(),
        &ht); // [手順] - 管理領域だけ不足したバッファーを指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_small_data = cplat_hashtable_create(
        &config, buf_mgmt.data(), buf_mgmt.size(), small_data.data(), small_data.size(),
        &ht); // [手順] - データ領域だけ不足したバッファーを指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_create = cplat_hashtable_create(
        &config, buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(),
        &ht); // [手順] - 十分な管理領域とデータ領域を指定して cplat_hashtable_create() を呼び出す。
    (void)cplat_hashtable_add(
        ht, "fig", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - キーを指定して cplat_hashtable_add() を呼び出す。
    std::vector<unsigned char> buf_mgmt2 = buf_mgmt;
    std::vector<unsigned char> buf_data2 = buf_data;
    int actual_ret_attach = cplat_hashtable_attach(
        buf_mgmt2.data(), buf_mgmt2.size(), buf_data2.data(), buf_data2.size(),
        &reattached); // [手順] - 複製した管理領域とデータ領域を指定して cplat_hashtable_attach() を呼び出す。
    int actual_ret_validate = cplat_hashtable_validate(reattached); // [手順] - cplat_hashtable_validate() を呼び出す。
    int actual_ret_find = cplat_hashtable_find_value_ref(
        reattached, "fig",
        &found); // [手順] - 再接続したハンドルを指定して cplat_hashtable_find_value_ref() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_hashtable_required_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_size);
    // [確認_異常系] - 管理領域だけ不足したバッファーを渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_small_mgmt);
    // [確認_異常系] - small_mgmt[0] が 0xAB であること。(不足時に管理領域バッファーを書き換えなかったことの確認)
    EXPECT_EQ(0xAB, small_mgmt[0]);
    // [確認_異常系] - データ領域だけ不足したバッファーを渡した cplat_hashtable_create() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_small_data);
    // [確認_正常系] - 十分な外部バッファーを渡した cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);
    EXPECT_EQ(CPLAT_OK, actual_ret_attach); // [確認_正常系] - cplat_hashtable_attach() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_hashtable_validate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_validate);
    // [確認_正常系] - 再接続後の cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_find);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - 外部バッファーの destroy を呼ぶ。
    cplat_hashtable_dispose(reattached);
}

// 同一外部バッファーへの複数ハンドル アタッチにおいて一方の破棄が他方に影響しないことの確認
TEST_F(hashtableTest, attach_shares_buffer_without_corrupting_other_handle)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_needed = 0;
    size_t data_needed = 0;
    cplat_hashtable *ht1 = nullptr;
    cplat_hashtable *ht2 = nullptr;
    std::vector<unsigned char> value(8, 3);
    const void *found = nullptr;

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 外部バッファー用の設定を用意する。
    (void)cplat_hashtable_required_size(&config, &mgmt_needed, &data_needed);
    std::vector<unsigned char> buf_mgmt(mgmt_needed, 0);
    std::vector<unsigned char> buf_data(data_needed, 0); // [状態] - 同一の外部バッファーを 1 組だけ用意する。

    // Pre-Assert

    // Act
    int actual_ret_create =
        cplat_hashtable_create(&config, buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(),
                               &ht1); // [手順] - 外部バッファーを指定して cplat_hashtable_create() を呼び出す。
    int actual_ret_attach =
        cplat_hashtable_attach(buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(),
                               &ht2); // [手順] - 同一のバッファーを指定して cplat_hashtable_attach() を呼び出す。
    int actual_ret_add = cplat_hashtable_add(
        ht1, "shared", value.data(),
        CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE); // [手順] - 一方のハンドルを指定して cplat_hashtable_add() を呼び出す。
    int actual_ret_find_via_ht2 = cplat_hashtable_find_value_ref(
        ht2, "shared", &found); // [手順] - もう一方のハンドルを指定して cplat_hashtable_find_value_ref() を呼び出す。
    cplat_hashtable_dispose(
        ht2); // [手順] - owns_buffer が 0 のため共有バッファーは解放されない状態で、一方のハンドルを指定して cplat_hashtable_dispose() を呼び出す。
    int actual_ret_find_via_ht1_after_dispose = cplat_hashtable_find_value_ref(
        ht1, "shared",
        &found); // [手順] - 破棄後にもう一方のハンドルを指定して cplat_hashtable_find_value_ref() を呼び出す。

    // Assert
    // [確認_正常系] - 外部バッファーを渡した cplat_hashtable_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_create);
    // [確認_正常系] - 同一バッファーに対する cplat_hashtable_attach() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_attach);
    // [確認_正常系] - ht2 が ht1 以外であること。(内部管理データが別々に確保されたことの確認)
    EXPECT_NE(static_cast<const void *>(ht1), static_cast<const void *>(ht2));
    // [確認_正常系] - 一方のハンドルでの cplat_hashtable_add() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_add);
    // [確認_正常系] - もう一方のハンドルでの cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。(追加内容がもう一方のハンドルから見えることの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_find_via_ht2);
    // [確認_正常系] - 一方の dispose 後の cplat_hashtable_find_value_ref() の戻り値が CPLAT_OK であること。(他方が動作を続けることの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_find_via_ht1_after_dispose);

    // Cleanup
    cplat_hashtable_dispose(ht1); // [破棄] - 残ったハンドルを破棄する。
}

// cplat_hashtable_create でメモリ確保失敗時に OUT_OF_MEMORY を返すことの確認
TEST_F(hashtableTest, create_returns_out_of_memory_when_calloc_fails)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _)).WillOnce(Return(nullptr));

    // Act
    int actual_ret = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                            &ht); // [手順] - 内部確保を指定して cplat_hashtable_create() を呼び出す。

    // Assert
    // [確認_異常系] - 確保に失敗するときの cplat_hashtable_create() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, ht); // [確認_異常系] - ht が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
}

// cplat_hashtable_create で内部管理データ確保失敗時に確保済み領域が解放されることの確認
TEST_F(hashtableTest, create_frees_buffer_when_handle_calloc_fails)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 妥当な設定を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目 (管理領域+データ領域) は製品 (prod) の処理へ委譲する。
    // [Pre-Assert手順] - cplat_calloc() から 2 回目 (内部管理データ) は nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _)).WillOnce(DoDefault()).WillOnce(Return(nullptr));
    EXPECT_CALL(mock_cplat_, cplat_free(_))
        .Times(
            1); // [Pre-Assert確認_異常系] - cplat_free() が 1 回呼び出されること。(確保済みの管理領域+データ領域が解放されたことの確認)

    // Act
    int actual_ret = cplat_hashtable_create(&config, nullptr, 0, nullptr, 0,
                                            &ht); // [手順] - 内部確保を指定して cplat_hashtable_create() を呼び出す。

    // Assert
    // [確認_異常系] - 内部管理データの確保に失敗するときの cplat_hashtable_create() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, ht); // [確認_異常系] - ht が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
}

// cplat_hashtable_attach で内部管理データ確保失敗時に OUT_OF_MEMORY を返すことの確認
TEST_F(hashtableTest, attach_returns_out_of_memory_when_calloc_fails)
{
    // Arrange
    cplat_hashtable_config config = {};
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *attached = reinterpret_cast<cplat_hashtable *>(1);
    size_t mgmt_needed = 0;
    size_t data_needed = 0;

    fill_config(&config, 4, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 外部バッファー用の設定を用意する。
    (void)cplat_hashtable_required_size(&config, &mgmt_needed, &data_needed);
    std::vector<unsigned char> buf_mgmt(mgmt_needed, 0);
    std::vector<unsigned char> buf_data(data_needed, 0);

    (void)cplat_hashtable_create(&config, buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(),
                                 &ht); // [状態] - 外部バッファーへ構築しておく。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から、内部管理データの確保に対して nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _)).WillOnce(Return(nullptr));

    // Act
    int actual_ret = cplat_hashtable_attach(
        buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(),
        &attached); // [手順] - 同じ外部バッファーを指定して cplat_hashtable_attach() を呼び出す。

    // Assert
    // [確認_異常系] - 内部管理データの確保に失敗するときの cplat_hashtable_attach() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    // [確認_異常系] - attached が nullptr であること。(失敗後の ht_out が nullptr になったことの確認)
    EXPECT_EQ(nullptr, attached);

    // Cleanup
    cplat_hashtable_dispose(ht); // [破棄] - ハッシュ テーブルを破棄する。
}

// cplat_hashtable_dispose に NULL を渡しても安全に無視されることの確認
TEST_F(hashtableTest, destroy_null_is_safe)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_free(_)).Times(0); // [Pre-Assert確認_正常系] - cplat_free() が呼び出されないこと。

    // Act
    cplat_hashtable_dispose(nullptr); // [手順] - nullptr を指定して cplat_hashtable_dispose() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(nullptr を渡した cplat_hashtable_dispose() がクラッシュしないことの確認)
}
