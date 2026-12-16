#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #define _HAS_STD_BYTE 0
    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <aclapi.h>
    #include <cplat/base/result.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/runtime/process.h>
    #include <cplat_ipc/ipc_transport.h>

    #include <atomic>
    #include <cstdio>
    #include <mutex>
    #include <vector>

    #pragma comment(lib, "advapi32.lib")

using testing::_;
using testing::AtLeast;
using testing::Invoke;
using testing::NiceMock;

namespace
{

/** 解決済みのアドレスを UTF-16 に変換した名前の要素数 [wchar_t] (終端 NUL を含む)。 */
constexpr unsigned int kResolvedAddrWcharCount = CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE;

std::atomic<uint32_t> g_protection_seq{1U};

// 現在のプロセスのユーザーの SID を、呼び出し側のバッファーへ写す。
bool copy_current_user_sid(std::vector<BYTE> &sid_out)
{
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return false;
    }

    DWORD needed = 0U;
    (void)GetTokenInformation(token, TokenUser, NULL, 0U, &needed);
    std::vector<BYTE> buffer(needed);
    const BOOL ok = GetTokenInformation(token, TokenUser, buffer.data(), needed, &needed);
    CloseHandle(token);
    if (!ok)
    {
        return false;
    }

    const PSID sid = reinterpret_cast<TOKEN_USER *>(buffer.data())->User.Sid;
    sid_out.resize(GetLengthSid(sid));
    return CopySid(static_cast<DWORD>(sid_out.size()), sid_out.data(), sid) != FALSE;
}

class ipcTransportPipeProtectionTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        ops_ = cplat_ipc_internal_transport_pipe_windows_ops();
        resolved_.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
        resolved_.scope = CPLAT_IPC_SCOPE_CUSTOM;
        std::snprintf(resolved_.address, sizeof(resolved_.address), "\\\\.\\pipe\\cplat-ipc-protection-test-%u-%u",
                      static_cast<unsigned>(cplat_process_get_pid()),
                      static_cast<unsigned>(g_protection_seq.fetch_add(1U)));
    }

    void TearDown() override
    {
        if (accepted_ != nullptr)
        {
            ops_->conn_close(accepted_);
        }

        if (reactor_ != nullptr)
        {
            cplat_deadline deadline{};
            cplat_timespan span{};
            EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(2000, &span));
            EXPECT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&span, &deadline));
            EXPECT_EQ(CPLAT_OK, ops_->reactor_drain(reactor_, deadline, nullptr));
            ops_->reactor_destroy(reactor_);
        }

        if (listener_ != nullptr)
        {
            ops_->listener_close(listener_);
        }
    }

    const cplat_ipc_internal_transport_ops *ops_ = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved_{};
    cplat_ipc_internal_transport_listener *listener_ = nullptr;
    cplat_ipc_internal_transport_reactor *reactor_ = nullptr;
    cplat_ipc_internal_transport_conn *accepted_ = nullptr;
};

