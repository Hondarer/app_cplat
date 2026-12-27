/**
 *******************************************************************************
 *  @file           named_pipe_windows.h
 *  @brief          Windows の名前付きパイプの作成と、接続相手の識別を行う API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/24
 *
 *  Windows 専用の API です。呼び出し元は `#if defined(PLATFORM_WINDOWS)` の中でのみ使用してください。\n
 *  Linux のローカル ソケットの接続相手は、`cplat/net/socket_linux.h` の関数で識別します。
 *
 *  接続の受け付け、送受信、終了には、Win32 の関数を使います。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_NAMED_PIPE_WINDOWS_H
#define CPLAT_NAMED_PIPE_WINDOWS_H

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_WINDOWS */

#include <stdint.h>

/**
 *  @ingroup        CPLAT_NET
 *  @{
 */

#if defined(PLATFORM_WINDOWS)

    /**
     *  @brief          実行ユーザー、LocalSystem、Administrators だけに接続を許可する指定。
     *
     *  実行ユーザーは、プロセスのユーザーです。スレッドが別のユーザーを偽装していても変わりません。\n
     *  パイプの所有者には、昇格の有無によらず、実行ユーザーを設定します。\n
     *  この指定がない場合は、OS の既定の権限になり、Everyone と匿名のアカウントにも読み取りを許可します。
     *
     *  @see            https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights
     */
    #define CPLAT_NAMED_PIPE_OWNER_ONLY 0x00000001U

    /** @brief 最初のインスタンスとして作成する指定。同じ名前のパイプがあれば @ref CPLAT_ERR_BUSY を返します。 */
    #define CPLAT_NAMED_PIPE_FIRST_INSTANCE 0x00000002U

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /**
     *  @brief          名前付きパイプのサーバー側のインスタンスを 1 つ作成します。
     *  @param[in]      name           `\\.\pipe\...` の形のパイプ名 (UTF-8)。NULL と空文字列を渡してはなりません。
     *  @param[in]      flags          @ref CPLAT_NAMED_PIPE_OWNER_ONLY と @ref CPLAT_NAMED_PIPE_FIRST_INSTANCE の
     *                                 論理和、または 0。
     *  @param[in]      allowed_client 接続を追加で許可するユーザーまたはグループ。追加しない場合は NULL。
     *                                 指定する場合は、@p flags に @ref CPLAT_NAMED_PIPE_OWNER_ONLY が要ります。
     *  @param[out]     pipe_out       作成したハンドルの格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out     エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUSY 、
     *                  または OS の失敗に対応する結果コードを返します。
     *
     *  作成したハンドルは、不要になったら `CloseHandle()` で閉じてください。
     *
     *  双方向のバイト ストリームのパイプを、重ね合わせ入出力 (`FILE_FLAG_OVERLAPPED`) で作成します。\n
     *  リモートからの接続は常に拒否し、ハンドルは子プロセスへ継承しません。\n
     *  同じ名前のインスタンスの数は制限しません。
     *
     *  @p flags に定義していないビットがある場合、@p allowed_client を @ref CPLAT_NAMED_PIPE_OWNER_ONLY なしで
     *  指定した場合、@p allowed_client の種別が @ref CPLAT_ACCOUNT_KIND_USER と @ref CPLAT_ACCOUNT_KIND_GROUP の
     *  どちらでもない場合は、パイプを作成せずに @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  @ref CPLAT_NAMED_PIPE_FIRST_INSTANCE を指定し、同じ名前のパイプがすでにある場合は @ref CPLAT_ERR_BUSY を
     *  返します。別のユーザーが作成したパイプでも同じです。\n
     *  2 つ目以降のインスタンスの権限は、最初のインスタンスを作成したときの指定に従います。
     *
     *  @p allowed_client には、読み書きだけを許可します。パイプのインスタンスを追加で作る権利は与えません。\n
     *  許可した相手は、`CreateFile()` に `FILE_GENERIC_READ | FILE_WRITE_DATA` を指定して接続してください。
     *  `GENERIC_WRITE` を指定すると、インスタンスを追加で作る権利も要求するため、拒否されます。
     *
     *  @ref CPLAT_NAMED_PIPE_OWNER_ONLY を指定した場合、スレッドが別のユーザーを偽装している間は作成できません。
     *  所有者に、偽装中のユーザーではなくプロセスのユーザーを設定するためです。
     *
     *  @see            https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights
     *  @see            https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createnamedpipew
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_named_pipe_create(const char *name, uint32_t flags,
                                                       const cplat_account_id *allowed_client, HANDLE *pipe_out,
                                                       cplat_error *detail_out);

    /**
     *  @brief          接続済みの名前付きパイプの相手のアカウントを取得します。
     *  @param[in]      pipe       接続済みのパイプのハンドル。サーバー側とクライアント側のどちらも渡せます。
     *  @param[in]      kind       @ref CPLAT_ACCOUNT_KIND_USER または @ref CPLAT_ACCOUNT_KIND_GROUP 。
     *                             GROUP は、相手のプライマリ グループです。サーバー側だけで取得できます。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_WOULD_BLOCK 、
     *                  @ref CPLAT_ERR_UNSUPPORTED 、または OS の失敗に対応する結果コードを返します。
     *
     *  @p pipe が無効値または NULL の場合、@p kind が @ref CPLAT_ACCOUNT_KIND_USER と
     *  @ref CPLAT_ACCOUNT_KIND_GROUP のどちらでもない場合、@p id_out が NULL の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            サーバー側から呼び出す場合
     *  パイプから最後に読んだデータの相手を、偽装によって識別します。\n
     *  接続の後、1 [byte] 以上を読んでから呼び出してください。読む前に呼び出すと、
     *  @ref CPLAT_ERR_WOULD_BLOCK で失敗する場合があります。\n
     *  匿名のレベルで接続した相手は識別できず、失敗を返します。
     *
     *  @par            クライアント側から呼び出す場合
     *  接続したパイプの所有者を、サーバーのユーザーとして取得します。サーバーのプロセスは開きません。
     *  このため、別のログオンで昇格したサーバーと、LocalSystem のサービスも識別できます。\n
     *  所有者を自分以外のユーザーに設定するには、管理者などが持つ特権 `SeRestorePrivilege` が要ります。\n
     *  @ref CPLAT_NAMED_PIPE_OWNER_ONLY で作成したパイプの所有者は、サーバーのプロセスのユーザーです。
     *  所有者を明示せずに作成したパイプでは、昇格したサーバーと LocalSystem の場合に、Administrators を
     *  返すことがあります。\n
     *  グループは、信頼できる値を得られないため取得できません。@p kind に @ref CPLAT_ACCOUNT_KIND_GROUP を
     *  指定した場合は @ref CPLAT_ERR_UNSUPPORTED を返します。
     *
     *  @warning        サーバー側の呼び出しで、偽装を解除できない場合と、呼び出しの前からスレッドが別のユーザーを
     *                  偽装していて元の偽装へ戻せない場合、この関数は戻らず、プロセスを異常終了させます。
     *                  相手または別のユーザーのまま処理が続くのを防ぐためです。
     *                  異常終了の方法は @ref CPLAT_ABORT と同じです。
     *
     *  @see            https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient
     *  @see            https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p pipe に対する操作は同時に実行できます。\n
     *  サーバー側では、同じ @p pipe からの読み込みと同時に呼び出さないでください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_named_pipe_get_peer_account(HANDLE pipe, cplat_account_kind kind,
                                                                 cplat_account_id *id_out, cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

#endif /* PLATFORM_WINDOWS */

/** @} */

#endif /* CPLAT_NAMED_PIPE_WINDOWS_H */
