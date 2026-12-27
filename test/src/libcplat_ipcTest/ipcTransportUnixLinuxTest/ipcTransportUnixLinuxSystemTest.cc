#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include "ipcTransportUnixLinuxTestSupport.h"

    #include <mock_fcntl.h>
    #include <sys/mock_file.h>
    #include <sys/mock_stat.h>

    #include <fcntl.h>
    #include <filesystem>
    #include <sys/file.h>
    #include <sys/stat.h>
    #include <sys/types.h>

using testing::InSequence;

namespace
{

// 一般のユーザーとして動かす場合の、偽の実効 uid。
constexpr uid_t kServiceUid = 54321U;

// 共通サービス空間のソケット ファイルを使うリスナーのテスト。
// 名前空間、インスタンス、宛先のディレクトリは、/run の代わりにテストごとの一時ディレクトリの下に置く。
// 実行するユーザーによらず同じ結果にするため、実効 uid と、ディレクトリの所有者は差し替える。
class ipcTransportUnixLinuxSystemTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        ops_ = cplat_ipc_internal_transport_unix_linux_ops();
        base_ = std::filesystem::temp_directory_path() /
                ("cplat_ipc_s_" + std::to_string(getpid()) + "_" + std::to_string(g_name_seq.fetch_add(1U)));
        dirs_[0] = base_ / "ns";
        dirs_[1] = dirs_[0] / "inst";
        dirs_[2] = dirs_[1] / "target";
        socket_path_ = (dirs_[2] / "socket").string();
        lock_path_ = (dirs_[2] / "lock").string();
        std::filesystem::create_directories(base_);

        resolved_.scope = CPLAT_IPC_SCOPE_SYSTEM;
        // [状態確認] - ソケット ファイルのパスを、解決済みエンドポイントへ設定できること。
        ASSERT_LT(socket_path_.size(), sizeof(resolved_.address));
        std::memcpy(resolved_.address, socket_path_.c_str(), socket_path_.size() + 1U);

        become_user(kServiceUid);

        // 実行するユーザーが作ったディレクトリを、owner_uid_ が所有しているように見せる。
        ON_CALL(mock_stat_, fstat(_, _, _, _, _))
            .WillByDefault(Invoke(
                [this](const char *file, const int line, const char *func, int fd, struct stat *status)
                {
                    const int rc = delegate_real_fstat(file, line, func, fd, status);
                    status->st_uid = owner_uid_;
                    return rc;
                }));
    }

    void TearDown() override
    {
        if (listener_ != nullptr)
        {
            ops_->listener_close(listener_);
        }

        std::error_code ec;
        std::filesystem::remove_all(base_, ec);
    }

    // 実効 uid と、ディレクトリの所有者を差し替える。
    void become_user(uid_t uid)
    {
        owner_uid_ = uid;
        ON_CALL(mock_unistd_, geteuid(_, _, _)).WillByDefault(Return(uid));
    }

    // 専用のユーザーのサービスのために、systemd などが用意する 3 つのディレクトリを、権限 0755 で作る。
    void create_dirs()
    {
        for (const std::filesystem::path &dir : dirs_)
        {
            std::filesystem::create_directory(dir);
            set_mode(dir, 0755U);
        }
    }

    static void set_mode(const std::filesystem::path &path, unsigned mode)
    {
        std::filesystem::permissions(path, static_cast<std::filesystem::perms>(mode));
    }

    static unsigned mode_of(const std::filesystem::path &path)
    {
        return static_cast<unsigned>(std::filesystem::status(path).permissions());
    }

    bool socket_exists() const
    {
        return std::filesystem::exists(std::filesystem::symlink_status(socket_path_));
    }

    bool lock_exists() const
    {
        return std::filesystem::exists(std::filesystem::symlink_status(lock_path_));
    }

    // ロック ファイルのロックを、テストから取れるかを返す。取れた場合は、すぐに外す。
    bool can_take_lock() const
    {
        const int fd = open(lock_path_.c_str(), O_RDWR | O_CLOEXEC);
        const bool taken = (fd >= 0) && (flock(fd, LOCK_EX | LOCK_NB) == 0);

        if (fd >= 0)
        {
            close(fd);
        }

        return taken;
    }

    const cplat_ipc_internal_transport_ops *ops_ = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved_{};
    cplat_ipc_internal_transport_listener *listener_ = nullptr;
    std::filesystem::path base_;
    std::filesystem::path dirs_[3];
    std::string socket_path_;
    std::string lock_path_;
    uid_t owner_uid_ = kServiceUid;
    int pad_ = 0; // 明示的なアラインメント。
    NiceMock<Mock_unistd> mock_unistd_;
    NiceMock<Mock_sys_stat> mock_stat_;
};

