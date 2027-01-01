#include <testfw.h>

#include <cplat/crt/stdlib.h>
#include <cplat/sync/sync_descriptor.h>

#include <mock_cplat.h>

#include <cstring>
#include <string>

using testing::_;
using testing::DoDefault;
using testing::NiceMock;
using testing::Return;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

// export / import が不正引数を拒否することの確認
TEST(syncDescriptorTest, rejects_invalid_export_and_import_arguments)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    unsigned int flags = 0U;

    // Pre-Assert

    // Act
    // [手順] - identity に nullptr を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int export_identity_result = cplat_internal_interprocess_sync_descriptor_export(
        nullptr, 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &descriptor_size);

    // [手順] - サイズ格納先に nullptr を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int export_size_result = cplat_internal_interprocess_sync_descriptor_export(
        "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        nullptr);

    // [手順] - descriptor に nullptr を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int import_descriptor_result = cplat_internal_interprocess_sync_descriptor_import(
        nullptr, sizeof(descriptor), CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);

    // [手順] - identity 格納先に nullptr を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int import_identity_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, sizeof(descriptor), CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        nullptr, &flags);

    // [手順] - flags 格納先に nullptr を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int import_flags_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, sizeof(descriptor), CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, nullptr);

    // Assert
    // [確認_異常系] - nullptr identity に対する cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, export_identity_result);

    // [確認_異常系] - nullptr サイズ格納先に対する cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, export_size_result);

    // [確認_異常系] - nullptr descriptor に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, import_descriptor_result);

    // [確認_異常系] - nullptr identity 格納先に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, import_identity_result);

    // [確認_異常系] - nullptr flags 格納先に対する cplat_internal_interprocess_sync_descriptor_import() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, import_flags_result);
}

// identity 長 0 とサイズ不一致を拒否することの確認
TEST(syncDescriptorTest, rejects_zero_and_mismatched_identity_lengths)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    unsigned int flags = 0U;

    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK,
                            CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor, &descriptor_size));

    // Pre-Assert

    // Act
    descriptor[8] = 0U;
    descriptor[9] = 0U;
    descriptor[10] = 0U;
    descriptor[11] = 0U;

    // [手順] - identity length 0 の descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int zero_length_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, 20U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, &identity,
        &flags);

    // [手順] - identity length とサイズが一致しない descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int short_descriptor_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);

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
    char *identity = nullptr;
    unsigned int flags = 0U; // [状態] - 出力バッファーと identity 格納先を用意する。

    // Pre-Assert

    // Act
    // [手順] - identity "lock-path" を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int export_result = cplat_internal_interprocess_sync_descriptor_export(
        "lock-path", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &descriptor_size);

    // [手順] - 同じ種別とバックエンドを指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int import_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);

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
    unsigned int flags = 0U;

    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK,
                            CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor, &descriptor_size));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返して identity 確保を失敗させ、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr)).WillRepeatedly(DoDefault());

    // Act
    int result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity,
        &flags); // [手順] - descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。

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
    // [手順] - descriptor を省略して必要サイズを問い合わせるため、nullptr を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int absent_result = cplat_internal_interprocess_sync_descriptor_export(
        "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, nullptr,
        &absent_size);

    // [手順] - 容量不足の descriptor を指定して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    int small_result = cplat_internal_interprocess_sync_descriptor_export(
        "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &small_size);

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
    unsigned int flags = 0U;

    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK,
                            CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor, &descriptor_size));
    memcpy(original, descriptor, descriptor_size);

    // Pre-Assert

    // Act
    const size_t kShortHeaderSize = CPLAT_INTERPROCESS_SYNC_DESCRIPTOR_HEADER_SIZE - 1U;

    // [手順] - ヘッダーより短い descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int short_header_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, kShortHeaderSize, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    descriptor[0] ^= 0xffU;

    // [手順] - magic が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int magic_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    memcpy(descriptor, original, descriptor_size);
    descriptor[4]++;

    // [手順] - version が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int version_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    memcpy(descriptor, original, descriptor_size);
    descriptor[5]++;

    // [手順] - kind が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int kind_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    memcpy(descriptor, original, descriptor_size);
    descriptor[6]++;

    // [手順] - backend が異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int backend_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    memcpy(descriptor, original, descriptor_size);
    descriptor[8]++;

    // [手順] - identity 長と全体サイズが異なる descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    int length_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);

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

struct FlagsRoundTripParam
{
    const char *name;
    cplat_internal_interprocess_sync_kind kind;
    unsigned int flags;
};

void PrintTo(const FlagsRoundTripParam &, std::ostream *);
void PrintTo(const FlagsRoundTripParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", kind: " << static_cast<int>(p.kind) << ", flags: " << p.flags;
}

class syncDescriptorFlagsTest : public TestWithParam<FlagsRoundTripParam>
{
};

