/**
 *  @file           cplat_ipc_test_peer_inject.h
 *  @brief          IPC のテストが共有する、接続相手のユーザーの取得結果を差し替える補助関数を提供します。
 */

#ifndef CPLAT_IPC_TEST_PEER_INJECT_H
#define CPLAT_IPC_TEST_PEER_INJECT_H

#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/account/account.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>

#include <cstdint>
#include <functional>

// 接続相手のユーザーの取得を差し替える関数。取得を実体へ委ねる場合は false を返す。
// 差し替える場合は、識別子を id_out へ書き込み、結果コードを rc_out へ書き込んで true を返す。
using PeerOverride = std::function<bool(cplat_account_id *id_out, int *rc_out)>;

// 接続相手のユーザーを取得する公開関数 (Linux と Windows で異なる) の既定の動作を、override_peer を先に呼ぶ動作にする。
inline void override_peer_account(testing::NiceMock<Mock_cplat> &mock_cplat, const PeerOverride &override_peer)
{
#if defined(PLATFORM_LINUX)
    ON_CALL(mock_cplat, cplat_socket_linux_get_peer_account(testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke(
            [override_peer](cplat_socket sock, cplat_account_kind kind, cplat_account_id *id_out,
                            cplat_error *detail_out) -> int
            {
                int rc = CPLAT_ERR_UNKNOWN;

                return override_peer(id_out, &rc)
                           ? rc
                           : delegate_real_cplat_socket_linux_get_peer_account(sock, kind, id_out, detail_out);
            }));
#elif defined(PLATFORM_WINDOWS)
    ON_CALL(mock_cplat, cplat_named_pipe_get_peer_account(testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke(
            [override_peer](HANDLE pipe, cplat_account_kind kind, cplat_account_id *id_out,
                            cplat_error *detail_out) -> int
            {
                int rc = CPLAT_ERR_UNKNOWN;

                return override_peer(id_out, &rc)
                           ? rc
                           : delegate_real_cplat_named_pipe_get_peer_account(pipe, kind, id_out, detail_out);
            }));
#endif /* PLATFORM_ */
}

// 自身の実効ユーザーの識別子を返す。
inline cplat_account_id self_user_id()
{
    cplat_account_id id{};
    EXPECT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id, nullptr));

    return id;
}

// 自身と、識別子の最後のバイトだけが異なるユーザーの識別子を返す。
inline cplat_account_id other_user_id()
{
    cplat_account_id id = self_user_id();
    id.value[id.size - 1U] = static_cast<uint8_t>(id.value[id.size - 1U] ^ 1U);

    return id;
}

#endif /* CPLAT_IPC_TEST_PEER_INJECT_H */
