#ifndef _IN_TEST_SRC
    #include "service_windows_watchdog.c"
#endif
#include "service_windows_watchdog.inject.h"

#if defined(PLATFORM_WINDOWS)

int test_service_windows_watchdog_check(void)
{
    return check_expiration();
}

#endif /* PLATFORM_WINDOWS */
