#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/crypto/crypto.h>
#include <cstring>
#include <numeric>
#include <memory>
#include <vector>

TEST(hkdfTest, rfc5869_case_1)
{
    // Arrange
    // [状態] - RFC 5869 付録 A.1 の入力と期待値を用意する。
    std::vector<uint8_t> input(22, 0x0b);
    std::vector<uint8_t> salt(13);
    std::vector<uint8_t> info(10);
    std::iota(salt.begin(), salt.end(), 0);
    std::iota(info.begin(), info.end(), 240);
    const uint8_t expected[] = {0x3c, 0xb2, 0x5f, 0x25, 0xfa, 0xac, 0xd5, 0x7a, 0x90, 0x43, 0x4f, 0x64, 0xd0, 0x36,
                                0x2f, 0x2a, 0x2d, 0x2d, 0x0a, 0x90, 0xcf, 0x1a, 0x5a, 0x4c, 0x5d, 0xb0, 0x2d, 0x56,
                                0xec, 0xc4, 0xc5, 0xbf, 0x34, 0x00, 0x72, 0x08, 0xd5, 0xb8, 0x87, 0x18, 0x58, 0x65};
    uint8_t key[sizeof(expected)]{};

    // Pre-Assert

    // Act
    // [手順] - cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(key, sizeof(key), input.data(), input.size(), salt.data(), salt.size(), info.data(),
                                   info.size());

    // Assert
    EXPECT_EQ(CPLAT_OK, result);                           // [確認_正常系] - 導出に成功すること。
    EXPECT_EQ(0, std::memcmp(expected, key, sizeof(key))); // [確認_正常系] - 出力の全バイトが一致すること。
}

TEST(hkdfTest, rfc5869_case_2)
{
    // Arrange
    // [状態] - RFC 5869 付録 A.2 の入力と期待値を用意する。
    std::vector<uint8_t> input(80);
    std::iota(input.begin(), input.end(), 0);
    std::vector<uint8_t> salt(80);
    std::vector<uint8_t> info(80);
    std::iota(salt.begin(), salt.end(), 96);
    std::iota(info.begin(), info.end(), 176);
    const uint8_t expected[] = {0xb1, 0x1e, 0x39, 0x8d, 0xc8, 0x03, 0x27, 0xa1, 0xc8, 0xe7, 0xf7, 0x8c, 0x59, 0x6a,
                                0x49, 0x34, 0x4f, 0x01, 0x2e, 0xda, 0x2d, 0x4e, 0xfa, 0xd8, 0xa0, 0x50, 0xcc, 0x4c,
                                0x19, 0xaf, 0xa9, 0x7c, 0x59, 0x04, 0x5a, 0x99, 0xca, 0xc7, 0x82, 0x72, 0x71, 0xcb,
                                0x41, 0xc6, 0x5e, 0x59, 0x0e, 0x09, 0xda, 0x32, 0x75, 0x60, 0x0c, 0x2f, 0x09, 0xb8,
                                0x36, 0x77, 0x93, 0xa9, 0xac, 0xa3, 0xdb, 0x71, 0xcc, 0x30, 0xc5, 0x81, 0x79, 0xec,
                                0x3e, 0x87, 0xc1, 0x4c, 0x01, 0xd5, 0xc1, 0xf3, 0x43, 0x4f, 0x1d, 0x87};
    uint8_t key[sizeof(expected)]{};

    // Pre-Assert

    // Act
    // [手順] - cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(key, sizeof(key), input.data(), input.size(), salt.data(), salt.size(), info.data(),
                                   info.size());

    // Assert
    EXPECT_EQ(CPLAT_OK, result);                           // [確認_正常系] - 導出に成功すること。
    EXPECT_EQ(0, std::memcmp(expected, key, sizeof(key))); // [確認_正常系] - 出力の全バイトが一致すること。
}

TEST(hkdfTest, rfc5869_case_3)
{
    // Arrange
    // [状態] - RFC 5869 付録 A.3 の入力と期待値を用意する。
    std::vector<uint8_t> input(22, 0x0b);
    const uint8_t expected[] = {0x8d, 0xa4, 0xe7, 0x75, 0xa5, 0x63, 0xc1, 0x8f, 0x71, 0x5f, 0x80, 0x2a, 0x06, 0x3c,
                                0x5a, 0x31, 0xb8, 0xa1, 0x1f, 0x5c, 0x5e, 0xe1, 0x87, 0x9e, 0xc3, 0x45, 0x4e, 0x5f,
                                0x3c, 0x73, 0x8d, 0x2d, 0x9d, 0x20, 0x13, 0x95, 0xfa, 0xa4, 0xb6, 0x1a, 0x96, 0xc8};
    uint8_t key[sizeof(expected)]{};

    // Pre-Assert

    // Act
    // [手順] - cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(key, sizeof(key), input.data(), input.size(), nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_OK, result);                           // [確認_正常系] - 導出に成功すること。
    EXPECT_EQ(0, std::memcmp(expected, key, sizeof(key))); // [確認_正常系] - 出力の全バイトが一致すること。
}

