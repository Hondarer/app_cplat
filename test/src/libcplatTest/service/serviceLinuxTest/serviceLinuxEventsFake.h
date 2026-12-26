#ifndef SERVICE_LINUX_EVENTS_FAKE_H
#define SERVICE_LINUX_EVENTS_FAKE_H

#include <cplat/base/result.h>

inline int events_phase = 0;
inline int events_needs_watchdog_extension = 0;
inline int events_start_result = CPLAT_OK;
inline int events_stop_result = CPLAT_OK;

inline void reset_events()
{
    events_phase = 0;
    events_needs_watchdog_extension = 0;
    events_start_result = CPLAT_OK;
    events_stop_result = CPLAT_OK;
}

#endif /* SERVICE_LINUX_EVENTS_FAKE_H */
