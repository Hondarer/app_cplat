/**
 *******************************************************************************
 *  @file           ipc_win_security.h
 *  @brief          Windows のトランスポートが使う、ユーザーの識別とアクセス制御の補助関数を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/29
 *  @version        1.0.0
 *
 *  Windows 以外では、この宣言は空です。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_IPC_INTERNAL_IPC_WIN_SECURITY_H
#define CPLAT_IPC_INTERNAL_IPC_WIN_SECURITY_H

#include <cplat/base/error.h>
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>

    #include <stddef.h>

    /** @brief ユーザーの SID の文字列表現を格納するバッファーの文字数 (終端を含む)。 */
    #define CPLAT_IPC_INTERNAL_WIN_SID_STRING_MAX 128U

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /**
     *  @brief          呼び出しプロセスのユーザーの SID の文字列表現を取得します。
     *  @param[out]     sid_out    SID 文字列 (UTF-16) の格納先。
     *  @param[in]      sid_chars  @p sid_out の文字数 (終端を含む)。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
     */
    int cplat_ipc_internal_win_get_current_user_sid_string(wchar_t *sid_out, size_t sid_chars, cplat_error *detail_out);

    /**
     *  @brief          作成ユーザー (と、指定した場合は LocalSystem) だけに許可するセキュリティ属性を作ります。
     *  @param[in]      include_system 0 以外なら LocalSystem にも許可する。
     *  @param[out]     attributes_out セキュリティ属性の格納先。
     *  @param[out]     descriptor_out 生成したセキュリティ記述子の格納先。使用後に `LocalFree` で解放する。
     *  @param[out]     detail_out     詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
     *
     *  DACL は、継承を無効にし (`D:P`)、作成ユーザーの SID に GENERIC_ALL を許可します。
     */
    int cplat_ipc_internal_win_make_owner_security(int include_system, SECURITY_ATTRIBUTES *attributes_out,
                                                   PSECURITY_DESCRIPTOR *descriptor_out, cplat_error *detail_out);

    /**
     *  @brief          指定したプロセスのユーザーが、呼び出しプロセスのユーザーと同じであることを確かめます。
     *  @param[in]      process_id 確認するプロセスのプロセス ID。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @return         同じなら `CPLAT_OK`、メモリ確保に失敗した場合は `CPLAT_ERR_OUT_OF_MEMORY`、
     *                  異なる場合や確認できない場合は `CPLAT_ERR_PERMISSION_DENIED` を返します。
     */
    int cplat_ipc_internal_win_verify_process_user(DWORD process_id, cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_IPC_INTERNAL_IPC_WIN_SECURITY_H */