// 専用のユーザーのサービスが、用意済みのディレクトリで待ち受け、クライアントが接続できること、
// 停止でソケット ファイルだけを消すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerAcceptsConnectionInPreparedDirectories)
{
    // Arrange
    create_dirs(); // [状態] - 3 つのディレクトリを、権限 0755 で用意する。
    cplat_ipc_internal_transport_conn *client = nullptr;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - root 以外では、mkdir() が呼び出されないこと。
    EXPECT_CALL(mock_stat_, mkdir(_, _, _, _, _)).Times(0);

    // Act
    const int open_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const bool socket_opened = socket_exists();
    const unsigned socket_mode = mode_of(socket_path_);
    const unsigned lock_mode = mode_of(lock_path_);
    const int connect_rc = ops_->client_connect(&resolved_, deadline_after_10s(), &client, nullptr);
    if (client != nullptr)
    {
        ops_->conn_close(client); // [手順] - 接続を閉じる。
    }

    if (listener_ != nullptr)
    {
        ops_->listener_close(listener_); // [手順] - リスナーを閉じる。
        listener_ = nullptr;
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, open_rc);    // [確認_正常系] - リスナーを開けること。
    EXPECT_TRUE(socket_opened);      // [確認_正常系] - ソケット ファイルを作ること。
    EXPECT_EQ(0600U, socket_mode);   // [確認_正常系] - 許可の指定がなければ、自身だけが接続できる権限にすること。
    EXPECT_EQ(0600U, lock_mode);     // [確認_正常系] - ロック ファイルを、自身だけが開ける権限で作ること。
    EXPECT_EQ(CPLAT_OK, connect_rc); // [確認_正常系] - クライアントが接続できること。
    EXPECT_FALSE(socket_exists());   // [確認_正常系] - 停止で、ソケット ファイルを消すこと。
    EXPECT_TRUE(lock_exists());      // [確認_正常系] - 停止の後も、ロック ファイルを残すこと。
    EXPECT_TRUE(can_take_lock());    // [確認_正常系] - 停止で、ロックを外すこと。
}

// 専用のユーザーのサービスに、宛先のディレクトリが用意されていない場合に、CPLAT_ERR_NOT_FOUND を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerOpenReturnsNotFoundWithoutPreparedDirectory)
{
    // Arrange
    create_dirs();
    std::filesystem::remove(dirs_[2]); // [状態] - 宛先のディレクトリだけがない状態にする。
    cplat_error detail{};

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, rc);                         // [確認_異常系] - 対象不在エラーを返すこと。
    EXPECT_EQ(static_cast<unsigned long>(ENOENT), detail.code); // [確認_異常系] - 詳細エラーに ENOENT を記録すること。
    EXPECT_EQ(nullptr, listener_);                              // [確認_異常系] - リスナーを返さないこと。
    EXPECT_FALSE(std::filesystem::exists(dirs_[2]));            // [確認_異常系] - ディレクトリを作らないこと。
}

// root のサービスが、足りないディレクトリを umask によらず 0755 で作り、すでにあるディレクトリの権限を変えないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, RootCreatesMissingDirectoriesRegardlessOfUmask)
{
    // Arrange
    become_user(0U); // [状態] - 実効 uid を root にする。
    std::filesystem::create_directory(dirs_[0]);
    set_mode(dirs_[0], 0711U); // [状態] - 名前空間のディレクトリだけを、権限 0711 で用意する。

    // Act
    const mode_t old_umask = umask(0077U); // [手順] - ファイル モード作成マスクを 0077 にする。
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    (void)umask(old_umask); // [手順] - ファイル モード作成マスクを戻す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);             // [確認_正常系] - リスナーを開けること。
    EXPECT_EQ(0711U, mode_of(dirs_[0])); // [確認_正常系] - すでにあるディレクトリの権限を変えないこと。
    EXPECT_EQ(0755U, mode_of(dirs_[1])); // [確認_正常系] - 作ったインスタンスのディレクトリの権限が 0755 であること。
    EXPECT_EQ(0755U, mode_of(dirs_[2])); // [確認_正常系] - 作った宛先のディレクトリの権限が 0755 であること。
}

