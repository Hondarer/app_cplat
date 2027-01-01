#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <sys/mock_socket.h>

    #include <cerrno>
    #include <cstddef>
    #include <cstdint>
    #include <cstring>
    #include <string>

    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/un.h>
    #include <unistd.h>

    #include <cplat/account/account.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/net/socket_linux.h>

using testing::_;
using testing::NiceMock;
using testing::Return;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

/** make_filled_id() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** mock が使うソケット (偽の値)。 */
constexpr cplat_socket kFakeSocket = 7;

/** すべてのメンバーを、書き換わったことが分かる値で埋めた識別子を作る。 */
cplat_account_id make_filled_id()
{
    cplat_account_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_account_id &id)
{
    const cplat_account_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** 識別子の種別と数値を "<種別>:<数値>" の形で返す。 */
std::string id_text(const cplat_account_id &id)
{
    uint32_t number = 0U;

    if (id.size != sizeof(number))
    {
        return "?";
    }

    std::memcpy(&number, id.value, sizeof(number));

    return std::string(id.kind == CPLAT_ACCOUNT_KIND_USER ? "user" : "group") + ":" + std::to_string(number);
}

/** getsockopt() の mock が整数値を返す動作を作る。 */
auto return_int(int value)
{
    return [value](const char *, const int, const char *, int, int, int, void *option, socklen_t *size) -> int
    {
        std::memcpy(option, &value, sizeof(value));
        *size = static_cast<socklen_t>(sizeof(value));
        return 0;
    };
}

/** getsockopt() の mock が相手の資格を返す動作を作る。 */
auto return_credential(uid_t uid, gid_t gid)
{
    return [uid, gid](const char *, const int, const char *, int, int, int, void *option, socklen_t *size) -> int
    {
        struct ucred credential = {};

        credential.pid = 1;
        credential.uid = uid;
        credential.gid = gid;
        std::memcpy(option, &credential, sizeof(credential));
        *size = static_cast<socklen_t>(sizeof(credential));
        return 0;
    };
}

/** 識別子を作る内部関数の mock が、渡された数値と種別から識別子を作る動作を返す。 */
auto make_id_from_number()
{
    return [](uint32_t number, cplat_account_kind kind, cplat_account_id *id_out) -> int
    {
        *id_out = {};
        id_out->kind = kind;
        id_out->size = static_cast<uint32_t>(sizeof(number));
        std::memcpy(id_out->value, &number, sizeof(number));

        return CPLAT_OK;
    };
}

} // namespace

/** 接続済みのローカル ソケットの組を使う確認。 */
class socketPeerAccountLinuxTest : public testing::Test
{
  protected:
    // [サブ手順 名前=socketPeerAccountLinuxTest.TearDown]
    void TearDown() override
    {
        for (int fd : fds_)
        {
            if (fd >= 0)
            {
                (void)close(fd); // [手順] - 開いたソケットを閉じる。
            }
        }
    }
    // [サブ手順終了]

    int fds_[4] = {-1, -1, -1, -1};
};

