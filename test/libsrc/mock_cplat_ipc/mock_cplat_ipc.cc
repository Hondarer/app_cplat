#include <cplat/base/platform.h>
#include <testfw.h>
#include <mock_cplat_ipc.h>

Mock_cplat_ipc *_mock_cplat_ipc = nullptr;

Mock_cplat_ipc::Mock_cplat_ipc()
{
    // cplat/ipc/ipc.h
    ON_CALL(*this, cplat_ipc_call(_, _, _, _, _, _, _, _, _, _)).WillByDefault(Invoke(delegate_real_cplat_ipc_call));
    ON_CALL(*this, cplat_ipc_client_open(_, _, _, _)).WillByDefault(Invoke(delegate_real_cplat_ipc_client_open));
    ON_CALL(*this, cplat_ipc_client_call(_, _, _, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(delegate_real_cplat_ipc_client_call));
    ON_CALL(*this, cplat_ipc_client_close(_)).WillByDefault(Invoke(delegate_real_cplat_ipc_client_close));
    ON_CALL(*this, cplat_ipc_server_create(_, _, _, _)).WillByDefault(Invoke(delegate_real_cplat_ipc_server_create));
    ON_CALL(*this, cplat_ipc_server_register_handler(_, _, _, _))
        .WillByDefault(Invoke(delegate_real_cplat_ipc_server_register_handler));
    ON_CALL(*this, cplat_ipc_server_start(_, _)).WillByDefault(Invoke(delegate_real_cplat_ipc_server_start));
    ON_CALL(*this, cplat_ipc_server_stop(_, _, _)).WillByDefault(Invoke(delegate_real_cplat_ipc_server_stop));
    ON_CALL(*this, cplat_ipc_server_dispose(_)).WillByDefault(Invoke(delegate_real_cplat_ipc_server_dispose));

    TESTFW_REGISTER_MOCK_INSTANCE(_mock_cplat_ipc);
}

Mock_cplat_ipc::~Mock_cplat_ipc()
{
    TESTFW_UNREGISTER_MOCK_INSTANCE(_mock_cplat_ipc);
}
