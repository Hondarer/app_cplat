#include <testfw.h>
#include "../../../cplat_test_process_exit_status.h"
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include <mock_fcntl.h>
#include <mock_signal.h>
#include <mock_systemd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include <cplat/service/service.h>
#include <cplat/service/service_internal.h>
#include <cplat/service/service_linux_events.h>
#include <cplat/service/service_session_users.h>
#include "serviceLinuxDefinition.h"
#include "serviceLinuxEventsFake.h"

using testing::_;
using testing::AnyNumber;
using testing::DoAll;
using testing::HasSubstr;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Not;
using testing::NotNull;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

namespace
{
/** systemctl の実行 1 回分の、cplat_process_run_sync() へ渡された指定 (テストの補助。確認は含みません)。 */
struct systemctl_call
{
    std::string command;
    long long timeout_ms = -1;
    long long grace_ms = -1;
    cplat_process_termination_scope scope = CPLAT_PROCESS_TERMINATION_SCOPE_CHILD;
    int stdout_callback = 0;
};

/** systemctl_stub() が作る動作の設定 (テストの補助。確認は含みません)。 */
struct systemctl_stub_config
{
    std::vector<systemctl_call> *calls;
    std::string version_line;
    std::string failing_command;
    int failing_result;
    int unused; /* 明示のパディング */
};

/** 時間幅をミリ秒へ変換します (テストの補助。確認は含みません)。 */
long long timespan_ms(const cplat_timespan &span)
{
    return static_cast<long long>(span.tv_sec) * 1000LL + static_cast<long long>(span.tv_nsec) / 1000000LL;
}

/**
 *  cplat_process_run_sync() の代わりに、渡された指定を記録し、systemctl --version には version_line を出力として渡す
 *  動作を作ります。failing_command に一致するコマンドだけ failing_result を返します (テストの補助。確認は含みません)。
 */
std::function<int(const cplat_process_options *, cplat_timespan, cplat_process_exit_status *,
                  cplat_process_start_stage *, cplat_error *)>
systemctl_stub(std::vector<systemctl_call> *calls, const std::string &version_line, const std::string &failing_command,
               int failing_result)
{
    const systemctl_stub_config config = {calls, version_line, failing_command, failing_result, 0};

    return [config](const cplat_process_options *options, cplat_timespan timeout, cplat_process_exit_status *status_out,
                    cplat_process_start_stage *, cplat_error *)
    {
        systemctl_call call;

        for (size_t i = 0U; options->argv[i] != nullptr; i++)
        {
            if (i > 0U)
            {
                call.command += " ";
            }

            call.command += options->argv[i];
        }

        call.timeout_ms = timespan_ms(timeout);
        call.grace_ms = timespan_ms(options->termination_grace_period);
        call.scope = options->termination_scope;
        call.stdout_callback = (options->stdout_spec.mode == CPLAT_PROCESS_STDIO_CALLBACK) ? 1 : 0;
        config.calls->push_back(call);
        if (!config.failing_command.empty() && call.command == config.failing_command)
        {
            return config.failing_result;
        }

        if (call.command == "systemctl --version" && call.stdout_callback != 0 && !config.version_line.empty())
        {
            options->output_fn(CPLAT_PROCESS_OUTPUT_STREAM_STDOUT, config.version_line.data(),
                               config.version_line.size(), options->output_context);
        }

        *status_out = cplat_test_process_exit_status_exited(0);
        return CPLAT_OK;
    };
}

class serviceLinuxTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        g_on_start_called = 0;
        g_on_run_called = 0;
        reset_events();
    }

    void TearDown() override
    {
        cplat_internal_service_stop_dispose();
        reset_events();
    }
};

} // namespace

// cplat_service_prepare_run の成功・失敗確認
TEST_F(serviceLinuxTest, prepare_run_blocks_sighup)
{
    // Arrange
    NiceMock<Mock_signal> mock_signal;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pthread_sigmask() が SIG_BLOCK を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - pthread_sigmask() から 1 回目は 0、2 回目は EINVAL を返す。
    EXPECT_CALL(mock_signal, pthread_sigmask(_, _, _, SIG_BLOCK, _, nullptr))
        .WillOnce(Return(0))
        .WillOnce(Return(EINVAL));

    // Act
    int actual_ok = cplat_service_prepare_run();  // [手順] - 1 回目の cplat_service_prepare_run() を呼び出す。
    int actual_err = cplat_service_prepare_run(); // [手順] - 2 回目の cplat_service_prepare_run() を呼び出す。

    // Assert
    // [確認_正常系] - 1 回目の cplat_service_prepare_run() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ok);
    // [確認_異常系] - 2 回目の cplat_service_prepare_run() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_err);
}

