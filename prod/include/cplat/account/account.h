/**
 *******************************************************************************
 *  @file           account.h
 *  @brief          ユーザーとグループの識別子を扱う公開 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  ユーザーとグループの識別子を、OS に依存しない値型 @ref cplat_account_id で扱います。\n
 *  現在のプロセスのユーザーとグループの取得、名前との相互変換、文字列との相互変換、
 *  識別子同士の比較を提供します。
 *
 *  @par            識別子の内容
 *  Linux では uid または gid (4 [byte]、ホストのバイト順)、Windows では SID です。\n
 *  識別子は値型であり、代入でコピーできます。確保と解放は不要です。\n
 *  有効な識別子は、`kind` が @ref CPLAT_ACCOUNT_KIND_USER または @ref CPLAT_ACCOUNT_KIND_GROUP 、
 *  `size` が 1 以上 @ref CPLAT_ACCOUNT_ID_VALUE_SIZE 以下の値です。\n
 *  cplat が返す識別子は、`value` の `size` より後ろがすべて 0 です。\n
 *  ゼロ初期化した値 (`kind` が @ref CPLAT_ACCOUNT_KIND_NONE) は、未設定を表します。
 *
 *  @par            文字列表現
 *  文字列表現は OS 固有の書式です。OS 間で互換性はありません。\n
 *  Linux は 10 進の数値 (`"1000"`)、Windows は SID の文字列 (`"S-1-5-21-..."`) です。
 *
 *  @par            昇格との関係
 *  UAC で昇格してもユーザーの識別子は変わりません。\n
 *  管理者権限の判定には @ref cplat_elevated_process_is_elevated を使用してください。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_ACCOUNT_ACCOUNT_H
#define CPLAT_ACCOUNT_ACCOUNT_H

#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/cplat_export.h>

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

/**
 *  @ingroup        CPLAT_ACCOUNT
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

/** @brief アカウント識別子の値の最大長 [byte] です。Windows の SECURITY_MAX_SID_SIZE に合わせます。 */
#define CPLAT_ACCOUNT_ID_VALUE_SIZE 68U

/** @brief アカウント識別子の文字列表現を収める配列の大きさ [byte] です。SID の文字列の最大 183 文字と終端を収めます。 */
#define CPLAT_ACCOUNT_ID_TEXT_SIZE 192U