// 接続した側と受け付けた側のどちらからも、相手の実効 uid と実効 gid を取得できることの確認
TEST_F(socketPeerAccountLinuxTest, both_ends_of_connection_return_peer_ids)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。

    // [状態] - cplat_internal_account_id_from_number() を、渡された数値と種別から識別子を作る動作にする。
    ON_CALL(mock_cplat, cplat_internal_account_id_from_number(_, _, _)).WillByDefault(make_id_from_number());
    struct sockaddr_un address = {};
    const std::string name = "socketPeerAccountLinuxTest-" + std::to_string(getpid());
    const socklen_t address_size = static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path) + 1U + name.size());
    const std::string user = "user:" + std::to_string(geteuid());
    const std::string group = "group:" + std::to_string(getegid());
    cplat_account_id ids[4] = {make_filled_id(), make_filled_id(), make_filled_id(), make_filled_id()};
    address.sun_family = AF_UNIX;
    std::memcpy(&address.sun_path[1], name.data(), name.size());
    fds_[0] = socket(AF_UNIX, SOCK_STREAM, 0); // [状態] - 待ち受けのソケットを作る。

    // [状態] - 待ち受けのソケットに、抽象名前空間の名前を割り当てる。
    // [状態確認] - bind() の戻り値が 0 であること。
    ASSERT_EQ(0, bind(fds_[0], reinterpret_cast<struct sockaddr *>(&address), address_size));

    // [状態] - 接続を待ち受ける。
    // [状態確認] - listen() の戻り値が 0 であること。
    ASSERT_EQ(0, listen(fds_[0], 1));
    fds_[1] = socket(AF_UNIX, SOCK_STREAM, 0); // [状態] - 接続する側のソケットを作る。

    // [状態] - 待ち受けのソケットに接続する。
    // [状態確認] - connect() の戻り値が 0 であること。
    ASSERT_EQ(0, connect(fds_[1], reinterpret_cast<struct sockaddr *>(&address), address_size));
    fds_[2] = accept(fds_[0], nullptr, nullptr); // [状態] - 接続を受け付ける。
    ASSERT_LE(0, fds_[2]);                       // [状態確認] - 受け付けたソケットが 0 以上であること。

    // Act
    // [手順] - 接続した側のソケットと USER を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int client_user = cplat_socket_linux_get_peer_account(fds_[1], CPLAT_ACCOUNT_KIND_USER, &ids[0], nullptr);

    // [手順] - 接続した側のソケットと GROUP を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int client_group = cplat_socket_linux_get_peer_account(fds_[1], CPLAT_ACCOUNT_KIND_GROUP, &ids[1], nullptr);

    // [手順] - 受け付けた側のソケットと USER を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int server_user = cplat_socket_linux_get_peer_account(fds_[2], CPLAT_ACCOUNT_KIND_USER, &ids[2], nullptr);

    // [手順] - 受け付けた側のソケットと GROUP を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int server_group = cplat_socket_linux_get_peer_account(fds_[2], CPLAT_ACCOUNT_KIND_GROUP, &ids[3], nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, client_user);  // [確認_正常系] - 接続した側の USER の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, client_group); // [確認_正常系] - 接続した側の GROUP の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, server_user);  // [確認_正常系] - 受け付けた側の USER の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, server_group); // [確認_正常系] - 受け付けた側の GROUP の戻り値が CPLAT_OK であること。
    EXPECT_EQ(user, id_text(ids[0]));  // [確認_正常系] - 接続した側の USER が実効 uid であること。
    EXPECT_EQ(group, id_text(ids[1])); // [確認_正常系] - 接続した側の GROUP が実効 gid であること。
    EXPECT_EQ(user, id_text(ids[2]));  // [確認_正常系] - 受け付けた側の USER が実効 uid であること。
    EXPECT_EQ(group, id_text(ids[3])); // [確認_正常系] - 受け付けた側の GROUP が実効 gid であること。
}
// [サブ手順参照 名前=socketPeerAccountLinuxTest.TearDown]

/** 相手がいない、または対象外の記述子。 */
enum class NoPeerKind
{
    Unconnected,
    Listening,
    Ipv4,
    Pipe,
};

struct NoPeerParam
{
    const char *name;
    NoPeerKind kind;
    int expected;
    int expected_errno;
    int pad = 0; /**< 明示的アラインメントです。 */
};

void PrintTo(const NoPeerParam &, std::ostream *);
void PrintTo(const NoPeerParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", kind: " << static_cast<int>(p.kind) << ", expected: " << p.expected
        << ", expected_errno: " << p.expected_errno;
}

class socketPeerAccountNoPeerTest : public socketPeerAccountLinuxTest, public testing::WithParamInterface<NoPeerParam>
{
};