// 非 root 時の install / uninstall が自動昇格せず CPLAT_ERR_PERMISSION_DENIED を返すことの確認
TEST_F(serviceLinuxTest, install_and_uninstall_require_root_without_elevation)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def();

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_elevated_process_is_elevated() が呼び出されること。
    // [Pre-Assert手順] - cplat_elevated_process_is_elevated() から非 root (0) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillRepeatedly(DoAll(SetArgPointee<0>(0), Return(CPLAT_OK)));

    // Act
    int actual_install =
        cplat_service_install(&def, nullptr);             // [手順] - 非 root で cplat_service_install() を呼び出す。
    int actual_uninstall = cplat_service_uninstall(&def); // [手順] - 非 root で cplat_service_uninstall() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_service_install() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_install);
    // [確認_異常系] - cplat_service_uninstall() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_uninstall);
}

// StartLimit 到達可能性検査 (到達不能およびオーバーフロー) で install が拒否されることの確認
TEST_F(serviceLinuxTest, install_rejects_unreachable_start_limit)
{
    // Arrange
    cplat_service_definition def = make_def();
    cplat_service_install_options unreachable = {};
    unreachable.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    unreachable.restart_delay.value = {5, 0};
    unreachable.start_limit_burst = 5U;
    unreachable.start_limit_interval.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    unreachable.start_limit_interval.value = {20, 0}; // (5-1)*5 == 20 >= 20 -> 到達不能

    cplat_service_install_options overflow = {};
    overflow.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    overflow.restart_delay.value = {INT64_MAX, 0};
    overflow.start_limit_burst = 0xFFFFFFFFU;
    overflow.start_limit_interval.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    overflow.start_limit_interval.value = {100, 0};

    // Pre-Assert

    // Act
    int actual_unreachable =
        cplat_service_install(&def, &unreachable); // [手順] - 到達不能な設定で cplat_service_install() を呼び出す。
    int actual_overflow =
        cplat_service_install(&def, &overflow); // [手順] - オーバーフロー設定で cplat_service_install() を呼び出す。

    // Assert
    // [確認_異常系] - 到達不能時の cplat_service_install() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_unreachable);
    // [確認_異常系] - オーバーフロー時の cplat_service_install() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_overflow);
}

// 受理できない時間項目の制御種別と時間幅で install が拒否されることの確認
TEST_F(serviceLinuxTest, install_rejects_invalid_time_settings)
{
    // Arrange
    cplat_service_definition def = make_def();
    std::vector<cplat_service_install_options> cases;
    cplat_service_install_options opts = {};

    opts = {};
    opts.start_limit_interval.control = CPLAT_TIMESPAN_CONTROL_VALUE; // 期間の時間幅 0
    cases.push_back(opts);
    opts = {};
    opts.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // watchdog の時間幅 0
    cases.push_back(opts);
    opts = {};
    opts.preshutdown_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // PRESHUTDOWN 猶予の時間幅 0
    cases.push_back(opts);
    opts = {};
    opts.restart_delay.control = CPLAT_TIMESPAN_CONTROL_DISABLED; // 遅延の無効
    cases.push_back(opts);
    opts = {};
    opts.start_limit_interval.control = CPLAT_TIMESPAN_CONTROL_DISABLED; // 期間の無効
    cases.push_back(opts);
    opts = {};
    opts.preshutdown_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED; // PRESHUTDOWN 猶予の無効
    cases.push_back(opts);
    opts = {};
    opts.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.restart_delay.value = {-1, 0}; // 遅延の負値
    cases.push_back(opts);
    opts = {};
    opts.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.restart_delay.value = {0, -1}; // 遅延の無期限
    cases.push_back(opts);
    opts = {};
    opts.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.restart_delay.value = {0, 1000000000}; // 遅延の非正規形
    cases.push_back(opts);
    opts = {};
    opts.restart_delay.control = (cplat_timespan_control)3; // 未定義の制御種別
    cases.push_back(opts);

    // Pre-Assert

    // Act
    std::vector<int> actual_results;
    for (const cplat_service_install_options &item : cases)
    {
        actual_results.push_back(
            cplat_service_install(&def, &item)); // [手順] - 受理できない時間項目で cplat_service_install() を呼び出す。
    }

    // Assert
    ASSERT_EQ(cases.size(), actual_results.size()); // [確認_異常系] - すべての入力を試したこと。
    for (size_t i = 0U; i < actual_results.size(); i++)
    {
        // [確認_異常系] - 各入力の cplat_service_install() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_results[i]) << "case " << i;
    }
}

