#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/hashtable/hashtable.h>
#include <mock_cplat.h>

#include <cstdint>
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
    config->timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    config->key_size = key_size;
    config->value_size = value_size;
    config->lifetime = lifetime;
}

} // namespace

class hashtableMoreTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// cplat_hashtable_attach に不正なバッファーや破損データを渡した場合のエラー返却の確認
TEST_F(hashtableMoreTest, attach_rejects_invalid_buffers)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_needed = 0;
    size_t data_needed = 0;
    cplat_hashtable *ht = nullptr;
    cplat_hashtable *attached = reinterpret_cast<cplat_hashtable *>(1);
    std::vector<unsigned char> value(8, 1);

    fill_config(&config, 2, 8, 8, 5, CPLAT_HASHTABLE_KEY_STRING); // [状態] - 外部バッファー用の設定を用意する。

    // Pre-Assert

    // Act
    (void)cplat_hashtable_required_size(&config, &mgmt_needed, &data_needed);
    std::vector<unsigned char> buf_mgmt(mgmt_needed, 0);
    std::vector<unsigned char> buf_data(data_needed, 0);
    (void)cplat_hashtable_create(&config, buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(), &ht);
    (void)cplat_hashtable_add(ht, "a", value.data(), CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE);
    int actual_ret_null = cplat_hashtable_attach(
        nullptr, mgmt_needed, buf_data.data(), buf_data.size(),
        &attached); // [手順] - buf_mgmt に nullptr を指定して cplat_hashtable_attach() を呼び出す。
    int actual_ret_small = cplat_hashtable_attach(
        buf_mgmt.data(), 4, buf_data.data(), buf_data.size(),
        &attached); // [手順] - 短すぎる buf_mgmt_size を指定して cplat_hashtable_attach() を呼び出す。
    std::vector<unsigned char> bad_magic = buf_mgmt;
    bad_magic[0] ^= 0xFF;
    int actual_ret_magic = cplat_hashtable_attach(
        bad_magic.data(), bad_magic.size(), buf_data.data(), buf_data.size(),
        &attached); // [手順] - マジックを壊した管理領域を指定して cplat_hashtable_attach() を呼び出す。
    std::vector<unsigned char> bad_version = buf_mgmt;
    bad_version[4] = 9;
    int actual_ret_version = cplat_hashtable_attach(
        bad_version.data(), bad_version.size(), buf_data.data(), buf_data.size(),
        &attached); // [手順] - 版番号を壊した管理領域を指定して cplat_hashtable_attach() を呼び出す。
    std::vector<unsigned char> small_data(1, 0);
    int actual_ret_small_data = cplat_hashtable_attach(
        buf_mgmt.data(), buf_mgmt.size(), small_data.data(), small_data.size(),
        &attached); // [手順] - 短すぎる buf_data_size を指定して cplat_hashtable_attach() を呼び出す。
    int actual_ret_ok =
        cplat_hashtable_attach(buf_mgmt.data(), buf_mgmt.size(), buf_data.data(), buf_data.size(),
                               &attached); // [手順] - 正常な複製を指定して cplat_hashtable_attach() を呼び出す。

    // Assert
    // [確認_異常系] - buf_mgmt に nullptr を渡した cplat_hashtable_attach() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null);
    // [確認_異常系] - 短すぎる管理領域を渡した cplat_hashtable_attach() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_small);
    // [確認_異常系] - マジックが一致しない管理領域を渡した cplat_hashtable_attach() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_ret_magic);
    // [確認_異常系] - 版番号が一致しない管理領域を渡した cplat_hashtable_attach() の戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, actual_ret_version);
    // [確認_異常系] - 短すぎるデータ領域を渡した cplat_hashtable_attach() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_small_data);
    // [確認_正常系] - 正常な複製に対する cplat_hashtable_attach() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_ok);

    // Cleanup
    cplat_hashtable_dispose(ht);
    cplat_hashtable_dispose(attached);
}

// サイズ乗算がオーバーフローする設定において cplat_hashtable_required_size および create が INVALID_ARGUMENT を返すことの確認
TEST_F(hashtableMoreTest, required_size_rejects_overflowing_layout)
{
    // Arrange
    cplat_hashtable_config config = {};
    size_t mgmt_size = 1;
    size_t data_size = 1;
    cplat_hashtable *ht = reinterpret_cast<cplat_hashtable *>(1);

    fill_config(&config, (SIZE_MAX / sizeof(uint64_t)) + 1u, 8, 8, 5,
                CPLAT_HASHTABLE_KEY_STRING); // [状態] - 乗算がオーバーフローする capacity を用意する。

    // Pre-Assert

    // Act
    int actual_ret_size = cplat_hashtable_required_size(
        &config, &mgmt_size, &data_size); // [手順] - 設定を指定して cplat_hashtable_required_size() を呼び出す。
    int actual_ret_create = cplat_hashtable_create(
        &config, nullptr, 0, nullptr, 0, &ht); // [手順] - 同じ設定を指定して cplat_hashtable_create() を呼び出す。

    // Assert
    // [確認_異常系] - オーバーフローする設定に対する cplat_hashtable_required_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_size);
    // [確認_異常系] - オーバーフローする設定に対する cplat_hashtable_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_create);
    // [確認_異常系] - mgmt_size が 1 であること。(失敗時に mgmt_size を書き換えなかったことの確認)
    EXPECT_EQ(1u, mgmt_size);
    // [確認_異常系] - data_size が 1 であること。(失敗時に data_size を書き換えなかったことの確認)
    EXPECT_EQ(1u, data_size);
}

