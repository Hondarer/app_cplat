#include "serviceLinuxDefinition.h"
#include "service_linux_events.inject.h"
#include <testfw.h>
#include <mock_cplat.h>
#include <mock_systemd.h>
#include <cplat/service/service_internal.h>
#include <cplat/service/service_linux_events.h>

using testing::_;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;

namespace
{
class serviceLinuxTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        g_on_start_called = 0;
        g_on_run_called = 0;
        test_svc_linux_events_reset_inhibit();
        test_svc_linux_events_set_definition(nullptr);
    }

    void TearDown() override
    {
        cplat_internal_service_stop_dispose();
        test_svc_linux_events_reset_inhibit();
        test_svc_linux_events_set_definition(nullptr);
    }
};

} // namespace

// イベント監視スレッドの必須初期化失敗時に on_start を呼ばず CPLAT_ERR_UNKNOWN を返すことの確認
TEST_F(serviceLinuxTest, run_fails_without_calling_on_start_when_sd_event_new_fails)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;
    cplat_service_definition def = make_def();
    int exit_code = 99;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_event_new() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_new() から -ENOMEM を返す。
    EXPECT_CALL(mock_systemd, sd_event_new(_, _, _, _)).WillOnce(Return(-ENOMEM));

    // Act
    int actual_ret = cplat_service_run(
        &def, &exit_code); // [手順] - sd_event_new() が失敗する状態で cplat_service_run() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_service_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, g_on_start_called); // [確認_異常系] - g_on_start_called が 0 であること。
    EXPECT_EQ(0, g_on_run_called);   // [確認_異常系] - g_on_run_called が 0 であること。
}

// WATCHDOG_USEC < 30 [s] のときイベント監視スレッド終了待ち上限が動的調整されることの確認
TEST_F(serviceLinuxTest, watchdog_adjusts_join_timeout_dynamically)
{
    // Arrange
    NiceMock<Mock_systemd> mock_systemd;
    cplat_service_definition def = make_def();
    // [状態] - サービスの実行準備をする。
    // [状態確認] - cplat_service_prepare_run() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_service_prepare_run());
    // [状態] - 停止処理の初期化をする。
    // [状態確認] - cplat_internal_service_stop_init() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_stop_init());
    ON_CALL(mock_systemd, sd_bus_open_system(_, _, _, _))
        .WillByDefault(Return(-ENOENT)); // [状態] - D-Bus に接続できない状態とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sd_watchdog_enabled() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は 10 [s]、2 回目は 0.5 [s] を設定して 1 を返す。
    EXPECT_CALL(mock_systemd, sd_watchdog_enabled(_, _, _, 0, _))
        .WillOnce(DoAll(SetArgPointee<4>(10000000ULL), Return(1)))
        .WillOnce(DoAll(SetArgPointee<4>(500000ULL), Return(1)));

    // Act
    int actual_start1 = cplat_internal_service_linux_events_start(&def); // [手順] - 10 [s] watchdog で起動する。
    int actual_timeout1 = test_svc_linux_events_get_join_timeout_ms();
    int actual_stop1 = cplat_internal_service_linux_events_stop(); // [手順] - 停止する。

    int actual_start2 = cplat_internal_service_linux_events_start(&def); // [手順] - 0.5 [s] watchdog で起動する。
    int actual_timeout2 = test_svc_linux_events_get_join_timeout_ms();
    int actual_stop2 = cplat_internal_service_linux_events_stop(); // [手順] - 停止する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_start1); // [確認_正常系] - 1 回目の起動が CPLAT_OK であること。
    EXPECT_EQ(10000, actual_timeout1);  // [確認_正常系] - actual_timeout1 が 10000 であること。
    EXPECT_EQ(CPLAT_OK, actual_stop1);  // [確認_正常系] - 1 回目の停止が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_start2); // [確認_正常系] - 2 回目の起動が CPLAT_OK であること。
    EXPECT_EQ(1000, actual_timeout2);   // [確認_正常系] - actual_timeout2 が 1000 であること。
    EXPECT_EQ(CPLAT_OK, actual_stop2);  // [確認_正常系] - 2 回目の停止が CPLAT_OK であること。
}