// パイプの DACL が、作成ユーザーと LocalSystem だけを許可し、継承を受けないことを確認する。
// see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportPipeProtectionTest, PipeDaclAllowsOnlyCreatorAndLocalSystem)
{
    // Arrange
    // [状態確認] - 名前付きパイプのリスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    std::vector<BYTE> user_sid;
    ASSERT_TRUE(copy_current_user_sid(user_sid)); // [状態確認] - 呼び出しプロセスのユーザーの SID を取得できること。
    BYTE system_sid[SECURITY_MAX_SID_SIZE];
    DWORD system_sid_size = sizeof(system_sid);
    // [状態確認] - LocalSystem の SID を作れること。
    ASSERT_TRUE(CreateWellKnownSid(WinLocalSystemSid, NULL, system_sid, &system_sid_size));
    wchar_t wide_name[kResolvedAddrWcharCount];
    // [状態確認] - パイプ名を UTF-16 に変換できること。
    ASSERT_GT(MultiByteToWideChar(CP_UTF8, 0, resolved_.address, -1, wide_name, kResolvedAddrWcharCount), 0);
    const HANDLE pipe = CreateFileW(wide_name, GENERIC_READ, 0U, NULL, OPEN_EXISTING, 0U, NULL);
    ASSERT_NE(INVALID_HANDLE_VALUE, pipe); // [状態確認] - 作成ユーザーとして、パイプを開けること。

    // Act
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    const DWORD get_rc =
        GetSecurityInfo(pipe, SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &dacl, NULL, &descriptor);
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0U;
    const BOOL control_ok = (get_rc == ERROR_SUCCESS) && GetSecurityDescriptorControl(descriptor, &control, &revision);
    int ace_count = -1;
    int allowed_count = 0;
    int user_count = 0;
    int system_count = 0;
    if ((get_rc == ERROR_SUCCESS) && (dacl != NULL))
    {
        ace_count = static_cast<int>(dacl->AceCount);
        for (DWORD i = 0U; i < dacl->AceCount; ++i)
        {
            LPVOID ace = NULL;
            if (!GetAce(dacl, i, &ace))
            {
                continue;
            }

            const ACE_HEADER *header = static_cast<ACE_HEADER *>(ace);
            if (header->AceType != ACCESS_ALLOWED_ACE_TYPE)
            {
                continue;
            }

            allowed_count++;
            const PSID sid = reinterpret_cast<PSID>(&static_cast<ACCESS_ALLOWED_ACE *>(ace)->SidStart);
            if (EqualSid(sid, user_sid.data()))
            {
                user_count++;
            }
            else if (EqualSid(sid, system_sid))
            {
                system_count++;
            }
        }
    }

    LocalFree(descriptor);
    CloseHandle(pipe);

    // Assert
    EXPECT_EQ(static_cast<DWORD>(ERROR_SUCCESS), get_rc); // [確認_正常系] - パイプのセキュリティ情報を取得できること。
    EXPECT_EQ(2, ace_count);                              // [確認_正常系] - DACL の ACE が 2 つだけであること。
    EXPECT_EQ(2, allowed_count);               // [確認_正常系] - 2 つの ACE が、どちらも許可の ACE であること。
    EXPECT_EQ(1, user_count);                  // [確認_正常系] - 呼び出しプロセスのユーザーの SID を許可すること。
    EXPECT_EQ(1, system_count);                // [確認_正常系] - LocalSystem の SID を許可すること。
    EXPECT_TRUE(control_ok);                   // [確認_正常系] - セキュリティ記述子の制御フラグを取得できること。
    EXPECT_NE(0, control & SE_DACL_PROTECTED); // [確認_正常系] - DACL が継承を受けない (保護されている) こと。
}