// 相手がいないソケットで、OS が返す値を相手と取り違えずに失敗を返すことの確認
// (待ち受けのソケットでは、OS が待ち受けた自身の uid を返す)
TEST_P(socketPeerAccountNoPeerTest, get_peer_account_fails_without_peer)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。
    cplat_error detail = {};

    // [状態] - 指定の種類の記述子を作る。
    switch (GetParam().kind)
    {
    case NoPeerKind::Ipv4:
        fds_[0] = socket(AF_INET, SOCK_STREAM, 0);
        break;
    case NoPeerKind::Pipe:
        // [状態] - パイプを作る。
        // [状態確認] - pipe() の戻り値が 0 であること。
        ASSERT_EQ(0, pipe(fds_));
        break;
    case NoPeerKind::Unconnected:
    case NoPeerKind::Listening:
    default:
        fds_[0] = socket(AF_UNIX, SOCK_STREAM, 0);
        break;
    }

    if (GetParam().kind == NoPeerKind::Listening)
    {
        struct sockaddr_un address = {};

        address.sun_family = AF_UNIX;

        // [状態] - OS が選んだ抽象名前空間の名前を割り当てる。
        // [状態確認] - bind() の戻り値が 0 であること。
        ASSERT_EQ(0, bind(fds_[0], reinterpret_cast<struct sockaddr *>(&address),
                          static_cast<socklen_t>(sizeof(sa_family_t))));

        // [状態] - 接続を待ち受ける。
        // [状態確認] - listen() の戻り値が 0 であること。
        ASSERT_EQ(0, listen(fds_[0], 1));
    }

    // Act
    // [手順] - 記述子を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int actual_ret = cplat_socket_linux_get_peer_account(fds_[0], CPLAT_ACCOUNT_KIND_USER, &id, &detail);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。

    // [確認_異常系 回数=PARAM] - 詳細の値が、期待する errno であること。
    EXPECT_EQ(static_cast<unsigned long>(GetParam().expected_errno), detail.code);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系 回数=PARAM] - 出力先が書き換えられていないこと。
}
// [サブ手順参照 名前=socketPeerAccountLinuxTest.TearDown]

INSTANTIATE_TEST_SUITE_P(, socketPeerAccountNoPeerTest,
                         Values(NoPeerParam{"unconnected", NoPeerKind::Unconnected, CPLAT_ERR_UNKNOWN, ENOTCONN},
                                NoPeerParam{"listening", NoPeerKind::Listening, CPLAT_ERR_UNKNOWN, ENOTCONN},
                                NoPeerParam{"ipv4", NoPeerKind::Ipv4, CPLAT_ERR_UNSUPPORTED, EOPNOTSUPP},
                                NoPeerParam{"not_socket", NoPeerKind::Pipe, CPLAT_ERR_UNKNOWN, ENOTSOCK}),
                         [](const TestParamInfo<NoPeerParam> &param_info)
                         { return std::string(param_info.param.name); });

struct CredentialParam
{
    const char *name;
    cplat_account_kind kind;
    uid_t uid;
    gid_t gid;
    int expected;
    const char *expected_id;
};

void PrintTo(const CredentialParam &, std::ostream *);
void PrintTo(const CredentialParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", kind: " << static_cast<int>(p.kind) << ", uid: " << p.uid << ", gid: " << p.gid
        << ", expected: " << p.expected << ", expected_id: \"" << p.expected_id << "\"";
}

class socketPeerAccountCredentialTest : public TestWithParam<CredentialParam>
{
};

