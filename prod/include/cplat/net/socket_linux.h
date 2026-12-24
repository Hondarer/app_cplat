/**
 *******************************************************************************
 *  @file           socket_linux.h
 *  @brief          Linux のローカル ソケットの接続相手を識別する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/24
 *
 *  Linux 専用の API です。呼び出し元は `#if defined(PLATFORM_LINUX)` の中でのみ使用してください。\n
 *  Windows の名前付きパイプの接続相手は、`cplat/net/named_pipe_windows.h` の関数で識別します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SOCKET_LINUX_H
#define CPLAT_SOCKET_LINUX_H

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <cplat/net/socket.h>

/**
 *  @ingroup        CPLAT_NET
 *  @{
 */

#if defined(PLATFORM_LINUX)

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /**
     *  @brief          接続済みのローカル ソケット (`AF_UNIX`) の相手のアカウントを取得します。
     *  @param[in]      sock       接続済みのソケット。`AF_UNIX` のソケットの記述子を渡せます。
     *  @param[in]      kind       @ref CPLAT_ACCOUNT_KIND_USER または @ref CPLAT_ACCOUNT_KIND_GROUP 。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  または OS の失敗に対応する結果コードを返します。
     *
     *  接続した側と受け付けた側のどちらからも、相手を取得できます。\n
     *  取得するのは、相手が接続した時点 (`connect()`、`listen()`、または `socketpair()` を呼んだ時点) の
     *  実効 uid または実効 gid です。その後に相手が ID を切り替えても、結果は変わりません。
     *
     *  @p sock が無効値の場合、@p kind が @ref CPLAT_ACCOUNT_KIND_USER と @ref CPLAT_ACCOUNT_KIND_GROUP の
     *  どちらでもない場合、@p id_out が NULL の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  IPv4 などの `AF_UNIX` 以外のソケットでは @ref CPLAT_ERR_UNSUPPORTED を返します。\n
     *  接続していないソケットと、待ち受けのソケットには相手がいないため、失敗を返します
     *  (詳細は `ENOTCONN`)。
     *
     *  @see            https://man7.org/linux/man-pages/man7/unix.7.html
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_socket_linux_get_peer_account(cplat_socket sock, cplat_account_kind kind,
                                                                   cplat_account_id *id_out, cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

#endif /* PLATFORM_LINUX */

/** @} */

#endif /* CPLAT_SOCKET_LINUX_H */
