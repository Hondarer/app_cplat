#include <cplat/base/platform.h>
#include <testfw.h>
#include <mock_trace.h>
#include <mock_cplat_ipc.h>

Mock_cplat_ipc *_mock_cplat_ipc = nullptr;

#define MOCK_CPLAT_IPC_EXPAND(...) __VA_ARGS__

#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) \
    type delegate_real_##name params \
    { \
        static auto real_fn = reinterpret_cast<decltype(&name)>(resolveSharedSymbolOrExit(kLibCplatIpcName, #name)); \
        return real_fn args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_IPC_EXPAND params) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) args; \
        type mock_ret; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat_ipc); mock_call) \
        { \
            mock_ret = mock_call->name args; \
        } \
        else \
        { \
            mock_ret = delegate_real_##name args; \
        } \
        trace.finish(mock_ret); \
        return mock_ret; \
    }

#define MOCK_CPLAT_IPC_VOID(type, name, params, args, matchers) \
    type delegate_real_##name params \
    { \
        static auto real_fn = reinterpret_cast<decltype(&name)>(resolveSharedSymbolOrExit(kLibCplatIpcName, #name)); \
        real_fn args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_IPC_EXPAND params) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) args; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat_ipc); mock_call) \
        { \
            mock_call->name args; \
        } \
        else \
        { \
            delegate_real_##name args; \
        } \
        trace.finish(); \
    }

#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET
#undef MOCK_CPLAT_IPC_EXPAND

Mock_cplat_ipc::Mock_cplat_ipc()
{
#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) \
    ON_CALL(*this, name matchers).WillByDefault(delegate_real_##name);
#define MOCK_CPLAT_IPC_VOID MOCK_CPLAT_IPC_RET
#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET

    TESTFW_REGISTER_MOCK_INSTANCE(_mock_cplat_ipc);
}

Mock_cplat_ipc::~Mock_cplat_ipc()
{
    TESTFW_UNREGISTER_MOCK_INSTANCE(_mock_cplat_ipc);
}
