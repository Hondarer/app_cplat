/**
 *******************************************************************************
 *  @file           crypto_windows.c
 *  @brief          CNG の AES-256-GCM で暗号化および復号する Windows 向け機能を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/03/12
 *  @version        1.0.0
 *
 *  Windows CNG (Cryptography Next Generation) の BCrypt API を使用して
 *  AES-256-GCM 暗号化・復号を実装します。\n
 *  Linux 実装 (OpenSSL) と同一の wire フォーマット ([暗号文][GCM タグ 16B]) を使用するため、
 *  クロスプラットフォーム通信に対応します。\n
 *  本ファイルは Windows ビルドでのみコンパイルされます (_WIN32 定義時)。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>
    #include <bcrypt.h>
    #pragma comment(lib, "bcrypt.lib")
    #include <string.h>
    #include <limits.h>

    #include <cplat/base/result.h>
    #include <cplat/crypto/crypto.h>
    #include <cplat/runtime/abort.h>

static int bcrypt_result(const NTSTATUS status);
static void destroy_key_or_abort(const BCRYPT_KEY_HANDLE h_key);
static void destroy_hash_or_abort(const BCRYPT_HASH_HANDLE h_hash);
static void close_algorithm_or_abort(const BCRYPT_ALG_HANDLE h_alg);
static int bcrypt_aes_gcm(const BOOL is_encrypt, uint8_t *dst, size_t *dst_size, const uint8_t *src,
                          const size_t src_size, const uint8_t *key, const uint8_t *nonce, const uint8_t *aad,
                          const size_t aad_size, uint8_t *tag, const ULONG tag_size);

/* Doxygen コメントは、宣言に記載 */

