#ifndef IPC_SERVER_INJECT_H
#define IPC_SERVER_INJECT_H

#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_transport.h>

#ifdef __cplusplus
extern "C"
{
#endif
    /* サーバーが使うトランスポートの操作テーブルを差し替える。差し替える前の操作テーブルを返す。 */
    const cplat_ipc_internal_transport_ops *ipc_server_inject_swap_ops(cplat_ipc_server *server,
                                                                       const cplat_ipc_internal_transport_ops *ops);
#ifdef __cplusplus
}
#endif

#endif /* IPC_SERVER_INJECT_H */
