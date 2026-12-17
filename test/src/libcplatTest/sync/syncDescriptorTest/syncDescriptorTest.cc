#include <testfw.h>

#include <cplat/crt/stdlib.h>
#include <cplat/sync/sync_descriptor.h>

#include <mock_cplat.h>

#include <cstring>

using testing::_;
using testing::DoDefault;
using testing::NiceMock;
using testing::Return;

// export / import が不正引数を拒否することの確認
TEST(syncDescriptorTest, rejects_invalid_export_and_import_arguments)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;

    // Pre-Assert

    // Act
    int export_identity_result = cplat_internal_interprocess_sync_descriptor_export(
        nullptr, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &descriptor_size); // [手順] - identity に nullptr を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int export_size_result = cplat_internal_interprocess_sync_descriptor_export(
        "identity", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        nullptr); // [手順] - サイズ格納先に nullptr を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int import_descriptor_result = cplat_internal_interprocess_sync_descriptor_import(
        nullptr, sizeof(descriptor), CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - descriptor に nullptr を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int import_identity_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, sizeof(descriptor), CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        nullptr); // [手順] - identity 格納先に nullptr を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr identity に対する cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, export_identity_result);
    // [確認_異常系] - nullptr サイズ格納先に対する cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, export_size_result);
    // [確認_異常系] - nullptr descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, import_descriptor_result);
    // [確認_異常系] - nullptr identity 格納先に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, import_identity_result);
}

// identity 長 0 とサイズ不一致を拒否することの確認
TEST(syncDescriptorTest, rejects_zero_and_mismatched_identity_lengths)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
                            descriptor, &descriptor_size));

    // Pre-Assert

    // Act
    descriptor[8] = 0U;
    descriptor[9] = 0U;
    descriptor[10] = 0U;
    descriptor[11] = 0U;
    int zero_length_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, 20U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - identity length 0 の descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int short_descriptor_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - identity length とサイズが一致しない descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。

    // Assert
    // [確認_異常系] - identity length 0 に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, zero_length_result);
    // [確認_異常系] - identity length とサイズが一致しない descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, short_descriptor_result);
}

// identity が同じ種別とバックエンドで往復することの確認
TEST(syncDescriptorTest, exports_and_imports_identity)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr; // [状態] - 出力バッファーと identity 格納先を用意する。

    // Pre-Assert

    // Act
    int export_result = cplat_internal_interprocess_sync_descriptor_export(
        "lock-path", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &descriptor_size); // [手順] - identity "lock-path" を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int import_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - 同じ種別とバックエンドを指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, export_result);
    // [確認_正常系] - cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, import_result);
    ASSERT_NE(nullptr, identity);        // [確認_正常系] - import した identity が nullptr 以外であること。
    EXPECT_STREQ("lock-path", identity); // [確認_正常系] - import した identity が "lock-path" であること。

    // Cleanup
    cplat_free(identity);
}

// identity 確保失敗が OUT_OF_MEMORY になることの確認
TEST(syncDescriptorTest, reports_out_of_memory_when_identity_allocation_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
                            descriptor, &descriptor_size));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返して identity 確保を失敗させ、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr)).WillRepeatedly(DoDefault());

    // Act
    int result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result);
    // [確認_異常系] - identity が nullptr であること。(確保失敗時に identity が設定されないことの確認)
    EXPECT_EQ(nullptr, identity);
}

// 省略と容量不足で必要サイズを返すことの確認
TEST(syncDescriptorTest, reports_required_size_for_absent_and_small_buffers)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t absent_size = 0U;
    size_t small_size = 1U;

    // Pre-Assert

    // Act
    int absent_result = cplat_internal_interprocess_sync_descriptor_export(
        "identity", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, nullptr,
        &absent_size); // [手順] - descriptor を省略して必要サイズを問い合わせるため、nullptr を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int small_result = cplat_internal_interprocess_sync_descriptor_export(
        "identity", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &small_size); // [手順] - 容量不足の descriptor を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。

    // Assert
    // [確認_正常系] - descriptor 省略時の cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, absent_result);
    // [確認_異常系] - 容量不足の descriptor に対する cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, small_result);
    // [確認_正常系] - small_size が absent_size と一致すること。(両方の呼び出しが同じ必要サイズを返すことの確認)
    EXPECT_EQ(absent_size, small_size);
}

// 壊れたヘッダー各欄を拒否することの確認
TEST(syncDescriptorTest, rejects_each_corrupt_header_field)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    unsigned char original[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
                            descriptor, &descriptor_size));
    memcpy(original, descriptor, descriptor_size);

    // Pre-Assert

    // Act
    const size_t kShortHeaderSize = CPLAT_INTERPROCESS_SYNC_DESCRIPTOR_HEADER_SIZE - 1U;
    int short_header_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, kShortHeaderSize, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - ヘッダーより短い descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    descriptor[0] ^= 0xffU;
    int magic_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - magic が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    memcpy(descriptor, original, descriptor_size);
    descriptor[4]++;
    int version_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - version が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    memcpy(descriptor, original, descriptor_size);
    descriptor[5]++;
    int kind_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - kind が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    memcpy(descriptor, original, descriptor_size);
    descriptor[6]++;
    int backend_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - backend が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    memcpy(descriptor, original, descriptor_size);
    descriptor[8]++;
    int length_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity); // [手順] - identity 長と全体サイズが異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。

    // Assert
    // [確認_異常系] - ヘッダーより短い descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, short_header_result);
    // [確認_異常系] - magic が異なる descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, magic_result);
    // [確認_異常系] - version が異なる descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, version_result);
    // [確認_異常系] - kind が異なる descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, kind_result);
    // [確認_異常系] - backend が異なる descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, backend_result);
    // [確認_異常系] - identity 長と全体サイズが異なる descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, length_result);
    // [確認_異常系] - identity が nullptr であること。(不正 descriptor から identity が生成されないことの確認)
    EXPECT_EQ(nullptr, identity);
}
