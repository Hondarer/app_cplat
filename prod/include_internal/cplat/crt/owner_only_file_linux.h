/**
 *******************************************************************************
 *  @file           owner_only_file_linux.h
 *  @brief          作成したファイルを所有者限定にして確かめる内部 API を宣言します (Linux)。
 *
 *  所有者限定のファイルを新しく作る `cplat_file_open()` と、プロセス横断ロックを開く関数が共有します。\n
 *  Windows では、`cplat/account/security_windows.h` の関数を使います。
 *
 *******************************************************************************
 */

#ifndef CPLAT_CRT_OWNER_ONLY_FILE_LINUX_H
#define CPLAT_CRT_OWNER_ONLY_FILE_LINUX_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX) || defined(DOXYGEN)

    /**
     *  所有者だけが読み書きできるファイルの権限です。
     */
    #define CPLAT_INTERNAL_OWNER_ONLY_FILE_MODE 0600

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /**
     *  @brief          作成したファイルの権限を 0600 にそろえ、所有者と権限を保持できたことを確かめます。
     *  @param[in]      fd  この呼び出しの直前に、呼び出し元が作成したファイルの記述子。
     *  @return         所有者が実効ユーザーで、権限が 0600 の場合は 0 を返します。それ以外は errno の値を返します。
     *
     *  結果は、`fchmod()` の戻り値だけでは決めず、続けて `fstat()` で読んだ所有者と権限で決めます。
     *
     *  Table: 確認の結果と戻り値
     *
     *  | 条件 | 戻り値 |
     *  | --- | --- |
     *  | 所有者が実効ユーザーで、権限が 0600 | 0 |
     *  | `fstat()` の失敗 | `fstat()` の errno |
     *  | 権限が 0600 でなく、`fchmod()` が `EPERM` と `ENOTSUP` 以外で失敗 | `fchmod()` の errno |
     *  | 上記以外 (ファイル システムが所有者または権限を保持できない) | `ENOTSUP` |
     *
     *  失敗した場合も、記述子を閉じず、ファイルを削除しません。後始末は呼び出し元が行います。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    int cplat_internal_owner_only_file_protect(int fd);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

#endif /* PLATFORM_LINUX || DOXYGEN */

#endif /* CPLAT_CRT_OWNER_ONLY_FILE_LINUX_H */
