#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

BOOL delegate_real_GetVolumePathNameU(const char *lpszFileName, char *lpszVolumePathName, DWORD cchBufferLength)
{
    static auto real_fn =
        reinterpret_cast<decltype(&GetVolumePathNameU)>(resolveSharedSymbolOrExit(kLibCplatName, "GetVolumePathNameU"));

    return real_fn(lpszFileName, lpszVolumePathName, cchBufferLength);
}

MOCK_WEAK_IMPL(BOOL, GetVolumePathNameU, const char *lpszFileName, char *lpszVolumePathName, DWORD cchBufferLength)
{
    BOOL mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->GetVolumePathNameU(lpszFileName, lpszVolumePathName, cchBufferLength);
    }
    else
    {
        mock_ret = delegate_real_GetVolumePathNameU(lpszFileName, lpszVolumePathName, cchBufferLength);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %s, 0x%p, %lu", __func__, (lpszFileName != nullptr) ? lpszFileName : "(null)",
               (void *)lpszVolumePathName, cchBufferLength);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %d\n", mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}

#endif /* PLATFORM_WINDOWS */
