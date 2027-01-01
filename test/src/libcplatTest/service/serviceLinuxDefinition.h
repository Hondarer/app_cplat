#ifndef SERVICE_LINUX_DEFINITION_H
#define SERVICE_LINUX_DEFINITION_H

#include <cplat/service/service.h>

namespace
{

int g_on_start_called = 0;
int g_on_run_called = 0;

extern "C"
{
    static int dummy_on_start(void *user_data)
    {
        (void)user_data;
        g_on_start_called++;

        return 0;
    }

    static int dummy_on_run(void *user_data)
    {
        (void)user_data;
        g_on_run_called++;

        return 0;
    }

    static void dummy_on_reload(void *user_data)
    {
        (void)user_data;
    }
}

cplat_service_definition make_def(bool with_reload = true)
{
    cplat_service_definition def = {};
    def.name = "my-service";
    def.display_name = "My Service";
    def.description = "My Service Description";
    def.on_start = dummy_on_start;
    def.on_run = dummy_on_run;
    def.on_stop = nullptr;
    def.on_event = nullptr;
    def.on_reload = with_reload ? dummy_on_reload : nullptr;
    def.tracer = nullptr;

    return def;
}

} // namespace

#endif /* SERVICE_LINUX_DEFINITION_H */
