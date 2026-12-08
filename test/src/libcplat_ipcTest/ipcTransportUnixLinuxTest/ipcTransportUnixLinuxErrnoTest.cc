#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include "ipcTransportUnixLinuxTestSupport.h"

namespace
{

// errno の値と、変換した結果コードの組。
struct ErrnoMappingParam
{
    const char *name;
    int err;
    int expected;
};

void PrintTo(const ErrnoMappingParam &, std::ostream *);
void PrintTo(const ErrnoMappingParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", err: " << p.err << ", expected: " << p.expected;
}

class ipcTransportUnixLinuxErrnoTest : public ipcTransportUnixLinuxTest,
                                       public ::testing::WithParamInterface<ErrnoMappingParam>
{
};

// リスナーのソケットの作成の失敗で、errno を結果コードへ変換し、詳細エラーに errno を残すことを確認する。
TEST_P(ipcTransportUnixLinuxErrnoTest, ListenerOpenSocketFailureMapsErrno)
{
    // Arrange
    const ErrnoMappingParam &param = GetParam();
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - AF_UNIX を指定した socket() が 1 回呼び出されること。
    // [Pre-Assert手順] - パラメーターの errno で失敗する。
    EXPECT_CALL(mock_socket, socket(_, _, _, AF_UNIX, _, _)).WillOnce(fail_with_errno(param.err));

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, &detail);

    // Assert
    EXPECT_EQ(param.expected, rc); // [確認_異常系] - errno を対応する結果コードで返すこと。
    EXPECT_EQ(static_cast<unsigned long>(param.err), detail.code); // [確認_異常系] - 詳細エラーに errno を残すこと。
    EXPECT_EQ(nullptr, listener_);                                 // [確認_異常系] - リスナーを返さないこと。
}

INSTANTIATE_TEST_SUITE_P(, ipcTransportUnixLinuxErrnoTest,
                         Values(ErrnoMappingParam{"ENOENT", ENOENT, CPLAT_ERR_NOT_FOUND},
                                ErrnoMappingParam{"ECONNREFUSED", ECONNREFUSED, CPLAT_ERR_NOT_FOUND},
                                ErrnoMappingParam{"EACCES", EACCES, CPLAT_ERR_PERMISSION_DENIED},
                                ErrnoMappingParam{"EPERM", EPERM, CPLAT_ERR_PERMISSION_DENIED},
                                ErrnoMappingParam{"ETIMEDOUT", ETIMEDOUT, CPLAT_ERR_TIMEOUT},
                                ErrnoMappingParam{"EADDRINUSE", EADDRINUSE, CPLAT_ERR_BUSY},
                                ErrnoMappingParam{"EBUSY", EBUSY, CPLAT_ERR_BUSY},
                                ErrnoMappingParam{"ENOMEM", ENOMEM, CPLAT_ERR_OUT_OF_MEMORY},
                                ErrnoMappingParam{"EMFILE", EMFILE, CPLAT_ERR_UNKNOWN}),
                         [](const TestParamInfo<ErrnoMappingParam> &param_info)
                         { return std::string(param_info.param.name); });
} // namespace

#endif // PLATFORM_LINUX