// 既定オプションおよび systemd 248 での unit 生成内容の確認
TEST_F(serviceLinuxTest, install_generates_default_unit_with_systemd_248)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(true);
    std::string written_unit;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。

    std::vector<systemctl_call> calls;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_elevated_process_is_elevated() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillOnce(DoAll(SetArgPointee<0>(1), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - cplat_process_get_executable_path() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_get_executable_path() から、実行ファイル パスに "/usr/local/bin/my-service" を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillOnce(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            }));
    // [Pre-Assert確認_正常系] - "/etc/systemd/system/my-service.service" と等しい文字列、"w" と等しい文字列を指定して cplat_fopen() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_fopen() から fake_unit_fp を返す。
    EXPECT_CALL(mock_cplat, cplat_fopen(StrEq("/etc/systemd/system/my-service.service"), StrEq("w"), _))
        .WillOnce(Return(fake_unit_fp));
    // [Pre-Assert確認_正常系] - fake_unit_fp を指定して cplat_fclose() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_fclose() から、書き込まれた内容を written_unit へ取り込み、ファイルを閉じて 0 を返す。
    EXPECT_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillOnce(Invoke(
            [&written_unit](FILE *fp, cplat_error *)
            {
                std::fflush(fp);
                std::rewind(fp);
                char buf[4096];
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
                buf[n] = '\0';
                written_unit = buf;
                std::fclose(fp);
                return 0;
            }));
    // [Pre-Assert確認_正常系] - cplat_process_run_sync() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、systemctl --version には出力 "systemd 248 (248-1)" を渡し、終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(3)
        .WillRepeatedly(Invoke(systemctl_stub(&calls, "systemd 248 (248-1)\n", "", CPLAT_OK)));

    // Act
    int actual_ret =
        cplat_service_install(&def, nullptr); // [手順] - 既定オプションで cplat_service_install() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_install() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - written_unit に既定の ExecStart 行が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("ExecStart=/usr/local/bin/my-service run\n"));
    // [確認_正常系] - written_unit に StartLimitIntervalSec=60 が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("StartLimitIntervalSec=60\n"));
    // [確認_正常系] - written_unit に StartLimitBurst=5 が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("StartLimitBurst=5\n"));
    // [確認_正常系] - written_unit に Restart=on-failure が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("Restart=on-failure\n"));
    // [確認_正常系] - written_unit に RestartSec=5 が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("RestartSec=5\n"));
    // [確認_正常系] - written_unit に WatchdogSec=30 が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("WatchdogSec=30\n"));
    // [確認_正常系] - written_unit に OOMScoreAdjust=-1000 が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("OOMScoreAdjust=-1000\n"));
    // [確認_正常系] - written_unit に ManagedOOMPreference=omit が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("ManagedOOMPreference=omit\n"));
    // [確認_正常系] - written_unit に ExecReload 行が含まれること。
    EXPECT_THAT(written_unit, HasSubstr("ExecReload=/bin/kill -HUP $MAINPID\n"));
    ASSERT_EQ(3U, calls.size());                        // [確認_正常系] - systemctl を 3 回実行すること。
    EXPECT_EQ("systemctl --version", calls[0].command); // [確認_正常系] - 最初に systemctl --version を実行すること。
    // [確認_正常系] - systemctl --version の標準出力を取り込むこと。(popen() を使わないことの確認)
    EXPECT_TRUE(calls[0].stdout_callback);
}

// disable_* オプションおよび空 run_args での unit 生成内容の確認
TEST_F(serviceLinuxTest, install_honors_disable_options_and_empty_run_args)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    cplat_service_install_options opts = {};
    opts.run_args = "";
    opts.disable_auto_restart = 1;
    opts.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED;
    opts.disable_oom_protection = 1;

    std::string written_unit;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_elevated_process_is_elevated() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillOnce(DoAll(SetArgPointee<0>(1), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - cplat_process_get_executable_path() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_get_executable_path() から、実行ファイル パスに "/usr/local/bin/my-service" を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillOnce(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            }));
    // [Pre-Assert確認_正常系] - cplat_fopen() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_fopen() から fake_unit_fp を返す。
    EXPECT_CALL(mock_cplat, cplat_fopen(_, _, _)).WillOnce(Return(fake_unit_fp));
    // [Pre-Assert確認_正常系] - fake_unit_fp を指定して cplat_fclose() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_fclose() から、書き込まれた内容を written_unit へ取り込み、ファイルを閉じて 0 を返す。
    EXPECT_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillOnce(Invoke(
            [&written_unit](FILE *fp, cplat_error *)
            {
                std::fflush(fp);
                std::rewind(fp);
                char buf[4096];
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
                buf[n] = '\0';
                written_unit = buf;
                std::fclose(fp);
                return 0;
            }));
    // [Pre-Assert確認_正常系] - cplat_process_run_sync() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(2)
        .WillRepeatedly(DoAll(SetArgPointee<2>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));

    // Act
    int actual_ret = cplat_service_install(
        &def, &opts); // [手順] - 全 disable オプションと空 run_args で cplat_service_install() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_install() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 引数なし ExecStart が出力されること。
    EXPECT_THAT(written_unit, HasSubstr("ExecStart=/usr/local/bin/my-service\n"));
    EXPECT_THAT(written_unit, Not(HasSubstr("Restart=")));     // [確認_正常系] - Restart= が出力されないこと。
    EXPECT_THAT(written_unit, Not(HasSubstr("StartLimit")));   // [確認_正常系] - StartLimit が出力されないこと。
    EXPECT_THAT(written_unit, Not(HasSubstr("WatchdogSec="))); // [確認_正常系] - WatchdogSec= が出力されないこと。
    // [確認_正常系] - OOMScoreAdjust= が出力されないこと。
    EXPECT_THAT(written_unit, Not(HasSubstr("OOMScoreAdjust=")));
    EXPECT_THAT(written_unit, Not(HasSubstr("ExecReload="))); // [確認_正常系] - ExecReload= が出力されないこと。
}

