#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #define _HAS_STD_BYTE 0
    #include <testfw.h>
    #include <mock_cplat.h>

    #include <aclapi.h>
    #include <cplat/account/account.h>
    #include <cplat/base/result.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/runtime/process.h>
    #include <cplat_ipc/ipc_transport.h>

    #include <atomic>
    #include <cstdio>
    #include <mutex>
    #include <string>
    #include <vector>

    #pragma comment(lib, "advapi32.lib")

using testing::_;
using testing::AtLeast;
using testing::Invoke;
using testing::NiceMock;
using testing::StrEq;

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
            EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(10000, &span));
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

// パイプの DACL が、作成ユーザー、LocalSystem、Administrators の 3 つだけにすべての権限を許可し、継承を受けないことを確認する。
// see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportPipeProtectionTest, PipeDaclAllowsOnlyCreatorSystemAndAdministrators)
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
    BYTE administrators_sid[SECURITY_MAX_SID_SIZE];
    DWORD administrators_sid_size = sizeof(administrators_sid);
    // [状態確認] - Administrators の SID を作れること。
    ASSERT_TRUE(CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, administrators_sid, &administrators_sid_size));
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
    int full_access_count = 0;
    int user_count = 0;
    int system_count = 0;
    int administrators_count = 0;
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

            const ACCESS_ALLOWED_ACE *allowed = static_cast<ACCESS_ALLOWED_ACE *>(ace);
            if ((allowed->Header.AceType != ACCESS_ALLOWED_ACE_TYPE) || (allowed->Header.AceFlags != 0U) ||
                (allowed->Mask != FILE_ALL_ACCESS))
            {
                continue;
            }

            full_access_count++;
            const PSID sid = reinterpret_cast<PSID>(&static_cast<ACCESS_ALLOWED_ACE *>(ace)->SidStart);
            user_count += (EqualSid(sid, user_sid.data()) != FALSE) ? 1 : 0;
            system_count += (EqualSid(sid, system_sid) != FALSE) ? 1 : 0;
            administrators_count += (EqualSid(sid, administrators_sid) != FALSE) ? 1 : 0;
        }
    }

    LocalFree(descriptor);
    CloseHandle(pipe);

    // Assert
    EXPECT_EQ(static_cast<DWORD>(ERROR_SUCCESS), get_rc); // [確認_正常系] - パイプのセキュリティ情報を取得できること。
    EXPECT_EQ(3, ace_count);                              // [確認_正常系] - DACL の ACE が 3 つだけであること。
    // [確認_正常系] - 3 つの ACE が、どれも継承に関わらない、すべての権限の許可であること。
    EXPECT_EQ(3, full_access_count);
    EXPECT_EQ(1, user_count);                  // [確認_正常系] - 呼び出しプロセスのユーザーの SID を許可すること。
    EXPECT_EQ(1, system_count);                // [確認_正常系] - LocalSystem の SID を許可すること。
    EXPECT_EQ(1, administrators_count);        // [確認_正常系] - Administrators の SID を許可すること。
    EXPECT_TRUE(control_ok);                   // [確認_正常系] - セキュリティ記述子の制御フラグを取得できること。
    EXPECT_NE(0, control & SE_DACL_PROTECTED); // [確認_正常系] - DACL が継承を受けない (保護されている) こと。
}

// パイプの全インスタンスを、所有者限定を指定した cplat_named_pipe_create() だけで作り、
// 最初のインスタンスの指定を、最初の 1 つだけに付けることを確認する。
// cplat_named_pipe_create() は、すべてのパイプを、リモートからの接続を拒否する指定で作る (確認は namedPipeWindowsTest)。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportPipeProtectionTest, AllInstancesAreCreatedByOwnerOnlyFunction)
{
    // Arrange
    cplat_timespan wait_span{};
    // [状態] - 待機時間として 10000 ミリ秒を用意する。
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(10000, &wait_span));
    cplat_timespan connect_span{};
    // [状態] - 接続の待ち時間として 10000 ミリ秒を用意する。
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(10000, &connect_span));
    cplat_deadline connect_deadline{};
    // [状態] - 接続の期限を用意する。
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&connect_span, &connect_deadline));
    NiceMock<Mock_cplat> mock_cplat;
    std::mutex flags_mutex;
    std::vector<uint32_t> create_flags;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 解決済みのアドレスを指定した cplat_named_pipe_create() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 指定されたフラグを記録し、実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_named_pipe_create(StrEq(resolved_.address), _, _, _, _))
        .Times(AtLeast(2))
        .WillRepeatedly(Invoke(
            [&flags_mutex, &create_flags](const char *name, uint32_t flags, const cplat_account_id *allowed_client,
                                          HANDLE *pipe_out, cplat_error *detail_out)
            {
                {
                    std::lock_guard<std::mutex> lock(flags_mutex);
                    create_flags.push_back(flags);
                }

                return delegate_real_cplat_named_pipe_create(name, flags, allowed_client, pipe_out, detail_out);
            }));

    // [Pre-Assert確認_異常系] - トランスポートが、CreateNamedPipeU() を直接呼び出さないこと。
    EXPECT_CALL(mock_cplat, CreateNamedPipeU(_, _, _, _, _, _, _, _)).Times(0);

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
    std::lock_guard<std::mutex> lock(flags_mutex);
    ASSERT_GE(create_flags.size(), 2U); // [確認_正常系] - 最初のインスタンスと、受け付けのインスタンスを作ること。
    // [確認_正常系] - 最初のインスタンスに、所有者限定と最初のインスタンスの指定を付けること。
    EXPECT_EQ(CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE, create_flags[0]);
    for (size_t i = 1U; i < create_flags.size(); ++i)
    {
        // [確認_正常系] - 2 つ目以降のインスタンスに、所有者限定だけを指定すること。
        EXPECT_EQ(CPLAT_NAMED_PIPE_OWNER_ONLY, create_flags[i]);
    }
}

