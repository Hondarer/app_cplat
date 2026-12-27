#include "ownerOnlyIntegrationTestSupport.h"

#if defined(PLATFORM_WINDOWS)

    #include <cplat/account/account.h>
    #include <cplat/base/result.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/runtime/process.h>

namespace
{

/** 識別子の種別と文字列表現を "<種別>:<文字列>" の形で返す。 */
std::string account_text(const cplat_account_id &id)
{
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0};

    if (cplat_account_id_to_string(text, sizeof(text), &id) != CPLAT_OK)
    {
        return "?";
    }

    return (id.kind == CPLAT_ACCOUNT_KIND_USER ? "user:" : "group:") + std::string(text);
}

/** スレッドのトークンの種類を表す文字列を返す。偽装していない場合は "none" を返す。 */
std::string thread_token_text()
{
    HANDLE token = nullptr;
    TOKEN_STATISTICS statistics = {};
    DWORD size = 0U;
    std::string text = "?";

    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token))
    {
        return GetLastError() == ERROR_NO_TOKEN ? "none" : "?";
    }

    if (GetTokenInformation(token, TokenStatistics, &statistics, static_cast<DWORD>(sizeof(statistics)), &size))
    {
        text = std::to_string(statistics.TokenId.HighPart) + "-" + std::to_string(statistics.TokenId.LowPart);
    }

    (void)CloseHandle(token);

    return text;
}

} // namespace

class ownerOnlyNamedPipeIntegrationTest : public Test
{
  protected:
    // [サブ手順 名前=ownerOnlyNamedPipeIntegrationTest.SetUp]
    void SetUp() override
    {
        // [状態] - このプロセスだけが使うパイプ名を決める。
        name_ = "\\\\.\\pipe\\ownerOnlyNamedPipeIntegrationTest-" + std::to_string(cplat_process_get_pid());
    }
    // [サブ手順終了]

    // [サブ手順 名前=ownerOnlyNamedPipeIntegrationTest.TearDown]
    void TearDown() override
    {
        for (HANDLE handle : {client_, server_, second_})
        {
            if (handle != INVALID_HANDLE_VALUE)
            {
                (void)CloseHandle(handle); // [手順] - 開いたハンドルを閉じる。
            }
        }
    }
    // [サブ手順終了]

    /** サーバー側を所有者限定で作り、識別のレベルで接続する。 */
    bool connect_pipe()
    {
        if (cplat_named_pipe_create(name_.c_str(), CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                                    nullptr, &server_, nullptr) != CPLAT_OK)
        {
            return false;
        }

        client_ = CreateFileA(name_.c_str(), FILE_GENERIC_READ | FILE_WRITE_DATA, 0U, nullptr, OPEN_EXISTING,
                              SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);

        return client_ != INVALID_HANDLE_VALUE;
    }

    /** クライアントから 1 [byte] を送り、サーバー側で読む。 */
    bool transfer_one_byte()
    {
        OVERLAPPED overlapped = {};
        char value = 'x';
        DWORD size = 0U;

        if (!WriteFile(client_, &value, 1U, &size, nullptr))
        {
            return false;
        }

        if (!ReadFile(server_, &value, 1U, nullptr, &overlapped) && GetLastError() != ERROR_IO_PENDING)
        {
            return false;
        }

        return GetOverlappedResult(server_, &overlapped, &size, TRUE) != FALSE && size == 1U;
    }

    std::string name_;
    HANDLE server_ = INVALID_HANDLE_VALUE;
    HANDLE client_ = INVALID_HANDLE_VALUE;
    HANDLE second_ = INVALID_HANDLE_VALUE;
};