// ほかのユーザーが変更できるディレクトリと、ディレクトリではないものを、どの段でも拒否することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerOpenRejectsUnsafeDirectoryAtEveryLevel)
{
    for (size_t level = 0U; level < 3U; ++level)
    {
        // Arrange
        create_dirs();
        const std::filesystem::path moved = base_ / "moved";
        int rcs[4];

        // Act
        set_mode(dirs_[level], 0775U); // [手順] - 対象の段を、グループが書き込める権限にする。
        rcs[0] = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
        set_mode(dirs_[level], 0757U); // [手順] - 対象の段を、だれでも書き込める権限にする。
        rcs[1] = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
        set_mode(dirs_[level], 0755U);
        std::filesystem::rename(dirs_[level], moved);
        std::filesystem::create_directory_symlink(moved,
                                                  dirs_[level]); // [手順] - 対象の段を、シンボリック リンクにする。
        rcs[2] = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
        std::filesystem::remove(dirs_[level]);
        close(open(dirs_[level].c_str(), O_WRONLY | O_CREAT | O_CLOEXEC,
                   0644)); // [手順] - 対象の段を、通常のファイルにする。
        rcs[3] = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
        std::filesystem::remove(dirs_[level]);
        std::filesystem::rename(moved, dirs_[level]);

        // Assert
        for (const int rc : rcs)
        {
            EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 安全ではないディレクトリを拒否すること。
        }

        EXPECT_EQ(nullptr, listener_); // [確認_異常系] - リスナーを返さないこと。
        EXPECT_FALSE(lock_exists());   // [確認_異常系] - 拒否した宛先に、ロック ファイルを作らないこと。
    }
}

// ディレクトリの所有者が、root か自身の場合だけ受け付けることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerOpenChecksDirectoryOwner)
{
    // Arrange
    create_dirs();
    cplat_error detail{};

    // Act
    owner_uid_ = kServiceUid + 1U; // [手順] - ディレクトリの所有者を、自身でも root でもないユーザーにする。
    const int other_rc = ops_->listener_open(&resolved_, nullptr, &listener_, &detail);
    owner_uid_ = 0U; // [手順] - ディレクトリの所有者を、root にする。
    const int root_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_rc);           // [確認_異常系] - ほかのユーザーの所有を拒否すること。
    EXPECT_EQ(static_cast<unsigned long>(EACCES), detail.code); // [確認_異常系] - 詳細エラーに EACCES を記録すること。
    EXPECT_EQ(CPLAT_OK, root_rc);                               // [確認_正常系] - root の所有を受け付けること。
}

// 稼働中のサーバーがある宛先の起動を CPLAT_ERR_BUSY で拒否し、稼働中のサーバーのソケット ファイルを消さないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportUnixLinuxSystemTest, SecondListenerIsBusyAndKeepsRunningSocket)
{
    // Arrange
    create_dirs();
    // [状態確認] - 1 つ目のリスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    cplat_ipc_internal_transport_listener *second = nullptr;
    cplat_ipc_internal_transport_conn *client = nullptr;

    // Act
    const int busy_rc = ops_->listener_open(&resolved_, nullptr, &second, nullptr);
    const bool second_is_null = (second == nullptr);
    const int connect_rc = ops_->client_connect(&resolved_, deadline_after_10s(), &client, nullptr);
    if (client != nullptr)
    {
        ops_->conn_close(client); // [手順] - 接続を閉じる。
    }

    ops_->listener_close(listener_);
    listener_ = nullptr; // [手順] - 1 つ目のリスナーを閉じる。
    const int reopen_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_rc); // [確認_異常系] - 2 つ目の起動が、ビジー エラーになること。
    EXPECT_TRUE(second_is_null);        // [確認_異常系] - 2 つ目のリスナーを返さないこと。
    EXPECT_EQ(CPLAT_OK, connect_rc);    // [確認_正常系] - 2 つ目の失敗の後も、1 つ目に接続できること。
    EXPECT_EQ(CPLAT_OK, reopen_rc);     // [確認_正常系] - 1 つ目の停止の後に、同じ宛先で起動できること。
}

