#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_line_strip_comment(char *line)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_line_strip_comment)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_line_strip_comment"));

    return real_fn(line);
}

MOCK_WEAK_IMPL(int, cplat_line_strip_comment, char *line)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_line_strip_comment(line);
    }
    else
    {
        mock_ret = delegate_real_cplat_line_strip_comment(line);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p", __func__, (const void *)line);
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
