#include "namedPipeWindowsTestSupport.h"

#if defined(PLATFORM_WINDOWS)

using testing::_;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

struct PipeCreateParam
{
    const char *name;
    uint32_t flags;
    DWORD open_mode;
    int owner_only;
    int has_allowed_client;
};

void PrintTo(const PipeCreateParam &, std::ostream *);
void PrintTo(const PipeCreateParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", flags: " << p.flags << ", open_mode: " << p.open_mode
        << ", owner_only: " << p.owner_only << ", has_allowed_client: " << p.has_allowed_client;
}

class namedPipeCreateWindowsTest : public TestWithParam<PipeCreateParam>
{
};

// 指定に応じたオープン モードと権限を使い、ほかは定めた値で作成し、リモートからの接続を常に拒否することの確認
TEST_P(namedPipeCreateWindowsTest, create_uses_fixed_values)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
    HANDLE pipe = nullptr;           // [状態] - ハンドルの格納先を用意する。
    const SECURITY_ATTRIBUTES *built = nullptr;
    const SECURITY_ATTRIBUTES *used = nullptr;
    const cplat_account_id account =
        make_peer_id(CPLAT_ACCOUNT_KIND_GROUP); // [状態] - 接続を許すアカウントを用意する。
    const cplat_account_id *const allowed_client = (GetParam().has_allowed_client != 0) ? &account : nullptr;

    // [状態] - cplat_internal_security_init_owner_only_pipe() を、渡された属性の場所を記録して CPLAT_OK を返すように設定する。
    ON_CALL(mock_cplat, cplat_internal_security_init_owner_only_pipe(_, _, _))
        .WillByDefault(
            [&built](cplat_internal_security *security, const cplat_account_id *, cplat_error *)
            {
                built = &security->attributes;
                return CPLAT_OK;
            });

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_internal_security_init_owner_only_pipe() が、所有者限定の指定の場合だけ、接続を許すアカウントを指定して 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_pipe(_, allowed_client, _))
        .Times(GetParam().owner_only);
    // [Pre-Assert確認_正常系 回数=PARAM] - CreateNamedPipeU() が、指定に応じたオープン モードと、定めた値を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateNamedPipeU() から、渡された属性を記録して偽のハンドルを返す。
    EXPECT_CALL(mock_cplat,
                CreateNamedPipeU(StrEq(kPipeName), GetParam().open_mode,
                                 PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                 PIPE_UNLIMITED_INSTANCES, 65536U, 65536U, 0U, _))
        .WillOnce(
            [&used](const char *, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPSECURITY_ATTRIBUTES attributes)
            {
                used = attributes;
                return kPipe;
            });

    // Act
    // [手順] - 指定を渡して cplat_named_pipe_create() を呼び出す。
    const int actual_ret = cplat_named_pipe_create(kPipeName, GetParam().flags, allowed_client, &pipe, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(kPipe, pipe);          // [確認_正常系 回数=PARAM] - 作成したハンドルを格納すること。
    // [確認_正常系 回数=PARAM] - 所有者限定の指定の場合だけ、属性を渡すこと。
    EXPECT_EQ(GetParam().owner_only != 0, used != nullptr);
    EXPECT_EQ(built, used); // [確認_正常系 回数=PARAM] - 渡した属性が、組み立てた属性であること。
}

INSTANTIATE_TEST_SUITE_P(
    , namedPipeCreateWindowsTest,
    Values(PipeCreateParam{"no_flags", 0U, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0, 0},
           PipeCreateParam{"owner_only", CPLAT_NAMED_PIPE_OWNER_ONLY, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 1, 0},
           PipeCreateParam{"owner_only_allowed_client", CPLAT_NAMED_PIPE_OWNER_ONLY,
                           PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 1, 1},
           PipeCreateParam{"first_instance", CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                           PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE, 0, 0},
           PipeCreateParam{"owner_only_first_instance", CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                           PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE, 1, 0}),
    [](const TestParamInfo<PipeCreateParam> &param_info) { return std::string(param_info.param.name); });

struct PipeCreateErrorParam
{
    const char *name;
    uint32_t flags;
    DWORD last_error;
    int expected;
};

void PrintTo(const PipeCreateErrorParam &, std::ostream *);
void PrintTo(const PipeCreateErrorParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", flags: " << p.flags << ", last_error: " << p.last_error
        << ", expected: " << p.expected;
}

class namedPipeCreateErrorWindowsTest : public TestWithParam<PipeCreateErrorParam>
{
};