// 開いたときの指定が、版 2 の offset 7 に格納され、読み込みで同じ値に戻ることの確認
TEST_P(syncDescriptorFlagsTest, flags_round_trip)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    unsigned int flags = 0xFFFFFFFFU; // [状態] - flags の格納先を、書き換わったことが分かる値にする。

    // Pre-Assert

    // Act
    // [手順] - 指定を渡して cplat_internal_interprocess_sync_descriptor_export() を呼び出す。
    const int export_result = cplat_internal_interprocess_sync_descriptor_export(
        "lock-path", GetParam().flags, GetParam().kind, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor,
        &descriptor_size);

    // [手順] - 書き出した descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    const int import_result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, GetParam().kind, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, &identity, &flags);

    // Assert
    EXPECT_EQ(CPLAT_OK, export_result); // [確認_正常系 回数=PARAM] - 書き出しの戻り値が CPLAT_OK であること。
    EXPECT_EQ(2, descriptor[4]);        // [確認_正常系 回数=PARAM] - 版が 2 であること。

    // [確認_正常系 回数=PARAM] - offset 7 が、指定した値であること。
    EXPECT_EQ(GetParam().flags, static_cast<unsigned int>(descriptor[7]));
    EXPECT_EQ(CPLAT_OK, import_result);  // [確認_正常系 回数=PARAM] - 読み込みの戻り値が CPLAT_OK であること。
    EXPECT_EQ(GetParam().flags, flags);  // [確認_正常系 回数=PARAM] - 読み込んだ flags が、指定した値であること。
    EXPECT_STREQ("lock-path", identity); // [確認_正常系 回数=PARAM] - identity が "lock-path" であること。

    // Cleanup
    cplat_free(identity);
}

INSTANTIATE_TEST_SUITE_P(, syncDescriptorFlagsTest,
                         Values(FlagsRoundTripParam{"lock_default", CPLAT_INTERPROCESS_SYNC_KIND_LOCK, 0U},
                                FlagsRoundTripParam{"lock_owner_only", CPLAT_INTERPROCESS_SYNC_KIND_LOCK,
                                                    CPLAT_INTERPROCESS_LOCK_OWNER_ONLY},
                                FlagsRoundTripParam{"rwlock_default", CPLAT_INTERPROCESS_SYNC_KIND_RWLOCK, 0U},
                                FlagsRoundTripParam{"rwlock_owner_only", CPLAT_INTERPROCESS_SYNC_KIND_RWLOCK,
                                                    CPLAT_INTERPROCESS_LOCK_OWNER_ONLY}),
                         [](const TestParamInfo<FlagsRoundTripParam> &param_info)
                         { return std::string(param_info.param.name); });

struct HeaderByteParam
{
    const char *name;
    size_t offset;
    unsigned int value;
    int expected;
};

void PrintTo(const HeaderByteParam &, std::ostream *);
void PrintTo(const HeaderByteParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", offset: " << p.offset << ", value: " << p.value << ", expected: " << p.expected;
}

class syncDescriptorHeaderByteTest : public TestWithParam<HeaderByteParam>
{
};

// 版 1 と、定義していない指定のビットを、保護なしで開ける形に読み替えずに拒否することの確認
TEST_P(syncDescriptorHeaderByteTest, import_checks_version_and_flags)
{
    // Arrange
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    char *identity = nullptr;
    unsigned int flags = 0xFFFFFFFFU; // [状態] - flags の格納先を、書き換わったことが分かる値にする。

    // [状態] - 正常な descriptor を生成する。
    // [状態確認] - cplat_internal_interprocess_sync_descriptor_export() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_interprocess_sync_descriptor_export(
                            "identity", 0U, CPLAT_INTERPROCESS_SYNC_KIND_LOCK,
                            CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE, descriptor, &descriptor_size));

    // [状態] - ヘッダーの 1 [byte] を、指定した値に変える。
    descriptor[GetParam().offset] = static_cast<unsigned char>(GetParam().value);

    // Pre-Assert

    // Act
    // [手順] - 変更した descriptor を指定して cplat_internal_interprocess_sync_descriptor_import() を呼び出す。
    const int actual_ret = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。

    // [確認_異常系 回数=PARAM] - 成功した場合だけ、identity の格納先に値が入ること。
    EXPECT_EQ(GetParam().expected != CPLAT_OK, identity == nullptr);

    // [確認_異常系 回数=PARAM] - 成功した場合だけ、flags の格納先が書き換えられること。
    EXPECT_EQ((GetParam().expected == CPLAT_OK) ? 0U : 0xFFFFFFFFU, flags);

    // Cleanup
    cplat_free(identity);
}

INSTANTIATE_TEST_SUITE_P(, syncDescriptorHeaderByteTest,
                         Values(HeaderByteParam{"version_1", 4U, 1U, CPLAT_ERR_VERSION_MISMATCH},
                                HeaderByteParam{"version_3", 4U, 3U, CPLAT_ERR_VERSION_MISMATCH},
                                HeaderByteParam{"flags_next_bit", 7U, 0x02U, CPLAT_ERR_CORRUPT_DESCRIPTOR},
                                HeaderByteParam{"flags_with_owner_only", 7U, 0x03U, CPLAT_ERR_CORRUPT_DESCRIPTOR},
                                HeaderByteParam{"flags_highest_bit", 7U, 0x81U, CPLAT_ERR_CORRUPT_DESCRIPTOR},
                                HeaderByteParam{"reserved_first", 12U, 0xFFU, CPLAT_OK},
                                HeaderByteParam{"reserved_last", 19U, 0xFFU, CPLAT_OK}),
                         [](const TestParamInfo<HeaderByteParam> &param_info)
                         { return std::string(param_info.param.name); });