// 所有者限定で作成したパイプの権限が定めたとおりで、2 つ目のインスタンスも同じ権限になることの確認
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.SetUp]
TEST_F(ownerOnlyNamedPipeIntegrationTest, pipe_has_exact_protection)
{
    // Arrange
    const std::string expected =
        owner_only_protection(true); // [状態] - 所有者が実行ユーザーの、所有者限定の権限を期待値とする。

    // Pre-Assert

    // Act
    // [手順] - 所有者限定と最初のインスタンスを指定して cplat_named_pipe_create() を呼び出す。
    const int first_ret = cplat_named_pipe_create(
        name_.c_str(), CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE, nullptr, &server_, nullptr);
    // [手順] - 同じ名前で、指定を 0 として cplat_named_pipe_create() を呼び出す。
    const int second_ret = cplat_named_pipe_create(name_.c_str(), 0U, nullptr, &second_, nullptr);
    const std::string first = protection_of_handle(server_);  // [手順] - 1 つ目のパイプの権限を、OS の関数で読む。
    const std::string second = protection_of_handle(second_); // [手順] - 2 つ目のパイプの権限を、OS の関数で読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_ret);  // [確認_正常系] - 1 つ目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_ret); // [確認_正常系] - 2 つ目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(expected, first);      // [確認_正常系] - 1 つ目の権限が期待値と完全に一致すること。
    EXPECT_EQ(expected, second);     // [確認_正常系] - 2 つ目の権限が、1 つ目の指定に従うこと。
}
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.TearDown]

// 接続を追加で許可したアカウントに、読み書きの権利だけを与えることを、作成したパイプの権限で確認する
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.SetUp]
TEST_F(ownerOnlyNamedPipeIntegrationTest, allowed_client_gets_read_and_write_only)
{
    // Arrange
    const std::string user = process_user_text(); // [状態] - 実行ユーザーの SID の文字列を取得する。
    // [状態] - 所有者限定の権限に、Authenticated Users の読み書きの権利を加えた権限を期待値とする。
    const std::string expected =
        "owner=" + user + " protected=1" +
        join_aces({ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_ALL_ACCESS, "S-1-5-18"),
                   ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_ALL_ACCESS, "S-1-5-32-544"),
                   ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_ALL_ACCESS, user),
                   ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_GENERIC_READ | FILE_WRITE_DATA, "S-1-5-11")});
    cplat_account_id allowed_client = {};
    // [状態] - Authenticated Users を、接続を許すアカウントとして用意する。
    // [状態確認] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&allowed_client, "S-1-5-11", CPLAT_ACCOUNT_KIND_GROUP));

    // Pre-Assert

    // Act
    // [手順] - 接続を許すアカウントを指定して cplat_named_pipe_create() を呼び出す。
    const int actual_ret =
        cplat_named_pipe_create(name_.c_str(), CPLAT_NAMED_PIPE_OWNER_ONLY, &allowed_client, &server_, nullptr);
    const std::string actual = protection_of_handle(server_); // [手順] - パイプの権限を、OS の関数で読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(expected, actual);     // [確認_正常系] - パイプの権限が期待値と完全に一致すること。
}
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.TearDown]