// 最初のインスタンスの指定での拒否だけを、同じ名前のパイプがある場合として区別することの確認
TEST_P(namedPipeCreateErrorWindowsTest, create_reports_os_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    HANDLE pipe = kPeerToken;            // [状態] - ハンドルの格納先を、書き換わったことが分かる値にする。
    cplat_error detail = {};
    // [状態] - cplat_internal_security_init_owner_only_pipe() から CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_security_init_owner_only_pipe(_, _, _)).WillByDefault(Return(CPLAT_OK));

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - CreateNamedPipeU() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateNamedPipeU() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_cplat, CreateNamedPipeU(_, _, _, _, _, _, _, _)).WillOnce(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_異常系 回数=PARAM] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から、指定のエラー コードを返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(GetParam().last_error));

    // Act
    // [手順] - 指定を渡して cplat_named_pipe_create() を呼び出す。
    const int actual_ret = cplat_named_pipe_create(kPipeName, GetParam().flags, nullptr, &pipe, &detail);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    // [確認_異常系 回数=PARAM] - 詳細の値が、OS のエラー コードであること。
    EXPECT_EQ(static_cast<unsigned long>(GetParam().last_error), detail.code);
    EXPECT_EQ(kPeerToken, pipe); // [確認_異常系 回数=PARAM] - ハンドルの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, namedPipeCreateErrorWindowsTest,
                         Values(PipeCreateErrorParam{"first_instance_exists", CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                                                     ERROR_ACCESS_DENIED, CPLAT_ERR_BUSY},
                                PipeCreateErrorParam{"owner_only_first_instance_exists",
                                                     CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                                                     ERROR_ACCESS_DENIED, CPLAT_ERR_BUSY},
                                PipeCreateErrorParam{"next_instance_denied", CPLAT_NAMED_PIPE_OWNER_ONLY,
                                                     ERROR_ACCESS_DENIED, CPLAT_ERR_PERMISSION_DENIED},
                                PipeCreateErrorParam{"first_instance_memory", CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                                                     ERROR_NOT_ENOUGH_MEMORY, CPLAT_ERR_OUT_OF_MEMORY},
                                PipeCreateErrorParam{"first_instance_invalid_name", CPLAT_NAMED_PIPE_FIRST_INSTANCE,
                                                     ERROR_INVALID_NAME, CPLAT_ERR_UNKNOWN}),
                         [](const TestParamInfo<PipeCreateErrorParam> &param_info)
                         { return std::string(param_info.param.name); });

// 所有者限定の権限を組み立てられない場合に、既定の権限でパイプを作成しないことの確認
TEST(namedPipeCreateFailureWindowsTest, create_does_not_create_pipe_when_security_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
    HANDLE pipe = kPeerToken;        // [状態] - ハンドルの格納先を、書き換わったことが分かる値にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_security_init_owner_only_pipe() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_pipe() から CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_pipe(_, _, _))
        .WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    EXPECT_CALL(mock_cplat, CreateNamedPipeU(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateNamedPipeU() が呼び出されないこと。

    // Act
    // [手順] - CPLAT_NAMED_PIPE_OWNER_ONLY を指定して cplat_named_pipe_create() を呼び出す。
    const int actual_ret = cplat_named_pipe_create(kPipeName, CPLAT_NAMED_PIPE_OWNER_ONLY, nullptr, &pipe, nullptr);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(kPeerToken, pipe); // [確認_異常系] - ハンドルの格納先が書き換えられていないこと。
}

namespace
{

/** 接続を許すアカウント。 */
const cplat_account_id kAllowedGroup = make_peer_id(CPLAT_ACCOUNT_KIND_GROUP);

/** 種別が未設定のアカウント。 */
const cplat_account_id kUnsetAccount = make_peer_id(CPLAT_ACCOUNT_KIND_NONE);

} // namespace

struct PipeCreateArgumentParam
{
    const char *name;
    const char *pipe_name;
    uint32_t flags;
    const cplat_account_id *allowed_client;
    int null_output;
};

void PrintTo(const PipeCreateArgumentParam &, std::ostream *);
void PrintTo(const PipeCreateArgumentParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", pipe_name: ";
    if (p.pipe_name != nullptr)
    {
        *os << "\"" << p.pipe_name << "\"";
    }
    else
    {
        *os << "NULL";
    }
    *os << ", flags: " << p.flags << ", allowed_client: " << (p.allowed_client == nullptr ? "NULL" : "not NULL")
        << ", null_output: " << p.null_output;
}

class namedPipeCreateArgumentWindowsTest : public TestWithParam<PipeCreateArgumentParam>
{
};

// 不正な引数、定義していない指定、接続を許すアカウントの誤った指定で、パイプを作成せずに INVALID_ARGUMENT を返すことの確認
TEST_P(namedPipeCreateArgumentWindowsTest, create_rejects_invalid_arguments)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
    HANDLE pipe = kPeerToken;        // [状態] - ハンドルの格納先を、書き換わったことが分かる値にする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_pipe(_, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_security_init_owner_only_pipe() が呼び出されないこと。
    EXPECT_CALL(mock_cplat, CreateNamedPipeU(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - CreateNamedPipeU() が呼び出されないこと。

    // Act
    // [手順] - 不正な引数を指定して cplat_named_pipe_create() を呼び出す。
    const int actual_ret = cplat_named_pipe_create(GetParam().pipe_name, GetParam().flags, GetParam().allowed_client,
                                                   GetParam().null_output != 0 ? nullptr : &pipe, nullptr);

    // Assert
    // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(kPeerToken, pipe); // [確認_異常系 回数=PARAM] - ハンドルの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, namedPipeCreateArgumentWindowsTest,
                         Values(PipeCreateArgumentParam{"null_name", nullptr, 0U, nullptr, 0},
                                PipeCreateArgumentParam{"empty_name", "", 0U, nullptr, 0},
                                PipeCreateArgumentParam{"null_output", kPipeName, 0U, nullptr, 1},
                                PipeCreateArgumentParam{"undefined_flag", kPipeName, 0x00000004U, nullptr, 0},
                                PipeCreateArgumentParam{"undefined_flag_with_defined", kPipeName, 0x80000003U, nullptr,
                                                        0},
                                PipeCreateArgumentParam{"allowed_client_without_owner_only", kPipeName,
                                                        CPLAT_NAMED_PIPE_FIRST_INSTANCE, &kAllowedGroup, 0},
                                PipeCreateArgumentParam{"allowed_client_without_kind", kPipeName,
                                                        CPLAT_NAMED_PIPE_OWNER_ONLY, &kUnsetAccount, 0}),
                         [](const TestParamInfo<PipeCreateArgumentParam> &param_info)
                         { return std::string(param_info.param.name); });

#endif /* PLATFORM_WINDOWS */