// ユニット ファイルを閉じる処理が失敗した場合に ERROR トレースを出して失敗し systemctl を実行しないことの確認
TEST_F(serviceLinuxTest, install_fails_when_unit_file_close_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスに "/usr/local/bin/my-service" を設定して CPLAT_OK を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_fopen() がユニット ファイル パスと "w" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_fopen() から一時ファイルを返す。
    EXPECT_CALL(mock_cplat, cplat_fopen(StrEq("/etc/systemd/system/my-service.service"), StrEq("w"), _))
        .WillOnce(Return(fake_unit_fp));
    // [Pre-Assert確認_異常系] - cplat_fclose() が一時ファイルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - 一時ファイルを閉じ EIO を記録して EOF を返す。
    EXPECT_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillOnce(Invoke(
            [](FILE *fp, cplat_error *err) -> int
            {
                (void)std::fclose(fp);
                cplat_error_capture_errno(err, EIO);
                return EOF;
            }));
    // [Pre-Assert確認_異常系] - cplat_tracer_writef_at() が任意の回数呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_tracer_writef_at(_, _, _, _)).Times(AnyNumber()).WillRepeatedly(Return(CPLAT_OK));
    // [Pre-Assert確認_異常系] - 書き込み失敗の ERROR トレースが 1 回出力されること。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_ERROR, _, HasSubstr("への書き込みに失敗しました")))
        .WillOnce(Return(CPLAT_OK));
    std::vector<systemctl_call> calls;
    // [Pre-Assert確認_異常系] - cplat_process_run_sync() が systemctl --version のための 1 回だけ呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、渡された指定を記録し、終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .WillOnce(Invoke(systemctl_stub(&calls, "systemd 252 (252-1)\n", "", CPLAT_OK)));

    // Act
    int actual_ret = cplat_service_install(&def, nullptr); // [手順] - cplat_service_install() を呼び出す。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_service_install() の戻り値が CPLAT_OK 以外であること。
    ASSERT_EQ(1U, calls.size());     // [確認_異常系] - systemctl の実行が 1 回だけであること。
    // [確認_異常系] - 実行したのが systemctl --version だけであること。(systemctl daemon-reload を実行しないことの確認)
    EXPECT_EQ("systemctl --version", calls[0].command);
}

// [Unit] に起動回数の制限を書き [Service] には書かないことの確認
TEST_F(serviceLinuxTest, install_writes_start_limit_in_unit_section)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    std::string written_unit;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスに "/usr/local/bin/my-service" を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _))
        .WillByDefault(
            Return(fake_unit_fp)); // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [&written_unit](FILE *fp, cplat_error *)
            {
                std::fflush(fp);
                std::rewind(fp);
                char buf[4096];
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
                buf[n] = '\0';
                written_unit = buf;
                std::fclose(fp);
                return 0;
            }));
    // [状態] - cplat_process_run_sync() から、終了コード 0 を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<2>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));

    // Pre-Assert

    // Act
    int actual_ret = cplat_service_install(
        &def, nullptr); // [手順] - on_reload が nullptr の定義で cplat_service_install() を呼び出す。

    // Assert
    const size_t unit_heading = written_unit.find("[Unit]\n");
    const size_t service_heading = written_unit.find("[Service]\n");
    const size_t interval_pos = written_unit.find("StartLimitIntervalSec=60\n");
    const size_t burst_pos = written_unit.find("StartLimitBurst=5\n");
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_install() の戻り値が CPLAT_OK であること。
    ASSERT_NE(std::string::npos, unit_heading);    // [確認_正常系] - written_unit に [Unit] があること。
    ASSERT_NE(std::string::npos, service_heading); // [確認_正常系] - written_unit に [Service] があること。
    EXPECT_LT(unit_heading, service_heading);      // [確認_正常系] - [Unit] が [Service] より前にあること。
    EXPECT_GT(interval_pos, unit_heading); // [確認_正常系] - StartLimitIntervalSec=60 が [Unit] より後にあること。
    // [確認_正常系] - StartLimitIntervalSec=60 が [Service] より前にあること。
    EXPECT_LT(interval_pos, service_heading);
    EXPECT_GT(burst_pos, unit_heading);    // [確認_正常系] - StartLimitBurst=5 が [Unit] より後にあること。
    EXPECT_LT(burst_pos, service_heading); // [確認_正常系] - StartLimitBurst=5 が [Service] より前にあること。
    const std::string service_section = written_unit.substr(service_heading);
    // [確認_正常系] - [Service] に StartLimitIntervalSec= がないこと。
    EXPECT_EQ(std::string::npos, service_section.find("StartLimitIntervalSec="));
    // [確認_正常系] - [Service] に StartLimitBurst= がないこと。
    EXPECT_EQ(std::string::npos, service_section.find("StartLimitBurst="));
    // [確認_正常系] - on_reload が nullptr のため ExecReload= がないこと。
    EXPECT_EQ(std::string::npos, written_unit.find("ExecReload="));
}

