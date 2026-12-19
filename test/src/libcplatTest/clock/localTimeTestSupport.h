#ifndef LOCAL_TIME_TEST_SUPPORT_H
#define LOCAL_TIME_TEST_SUPPORT_H

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/local_time.h>
#include <cplat/crt/stdlib.h>
#include <cplat/clock/utc_time.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

static char g_local_time_saved_timezone[4096] = {};
static int g_local_time_had_timezone = 0;

#if defined(PLATFORM_LINUX)
static void set_local_time_test_timezone(const char *value)
{
    ASSERT_EQ(CPLAT_OK, cplat_setenv("TZ", value, 1, nullptr));
}
#endif /* PLATFORM_LINUX */

class LocalTimeTestBase : public Test
{
  protected:
    void SetUp() override
    {
        int exists = 0;
        ASSERT_EQ(CPLAT_OK, cplat_getenv("TZ", g_local_time_saved_timezone, sizeof(g_local_time_saved_timezone),
                                         &exists, nullptr));
        g_local_time_had_timezone = exists;
    }

    void TearDown() override
    {
        if (g_local_time_had_timezone != 0)
        {
            (void)cplat_setenv("TZ", g_local_time_saved_timezone, 1, nullptr);
        }
        else
        {
            (void)cplat_unsetenv("TZ", nullptr);
        }
    }
};

#endif /* LOCAL_TIME_TEST_SUPPORT_H */
