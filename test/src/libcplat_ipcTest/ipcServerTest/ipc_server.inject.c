#ifndef _IN_TEST_SRC
    #include "ipc_server.c"
#endif
#include "ipc_server.inject.h"
const cplat_ipc_internal_transport_ops *ipc_server_inject_swap_ops(cplat_ipc_server *server,
                                                                   const cplat_ipc_internal_transport_ops *ops)
{
    const cplat_ipc_internal_transport_ops *previous = server->ops;

    server->ops = ops;

    return previous;
}
