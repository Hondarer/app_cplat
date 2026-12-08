/**
 *******************************************************************************
 *  @file           cplat_ipc_internal.h
 *  @brief          cplat_ipc ライブラリの公開 API と内部 API をまとめて取り込みます。
 *  @author         Tetsuo Honda
 *  @date           2026/12/08
 *  @version        1.0.0
 *
 *  cplat_ipc ライブラリの内部ヘッダーを 1 つにまとめたヘッダーです。\n
 *  利用者は `#include <cplat_ipc_internal.h>` で本ライブラリの全公開 + 全内部 API にアクセスできます。
 *
 *  アンブレラ ヘッダーは利便性と引き換えにコンパイル時間がかかります。\n
 *  個別ヘッダーを利用するか、アンブレラ ヘッダーを利用するかは利用者にて選択してください。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_IPC_INTERNAL_H
#define CPLAT_IPC_INTERNAL_H

#include <cplat/ipc/ipc.h> /* 内部 API で公開定数、公開型、公開関数などに依存している可能性を考慮 */

#include <cplat_ipc/ipc_protocol.h>
#include <cplat_ipc/ipc_transport.h>
#include <cplat_ipc/ipc_win_security.h>

#endif /* CPLAT_IPC_INTERNAL_H */
