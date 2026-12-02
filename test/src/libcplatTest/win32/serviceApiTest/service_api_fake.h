#ifndef CPLAT_SERVICE_API_TEST_FAKE_H
#define CPLAT_SERVICE_API_TEST_FAKE_H
#include <cplat/base/windows_sdk.h>
#ifdef __cplusplus
extern "C"
{
#endif
#include <cplat/win32/win32.h>
#ifdef __cplusplus
}
#endif
#if defined(PLATFORM_WINDOWS)
    #ifdef __cplusplus
extern "C"
{
    #endif
    BOOL fake_StartServiceCtrlDispatcherW(const SERVICE_TABLE_ENTRYW *table);
    #ifdef __cplusplus
}
    #endif
    #define StartServiceCtrlDispatcherW fake_StartServiceCtrlDispatcherW
#endif /* PLATFORM_WINDOWS */
#endif /* CPLAT_SERVICE_API_TEST_FAKE_H */