// 時間項目の時間幅を systemd の時間指定の単位で書くことの確認
TEST_F(serviceLinuxTest, install_writes_time_settings_in_systemd_units)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    std::string written_unit;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスに "/usr/local/bin/my-service" を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _))
        .WillByDefault(
            Return(fake_unit_fp)); // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [&written_unit](FILE *fp, cplat_error *)
            {
                std::fflush(fp);
                std::rewind(fp);
                char buf[4096];
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
                buf[n] = '\0';
                written_unit = buf;
                std::fclose(fp);
                return 0;
            }));
    // [状態] - cplat_process_run_sync() から、終了コード 0 を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<2>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));
    cplat_service_install_options opts = {};
    opts.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.restart_delay.value = {1, 500000000}; // 1.5 [s]
    opts.start_limit_interval.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.start_limit_interval.value = {90, 0}; // 90 [s]
    opts.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.watchdog_timeout.value = {1, 500}; // 1.0000005 [s]

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_service_install(&def, &opts); // [手順] - 時間項目を指定して cplat_service_install() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_install() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(written_unit, HasSubstr("RestartSec=1500ms\n")); // [確認_正常系] - 1.5 [s] をミリ秒の単位で書くこと。
    // [確認_正常系] - 秒の整数を単位なしで書くこと。
    EXPECT_THAT(written_unit, HasSubstr("StartLimitIntervalSec=90\n"));
    // [確認_正常系] - マイクロ秒未満の端数を切り上げて書くこと。
    EXPECT_THAT(written_unit, HasSubstr("WatchdogSec=1000001us\n"));
}

// 再起動遅延の時間幅 0 を受理し、待機なしの再起動を書くことの確認
TEST_F(serviceLinuxTest, install_accepts_zero_restart_delay)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    std::string written_unit;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスに "/usr/local/bin/my-service" を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _))
        .WillByDefault(
            Return(fake_unit_fp)); // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [&written_unit](FILE *fp, cplat_error *)
            {
                std::fflush(fp);
                std::rewind(fp);
                char buf[4096];
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
                buf[n] = '\0';
                written_unit = buf;
                std::fclose(fp);
                return 0;
            }));
    // [状態] - cplat_process_run_sync() から、終了コード 0 を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<2>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));
    cplat_service_install_options opts = {};
    opts.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.restart_delay.value = {0, 0};

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_service_install(&def, &opts); // [手順] - 再起動遅延を時間幅 0 にして cplat_service_install() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_install() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(written_unit, HasSubstr("RestartSec=0\n")); // [確認_正常系] - RestartSec=0 を書くこと。
}