/** @brief アカウントの名前を収める配列の大きさ [byte] です。Windows の「ドメイン\名前」(各 256 文字) の UTF-8 と終端を収めます。 */
#define CPLAT_ACCOUNT_NAME_SIZE 1540U

    /** @brief アカウントの種別です。 */
    typedef enum cplat_account_kind
    {
        CPLAT_ACCOUNT_KIND_NONE = 0, /**< 識別子が未設定。 */
        CPLAT_ACCOUNT_KIND_USER = 1, /**< ユーザー。 */
        CPLAT_ACCOUNT_KIND_GROUP = 2 /**< グループ。 */
    } cplat_account_kind;
    static_assert(sizeof(cplat_account_kind) == sizeof(int), "cplat_account_kind must be int-sized");

    /** @brief 現在のプロセスから取得するアカウントの区分です。 */
    typedef enum cplat_account_current
    {
        CPLAT_ACCOUNT_CURRENT_REAL = 1, /**< Linux: 実 ID / Windows: プロセスのトークン。 */
        CPLAT_ACCOUNT_CURRENT_EFFECTIVE =
            2 /**< Linux: 実効 ID / Windows: 偽装中はスレッドのトークン、それ以外はプロセスのトークン。 */
    } cplat_account_current;
    static_assert(sizeof(cplat_account_current) == sizeof(int), "cplat_account_current must be int-sized");

    /** @brief アカウント識別子です。値型であり、代入でコピーできます。 */
    typedef struct cplat_account_id
    {
        cplat_account_kind kind; /**< 種別。 */
        uint32_t size;           /**< value の有効な長さ [byte]。 */
        uint8_t value
            [CPLAT_ACCOUNT_ID_VALUE_SIZE]; /**< Linux: uid または gid (4 [byte]、ホストのバイト順) / Windows: SID。 */
    } cplat_account_id;

    /**
     *  @brief          現在のプロセスのユーザーまたはグループの識別子を取得します。
     *  @param[in]      kind       取得する種別。@ref CPLAT_ACCOUNT_KIND_USER または
     *                             @ref CPLAT_ACCOUNT_KIND_GROUP 。
     *  @param[in]      which      取得する区分。@ref CPLAT_ACCOUNT_CURRENT_REAL または
     *                             @ref CPLAT_ACCOUNT_CURRENT_EFFECTIVE 。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、その他の OS の失敗に対応する
     *                  結果コードのいずれかを返します。
     *
     *  @p kind が USER と GROUP 以外、@p which が未定義の値、@p id_out が NULL の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            OS の差
     *  - Linux: USER は REAL が `getuid()`、EFFECTIVE が `geteuid()` です。
     *    GROUP は REAL が `getgid()`、EFFECTIVE が `getegid()` です。
     *  - Windows: REAL はプロセスのトークンです。EFFECTIVE はスレッドのトークン (偽装中) を優先し、
     *    スレッドのトークンがない場合はプロセスのトークンです。
     *    USER は `TokenUser`、GROUP は `TokenPrimaryGroup` から取得します。
     *
     *  @par            必要な権限
     *  特別な権限は不要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_get_current(cplat_account_kind kind, cplat_account_current which,
                                                         cplat_account_id *id_out, cplat_error *detail_out);

    /**
     *  @brief          名前からユーザーまたはグループの識別子を求めます。
     *  @param[in]      name       アカウントの名前 (UTF-8)。NULL および空文字は渡してはなりません。
     *  @param[in]      kind       求める種別。@ref CPLAT_ACCOUNT_KIND_USER または
     *                             @ref CPLAT_ACCOUNT_KIND_GROUP 。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_LIMIT_EXCEEDED 、
     *                  @ref CPLAT_ERR_INVALID_ENCODING 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  該当する名前がない場合は @ref CPLAT_ERR_NOT_FOUND を返します。\n
     *  @ref CPLAT_ERR_LIMIT_EXCEEDED は Linux だけが返します。\n
     *  @ref CPLAT_ERR_INVALID_ENCODING は Windows だけが返します。
     *
     *  @par            OS の差
     *  - Linux: USER は `getpwnam_r()`、GROUP は `getgrnam_r()` で求めます。
     *    作業用の領域は 1024 [byte] から始め、`ERANGE` のたびに 2 倍にして 65536 [byte] まで試します。
     *    それでも収まらない場合は @ref CPLAT_ERR_LIMIT_EXCEEDED を返します。
     *  - Windows: 名前を UTF-16 へ変換し、ローカル コンピューターを対象に `LookupAccountNameW()` で求めます。
     *    OS が返した種別が `SidTypeUser` なら USER、`SidTypeGroup`、`SidTypeAlias`、
     *    `SidTypeWellKnownGroup` なら GROUP です。
     *    ただし、サービスの実行ユーザーになる LocalSystem (S-1-5-18)、LocalService (S-1-5-19)、
     *    NetworkService (S-1-5-20) は、種別が `SidTypeWellKnownGroup` でも USER です
     *    (@ref cplat_account_get_current が返すユーザーの識別子と往復できるようにするため)。
     *    成功時の SID の長さは、`LookupAccountNameW()` が返す容量ではなく `GetLengthSid()` で求めます。
     *    求めた @p kind と異なる場合と、それ以外の種別の場合は、詳細に `ERROR_NONE_MAPPED` を記録して
     *    @ref CPLAT_ERR_NOT_FOUND を返します。
     *
     *  @par            必要な権限
     *  特別な権限は不要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_lookup_name(const char *name, cplat_account_kind kind,
                                                         cplat_account_id *id_out, cplat_error *detail_out);

    /**
     *  @brief          識別子からアカウントの名前を求めます。
     *  @param[out]     name_out   名前 (UTF-8) の格納先。NULL を渡してはなりません。
     *                             @ref CPLAT_ACCOUNT_NAME_SIZE [byte] あれば、どの名前も収まります。
     *                             失敗した場合は、先頭を空文字列にします。
     *  @param[in]      name_size  @p name_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      id         識別子。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_LIMIT_EXCEEDED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p id が不正な識別子 (`kind` が USER と GROUP 以外、`size` が 0 または 68 超、
     *  Linux で `size` が 4 以外、Windows で SID として不正) の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  名前が @p name_out に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。\n
     *  該当するアカウントがない場合は @ref CPLAT_ERR_NOT_FOUND を返します。\n
     *  @ref CPLAT_ERR_LIMIT_EXCEEDED は Linux だけが返します。
     *
     *  @par            OS の差
     *  - Linux: USER は `getpwuid_r()`、GROUP は `getgrgid_r()` で求めます。
     *    作業用の領域の扱いは @ref cplat_account_lookup_name と同じです。名前だけを返します。
     *  - Windows: ローカル コンピューターを対象に `LookupAccountSidW()` で求め、
     *    `ドメイン\名前` を返します。ドメイン名が空の場合は名前だけを返します。
     *
     *  @par            必要な権限
     *  特別な権限は不要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_get_name(char *name_out, size_t name_size, cplat_error *detail_out,
                                                      const cplat_account_id *id);

    /**
     *  @brief          識別子を文字列表現へ変換します。
     *  @param[out]     text_out   文字列表現の格納先。NULL を渡してはなりません。
     *                             @ref CPLAT_ACCOUNT_ID_TEXT_SIZE [byte] あれば、どの識別子も収まります。
     *                             失敗した場合は、先頭を空文字列にします。
     *  @param[in]      text_size  @p text_out のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      id         識別子。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  文字列表現は OS 固有の書式であり、OS 間で互換性はありません。
     *
     *  @par            OS の差
     *  - Linux: 符号なし 10 進の数値です。
     *  - Windows: `S-<版>-<権限>-<副権限>...` です。権限は 2^32 未満なら 10 進、
     *    2^32 以上なら `0x` と、先頭の 0 を付けない大文字の 16 進です。
     *    OS の関数を使わず、SID のバイト列から組み立てます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_id_to_string(char *text_out, size_t text_size, const cplat_account_id *id);

    /**
     *  @brief          文字列表現から識別子を作ります。
     *  @param[out]     id_out 識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[in]      text   文字列表現。NULL および空文字は渡してはなりません。
     *  @param[in]      kind   識別子の種別。@ref CPLAT_ACCOUNT_KIND_USER または
     *                         @ref CPLAT_ACCOUNT_KIND_GROUP 。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_RANGE のいずれかを返します。
     *
     *  書式が不正な場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  @ref CPLAT_ERR_OUT_OF_RANGE は Linux だけが返します。
     *
     *  @par            OS の差
     *  - Linux: 符号、空白、桁以外の文字を含まない 10 進の数値です。
     *    `UINT32_MAX` を超える場合は @ref CPLAT_ERR_OUT_OF_RANGE を返します。
     *  - Windows: `S-1-` で始まる SID の文字列です。OS の関数を使わず解析します。
     *    権限は、2^32 未満の 10 進、または `0x` に続く 1 桁以上 12 桁以下の 16 進で、
     *    16 進の英字は大文字と小文字を区別しません。\n
     *    副権限は 1 個以上 15 個以下です。`BA` などの別名は受け付けません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_id_from_string(cplat_account_id *id_out, const char *text,
                                                            cplat_account_kind kind);

    /**
     *  @brief          2 つの識別子が等しいかを判定します。
     *  @param[in]      left  1 つ目の識別子。NULL 可。
     *  @param[in]      right 2 つ目の識別子。NULL 可。
     *  @return         `kind`、`size`、`value` の先頭 `size` [byte] がすべて等しい場合は 1、
     *                  それ以外は 0 を返します。どちらかが NULL の場合、または `size` が
     *                  @ref CPLAT_ACCOUNT_ID_VALUE_SIZE を超える場合は 0 を返します。
     *
     *  `value` の `size` より後ろは比較しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_id_equals(const cplat_account_id *left, const cplat_account_id *right);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_ACCOUNT_ACCOUNT_H */