// uid と gid を取り違えず、片方でも相手の資格がない場合は失敗を返すことの確認
TEST_P(socketPeerAccountCredentialTest, get_peer_account_selects_requested_kind)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_sys_socket; // [状態] - sys/socket の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_id id = {};                  // [状態] - 出力先を用意する。

    // [状態] - cplat_internal_account_id_from_number() を、渡された数値と種別から識別子を作る動作にする。
    ON_CALL(mock_cplat, cplat_internal_account_id_from_number(_, _, _)).WillByDefault(make_id_from_number());

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - getsockopt() が SO_DOMAIN を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、AF_UNIX を設定して 0 を返す。
    EXPECT_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, SO_DOMAIN, _, _)).WillOnce(return_int(AF_UNIX));

    // [Pre-Assert確認_正常系 回数=PARAM] - getsockopt() が SO_ACCEPTCONN を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、0 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, SO_ACCEPTCONN, _, _)).WillOnce(return_int(0));

    // [Pre-Assert確認_正常系 回数=PARAM] - getsockopt() が SO_PEERCRED を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、指定の uid と gid を設定して 0 を返す。
    EXPECT_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, SO_PEERCRED, _, _))
        .WillOnce(return_credential(GetParam().uid, GetParam().gid));

    // Act
    // [手順] - 種別を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int actual_ret = cplat_socket_linux_get_peer_account(kFakeSocket, GetParam().kind, &id, nullptr);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が、期待する結果コードであること。

    // [確認_正常系 回数=PARAM] - 識別子が期待値であること。(失敗した場合は、書き換えられずに空のままであること)
    EXPECT_EQ(std::string(GetParam().expected_id), id_text(id));
}

INSTANTIATE_TEST_SUITE_P(
    , socketPeerAccountCredentialTest,
    Values(CredentialParam{"user", CPLAT_ACCOUNT_KIND_USER, 1001U, 2002U, CPLAT_OK, "user:1001"},
           CredentialParam{"group", CPLAT_ACCOUNT_KIND_GROUP, 1001U, 2002U, CPLAT_OK, "group:2002"},
           CredentialParam{"root", CPLAT_ACCOUNT_KIND_USER, 0U, 0U, CPLAT_OK, "user:0"},
           CredentialParam{"no_uid", CPLAT_ACCOUNT_KIND_GROUP, static_cast<uid_t>(-1), 2002U, CPLAT_ERR_UNKNOWN, "?"},
           CredentialParam{"no_gid", CPLAT_ACCOUNT_KIND_USER, 1001U, static_cast<gid_t>(-1), CPLAT_ERR_UNKNOWN, "?"}),
    [](const TestParamInfo<CredentialParam> &param_info) { return std::string(param_info.param.name); });

struct QueryFailureParam
{
    const char *name;
    int failing_option;
    int expected_calls;
};

void PrintTo(const QueryFailureParam &, std::ostream *);
void PrintTo(const QueryFailureParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", failing_option: " << p.failing_option
        << ", expected_calls: " << p.expected_calls;
}

class socketPeerAccountQueryFailureTest : public TestWithParam<QueryFailureParam>
{
};

// 照会のどれかが失敗した場合に、続きを照会せずに失敗を返すことの確認
TEST_P(socketPeerAccountQueryFailureTest, get_peer_account_reports_query_failure)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_sys_socket; // [状態] - sys/socket の mock を用意する。
    cplat_account_id id = make_filled_id();    // [状態] - 出力先を埋めて用意する。
    cplat_error detail = {};
    int calls = 0; // [状態] - getsockopt() の呼び出し回数を 0 にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - getsockopt() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、指定のオプションでは errno に ENOBUFS を設定して -1 を返し、ほかは成功を返す。
    EXPECT_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, _, _, _))
        .WillRepeatedly(
            [&calls](const char *file, const int line, const char *func, int fd, int level, int option_name,
                     void *option, socklen_t *size) -> int
            {
                calls++;
                if (option_name == GetParam().failing_option)
                {
                    errno = ENOBUFS;
                    return -1;
                }

                return return_int(option_name == SO_DOMAIN ? AF_UNIX : 0)(file, line, func, fd, level, option_name,
                                                                          option, size);
            });

    // Act
    // [手順] - USER を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int actual_ret = cplat_socket_linux_get_peer_account(kFakeSocket, CPLAT_ACCOUNT_KIND_USER, &id, &detail);

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_OK でないこと。

    // [確認_異常系 回数=PARAM] - 詳細の値が ENOBUFS であること。
    EXPECT_EQ(static_cast<unsigned long>(ENOBUFS), detail.code);

    // [確認_異常系 回数=PARAM] - 失敗した後に照会しないこと。
    EXPECT_EQ(GetParam().expected_calls, calls);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系 回数=PARAM] - 出力先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, socketPeerAccountQueryFailureTest,
                         Values(QueryFailureParam{"SO_DOMAIN", SO_DOMAIN, 1},
                                QueryFailureParam{"SO_ACCEPTCONN", SO_ACCEPTCONN, 2},
                                QueryFailureParam{"SO_PEERCRED", SO_PEERCRED, 3}),
                         [](const TestParamInfo<QueryFailureParam> &param_info)
                         { return std::string(param_info.param.name); });