// 前回の異常終了で残ったソケット ファイルとロック ファイルがあっても、起動できることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerOpenReplacesSocketLeftByCrashedServer)
{
    // Arrange
    create_dirs();
    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, socket_path_.c_str(), socket_path_.size() + 1U);
    const int stale_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    // [状態] - ソケット ファイルを作ったまま、ソケットだけを閉じる。
    // [状態確認] - ソケット ファイルを作れること。
    ASSERT_EQ(0, bind(stale_fd, reinterpret_cast<const struct sockaddr *>(&addr), sizeof(addr)));
    close(stale_fd);
    close(open(lock_path_.c_str(), O_RDWR | O_CREAT | O_CLOEXEC,
               0600)); // [状態] - だれもロックしていないファイルを置く。
    cplat_ipc_internal_transport_conn *client = nullptr;

    // Act
    const int stale_connect_rc = ops_->client_connect(&resolved_, deadline_after_10s(), &client, nullptr);
    const int open_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int connect_rc = ops_->client_connect(&resolved_, deadline_after_10s(), &client, nullptr);
    if (client != nullptr)
    {
        ops_->conn_close(client); // [手順] - 接続を閉じる。
    }

    // Assert
    // [確認_異常系] - サーバーがいない間は、対象不在エラーになること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, stale_connect_rc);
    EXPECT_EQ(CPLAT_OK, open_rc);    // [確認_正常系] - 残ったファイルがあっても、リスナーを開けること。
    EXPECT_EQ(CPLAT_OK, connect_rc); // [確認_正常系] - 新しいサーバーに接続できること。
}

// 接続を許す範囲ごとの権限を、待ち受けを始める前に設定することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerOpenAppliesPolicyBeforeListening)
{
    // Arrange
    create_dirs();
    NiceMock<Mock_sys_socket> mock_socket;
    const gid_t group = 4321U;
    cplat_ipc_access_policy policies[3]{};
    policies[0].mode = CPLAT_IPC_ACCESS_CURRENT_USER;        // [状態] - 1 つ目は、自身だけに許す。
    policies[1].mode = CPLAT_IPC_ACCESS_GROUP;               // [状態] - 2 つ目は、gid 4321 のグループに許す。
    policies[2].mode = CPLAT_IPC_ACCESS_AUTHENTICATED_USERS; // [状態] - 3 つ目は、全ユーザーに許す。
    // [状態確認] - グループの識別子を作れること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&policies[1].group, "4321", CPLAT_ACCOUNT_KIND_GROUP));
    int rcs[3];
    unsigned modes[3];

    // Pre-Assert
    {
        InSequence sequence;
        // [Pre-Assert確認_正常系] - 1 つ目で、権限 0600 を指定した chmod() が最初に呼び出されること。
        EXPECT_CALL(mock_stat_, chmod(_, _, _, StrEq(socket_path_), 0600U));
        // [Pre-Assert確認_正常系] - 1 つ目で、chmod() の後に listen() が呼び出されること。
        EXPECT_CALL(mock_socket, listen(_, _, _, _, SOMAXCONN));
        // [Pre-Assert確認_正常系] - 2 つ目で、所有者を変えずにグループを指定した chown() が最初に呼び出されること。
        // [Pre-Assert手順] - chown() は、実行するユーザーの権限によらず 0 を返す。
        EXPECT_CALL(mock_unistd_, chown(_, _, _, StrEq(socket_path_), static_cast<uid_t>(-1), group))
            .WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - 2 つ目で、chown() の後に、権限 0660 を指定した chmod() が呼び出されること。
        EXPECT_CALL(mock_stat_, chmod(_, _, _, StrEq(socket_path_), 0660U));
        // [Pre-Assert確認_正常系] - 2 つ目で、chmod() の後に listen() が呼び出されること。
        EXPECT_CALL(mock_socket, listen(_, _, _, _, SOMAXCONN));
        // [Pre-Assert確認_正常系] - 3 つ目で、権限 0666 を指定した chmod() が最初に呼び出されること。
        EXPECT_CALL(mock_stat_, chmod(_, _, _, StrEq(socket_path_), 0666U));
        // [Pre-Assert確認_正常系] - 3 つ目で、chmod() の後に listen() が呼び出されること。
        EXPECT_CALL(mock_socket, listen(_, _, _, _, SOMAXCONN));
    }

    // Act
    for (size_t i = 0U; i < 3U; ++i)
    {
        rcs[i] = ops_->listener_open(&resolved_, &policies[i], &listener_, nullptr);
        modes[i] = socket_exists() ? mode_of(socket_path_) : 0U;
        if (listener_ != nullptr)
        {
            ops_->listener_close(listener_);
            listener_ = nullptr; // [手順] - リスナーを閉じる。
        }
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, rcs[0]); // [確認_正常系] - 自身だけに許す指定で、リスナーを開けること。
    EXPECT_EQ(CPLAT_OK, rcs[1]); // [確認_正常系] - グループに許す指定で、リスナーを開けること。
    EXPECT_EQ(CPLAT_OK, rcs[2]); // [確認_正常系] - 全ユーザーに許す指定で、リスナーを開けること。
    EXPECT_EQ(0600U, modes[0]);  // [確認_正常系] - 自身だけが接続できる権限になること。
    EXPECT_EQ(0660U, modes[1]);  // [確認_正常系] - グループも接続できる権限になること。
    EXPECT_EQ(0666U, modes[2]);  // [確認_正常系] - だれでも接続できる権限になること。
}