// パイプの全インスタンスを、リモートからの接続を拒否する指定で作ることを確認する。
// see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createnamedpipea
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportPipeProtectionTest, PipeRejectsRemoteClients)
{
    // Arrange
    cplat_timespan wait_span{};
    // [状態] - 待機時間として 1000 ミリ秒を用意する。
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(1000, &wait_span));
    cplat_timespan connect_span{};
    // [状態] - 接続の待ち時間として 2000 ミリ秒を用意する。
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(2000, &connect_span));
    cplat_deadline connect_deadline{};
    // [状態] - 接続の期限を用意する。
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&connect_span, &connect_deadline));
    NiceMock<Mock_cplat> mock_cplat;
    std::mutex modes_mutex;
    std::vector<DWORD> pipe_modes;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateNamedPipeU() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 指定されたパイプのモードを記録し、実体へ委ねる。
    EXPECT_CALL(mock_cplat, CreateNamedPipeU(_, _, _, _, _, _, _, _))
        .Times(AtLeast(2))
        .WillRepeatedly(Invoke(
            [&modes_mutex, &pipe_modes](const char *name, DWORD open_mode, DWORD pipe_mode, DWORD max_instances,
                                        DWORD out_size, DWORD in_size, DWORD default_timeout,
                                        LPSECURITY_ATTRIBUTES attributes)
            {
                {
                    std::lock_guard<std::mutex> lock(modes_mutex);
                    pipe_modes.push_back(pipe_mode);
                }

                return delegate_real_CreateNamedPipeU(name, open_mode, pipe_mode, max_instances, out_size, in_size,
                                                      default_timeout, attributes);
            }));

    // Act
    const int listen_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int reactor_rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);
    // リアクターは最初のインスタンスで受け付けを始め、接続を受け付けた後に次のインスタンスを作る。
    cplat_ipc_internal_transport_conn *client = nullptr;
    const int connect_rc = ops_->client_connect(&resolved_, connect_deadline, &client, nullptr);
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int wait_rc = ops_->reactor_wait(reactor_, wait_span, events, 4U, &count, nullptr);
    if ((wait_rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        accepted_ = events[0].accepted_conn; // [手順] - 受け付けた接続を取り出す。
    }

    if (client != nullptr)
    {
        ops_->conn_close(client); // [手順] - クライアントの接続を閉じる。
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, listen_rc);  // [確認_正常系] - 最初のインスタンスを作れること。
    EXPECT_EQ(CPLAT_OK, reactor_rc); // [確認_正常系] - リアクターを作れること。
    EXPECT_EQ(CPLAT_OK, connect_rc); // [確認_正常系] - クライアントが接続できること。
    EXPECT_NE(nullptr, accepted_);   // [確認_正常系] - 接続を受け付け、次の受け付けのインスタンスを作ること。
    std::lock_guard<std::mutex> lock(modes_mutex);
    ASSERT_GE(pipe_modes.size(), 2U); // [確認_正常系] - 最初のインスタンスと、受け付けのインスタンスを作ること。
    for (const DWORD mode : pipe_modes)
    {
        // [確認_正常系] - すべてのインスタンスでリモートからの接続を拒否すること。
        EXPECT_NE(0U, mode & PIPE_REJECT_REMOTE_CLIENTS);
    }
}

// クライアントが、別のユーザーのサーバー、またはサーバーのプロセスを確かめられない接続を拒否することを確認する。
// see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnamedpipeserverprocessid
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportPipeProtectionTest, ClientRejectsServerOfDifferentUser)
{
    // Arrange
    // [状態確認] - 名前付きパイプのリスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    // [状態確認] - リアクターを作れること (接続の受け付けを開始する)。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_create(listener_, 8U, &reactor_, nullptr));
    cplat_timespan wait_span{};
    // [状態] - 待機時間として 1000 ミリ秒を用意する。
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(1000, &wait_span));
    cplat_timespan connect_span{};
    // [状態] - 接続の待ち時間として 2000 ミリ秒を用意する。
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(2000, &connect_span));
    cplat_deadline first_deadline{};
    // [状態] - 1 回目の接続の期限を用意する。
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&connect_span, &first_deadline));
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetNamedPipeServerProcessId() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は System プロセスの PID 4 を返し、2 回目は失敗 (FALSE) を返す。
    EXPECT_CALL(mock_windows, GetNamedPipeServerProcessId(_, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, HANDLE, PULONG server_process_id)
            {
                *server_process_id = 4U;
                return TRUE;
            }))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, HANDLE, PULONG)
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            }));

    // Act
    cplat_ipc_internal_transport_conn *first_conn = nullptr;
    const int first_rc = ops_->client_connect(&resolved_, first_deadline, &first_conn, nullptr);
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int wait_rc = ops_->reactor_wait(reactor_, wait_span, events, 4U, &count, nullptr);
    if ((wait_rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        accepted_ = events[0].accepted_conn; // [手順] - 1 回目の接続を受け付けたサーバー側の接続を取り出す。
    }

    cplat_deadline second_deadline{};
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&connect_span, &second_deadline));
    cplat_ipc_internal_transport_conn *second_conn = nullptr;
    const int second_rc = ops_->client_connect(&resolved_, second_deadline, &second_conn, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, first_rc); // [確認_異常系] - 別のユーザーのサーバーへの接続を拒否すること。
    EXPECT_EQ(nullptr, first_conn);                   // [確認_異常系] - 接続ハンドルを返さないこと。
    // [確認_異常系] - サーバーのプロセスを確かめられない接続を拒否すること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, second_rc);
    EXPECT_EQ(nullptr, second_conn); // [確認_異常系] - 接続ハンドルを返さないこと。
}

} // namespace

#endif // PLATFORM_WINDOWS