// 接続を許す範囲に応じたアカウントを、最初のインスタンスと次のインスタンスの両方に指定することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportPipeProtectionTest, AllInstancesAllowClientsOfPolicy)
{
    // Arrange
    cplat_account_id users_group{};
    // [状態確認] - BUILTIN\Users の識別子を作れること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&users_group, "S-1-5-32-545", CPLAT_ACCOUNT_KIND_GROUP));
    cplat_ipc_access_policy policies[3]{};
    policies[0].mode = CPLAT_IPC_ACCESS_CURRENT_USER; // [状態] - 1 つ目は、自身だけに許す。
    policies[1].mode = CPLAT_IPC_ACCESS_GROUP;        // [状態] - 2 つ目は、BUILTIN\Users に許す。
    policies[1].group = users_group;
    policies[2].mode = CPLAT_IPC_ACCESS_AUTHENTICATED_USERS; // [状態] - 3 つ目は、全ユーザーに許す。
    const std::string expected[3] = {"", "S-1-5-32-545", "S-1-5-11"};
    cplat_timespan span{};
    // [状態確認] - 待ち時間として 10000 ミリ秒を用意できること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(10000, &span));

    for (size_t i = 0U; i < 3U; ++i)
    {
        cplat_deadline deadline{};
        // [状態確認] - 期限を用意できること。
        ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&span, &deadline));
        NiceMock<Mock_cplat> mock_cplat;
        std::vector<std::string> allowed;

        // Pre-Assert
        // [Pre-Assert確認_正常系] - 解決済みのアドレスを指定した cplat_named_pipe_create() が 2 回以上呼び出されること。
        // [Pre-Assert手順] - 許可を加えるアカウントを文字列で記録し、実体へ委ねる。
        EXPECT_CALL(mock_cplat, cplat_named_pipe_create(StrEq(resolved_.address), _, _, _, _))
            .Times(AtLeast(2))
            .WillRepeatedly(Invoke(
                [&allowed](const char *name, uint32_t flags, const cplat_account_id *allowed_client, HANDLE *pipe_out,
                           cplat_error *detail_out)
                {
                    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = "";
                    if (allowed_client != nullptr)
                    {
                        EXPECT_EQ(CPLAT_OK, cplat_account_id_to_string(text, sizeof(text), allowed_client));
                    }

                    allowed.push_back(text);
                    return delegate_real_cplat_named_pipe_create(name, flags, allowed_client, pipe_out, detail_out);
                }));

        // Act
        cplat_ipc_internal_transport_conn *client = nullptr;
        cplat_ipc_internal_transport_conn *accepted = nullptr;
        cplat_ipc_internal_reactor_event events[4];
        size_t count = 0U;
        const int listen_rc = ops_->listener_open(&resolved_, &policies[i], &listener_, nullptr);
        const int reactor_rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);
        const int connect_rc = ops_->client_connect(&resolved_, deadline, &client, nullptr);
        const int wait_rc = ops_->reactor_wait(reactor_, span, events, 4U, &count, nullptr);
        if ((wait_rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
        {
            accepted = events[0].accepted_conn;
        }

        if (accepted != nullptr)
        {
            ops_->conn_close(accepted); // [手順] - 受け付けた接続を閉じる。
        }

        if (client != nullptr)
        {
            ops_->conn_close(client); // [手順] - クライアントの接続を閉じる。
        }

        const int drain_rc = ops_->reactor_drain(reactor_, deadline, nullptr);
        ops_->reactor_destroy(reactor_);
        reactor_ = nullptr;
        ops_->listener_close(listener_);
        listener_ = nullptr; // [手順] - リアクターとリスナーを閉じる。

        // Assert
        EXPECT_EQ(CPLAT_OK, listen_rc);  // [確認_正常系] - リスナーを開けること。
        EXPECT_EQ(CPLAT_OK, reactor_rc); // [確認_正常系] - リアクターを作れること。
        EXPECT_EQ(CPLAT_OK, connect_rc); // [確認_正常系] - クライアントが接続できること。
        EXPECT_NE(nullptr, accepted);    // [確認_正常系] - 接続を受け付けること。
        EXPECT_EQ(CPLAT_OK, drain_rc);   // [確認_正常系] - リアクターを止められること。
        ASSERT_GE(allowed.size(), 2U);   // [確認_正常系] - 最初のインスタンスと、次のインスタンスを作ること。

        for (const std::string &text : allowed)
        {
            EXPECT_EQ(expected[i], text); // [確認_正常系] - どのインスタンスにも、同じアカウントを指定すること。
        }
    }
}

} // namespace

#endif // PLATFORM_WINDOWS