int cplat_crypto_encrypt(uint8_t *dst, size_t *dst_size, const uint8_t *src, const size_t src_size, const uint8_t *key,
                         const uint8_t *nonce, const uint8_t *aad, const size_t aad_size)
{
    uint8_t tag[CPLAT_CRYPTO_TAG_SIZE];
    size_t enc_len;

    if (dst == NULL || dst_size == NULL || (src == NULL && src_size > 0) || key == NULL || nonce == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (src_size > (size_t)INT_MAX || (aad != NULL && aad_size > (size_t)INT_MAX) ||
        src_size > SIZE_MAX - CPLAT_CRYPTO_TAG_SIZE)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    if (*dst_size < src_size + CPLAT_CRYPTO_TAG_SIZE)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    /*
     * 暗号文長は平文長と等しい。正本は app/cplat/docs/functional-spec/crypto.md の「暗号化の形式」節である。
     * 認証タグは tag へ出るため、BCrypt へ渡す出力先の長さは平文長である。
     */
    enc_len = src_size;

    {
        /*
         * Microsoft の資料は、pbInput と pbOutput の両方が NULL の場合の扱いだけを定めている
         * (認証付きの暗号では、長さ 0 のデータの暗号化として扱う)。
         * pbInput だけが NULL の場合の扱いは資料になく、bcrypt.h の注釈は pbInput を省略可能としている。
         * 資料で確認できない動作に依存しないよう、src が NULL のときは、長さ 0 でも有効なポインターを渡す。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptencrypt
         */
        static const uint8_t empty_src[1] = {0};
        const uint8_t *actual_src;
        int bcrypt_result;

        if (src != NULL)
        {
            actual_src = src;
        }
        else
        {
            actual_src = empty_src;
        }

        bcrypt_result = bcrypt_aes_gcm(TRUE, dst, &enc_len, actual_src, src_size, key, nonce, aad, aad_size, tag,
                                       (ULONG)CPLAT_CRYPTO_TAG_SIZE);
        if (bcrypt_result != CPLAT_OK)
        {
            return bcrypt_result;
        }
    }

    /* 認証タグを暗号文の直後に付加する。 */
    memcpy(dst + enc_len, tag, CPLAT_CRYPTO_TAG_SIZE);
    *dst_size = enc_len + CPLAT_CRYPTO_TAG_SIZE;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_crypto_decrypt(uint8_t *dst, size_t *dst_size, const uint8_t *src, const size_t src_size, const uint8_t *key,
                         const uint8_t *nonce, const uint8_t *aad, const size_t aad_size)
{
    size_t plain_len;

    if (dst == NULL || dst_size == NULL || src == NULL || src_size < CPLAT_CRYPTO_TAG_SIZE || key == NULL ||
        nonce == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    plain_len = src_size - CPLAT_CRYPTO_TAG_SIZE;
    if (plain_len > (size_t)INT_MAX || (aad != NULL && aad_size > (size_t)INT_MAX))
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    if (plain_len > 0 && *dst_size < plain_len)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    /*
     * タグは暗号文の末尾 CPLAT_CRYPTO_TAG_SIZE [byte] である。BCryptDecrypt() がタグを検証する。
     * STATUS_AUTH_TAG_MISMATCH のときは CPLAT_ERR_AUTHENTICATION_FAILED を返す。
     */
    return bcrypt_aes_gcm(FALSE, dst, dst_size, src, plain_len, key, nonce, aad, aad_size, (uint8_t *)(src + plain_len),
                          (ULONG)CPLAT_CRYPTO_TAG_SIZE);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_passphrase_to_key(uint8_t *key_out, const uint8_t *passphrase, const size_t passphrase_size)
{
    BCRYPT_ALG_HANDLE h_alg = NULL;
    BCRYPT_HASH_HANDLE h_hash = NULL;
    NTSTATUS status;
    static const uint8_t empty[1] = {0};
    const uint8_t *data;
    ULONG data_len;

    /* 引数検証は Linux 実装 (crypto_linux.c) と同じく、関数の先頭で行う。 */
    if (key_out == NULL || (passphrase == NULL && passphrase_size > 0))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (passphrase_size > (size_t)UINT32_MAX)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    if (passphrase != NULL)
    {
        data = passphrase;
        data_len = (ULONG)passphrase_size;
    }
    else
    {
        /*
         * Microsoft の資料と bcrypt.h の注釈は、BCryptHashData() の pbInput を省略可能としていないため、
         * NULL を渡さない。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcrypthashdata
         */
        data = empty;
        data_len = 0UL;
    }

    status = BCryptOpenAlgorithmProvider(&h_alg, BCRYPT_SHA256_ALGORITHM, NULL, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return bcrypt_result(status);
    }

    status = BCryptCreateHash(h_alg, &h_hash, NULL, 0, NULL, 0, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        close_algorithm_or_abort(h_alg);
        return bcrypt_result(status);
    }

    status = BCryptHashData(h_hash, (PUCHAR)data, data_len, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        destroy_hash_or_abort(h_hash);
        close_algorithm_or_abort(h_alg);
        return bcrypt_result(status);
    }

    status = BCryptFinishHash(h_hash, (PUCHAR)key_out, (ULONG)CPLAT_CRYPTO_KEY_SIZE, 0);

    destroy_hash_or_abort(h_hash);
    close_algorithm_or_abort(h_alg);

    if (BCRYPT_SUCCESS(status))
    {
        return CPLAT_OK;
    }
    else
    {
        return bcrypt_result(status);
    }
}

/* BCrypt の NTSTATUS を公開結果コードへ変換する。
 * see: https://learn.microsoft.com/windows/win32/api/bcrypt/nf-bcrypt-bcryptdecrypt
 */
static int bcrypt_result(const NTSTATUS status)
{
    if (status == (NTSTATUS)0xC000A002L) /* STATUS_AUTH_TAG_MISMATCH */
    {
        return CPLAT_ERR_AUTHENTICATION_FAILED;
    }

    if (status == (NTSTATUS)0xC0000017L || status == (NTSTATUS)0xC000009AL) /* NO_MEMORY / INSUFFICIENT_RESOURCES */
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    return CPLAT_ERR_UNKNOWN;
}

/*
 * BCrypt の解放関数が失敗した場合は、プロセスを異常終了させる。
 * 文書が挙げる失敗は、ハンドルが無効な場合 (STATUS_INVALID_HANDLE) だけである。
 * ハンドルは直前まで正常に使えていたため、失敗は内部状態の破壊を示す。
 * 続行すると、鍵のデータが解放されないままプロセスのメモリに残る可能性がある。
 * see: https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptdestroykey
 * see: https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptdestroyhash
 * see: https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptclosealgorithmprovider
 */
static void destroy_key_or_abort(const BCRYPT_KEY_HANDLE h_key)
{
    if (!BCRYPT_SUCCESS(BCryptDestroyKey(h_key)))
    {
        CPLAT_ABORT("BCrypt の鍵を破棄できません");
    }
}

/* 失敗時の扱いと根拠は destroy_key_or_abort() と同じである。 */
static void destroy_hash_or_abort(const BCRYPT_HASH_HANDLE h_hash)
{
    if (!BCRYPT_SUCCESS(BCryptDestroyHash(h_hash)))
    {
        CPLAT_ABORT("BCrypt のハッシュを破棄できません");
    }
}

/* 失敗時の扱いと根拠は destroy_key_or_abort() と同じである。 */
static void close_algorithm_or_abort(const BCRYPT_ALG_HANDLE h_alg)
{
    if (!BCRYPT_SUCCESS(BCryptCloseAlgorithmProvider(h_alg, 0)))
    {
        CPLAT_ABORT("BCrypt のアルゴリズム プロバイダーを閉じられません");
    }
}

/*
 * BCrypt で AES-256-GCM の暗号化または復号を行う。
 * is_encrypt が TRUE のときは暗号化し、FALSE のときは復号する。復号ではタグ検証を含む。
 * src と src_size は、暗号化では平文、復号ではタグを除いた暗号文である。
 * tag は、暗号化では出力バッファー、復号では検証する入力バッファーである。
 * 成功したときは CPLAT_OK を返し、dst_size に書き込んだバイト数を格納する。
 * 認証不一致は CPLAT_ERR_AUTHENTICATION_FAILED、識別できるメモリ不足は CPLAT_ERR_OUT_OF_MEMORY を返す。
 * これらに分類できないバックエンドの失敗は CPLAT_ERR_UNKNOWN を返す。
 * これらの失敗時は dst_size を更新しない。
 */
static int bcrypt_aes_gcm(const BOOL is_encrypt, uint8_t *dst, size_t *dst_size, const uint8_t *src,
                          const size_t src_size, const uint8_t *key, const uint8_t *nonce, const uint8_t *aad,
                          const size_t aad_size, uint8_t *tag, const ULONG tag_size)
{
    BCRYPT_ALG_HANDLE h_alg = NULL;
    BCRYPT_KEY_HANDLE h_key = NULL;
    NTSTATUS status;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth_info;
    ULONG len = 0;

    status = BCryptOpenAlgorithmProvider(&h_alg, BCRYPT_AES_ALGORITHM, NULL, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return bcrypt_result(status);
    }

    status =
        BCryptSetProperty(h_alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
    if (!BCRYPT_SUCCESS(status))
    {
        close_algorithm_or_abort(h_alg);
        return bcrypt_result(status);
    }

    status = BCryptGenerateSymmetricKey(h_alg, &h_key, NULL, 0, (PUCHAR)key, (ULONG)CPLAT_CRYPTO_KEY_SIZE, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        close_algorithm_or_abort(h_alg);
        return bcrypt_result(status);
    }

    /*
     * cbSize と dwInfoVersion は直接代入しない。BCRYPT_INIT_AUTH_MODE_INFO() で初期化する。
     * see: https://learn.microsoft.com/windows/win32/api/bcrypt/ns-bcrypt-bcrypt_authenticated_cipher_mode_info
     */
    BCRYPT_INIT_AUTH_MODE_INFO(auth_info);
    auth_info.pbNonce = (PUCHAR)nonce;
    auth_info.cbNonce = (ULONG)CPLAT_CRYPTO_NONCE_SIZE;
    auth_info.pbAuthData = (PUCHAR)aad;

    /*
     * 追加認証データがない場合、API は pbAuthData を NULL、cbAuthData を 0 にするよう要求する。
     * aad が NULL のときは aad_size を使わない。
     * see: https://learn.microsoft.com/windows/win32/api/bcrypt/ns-bcrypt-bcrypt_authenticated_cipher_mode_info
     */
    if (aad != NULL)
    {
        auth_info.cbAuthData = (ULONG)aad_size;
    }
    else
    {
        auth_info.cbAuthData = 0U;
    }

    auth_info.pbTag = (PUCHAR)tag;
    auth_info.cbTag = tag_size;

    /*
     * GCM のノンスは pbNonce で渡す。BCryptEncrypt() と BCryptDecrypt() の IV 引数は使わない。
     * see: https://learn.microsoft.com/windows/win32/api/bcrypt/ns-bcrypt-bcrypt_authenticated_cipher_mode_info
     */
    if (is_encrypt)
    {
        status = BCryptEncrypt(h_key, (PUCHAR)src, (ULONG)src_size, &auth_info, NULL, 0, (PUCHAR)dst, (ULONG)src_size,
                               &len, 0);
    }
    else
    {
        status = BCryptDecrypt(h_key, (PUCHAR)src, (ULONG)src_size, &auth_info, NULL, 0, (PUCHAR)dst, (ULONG)src_size,
                               &len, 0);
    }

    destroy_key_or_abort(h_key);
    close_algorithm_or_abort(h_alg);

    if (!BCRYPT_SUCCESS(status))
    {
        return bcrypt_result(status);
    }

    *dst_size = (size_t)len;

    return CPLAT_OK;
}

#endif /* PLATFORM_WINDOWS */
