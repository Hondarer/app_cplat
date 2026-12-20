#ifndef MOCK_CPLAT_IPC_H
#define MOCK_CPLAT_IPC_H

#include <cplat/base/platform.h>
#include <testfw.h>
#include <stddef.h>
#include <stdint.h>

#include <cplat/ipc/ipc.h>

inline constexpr char kLibCplatIpcName[] = "libcplat_ipc" TESTFW_SHARED_LIBRARY_EXTENSION;

#if defined(COMPILER_MSVC)
    // /ALTERNATENAME だけでは静的ライブラリから実装を取り込めないため、利用側で実体の参照を強制する。
    #define MOCK_CPLAT_IPC_LINK_IMPL(func) __pragma(comment(linker, "/INCLUDE:_mock_impl_" #func))
    #define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) MOCK_CPLAT_IPC_LINK_IMPL(name)
    #define MOCK_CPLAT_IPC_VOID                                    MOCK_CPLAT_IPC_RET
    #include <mock_cplat_ipc_api_table.h>
    #undef MOCK_CPLAT_IPC_VOID
    #undef MOCK_CPLAT_IPC_RET
    #undef MOCK_CPLAT_IPC_LINK_IMPL
#endif

#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) extern type delegate_real_##name params;
#define MOCK_CPLAT_IPC_VOID                                    MOCK_CPLAT_IPC_RET
#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET

class Mock_cplat_ipc
{
  public:
#define MOCK_CPLAT_IPC_RET(type, name, params, args, matchers) MOCK_METHOD(type, name, params);
#define MOCK_CPLAT_IPC_VOID                                    MOCK_CPLAT_IPC_RET
#include <mock_cplat_ipc_api_table.h>
#undef MOCK_CPLAT_IPC_VOID
#undef MOCK_CPLAT_IPC_RET

    Mock_cplat_ipc();
    virtual ~Mock_cplat_ipc();
};

extern Mock_cplat_ipc *_mock_cplat_ipc;

#endif /* MOCK_CPLAT_IPC_H */