// 資格を取得した後に識別子を作れない場合に、その結果コードを返すことの確認
TEST(socketPeerAccountConvertFailureTest, get_peer_account_reports_convert_failure)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_sys_socket; // [状態] - sys/socket の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id();    // [状態] - 出力先を埋めて用意する。
    cplat_error detail = {};

    // [状態] - SO_DOMAIN の照会に、AF_UNIX を返すように設定する。
    ON_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, SO_DOMAIN, _, _)).WillByDefault(return_int(AF_UNIX));

    // [状態] - SO_ACCEPTCONN の照会に、0 を返すように設定する。
    ON_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, SO_ACCEPTCONN, _, _)).WillByDefault(return_int(0));
    ON_CALL(mock_sys_socket, getsockopt(_, _, _, 7, SOL_SOCKET, SO_PEERCRED, _, _))
        .WillByDefault(return_credential(1001U, 2002U)); // [状態] - SO_PEERCRED の照会に、資格を返すように設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_account_id_from_number() が、uid と USER を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_account_id_from_number() から CPLAT_ERR_INVALID_ARGUMENT を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_account_id_from_number(1001U, CPLAT_ACCOUNT_KIND_USER, _))
        .WillOnce(Return(CPLAT_ERR_INVALID_ARGUMENT));

    // Act
    // [手順] - USER を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int actual_ret = cplat_socket_linux_get_peer_account(kFakeSocket, CPLAT_ACCOUNT_KIND_USER, &id, &detail);

    // Assert
    // [確認_異常系] - 識別子を作る関数の結果コードを返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_NE(0, cplat_error_is_set(&detail)); // [確認_異常系] - 詳細のエラーを設定すること。
    EXPECT_TRUE(is_filled_id(id));             // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 不正な引数で、OS へ問い合わせずに INVALID_ARGUMENT を返すことの確認
TEST(socketPeerAccountArgumentTest, get_peer_account_rejects_invalid_arguments)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_sys_socket; // [状態] - sys/socket の mock を用意する。
    cplat_account_id id = make_filled_id();    // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - getsockopt() が呼び出されないこと。
    EXPECT_CALL(mock_sys_socket, getsockopt(_, _, _, _, _, _, _, _)).Times(0);

    // Act
    // [手順] - ソケットに CPLAT_INVALID_SOCKET を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int invalid_socket =
        cplat_socket_linux_get_peer_account(CPLAT_INVALID_SOCKET, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);

    // [手順] - 種別に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int invalid_kind = cplat_socket_linux_get_peer_account(kFakeSocket, CPLAT_ACCOUNT_KIND_NONE, &id, nullptr);

    // [手順] - 出力先に nullptr を指定して cplat_socket_linux_get_peer_account() を呼び出す。
    const int null_output = cplat_socket_linux_get_peer_account(kFakeSocket, CPLAT_ACCOUNT_KIND_USER, nullptr, nullptr);

    // Assert
    // [確認_異常系] - 不正なソケットの戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_socket);

    // [確認_異常系] - 不正な種別の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_kind);

    // [確認_異常系] - 出力先が nullptr の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_output);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

#endif /* PLATFORM_LINUX */