// グループの識別子の大きさが gid と異なる場合に、CPLAT_ERR_INVALID_ARGUMENT を返し、資源を残さないことを確認する。
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerOpenRejectsGroupOfUnexpectedSize)
{
    // Arrange
    create_dirs();
    cplat_ipc_access_policy policy{};
    policy.mode = CPLAT_IPC_ACCESS_GROUP;
    policy.group.kind = CPLAT_ACCOUNT_KIND_GROUP;
    policy.group.size =
        static_cast<uint32_t>(sizeof(gid_t) + 1U); // [状態] - 識別子の大きさを、gid より 1 バイト大きくする。

    // Act
    const int rc = ops_->listener_open(&resolved_, &policy, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 引数不正を返すこと。
    EXPECT_FALSE(socket_exists());             // [確認_異常系] - ソケット ファイルを残さないこと。
    EXPECT_TRUE(can_take_lock());              // [確認_異常系] - ロックを残さないこと。
}

// 停止でソケット ファイルを消す時点で、まだロックを持っていることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportUnixLinuxSystemTest, ListenerCloseRemovesSocketWhileHoldingLock)
{
    // Arrange
    create_dirs();
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    bool lock_was_free = true;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ソケット ファイルを指定した unlink() が 1 回呼び出されること。
    // [Pre-Assert手順] - ロックを取れるかを記録した後、実際の unlink() を呼ぶ。
    EXPECT_CALL(mock_unistd_, unlink(_, _, _, StrEq(socket_path_)))
        .WillOnce(Invoke(
            [this, &lock_was_free](const char *file, const int line, const char *func, const char *path)
            {
                lock_was_free = can_take_lock();
                return delegate_real_unlink(file, line, func, path);
            }));

    // Act
    ops_->listener_close(listener_);
    listener_ = nullptr; // [手順] - リスナーを閉じる。

    // Assert
    EXPECT_FALSE(lock_was_free);  // [確認_正常系] - ソケット ファイルを消す時点で、ロックを持っていること。
    EXPECT_TRUE(can_take_lock()); // [確認_正常系] - 閉じ終えた後は、ロックを外していること。
}

// パスが 107 バイトを超える場合と、ディレクトリの段が足りない場合に、CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
// cplat-req: id=CPLAT-IPC-CONS-002; uuid=08b7ed11-7030-4e96-ace2-d58e1e66da12
TEST_F(ipcTransportUnixLinuxSystemTest, InvalidSocketPathIsRejected)
{
    // Arrange
    cplat_ipc_internal_resolved_endpoint long_resolved = resolved_;
    std::memset(long_resolved.address, 'n', 108U);
    long_resolved.address[108] = '\0'; // [状態] - 1 つ目のパスを、108 バイトにする。
    cplat_ipc_internal_resolved_endpoint empty_resolved = resolved_;
    empty_resolved.address[0] = '\0'; // [状態] - 2 つ目のパスを、空にする。
    cplat_ipc_internal_resolved_endpoint flat_resolved = resolved_;
    std::strcpy(flat_resolved.address, "socket"); // [状態] - 3 つ目のパスに、ディレクトリを含めない。
    cplat_ipc_internal_resolved_endpoint shallow_resolved = resolved_;
    std::strcpy(shallow_resolved.address, "/a/socket"); // [状態] - 4 つ目のパスを、ディレクトリが 2 段のパスにする。
    cplat_ipc_internal_transport_conn *client = nullptr;

    // Act
    const int long_rc = ops_->listener_open(&long_resolved, nullptr, &listener_, nullptr);
    const int long_connect_rc = ops_->client_connect(&long_resolved, deadline_after_10s(), &client, nullptr);
    const int empty_rc = ops_->listener_open(&empty_resolved, nullptr, &listener_, nullptr);
    const int flat_rc = ops_->listener_open(&flat_resolved, nullptr, &listener_, nullptr);
    const int shallow_rc = ops_->listener_open(&shallow_resolved, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, long_rc); // [確認_異常系] - 長すぎるパスのリスナーを拒否すること。
    // [確認_異常系] - 長すぎるパスへの接続を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, long_connect_rc);
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_rc);   // [確認_異常系] - 空のパスを拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, flat_rc);    // [確認_異常系] - ディレクトリのないパスを拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, shallow_rc); // [確認_異常系] - ディレクトリの段が足りないパスを拒否すること。
}

