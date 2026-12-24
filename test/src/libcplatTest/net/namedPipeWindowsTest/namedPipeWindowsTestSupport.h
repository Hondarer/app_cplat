#ifndef NAMED_PIPE_WINDOWS_TEST_SUPPORT_H
#define NAMED_PIPE_WINDOWS_TEST_SUPPORT_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    // testfw.h が using namespace std; を行う前に Windows SDK を取り込み、byte のあいまいさを避ける。
    #include <cplat/base/windows_sdk.h>

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <cstdint>
    #include <cstring>
    #include <string>

    #include <cplat/account/account.h>
    #include <cplat/account/security_windows.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/net/named_pipe_windows.h>

/** 確認に使うハンドル (偽の値) を作る。 */
inline HANDLE fake_handle(uintptr_t value)
{
    return reinterpret_cast<HANDLE>(value);
}

/** パイプのハンドル (偽の値)。 */
inline const HANDLE kPipe = fake_handle(0x6001U);

/** 相手のトークンのハンドル (偽の値)。 */
inline const HANDLE kPeerToken = fake_handle(0x6002U);

/** 呼び出しの前からスレッドが偽装しているトークンのハンドル (偽の値)。 */
inline const HANDLE kPreviousToken = fake_handle(0x6003U);

/** サーバーのプロセスのハンドル (偽の値)。 */
inline const HANDLE kServerProcess = fake_handle(0x6004U);

/** サーバーのプロセス ID (偽の値)。 */
constexpr ULONG kServerProcessId = 4321U;

/** パイプ名。mock が受け取るだけで、実体は作らない。 */
constexpr char kPipeName[] = "\\\\.\\pipe\\namedPipeWindowsTest";

/** すべてのメンバーを、書き換わったことが分かる値で埋めた識別子を作る。 */
inline cplat_account_id make_filled_id()
{
    cplat_account_id id;

    std::memset(&id, 0xA5, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
inline bool is_filled_id(const cplat_account_id &id)
{
    const cplat_account_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** 識別子を取得する内部関数の mock が返す識別子を作る。 */
inline cplat_account_id make_peer_id(cplat_account_kind kind)
{
    cplat_account_id id = {};

    id.kind = kind;
    id.size = 12U;
    id.value[0] = 1U;

    return id;
}

#endif /* PLATFORM_WINDOWS */

#endif /* NAMED_PIPE_WINDOWS_TEST_SUPPORT_H */
