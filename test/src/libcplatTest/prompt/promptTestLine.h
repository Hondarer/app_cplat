#ifndef PROMPT_TEST_LINE_H
#define PROMPT_TEST_LINE_H

#include <testfw.h>
#include <mock_cplat.h>
#include <cstring>
#include <new>

// 失敗時に以前の内容が消えることも検証できるように、確保済みの領域を用意する。
struct PromptTestLine : cplat_line_buffer
{
    explicit PromptTestLine(size_t bytes, const char *initial = "")
    {
        cplat_line_buffer_init(this);

        if (bytes != 0U)
        {
            data = static_cast<char *>(delegate_real_cplat_malloc(bytes));
            if (data == nullptr)
            {
                throw std::bad_alloc();
            }

            capacity = bytes;
            length = std::strlen(initial);
            std::memcpy(data, initial, length + 1U);
        }
    }

    ~PromptTestLine()
    {
        cplat_line_buffer_dispose(this);
    }

    PromptTestLine(const PromptTestLine &) = delete;
    PromptTestLine &operator=(const PromptTestLine &) = delete;
};

inline auto returnPromptInput(const char *text)
{
    return [text](cplat_line_buffer *line, FILE *, size_t, cplat_error *) -> int
    {
        const size_t length = std::strlen(text);
        if (length >= line->capacity)
        {
            return CPLAT_ERR_LIMIT_EXCEEDED;
        }

        std::memcpy(line->data, text, length + 1U);
        line->length = length;
        return CPLAT_OK;
    };
}

#endif
