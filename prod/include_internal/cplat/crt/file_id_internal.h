/**
 *******************************************************************************
 *  @file           file_id_internal.h
 *  @brief          ファイル識別子を照会する内部 API を宣言します。
 *
 *  `cplat_file_get_id()`、`cplat_file_get_path_id()`、`cplat_path_is_same_file()` の 3 つが共有します。
 *
 *******************************************************************************
 */

#ifndef CPLAT_CRT_FILE_ID_INTERNAL_H
#define CPLAT_CRT_FILE_ID_INTERNAL_H

#include <cplat/crt/file.h>
#include <cplat/base/error.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_WINDOWS */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          開いているファイルから識別子を取得します。
     *  @param[in]      handle     対象のハンドル (Linux は fd、Windows は HANDLE)。
     *  @param[out]     id_out     識別子の格納先。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         成功時は CPLAT_OK、失敗時は結果コードを返します。
     *
     *  Linux では `fstat()` を使います。\n
     *  Windows では `GetFileInformationByHandleEx(FileIdInfo)` を使い、
     *  `ERROR_NOT_SUPPORTED` または `ERROR_INVALID_PARAMETER` で失敗した場合だけ
     *  `GetFileInformationByHandle()` へ切り替えます。\n
     *  切り替えを 2 つのエラーに限る理由は、ReFS で一時的な失敗が起きたときに 64 ビットの識別子へ
     *  落ちないようにするためです。ReFS の 64 ビットの識別子は一意とは限りません。\n
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information
     */
#if defined(PLATFORM_LINUX) || defined(DOXYGEN)
    int cplat_internal_file_id_from_handle(int handle, cplat_file_id *id_out, cplat_error *detail_out);
#elif defined(PLATFORM_WINDOWS)
int cplat_internal_file_id_from_handle(HANDLE handle, cplat_file_id *id_out, cplat_error *detail_out);
#endif /* PLATFORM_ */

    /**
     *  @brief          2 つの識別子が等しいかを判定します。
     *  @param[in]      left  左辺。
     *  @param[in]      right 右辺。
     *  @return         両方とも NULL 以外で、volume が等しく、index の 16 バイトがすべて等しい場合に 1 を返します。\n
     *                  それ以外と、どちらかが NULL の場合は 0 を返します。
     *
     *  `cplat_file_id_equals()` と同じ比較です。
     */
    int cplat_internal_file_id_equals(const cplat_file_id *left, const cplat_file_id *right);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_CRT_FILE_ID_INTERNAL_H */