// 接続を許されていないユーザーの接続が、CPLAT_ERR_PERMISSION_DENIED になることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_F(ipcTransportUnixLinuxSystemTest, ClientConnectReturnsPermissionDenied)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_ipc_internal_transport_conn *client = nullptr;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - ソケット ファイルに書き込めない場合の EACCES で失敗する。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _)).WillOnce(fail_with_errno(EACCES));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_10s(), &client, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 権限のエラーを返すこと。
    EXPECT_EQ(nullptr, client);                 // [確認_異常系] - 接続を返さないこと。
}

// 起動の途中で失敗させる OS の呼び出し。
enum class FailPoint
{
    kMkdir,
    kDirOpen,
    kFchmod,
    kFstat,
    kLockOpen,
    kFlock,
    kUnlink,
    kSocket,
    kBind,
    kChown,
    kChmod,
    kListen
};

// 失敗させる呼び出しと、試験の名前。
struct FailCase
{
    FailPoint point;
    int pad; // 明示的なアラインメント。
    const char *name;
};

void PrintTo(const FailCase &fail_case, std::ostream *os)
{
    *os << fail_case.name;
}

class ipcTransportUnixLinuxSystemFailureTest : public ipcTransportUnixLinuxSystemTest,
                                               public ::testing::WithParamInterface<FailCase>
{
};

