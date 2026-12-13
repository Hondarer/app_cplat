/**
 *******************************************************************************
 *  @file           crt.h
 *  @brief          crt モジュール内で共有する補助処理を定義します。
 *  @author         Tetsuo Honda
 *  @date           2026/09/22
 *  @version        1.0.0
 *
 *  本ヘッダーは `prod/libsrc/cplat/crt/` のモジュール私有ヘッダーです。\n
 *  同一ディレクトリ内の実装ファイルからのみ `#include "crt.h"` で取り込みます。
 *
 *  本ヘッダーで定義する関数は、呼び出し元が同一ディレクトリ内に限定されるため、NULL チェックは行いません。\n
 *  前提条件は各関数の Doxygen コメントに記載します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CRT_PRIVATE_H
#define CRT_PRIVATE_H

#include <cplat/base/platform.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

#if defined(PLATFORM_WINDOWS)

    /** Windows `_wfsopen()` 用のモード変換ワイド文字列バッファーの要素数 [wchar_t 要素数] (終端 NUL を含む) です。 */
    #define CRT_WMODES_CAPACITY (64U)

#endif /* PLATFORM_WINDOWS */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CRT_PRIVATE_H */
