#ifndef SERVICE_LINUX_TEST_SUPPORT_H
#define SERVICE_LINUX_TEST_SUPPORT_H

#include <testfw.h>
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
#include "service_linux_events.inject.h"

using testing::_;
using testing::AnyNumber;
using testing::DoAll;
using testing::HasSubstr;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Not;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

/** コールバックの呼び出しの記録 (on_run を実行するスレッドだけが追加する)。 */
extern std::vector<std::string> g_run_calls;

/** on_reload の呼び出し回数 (イベント監視スレッドが加算する)。 */
extern std::atomic<int> g_reload_count;

/** on_event に配送されたイベントの種別。 */
extern std::vector<cplat_service_event_type> g_dispatched_events;

/** 各コールバックの中で実行する処理。 */
extern std::function<void()> g_on_start_action;
extern std::function<void()> g_on_run_action;
extern std::function<void()> g_on_stop_action;
extern std::function<void()> g_on_reload_action;

namespace
{

extern "C"
{
    static int run_test_on_start(void *user_data)
    {
        (void)user_data;
        g_run_calls.push_back("on_start");
        if (g_on_start_action)
        {
            g_on_start_action();
        }
        return 0;
    }

    static int run_test_on_run(void *user_data)
    {
        (void)user_data;
        g_run_calls.push_back("on_run");
        if (g_on_run_action)
        {
            g_on_run_action();
        }
        return 0;
    }

    static int run_test_on_stop(void *user_data)
    {
        (void)user_data;
        g_run_calls.push_back("on_stop");
        if (g_on_stop_action)
        {
            g_on_stop_action();
        }
        return 0;
    }

    static void run_test_on_reload(void *user_data)
    {
        (void)user_data;
        g_reload_count++;
        if (g_on_reload_action)
        {
            g_on_reload_action();
        }
    }

    static void run_test_on_event(const cplat_service_event_info *info, void *user_data)
    {
        (void)user_data;
        g_dispatched_events.push_back(info->type);
    }
}

cplat_service_definition make_run_def(bool with_reload = false, bool with_event = false)
{
    cplat_service_definition def = {};
    def.name = "service-linux-test";
    def.display_name = "Service Linux Test";
    def.description = "service_linux.c の単体テスト用定義です。";
    def.on_start = run_test_on_start;
    def.on_run = run_test_on_run;
    def.on_stop = run_test_on_stop;
    def.on_event = with_event ? run_test_on_event : nullptr;
    def.on_reload = with_reload ? run_test_on_reload : nullptr;
    def.tracer = nullptr;
    return def;
}

sd_bus_message *const k_dummy_message = reinterpret_cast<sd_bus_message *>(static_cast<uintptr_t>(0x20));

} // namespace

#endif /* SERVICE_LINUX_TEST_SUPPORT_H */
