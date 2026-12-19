#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_pinned_prompt_readline_with_initial_at(cplat_pinned_prompt *screen, cplat_line_buffer *line,
                                                               const char *prompt_str, const char *initial_text,
                                                               const char *file, int source_line)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_pinned_prompt_readline_with_initial_at)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_pinned_prompt_readline_with_initial_at"));

    return real_fn(screen, line, prompt_str, initial_text, file, source_line);
}

MOCK_WEAK_IMPL(int, cplat_pinned_prompt_readline_with_initial_at, cplat_pinned_prompt *screen, cplat_line_buffer *line, const char *prompt_str, const char *initial_text, const char *file, int source_line)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_pinned_prompt_readline_with_initial_at(screen, line, prompt_str,
                                                                             initial_text, file, source_line);
    }
    else
    {
        mock_ret = delegate_real_cplat_pinned_prompt_readline_with_initial_at(screen, line, prompt_str,
                                                                              initial_text, file, source_line);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s \"%s\" \"%s\"", __func__, prompt_str != nullptr ? prompt_str : "",
               initial_text != nullptr ? initial_text : "");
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