TEST(hkdfTest, empty_output)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 出力長を 0 にして cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 0, &input, 1, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, too_long)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 出力長を 8,161 にして cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 8161, &input, 1, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, null_output)
{
    // Arrange

    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 出力先を省いて cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(nullptr, 1, &input, 1, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, null_input)
{
    // Arrange
    uint8_t key = 0;

    // Pre-Assert

    // Act
    // [手順] - 入力鍵を省いて cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, nullptr, 0, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, null_salt)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 長さだけを指定したソルトで cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 1, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, null_info)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 長さだけを指定した用途情報で cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 0, nullptr, 1);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, large_input)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 入力鍵の長さを上限より大きくして cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, &input, SIZE_MAX, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, large_salt)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - ソルトの長さを上限より大きくして cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, &input, 1, &input, SIZE_MAX, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, large_info)
{
    // Arrange
    uint8_t key = 0;
    const uint8_t input = 1;

    // Pre-Assert

    // Act
    // [手順] - 用途情報の長さを上限より大きくして cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 0, &input, SIZE_MAX);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, result); // [確認_異常系] - 指定した引数が拒否されること。
}

TEST(hkdfTest, maximum_length)
{
    // Arrange
    const uint8_t input = 0;
    std::vector<uint8_t> key(8160);

    // Pre-Assert

    // Act
    // [手順] - 空の入力から 8,160 バイトを導出するため cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(key.data(), key.size(), &input, 0, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 上限まで導出できること。
    EXPECT_EQ(206, key.back());  // [確認_正常系] - 255 番目のブロックの末尾が期待値と一致すること。
}

#ifdef _WIN32
    #include <mock_bcrypt.h>
    #include <cstdlib>

using namespace testing;

TEST(hkdfTest, aborts_on_BCryptDestroyHash_failure)
{
    // Arrange
    NiceMock<Mock_bcrypt> bcrypt;
    NiceMock<Mock_cplat> cplat;
    uint8_t key = 0;
    const uint8_t input = 1;
    // [状態] - BCryptDestroyHash() が失敗するように設定する。
    ON_CALL(bcrypt, BCryptDestroyHash(_, _, _, _)).WillByDefault(Return(static_cast<NTSTATUS>(0xC0000008L)));
    // [状態] - cplat_abort_at() が終了コード 3 で終了するように設定する。
    ON_CALL(cplat, cplat_abort_at(_, _, _, _, _)).WillByDefault(InvokeWithoutArgs([] { std::_Exit(3); }));

    // Pre-Assert

    // Act / Assert
    // [確認_異常系] - BCryptDestroyHash() に失敗すると異常終了すること。
    EXPECT_EXIT((void)cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 0, nullptr, 0), ExitedWithCode(3), "");
}

TEST(hkdfTest, aborts_on_BCryptCloseAlgorithmProvider_failure)
{
    // Arrange
    NiceMock<Mock_bcrypt> bcrypt;
    NiceMock<Mock_cplat> cplat;
    uint8_t key = 0;
    const uint8_t input = 1;
    // [状態] - BCryptCloseAlgorithmProvider() が失敗するように設定する。
    ON_CALL(bcrypt, BCryptCloseAlgorithmProvider(_, _, _, _, _))
        .WillByDefault(Return(static_cast<NTSTATUS>(0xC0000008L)));
    // [状態] - cplat_abort_at() が終了コード 3 で終了するように設定する。
    ON_CALL(cplat, cplat_abort_at(_, _, _, _, _)).WillByDefault(InvokeWithoutArgs([] { std::_Exit(3); }));

    // Pre-Assert

    // Act / Assert
    // [確認_異常系] - BCryptCloseAlgorithmProvider() に失敗すると異常終了すること。
    EXPECT_EXIT((void)cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 0, nullptr, 0), ExitedWithCode(3), "");
}
#endif

#ifndef _WIN32
    #include <openssl/evp.h>
    #include <openssl/crypto.h>

TEST(hkdfTest, clears_workspace_on_provider_failure)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock;
    const uint8_t input = 1;
    uint8_t key = 0;
    // [状態] - このスレッドだけで使用する OpenSSL のコンテキストを用意する。
    std::unique_ptr<OSSL_LIB_CTX, decltype(&OSSL_LIB_CTX_free)> context(OSSL_LIB_CTX_new(), OSSL_LIB_CTX_free);
    ASSERT_NE(nullptr, context.get()); // [状態確認] - コンテキストを作成できたこと。
    // [状態確認] - 存在しないプロバイダーを指定できたこと。
    ASSERT_EQ(1, EVP_set_default_properties(context.get(), "provider=missing"));
    OSSL_LIB_CTX *previous = OSSL_LIB_CTX_set0_default(context.get());

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_secure_zero() で展開用の領域と中間鍵を消去すること。
    EXPECT_CALL(mock, cplat_secure_zero(testing::NotNull(), 32)).Times(2);

    // Act
    // [手順] - HMAC を取得できない状態で cplat_hkdf_sha256() を呼び出す。
    int result = cplat_hkdf_sha256(&key, 1, &input, 1, nullptr, 0, nullptr, 0);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result); // [確認_異常系] - 導出に失敗すること。

    // Cleanup
    (void)OSSL_LIB_CTX_set0_default(previous);
}
#endif