// root 権限での uninstall 成功 (unit ファイル ENOENT 許容) の確認
TEST_F(serviceLinuxTest, uninstall_succeeds_even_if_unit_file_missing)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def();

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_elevated_process_is_elevated() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillOnce(DoAll(SetArgPointee<0>(1), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - stop、disable、daemon-reload の 3 回 cplat_process_run_sync() が呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(3)
        .WillRepeatedly(DoAll(SetArgPointee<2>(cplat_test_process_exit_status_exited(0)), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - "/etc/systemd/system/my-service.service" と等しい文字列を指定して cplat_remove() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_remove() から、errno に ENOENT を記録して -1 を返す。
    EXPECT_CALL(mock_cplat, cplat_remove(StrEq("/etc/systemd/system/my-service.service"), _))
        .WillOnce(Invoke(
            [](const char *, cplat_error *err)
            {
                cplat_error_capture_errno(err, ENOENT);
                return -1;
            }));

    // Act
    int actual_ret =
        cplat_service_uninstall(&def); // [手順] - unit が存在しない状態で cplat_service_uninstall() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_uninstall() の戻り値が CPLAT_OK であること。
}

// 登録で実行する systemctl が、期限 30 秒、猶予時間 5 秒、子孫の管理を指定して実行されることの確認
TEST_F(serviceLinuxTest, install_runs_systemctl_with_finite_timeout_and_grace)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    std::vector<systemctl_call> calls;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _))
        .WillByDefault(
            Return(fake_unit_fp)); // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [](FILE *fp, cplat_error *)
            {
                std::fclose(fp);
                return 0;
            })); // [状態] - cplat_fclose() から、ファイルを閉じて 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_process_run_sync() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、渡された指定を記録し、終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(3)
        .WillRepeatedly(Invoke(systemctl_stub(&calls, "systemd 252 (252-1)\n", "", CPLAT_OK)));

    // Act
    int actual_ret = cplat_service_install(&def, nullptr); // [手順] - cplat_service_install() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_install() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(3U, calls.size());     // [確認_正常系] - systemctl を 3 回実行すること。
    EXPECT_EQ("systemctl --version", calls[0].command); // [確認_正常系] - 1 回目が systemctl --version であること。
    // [確認_正常系] - 2 回目が systemctl daemon-reload であること。
    EXPECT_EQ("systemctl daemon-reload", calls[1].command);
    // [確認_正常系] - 3 回目が systemctl enable であること。
    EXPECT_EQ("systemctl enable my-service", calls[2].command);
    for (size_t i = 0U; i < calls.size(); i++)
    {
        EXPECT_EQ(30000LL, calls[i].timeout_ms) << calls[i].command; // [確認_正常系] - 期限が 30 秒であること。
        EXPECT_EQ(5000LL, calls[i].grace_ms) << calls[i].command;    // [確認_正常系] - 猶予時間が 5 秒であること。
        // [確認_正常系] - 子孫まで終了させる指定であること。
        EXPECT_EQ(CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS, calls[i].scope) << calls[i].command;
    }
    EXPECT_EQ(0, calls[1].stdout_callback); // [確認_正常系] - daemon-reload の標準出力は取り込まないこと。
}

// 登録の解除で実行する systemctl stop の期限が 200 秒、ほかが 30 秒、猶予時間が 5 秒であることの確認
TEST_F(serviceLinuxTest, uninstall_runs_systemctl_stop_with_longer_timeout)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def();
    std::vector<systemctl_call> calls;
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_remove(_, _))
        .WillByDefault(Return(0)); // [状態] - cplat_remove() から 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_process_run_sync() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、渡された指定を記録し、終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(3)
        .WillRepeatedly(Invoke(systemctl_stub(&calls, "", "", CPLAT_OK)));

    // Act
    int actual_ret = cplat_service_uninstall(&def); // [手順] - cplat_service_uninstall() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_service_uninstall() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(3U, calls.size());     // [確認_正常系] - systemctl を 3 回実行すること。
    EXPECT_EQ("systemctl stop my-service", calls[0].command); // [確認_正常系] - 1 回目が systemctl stop であること。
    EXPECT_EQ(200000LL, calls[0].timeout_ms);                 // [確認_正常系] - stop の期限が 200 秒であること。
    // [確認_正常系] - 2 回目が systemctl disable であること。
    EXPECT_EQ("systemctl disable my-service", calls[1].command);
    EXPECT_EQ(30000LL, calls[1].timeout_ms); // [確認_正常系] - disable の期限が 30 秒であること。
    // [確認_正常系] - 3 回目が systemctl daemon-reload であること。
    EXPECT_EQ("systemctl daemon-reload", calls[2].command);
    EXPECT_EQ(30000LL, calls[2].timeout_ms); // [確認_正常系] - daemon-reload の期限が 30 秒であること。
    for (size_t i = 0U; i < calls.size(); i++)
    {
        EXPECT_EQ(5000LL, calls[i].grace_ms) << calls[i].command; // [確認_正常系] - 猶予時間が 5 秒であること。
        // [確認_正常系] - 子孫まで終了させる指定であること。
        EXPECT_EQ(CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS, calls[i].scope) << calls[i].command;
    }
}

// 登録の daemon-reload の期限切れを、外部コマンドの失敗と同じく CPLAT_ERR_UNKNOWN とすることの確認
TEST_F(serviceLinuxTest, install_treats_systemctl_timeout_as_command_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    cplat_service_install_options opts = {};
    std::vector<systemctl_call> calls;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    opts.disable_oom_protection = 1;  // [状態] - systemctl --version を実行しない指定にする。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _))
        .WillByDefault(
            Return(fake_unit_fp)); // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [](FILE *fp, cplat_error *)
            {
                std::fclose(fp);
                return 0;
            })); // [状態] - cplat_fclose() から、ファイルを閉じて 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_process_run_sync() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から CPLAT_ERR_TIMEOUT を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(1)
        .WillRepeatedly(Invoke(systemctl_stub(&calls, "", "systemctl daemon-reload", CPLAT_ERR_TIMEOUT)));

    // Act
    int actual_ret = cplat_service_install(&def, &opts); // [手順] - cplat_service_install() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_service_install() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    ASSERT_EQ(1U, calls.size()); // [確認_異常系] - systemctl enable を実行しないこと。
    // [確認_異常系] - 実行したのが daemon-reload だけであること。
    EXPECT_EQ("systemctl daemon-reload", calls[0].command);
}

