/**
 *******************************************************************************
 *  @file           ipc_export.h
 *  @brief          cplat_ipc の Windows DLL エクスポートおよび呼び出し規約マクロを定義します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/08
 *  @version        1.0.0
 *
 *  cplat_ipc は、libcplat とは別の共有ライブラリ (libcplat_ipc) です。\n
 *  cplat の `CPLAT_EXPORT` は再利用しません。cplat_ipc を `CPLAT_EXPORTS` でビルドすると、
 *  cplat_ipc が取り込む libcplat の公開関数 (`cplat_*`) の宣言まで `__declspec(dllexport)` になるためです。
 *  cplat_ipc の公開関数は、このヘッダーの `CPLAT_IPC_EXPORT` と `CPLAT_IPC_API` で宣言します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは cplat_ipc の公開ヘッダーとソースから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_IPC_IPC_EXPORT_H
#define CPLAT_IPC_IPC_EXPORT_H

/**
 *  @ingroup        CPLAT_IPC
 *  @{
 */

/* 文書生成の Doxyfile は PREDEFINED で DOXYGEN を定義するため、この分岐のマクロは修飾子へ展開しない。 */
#ifdef DOXYGEN

    /**
     *  @brief          DLL エクスポート/インポート制御マクロです。
     *
     *  ビルド条件に応じて次の値を取ります。
     *
     *  Table: CPLAT_IPC_EXPORT のビルド条件別の展開値
     *
     *  | 条件                                                                   | 値                                       |
     *  | ---------------------------------------------------------------------- | ---------------------------------------- |
     *  | Linux / `CPLAT_IPC_STATIC` が 1 の場合 (静的リンク)                    | (空)                                     |
     *  | Linux / `CPLAT_IPC_STATIC` が 0 (または未定義) の場合 (共有ライブラリ) | `__attribute__((visibility("default")))` |
     *  | Windows / `__INTELLISENSE__` 定義時                                    | (空)                                     |
     *  | Windows / `CPLAT_IPC_STATIC` が 1 の場合 (静的リンク)                  | (空)                                     |
     *  | Windows / `CPLAT_IPC_EXPORTS` が 1 の場合 (DLL ビルド)                 | `__declspec(dllexport)`                  |
     *  | Windows / `CPLAT_IPC_EXPORTS` が 0 (または未定義) の場合 (DLL 利用側)  | `__declspec(dllimport)`                  |
     */
    #define CPLAT_IPC_EXPORT

    /**
     *  @brief          呼び出し規約マクロです。
     *
     *  Windows 環境では `__stdcall` 呼び出し規約を指定します。\n
     *  Linux (非 Windows) 環境では空に展開されます。
     */
    #define CPLAT_IPC_API

#else /* !DOXYGEN */
    /*
     * CPLAT_DLL_EXPORT() は PREFIX_STATIC と PREFIX_EXPORTS が 0 または 1 であることを前提とする。
     * 正本は cplat/base/dll_exports.h のファイル コメントである。
     */
    #ifndef CPLAT_IPC_STATIC
        #define CPLAT_IPC_STATIC 0
    #endif /* CPLAT_IPC_STATIC */
    #ifndef CPLAT_IPC_EXPORTS
        #define CPLAT_IPC_EXPORTS 0
    #endif /* CPLAT_IPC_EXPORTS */
    #include <cplat/base/dll_exports.h>
    #define CPLAT_IPC_EXPORT CPLAT_DLL_EXPORT(CPLAT_IPC)
    #define CPLAT_IPC_API    CPLAT_DLL_API(CPLAT_IPC)

#endif /* DOXYGEN */

/** @} */

#endif /* CPLAT_IPC_IPC_EXPORT_H */