// 起動の途中のどの呼び出しが失敗しても、errno を変換した結果コードを返し、ソケット ファイルとロックを残さず、
// 次の起動が成功することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
TEST_P(ipcTransportUnixLinuxSystemFailureTest, ListenerOpenFailureLeavesNoResource)
{
    // Arrange
    const FailPoint point = GetParam().point;
    NiceMock<Mock_sys_socket> mock_socket;
    NiceMock<Mock_fcntl> mock_fcntl;
    NiceMock<Mock_sys_file> mock_file;
    cplat_ipc_access_policy policy{};
    policy.mode = CPLAT_IPC_ACCESS_GROUP;
    // [状態確認] - グループの識別子を作れること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&policy.group, "4321", CPLAT_ACCOUNT_KIND_GROUP));
    become_user(0U); // [状態] - 実効 uid を root にする。
    // [状態] - chown() は、実行するユーザーの権限によらず 0 を返す。
    ON_CALL(mock_unistd_, chown(_, _, _, _, _, _)).WillByDefault(Return(0));

    // Pre-Assert
    switch (point)
    {
    case FailPoint::kMkdir:
        // [Pre-Assert確認_異常系] - mkdir() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - mkdir() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_stat_, mkdir(_, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_mkdir));
        break;
    case FailPoint::kDirOpen:
        // [Pre-Assert確認_異常系] - open() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - open() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_fcntl, open(_, _, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_open));
        break;
    case FailPoint::kFchmod:
        // [Pre-Assert確認_異常系] - fchmod() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - fchmod() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_stat_, fchmod(_, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_fchmod));
        break;
    case FailPoint::kFstat:
        // [Pre-Assert確認_異常系] - fstat() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - fstat() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_stat_, fstat(_, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(testing::DoDefault());
        break;
    case FailPoint::kLockOpen:
        // [Pre-Assert確認_異常系] - ロック ファイルのほかの open() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - ほかの open() は、実際の open() を呼び出す。
        EXPECT_CALL(mock_fcntl, open(_, _, _, _, _, _)).WillRepeatedly(Invoke(delegate_real_open));
        // [Pre-Assert確認_異常系] - open() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - open() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_fcntl, open(_, _, _, StrEq(lock_path_), _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_open));
        break;
    case FailPoint::kFlock:
        // [Pre-Assert確認_異常系] - flock() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - flock() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_file, flock(_, _, _, _, LOCK_EX | LOCK_NB))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_flock));
        break;
    case FailPoint::kUnlink:
        // [Pre-Assert確認_異常系] - unlink() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - unlink() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_unistd_, unlink(_, _, _, StrEq(socket_path_)))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_unlink));
        break;
    case FailPoint::kSocket:
        // [Pre-Assert確認_異常系] - socket() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - socket() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_socket, socket(_, _, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_socket));
        break;
    case FailPoint::kBind:
        // [Pre-Assert確認_異常系] - bind() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - bind() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_socket, bind(_, _, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_bind));
        break;
    case FailPoint::kChown:
        // [Pre-Assert確認_異常系] - chown() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - chown() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_unistd_, chown(_, _, _, _, _, _)).WillOnce(fail_with_errno(EIO)).WillRepeatedly(Return(0));
        break;
    case FailPoint::kChmod:
        // [Pre-Assert確認_異常系] - chmod() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - chmod() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_stat_, chmod(_, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_chmod));
        break;
    case FailPoint::kListen:
    default:
        // [Pre-Assert確認_異常系] - listen() が 1 回以上呼び出されること。
        // [Pre-Assert手順] - listen() の 1 回目だけを EIO で失敗させ、以後は成功させる。
        EXPECT_CALL(mock_socket, listen(_, _, _, _, _))
            .WillOnce(fail_with_errno(EIO))
            .WillRepeatedly(Invoke(delegate_real_listen));
        break;
    }

    // Act
    cplat_error expected{};
    cplat_error detail{};
    cplat_error_capture_errno(&expected, EIO);
    const int rc = ops_->listener_open(&resolved_, &policy, &listener_, &detail);
    const bool listener_is_null = (listener_ == nullptr);
    const bool socket_left = socket_exists();
    const int retry_rc = ops_->listener_open(&resolved_, &policy, &listener_, nullptr);

    // Assert
    EXPECT_EQ(cplat_error_to_result(&expected), rc);         // [確認_異常系] - EIO に対応する結果コードを返すこと。
    EXPECT_EQ(static_cast<unsigned long>(EIO), detail.code); // [確認_異常系] - 詳細エラーに EIO を記録すること。
    EXPECT_TRUE(listener_is_null);                           // [確認_異常系] - リスナーを返さないこと。
    EXPECT_FALSE(socket_left);                               // [確認_異常系] - ソケット ファイルを残さないこと。
    EXPECT_EQ(CPLAT_OK, retry_rc);                           // [確認_正常系] - ロックを残さず、次の起動が成功すること。
}

INSTANTIATE_TEST_SUITE_P(AllCalls, ipcTransportUnixLinuxSystemFailureTest,
                         Values(FailCase{FailPoint::kMkdir, 0, "Mkdir"}, FailCase{FailPoint::kDirOpen, 0, "DirOpen"},
                                FailCase{FailPoint::kFchmod, 0, "Fchmod"}, FailCase{FailPoint::kFstat, 0, "Fstat"},
                                FailCase{FailPoint::kLockOpen, 0, "LockOpen"}, FailCase{FailPoint::kFlock, 0, "Flock"},
                                FailCase{FailPoint::kUnlink, 0, "Unlink"}, FailCase{FailPoint::kSocket, 0, "Socket"},
                                FailCase{FailPoint::kBind, 0, "Bind"}, FailCase{FailPoint::kChown, 0, "Chown"},
                                FailCase{FailPoint::kChmod, 0, "Chmod"}, FailCase{FailPoint::kListen, 0, "Listen"}),
                         [](const TestParamInfo<FailCase> &param_info) { return std::string(param_info.param.name); });

/*
 * 次の条件は、到達できない (how-to-test.md「到達できない条件への対処」手順 3)。
 * - prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c の prepare_system_location の、cplat_strcpy の失敗の分岐:
 *   呼び出し元の unix_linux_listener_open が、パスの長さを build_sockaddr で先に検査するため。
 */

} // namespace

#endif // PLATFORM_LINUX
