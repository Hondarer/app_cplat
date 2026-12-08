#ifndef IPC_CLIENT_INJECT_H
#define IPC_CLIENT_INJECT_H

#include <cplat/ipc/ipc.h>

#ifdef __cplusplus
extern "C"
{
#endif
    /* 接続、操作テーブル、排他のいずれも持たない、ゼロ初期化したクライアントの領域を確保して返す。 */
    cplat_ipc_client *ipc_client_inject_create_unopened(void);
#ifdef __cplusplus
}
#endif

#endif /* IPC_CLIENT_INJECT_H */
