#ifndef ETW_SESSION_INTEGRATION_TEST_SUPPORT_H
#define ETW_SESSION_INTEGRATION_TEST_SUPPORT_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>
    #include <TraceLoggingProvider.h>
    #include <testfw.h>
    #include <cplat/trace/etw.h>

    #include <mutex>
    #include <vector>
    #include <string>
    #include <utility>
    #include <cstdio>

    #define TEST_PROVIDER_GUID "0dfe6031-5678-4688-aee8-611340997caa"

struct EventCollector
{
    std::mutex mtx;
    struct EventRecord
    {
        int level;
        uint32_t process_id;
        bool has_service;
        int64_t timestamp_100ns;
        std::string event_name;
        std::string service;
        std::string message;
    };
    std::vector<EventRecord> events;
};

// [サブ手順 名前=etwSessionIntegrationTest.collect_callback]
static void collect_callback(const cplat_etw_event *event, void *context)
{
    EventCollector *collector = static_cast<EventCollector *>(context);
    std::lock_guard<std::mutex> lock(collector->mtx);

    // [状態確認] - event が nullptr 以外であること。
    ASSERT_NE(nullptr, event);
    EventCollector::EventRecord record;
    record.level = event->level;
    record.process_id = event->process_id;
    record.has_service = (event->service != nullptr);
    record.timestamp_100ns = event->timestamp_100ns;

    if (event->event_name != nullptr)
    {
        record.event_name = event->event_name;
    }

    if (event->service != nullptr)
    {
        record.service = event->service;
    }

    if (event->message != nullptr)
    {
        record.message = event->message;
    }

    collector->events.push_back(record);
}
    // [サブ手順終了]

#endif /* PLATFORM_WINDOWS */

#endif /* ETW_SESSION_INTEGRATION_TEST_SUPPORT_H */
