#ifndef _IN_TEST_SRC
    #include "service_windows.c"
#endif
#include "service_windows.inject.h"

#if defined(PLATFORM_WINDOWS)

void test_service_windows_set_status_handle(void *handle)
{
    s_status_handle = (SERVICE_STATUS_HANDLE)handle;
    memset(&s_status, 0, sizeof(s_status));
}

void test_service_windows_set_status_lock(void *lock)
{
    s_status_lock = (cplat_local_lock *)lock;
}

void test_service_windows_set_definition(const cplat_service_definition *def)
{
    s_def = def;
}

void test_service_windows_handle_session_change(unsigned long ev_type, void *ev_data)
{
    handle_session_change((DWORD)ev_type, (LPVOID)ev_data);
}

void test_service_windows_record_session_users(void)
{
    record_initial_session_users();
}

int test_service_windows_timespan_to_dword_milliseconds(cplat_timespan span, unsigned long *milliseconds_out)
{
    return timespan_to_dword_milliseconds(span, (DWORD *)milliseconds_out);
}

#endif /* PLATFORM_WINDOWS */
