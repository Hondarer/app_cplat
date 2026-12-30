/**
 *******************************************************************************
 *  @file           hkdf.c
 *  @brief          HKDF-SHA-256 で鍵を導出します。
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/crypto/crypto.h>
#include <cplat/runtime/memory_lock.h>
#include <string.h>

#if defined(PLATFORM_LINUX)
    #include <openssl/evp.h>
    #include <openssl/core_names.h>
    #include <openssl/params.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <bcrypt.h>
    #include <cplat/runtime/abort.h>
    #pragma comment(lib, "bcrypt.lib")
#endif

#define HASH_SIZE 32U

/**
 *  @brief          抽出または展開の 1 ブロック分の HMAC-SHA-256 を計算します。
 *  @param[out]     out             32 バイトの出力先。
 *  @param[in]      key             認証鍵。
 *  @param[in]      key_size        認証鍵の長さ [byte]。
 *  @param[in]      previous        直前のブロック。抽出時は NULL。
 *  @param[in]      previous_size   直前のブロックの長さ [byte]。先頭では 0。
 *  @param[in]      data            入力鍵または用途情報。
 *  @param[in]      data_size       入力の長さ [byte]。
 *  @param[in]      counter         展開の連番。抽出時は 0。
 *  @return         成功時は CPLAT_OK、失敗時は CPLAT_ERR_UNKNOWN を返します。
 */
static int hmac_sha256(uint8_t *out, const uint8_t *key, size_t key_size, const uint8_t *previous, size_t previous_size,
                       const uint8_t *data, size_t data_size, uint8_t counter);

/* Doxygen コメントは、宣言に記載 */

int cplat_hkdf_sha256(uint8_t *key_out, const size_t key_size, const uint8_t *input_key, const size_t input_key_size,
                      const uint8_t *salt, const size_t salt_size, const uint8_t *info, const size_t info_size)
{
    static const uint8_t empty_salt[HASH_SIZE] = {0};
    uint8_t prk[HASH_SIZE];
    uint8_t block[HASH_SIZE];
    size_t offset = 0;
    int result;

    if ((key_out == NULL) || (key_size == 0) || (key_size > UINT8_MAX * HASH_SIZE) || (input_key == NULL) ||
        ((salt == NULL) && (salt_size != 0)) || ((info == NULL) && (info_size != 0)))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if ((input_key_size > UINT32_MAX) || (salt_size > UINT32_MAX) || (info_size > UINT32_MAX))
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    /* see: https://www.rfc-editor.org/rfc/rfc5869#section-2.2 */
    result = hmac_sha256(prk, salt_size == 0 ? empty_salt : salt, salt_size == 0 ? sizeof(empty_salt) : salt_size, NULL,
                         0, input_key, input_key_size, 0);
    while ((result == CPLAT_OK) && (offset < key_size))
    {
        size_t remaining = key_size - offset;
        size_t copy_size = remaining < HASH_SIZE ? remaining : HASH_SIZE;

        /* 連番は 1 ～ 255。前のブロックを読み終えてから同じ領域へ出力する。 */
        result = hmac_sha256(block, prk, sizeof(prk), block, offset == 0 ? 0 : sizeof(block), info, info_size,
                             (uint8_t)(offset / HASH_SIZE + 1U));
        if (result == CPLAT_OK)
        {
            memcpy(key_out + offset, block, copy_size);
            offset += copy_size;
        }
    }

    cplat_secure_zero(block, sizeof(block));
    cplat_secure_zero(prk, sizeof(prk));

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int hmac_sha256(uint8_t *out, const uint8_t *key, const size_t key_size, const uint8_t *previous,
                       const size_t previous_size, const uint8_t *data, const size_t data_size, uint8_t counter)
{
#if defined(PLATFORM_LINUX)
    char digest[] = "SHA256";
    OSSL_PARAM params[] = {OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest, 0), OSSL_PARAM_END};
    EVP_MAC *mac = EVP_MAC_fetch(NULL, "HMAC", NULL);
    EVP_MAC_CTX *ctx = NULL;
    size_t written = 0;
    int result = CPLAT_ERR_UNKNOWN;

    if (mac != NULL)
    {
        ctx = EVP_MAC_CTX_new(mac);
        EVP_MAC_free(mac);
    }

    if ((ctx != NULL) && (EVP_MAC_init(ctx, key, key_size, params) == 1) &&
        ((previous_size == 0) || (EVP_MAC_update(ctx, previous, previous_size) == 1)) &&
        ((data_size == 0) || (EVP_MAC_update(ctx, data, data_size) == 1)) &&
        ((counter == 0) || (EVP_MAC_update(ctx, &counter, sizeof(counter)) == 1)) &&
        (EVP_MAC_final(ctx, out, &written, HASH_SIZE) == 1) && (written == HASH_SIZE))
    {
        result = CPLAT_OK;
    }

    EVP_MAC_CTX_free(ctx);

    return result;
#elif defined(PLATFORM_WINDOWS)
    BCRYPT_ALG_HANDLE algorithm = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    NTSTATUS status;

    /* see: https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptopenalgorithmprovider */
    status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (!BCRYPT_SUCCESS(status))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    status = BCryptCreateHash(algorithm, &hash, NULL, 0, (PUCHAR)key, (ULONG)key_size, 0);
    if (BCRYPT_SUCCESS(status))
    {
        if (previous_size != 0)
        {
            status = BCryptHashData(hash, (PUCHAR)previous, (ULONG)previous_size, 0);
        }

        if (BCRYPT_SUCCESS(status) && (data_size != 0))
        {
            status = BCryptHashData(hash, (PUCHAR)data, (ULONG)data_size, 0);
        }

        if (BCRYPT_SUCCESS(status) && (counter != 0))
        {
            status = BCryptHashData(hash, &counter, 1, 0);
        }

        if (BCRYPT_SUCCESS(status))
        {
            status = BCryptFinishHash(hash, out, HASH_SIZE, 0);
        }

        if (!BCRYPT_SUCCESS(BCryptDestroyHash(hash)))
        {
            CPLAT_ABORT("BCrypt のハッシュを破棄できません");
        }
    }

    if (!BCRYPT_SUCCESS(BCryptCloseAlgorithmProvider(algorithm, 0)))
    {
        CPLAT_ABORT("BCrypt のアルゴリズム プロバイダーを閉じられません");
    }

    return BCRYPT_SUCCESS(status) ? CPLAT_OK : CPLAT_ERR_UNKNOWN;
#endif
}
