#ifndef SERVICE_WINDOWS_TEST_SUPPORT_H
#define SERVICE_WINDOWS_TEST_SUPPORT_H

#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>
#include "../../../cplat_test_timespan.h"

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>
    #include <mock_wtsapi32.h>

    #include <cstdint>
    #include <cstdlib>
    #include <cstdio>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/runtime/shutdown_relay.h>
    #include <cplat/service/service.h>
    #include <cplat/service/service_internal.h>
    #include <cplat/service/service_session_users.h>
    #include "service_windows.inject.h"

using testing::_;
using testing::AnyNumber;
using testing::DoAll;
using testing::HasSubstr;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

namespace
{

extern "C"
{
    static int dummy_on_run(void *user_data)
    {
        (void)user_data;
        return 0;
    }
}

cplat_service_definition make_def()
{
    cplat_service_definition def = {};
    def.name = "test-win-svc";
    def.display_name = "Test Windows Service";
    def.description = "Test Windows Description";
    def.on_run = dummy_on_run;
    return def;
}

} // namespace

#endif /* PLATFORM_WINDOWS */

#endif /* SERVICE_WINDOWS_TEST_SUPPORT_H */