// 登録の daemon-reload を起動できない場合に、OS の説明を含むログを出し、CPLAT_ERR_UNKNOWN を返すことの確認
TEST_F(serviceLinuxTest, install_logs_reason_when_systemctl_cannot_be_started)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    cplat_service_install_options opts = {};
    const std::string reason = strerror(ENOENT); // [状態] - ENOENT の説明を用意する。
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    opts.disable_oom_protection = 1;  // [状態] - systemctl --version を実行しない指定にする。
    // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(SetArgPointee<0>(1), Return(CPLAT_OK)));
    // [状態] - cplat_process_get_executable_path() から、実行ファイル パスを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            }));
    // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _)).WillByDefault(Return(fake_unit_fp));
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [](FILE *fp, cplat_error *)
            {
                std::fclose(fp);
                return 0;
            })); // [状態] - cplat_fclose() から、ファイルを閉じて 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_process_run_sync() が、段階と詳細の格納先を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、段階 EXECUTE と ENOENT の詳細を設定して CPLAT_ERR_NOT_FOUND を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, NotNull(), NotNull()))
        .WillOnce(Invoke(
            [](const cplat_process_options *, cplat_timespan, cplat_process_exit_status *,
               cplat_process_start_stage *stage_out, cplat_error *detail_out)
            {
                *stage_out = CPLAT_PROCESS_START_STAGE_EXECUTE;
                cplat_error_capture_errno(detail_out, ENOENT);
                return CPLAT_ERR_NOT_FOUND;
            }));
    // [Pre-Assert確認_異常系] - ほかのログが、任意の回数出力されること。
    EXPECT_CALL(mock_cplat, cplat_tracer_writef_at(_, _, _, _)).Times(testing::AnyNumber());
    // [Pre-Assert確認_異常系] - コマンドと OS の説明を含むエラーのログが 1 回出力されること。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_ERROR, _,
                                       testing::EndsWith("外部コマンドを起動できませんでした: systemctl: " + reason)))
        .WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_service_install(&def, &opts); // [手順] - cplat_service_install() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_service_install() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
}

// 登録の daemon-reload が異常終了した場合に、シグナル番号を含むログを出し、CPLAT_ERR_UNKNOWN を返すことの確認
TEST_F(serviceLinuxTest, install_logs_signal_when_systemctl_ends_abnormally)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    cplat_service_install_options opts = {};
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    opts.disable_oom_protection = 1;  // [状態] - systemctl --version を実行しない指定にする。

    // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(SetArgPointee<0>(1), Return(CPLAT_OK)));

    // [状態] - cplat_process_get_executable_path() から、実行ファイル パスを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            }));

    // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _)).WillByDefault(Return(fake_unit_fp));
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [](FILE *fp, cplat_error *)
            {
                std::fclose(fp);
                return 0;
            })); // [状態] - cplat_fclose() から、ファイルを閉じて 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_process_run_sync() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、異常終了の値 SIGSEGV を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(cplat_test_process_exit_status_abnormal(SIGSEGV)), Return(CPLAT_OK)));

    // [Pre-Assert確認_異常系] - ほかのログが、任意の回数出力されること。
    EXPECT_CALL(mock_cplat, cplat_tracer_writef_at(_, _, _, _)).Times(testing::AnyNumber());

    // [Pre-Assert確認_異常系] - コマンドとシグナル番号 11 を含むエラーのログが 1 回出力されること。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_ERROR, _,
                                       testing::EndsWith("外部コマンドが異常終了しました (シグナル 11): systemctl")))
        .WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_service_install(&def, &opts); // [手順] - cplat_service_install() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_service_install() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
}