// 最初のインスタンスの指定では、同じ名前のパイプがある間だけ BUSY になることの確認
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.SetUp]
TEST_F(ownerOnlyNamedPipeIntegrationTest, first_instance_is_exclusive)
{
    // Arrange
    const uint32_t flags = CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE;
    // [状態] - 最初のインスタンスを作る。
    // [状態確認] - cplat_named_pipe_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_named_pipe_create(name_.c_str(), flags, nullptr, &server_, nullptr));

    // Pre-Assert

    // Act
    // [手順] - 同じ名前と指定で cplat_named_pipe_create() を呼び出す。
    const int busy_ret = cplat_named_pipe_create(name_.c_str(), flags, nullptr, &second_, nullptr);
    (void)CloseHandle(server_); // [手順] - 最初のインスタンスを閉じる。
    server_ = INVALID_HANDLE_VALUE;
    // [手順] - 同じ名前と指定で、もう一度 cplat_named_pipe_create() を呼び出す。
    const int again_ret = cplat_named_pipe_create(name_.c_str(), flags, nullptr, &second_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_ret); // [確認_異常系] - パイプがある間の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_OK, again_ret);      // [確認_正常系] - 閉じた後の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.TearDown]

// 接続の両側から相手のユーザーを、サーバー側だけからプライマリ グループを取得でき、スレッドの偽装が残らないことの確認
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.SetUp]
TEST_F(ownerOnlyNamedPipeIntegrationTest, both_ends_identify_peer)
{
    // Arrange
    cplat_account_id user = {};
    cplat_account_id group = {};
    cplat_account_id ids[4] = {};
    // [状態] - 実行ユーザーの識別子を期待値とする。
    // [状態確認] - cplat_account_get_current() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &user, nullptr));
    // [状態] - 実行ユーザーのプライマリ グループの識別子を期待値とする。
    // [状態確認] - cplat_account_get_current() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_GROUP, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &group, nullptr));
    // [状態] - パイプを接続する。
    // [状態確認] - パイプを接続できること。
    ASSERT_TRUE(connect_pipe());
    // [状態] - クライアントから 1 [byte] を送り、サーバー側で読む。
    // [状態確認] - 1 [byte] を読めること。
    ASSERT_TRUE(transfer_one_byte());

    // Pre-Assert

    // Act
    // [手順] - サーバー側と USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int server_user = cplat_named_pipe_get_peer_account(server_, CPLAT_ACCOUNT_KIND_USER, &ids[0], nullptr);
    // [手順] - サーバー側と GROUP を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int server_group = cplat_named_pipe_get_peer_account(server_, CPLAT_ACCOUNT_KIND_GROUP, &ids[1], nullptr);
    // [手順] - クライアント側と USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int client_user = cplat_named_pipe_get_peer_account(client_, CPLAT_ACCOUNT_KIND_USER, &ids[2], nullptr);
    // [手順] - クライアント側と GROUP を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int client_group = cplat_named_pipe_get_peer_account(client_, CPLAT_ACCOUNT_KIND_GROUP, &ids[3], nullptr);
    const std::string token = thread_token_text(); // [手順] - 呼び出しの後のスレッドの偽装を、OS の関数で調べる。

    // Assert
    EXPECT_EQ(CPLAT_OK, server_user);  // [確認_正常系] - サーバー側の USER の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, server_group); // [確認_正常系] - サーバー側の GROUP の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, client_user);  // [確認_正常系] - クライアント側の USER の戻り値が CPLAT_OK であること。
    // [確認_異常系] - クライアント側の GROUP の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, client_group);
    EXPECT_EQ(account_text(user), account_text(ids[0])); // [確認_正常系] - サーバー側の USER が実行ユーザーであること。
    EXPECT_EQ(account_text(group),
              account_text(ids[1])); // [確認_正常系] - サーバー側の GROUP がプライマリ グループであること。
    EXPECT_EQ(account_text(user),
              account_text(ids[2]));       // [確認_正常系] - クライアント側の USER が実行ユーザーであること。
    EXPECT_EQ(std::string("none"), token); // [確認_正常系] - スレッドが誰も偽装していないこと。
}
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.TearDown]

// 呼び出しの前からスレッドが偽装している場合に、相手の識別の後も、同じトークンで偽装していることの確認
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.SetUp]
TEST_F(ownerOnlyNamedPipeIntegrationTest, server_side_keeps_existing_impersonation)
{
    // Arrange
    cplat_account_id id = {};
    // [状態] - パイプを接続する。
    // [状態確認] - パイプを接続できること。
    ASSERT_TRUE(connect_pipe());
    // [状態] - クライアントから 1 [byte] を送り、サーバー側で読む。
    // [状態確認] - 1 [byte] を読めること。
    ASSERT_TRUE(transfer_one_byte());
    // [状態] - スレッドに、自身を偽装するトークンを付ける。
    // [状態確認] - ImpersonateSelf() が成功すること。
    ASSERT_NE(FALSE, ImpersonateSelf(SecurityImpersonation));
    const std::string before = thread_token_text(); // [状態] - 呼び出しの前のトークンを記録する。

    // Pre-Assert

    // Act
    // [手順] - サーバー側と USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(server_, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);
    const std::string after = thread_token_text(); // [手順] - 呼び出しの後のトークンを調べる。
    (void)RevertToSelf();                          // [手順] - 確認に使った偽装を解除する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);        // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_NE(std::string("none"), before); // [確認_正常系] - 呼び出しの前に、スレッドが偽装していること。
    EXPECT_NE(std::string("?"), before);    // [確認_正常系] - 呼び出しの前のトークンを調べられること。
    EXPECT_EQ(before, after);               // [確認_正常系] - 呼び出しの後のトークンが、前と同じであること。
}
// [サブ手順参照 名前=ownerOnlyNamedPipeIntegrationTest.TearDown]

#endif /* PLATFORM_WINDOWS */
