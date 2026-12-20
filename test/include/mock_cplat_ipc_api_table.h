// cplat/ipc/ipc.h の戻り値の型、関数名、仮引数、実引数、Google Mock のマッチャーを記す。
// 宣言、実装、エクスポート検査ごとに繰り返し展開するため、インクルード ガードを置かない。
#ifndef MOCK_CPLAT_IPC_RET
    #error Define MOCK_CPLAT_IPC_RET before including mock_cplat_ipc_api_table.h
#endif
#ifndef MOCK_CPLAT_IPC_VOID
    #error Define MOCK_CPLAT_IPC_VOID before including mock_cplat_ipc_api_table.h
#endif

// clang-format off
MOCK_CPLAT_IPC_RET(int, cplat_ipc_call, (const cplat_ipc_endpoint *endpoint, uint32_t method_id, const void *request_data, size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out, int *status_out, cplat_timespan timeout, cplat_error *detail_out), (endpoint, method_id, request_data, request_size, response_buffer, response_size, response_size_out, status_out, timeout, detail_out), (_, _, _, _, _, _, _, _, _, _))
MOCK_CPLAT_IPC_RET(int, cplat_ipc_client_open, (const cplat_ipc_endpoint *endpoint, cplat_timespan timeout, cplat_ipc_client **client_out, cplat_error *detail_out), (endpoint, timeout, client_out, detail_out), (_, _, _, _))
MOCK_CPLAT_IPC_RET(int, cplat_ipc_client_call, (cplat_ipc_client *client, uint32_t method_id, const void *request_data, size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out, int *status_out, cplat_timespan timeout, cplat_error *detail_out), (client, method_id, request_data, request_size, response_buffer, response_size, response_size_out, status_out, timeout, detail_out), (_, _, _, _, _, _, _, _, _, _))
MOCK_CPLAT_IPC_VOID(void, cplat_ipc_client_close, (cplat_ipc_client *client), (client), (_))
MOCK_CPLAT_IPC_RET(int, cplat_ipc_server_create, (const cplat_ipc_endpoint *endpoint, const cplat_ipc_server_options *options, cplat_ipc_server **server_out, cplat_error *detail_out), (endpoint, options, server_out, detail_out), (_, _, _, _))
MOCK_CPLAT_IPC_RET(int, cplat_ipc_server_register_handler, (cplat_ipc_server *server, uint32_t method_id, cplat_ipc_handler_fn handler, void *user_context), (server, method_id, handler, user_context), (_, _, _, _))
MOCK_CPLAT_IPC_RET(int, cplat_ipc_server_start, (cplat_ipc_server *server, cplat_error *detail_out), (server, detail_out), (_, _))
MOCK_CPLAT_IPC_RET(int, cplat_ipc_server_stop, (cplat_ipc_server *server, cplat_timespan timeout, cplat_error *detail_out), (server, timeout, detail_out), (_, _, _))
MOCK_CPLAT_IPC_VOID(void, cplat_ipc_server_dispose, (cplat_ipc_server *server), (server), (_))

// clang-format on