// 登録の解除の stop の期限切れを無視して続け、systemctl --version の期限切れで ManagedOOMPreference を書かないことの確認
TEST_F(serviceLinuxTest, stop_and_version_timeouts_follow_existing_failure_paths)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_service_definition def = make_def(false);
    std::vector<systemctl_call> uninstall_calls;
    std::vector<systemctl_call> install_calls;
    std::string written_unit;
    FILE *fake_unit_fp = tmpfile();
    ASSERT_NE(nullptr, fake_unit_fp); // [状態確認] - 一時ファイルを開けること。
    ON_CALL(mock_cplat, cplat_elevated_process_is_elevated(_))
        .WillByDefault(DoAll(
            SetArgPointee<0>(1),
            Return(
                CPLAT_OK))); // [状態] - cplat_elevated_process_is_elevated() から、管理者権限ありを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_remove(_, _))
        .WillByDefault(Return(0)); // [状態] - cplat_remove() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_process_get_executable_path(_, _))
        .WillByDefault(Invoke(
            [](char *buf, size_t size)
            {
                std::snprintf(buf, size, "/usr/local/bin/my-service");
                return CPLAT_OK;
            })); // [状態] - cplat_process_get_executable_path() から、実行ファイル パスを設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fopen(_, _, _))
        .WillByDefault(
            Return(fake_unit_fp)); // [状態] - cplat_fopen() から fake_unit_fp を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_fclose(fake_unit_fp, _))
        .WillByDefault(Invoke(
            [&written_unit](FILE *fp, cplat_error *)
            {
                std::fflush(fp);
                std::rewind(fp);
                char buf[4096];
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
                buf[n] = '\0';
                written_unit = buf;
                std::fclose(fp);
                return 0;
            })); // [状態] - cplat_fclose() から、書き込まれた内容を written_unit へ取り込み、ファイルを閉じて 0 を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_process_run_sync() が、登録の解除で 3 回、登録で 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_process_run_sync() から、stop と --version には CPLAT_ERR_TIMEOUT を、ほかには終了コード 0 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_process_run_sync(_, _, _, _, _))
        .Times(6)
        .WillOnce(Invoke(systemctl_stub(&uninstall_calls, "", "systemctl stop my-service", CPLAT_ERR_TIMEOUT)))
        .WillOnce(Invoke(systemctl_stub(&uninstall_calls, "", "", CPLAT_OK)))
        .WillOnce(Invoke(systemctl_stub(&uninstall_calls, "", "", CPLAT_OK)))
        .WillOnce(Invoke(systemctl_stub(&install_calls, "", "systemctl --version", CPLAT_ERR_TIMEOUT)))
        .WillRepeatedly(Invoke(systemctl_stub(&install_calls, "", "", CPLAT_OK)));

    // Act
    int uninstall_ret = cplat_service_uninstall(&def);      // [手順] - cplat_service_uninstall() を呼び出す。
    int install_ret = cplat_service_install(&def, nullptr); // [手順] - cplat_service_install() を呼び出す。

    // Assert
    // [確認_異常系] - stop の期限切れでも cplat_service_uninstall() が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, uninstall_ret);
    // [確認_異常系] - stop の期限切れの後も disable と daemon-reload を実行すること。
    ASSERT_EQ(3U, uninstall_calls.size());
    // [確認_異常系] - 2 回目が disable であること。
    EXPECT_EQ("systemctl disable my-service", uninstall_calls[1].command);
    // [確認_異常系] - --version の期限切れでも cplat_service_install() が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, install_ret);
    // [確認_異常系] - ManagedOOMPreference= を書かないこと。
    EXPECT_THAT(written_unit, Not(HasSubstr("ManagedOOMPreference=")));
}

// 停止中遷移後の READY=1 / RELOADING=1 抑止と STATUS= 送信の確認
TEST_F(serviceLinuxTest, notify_suppresses_after_stopping_and_sends_status)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;
    reset_events();

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 0、"READY=1" と等しい文字列を指定して sd_notify() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_notify() から 1 を返す。
    EXPECT_CALL(mock_systemd, sd_notify(_, _, _, 0, StrEq("READY=1"))).Times(1).WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - 0、"STOPPING=1" と等しい文字列を指定して sd_notify() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_notify() から 1 を返す。
    EXPECT_CALL(mock_systemd, sd_notify(_, _, _, 0, StrEq("STOPPING=1"))).Times(1).WillOnce(Return(1));
    EXPECT_CALL(mock_systemd, sd_notify(_, _, _, 0, StrEq("RELOADING=1")))
        .Times(
            0); // [Pre-Assert確認_正常系] - 0、"RELOADING=1" と等しい文字列を指定した sd_notify() の呼び出しがないこと。
    // [Pre-Assert確認_正常系] - 0、"STATUS=ok" と等しい文字列を指定して sd_notify() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_notify() から 1 を返す。
    EXPECT_CALL(mock_systemd, sd_notify(_, _, _, 0, StrEq("STATUS=ok"))).Times(1).WillOnce(Return(1));

    // Act
    cplat_internal_service_os_notify_ready();     // [手順] - 起動中から動作中へ遷移する。
    cplat_internal_service_os_notify_stopping();  // [手順] - 動作中から停止中へ遷移する。
    cplat_internal_service_os_notify_ready();     // [手順] - 停止中に READY=1 を試みる。
    cplat_internal_service_os_notify_reloading(); // [手順] - 停止中に RELOADING=1 を試みる。
    cplat_service_set_status_text("ok");          // [手順] - STATUS=ok を送信する。

    // Assert
    EXPECT_EQ(2, events_phase); // [確認_正常系] - 段階が停止中 (2) のままであること。
}
