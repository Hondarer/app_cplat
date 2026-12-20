#ifndef PINNED_PROMPT_TEST_SUPPORT_H
#define PINNED_PROMPT_TEST_SUPPORT_H

#include <testfw.h>
#include <cplat/base/platform.h>
#include <mock_cplat.h>
#include <mock_stdio.h>
#include <cplat/base/result.h>
#include <cplat/prompt/pinned_prompt.h>
#include <cplat/prompt/prompt_platform.h>

#include "pinned_prompt.inject.h"

#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

using testing::_;
using testing::DoAll;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::ReturnArg;
using testing::SaveArg;
using testing::SetArgPointee;
using testing::SetArrayArgument;

/**
 *  @brief          pinnedPromptTest 専用の prompt_platform_* mock 状態管理です。
 *
 *  prompt_platform.c / prompt_linux.c / prompt_windows.c は各専用テストが直接試験するため、
 *  pinnedPromptTest では mock_cplat の弱リンク内部関数 mock に ON_CALL を設定して端末依存を置き換えます。
 *
 *  保持する状態:
 *  - is_tty: prompt_platform_is_tty() の戻り値
 *  - cols, rows: prompt_platform_get_size() が返す寸法
 *  - enter_result, leave_result: raw モード移行・復元の戻り値
 *  - init_result: prompt_platform_init_cancelable() の戻り値
 *  - input_results, input_offset: read_char / read_char_nb が順に返す入力列
 *  - read_char_nb_timeout_at: 指定した read_char_nb 呼び出し回数 (1 始まり) で TIMEOUT を返す (0 で無効)
 *  - canceled_contexts: stop_input() が呼ばれた prompt_platform_context の集合 (mutex で保護)
 *  - read_line_handler: 非 TTY 行入力の差し替え手順 (未設定時は CPLAT_ERR_EOF)
 *
 *  初期化条件:
 *  - 各テスト ケースで本クラスの新しいインスタンスを生成します。
 *  - コンストラクターで上記すべての状態を既定値 (is_tty=0, cols=80, rows=24, enter_result=0,
 *    leave_result=0, init_result=0, 入力列空, 取消集合空, read_line は EOF) に初期化し、
 *    NiceMock<Mock_cplat> の ON_CALL へ接続します。
 *  - テスト内で cplat_realloc() 等へ追加の EXPECT_CALL を設定する場合は mock() を使います。
 *    (_mock_cplat は単一スロットのため、同一テスト内で別の Mock_cplat を重ねて生成しません)
 */
class PinnedPromptPlatformMock
{
  public:
    using ReadLineHandler = std::function<int(prompt_platform_context *, cplat_line_buffer *, size_t)>;

    PinnedPromptPlatformMock()
    {
        reset();
        bind_defaults();
    }

    NiceMock<Mock_cplat> &mock()
    {
        return mock_cplat_;
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        is_tty_ = 0;
        cols_ = 80;
        rows_ = 24;
        enter_result_ = 0;
        leave_result_ = 0;
        init_result_ = 0;
        input_results_.clear();
        input_offset_ = 0U;
        read_char_nb_calls_ = 0U;
        read_char_nb_timeout_at_ = 0U;
        canceled_contexts_.clear();
        read_line_handler_ = nullptr;
    }

    void set_is_tty(int is_tty)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        is_tty_ = is_tty;
    }

    void set_size(int cols, int rows)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cols_ = cols;
        rows_ = rows;
    }

    void set_raw_results(int enter_result, int leave_result)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        enter_result_ = enter_result;
        leave_result_ = leave_result;
    }

    void set_init_result(int init_result)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        init_result_ = init_result;
    }

    void set_input_results(const int *results, size_t count)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (results == nullptr || count == 0U)
        {
            input_results_.clear();
        }
        else
        {
            input_results_.assign(results, results + count);
        }
        input_offset_ = 0U;
        read_char_nb_calls_ = 0U;
    }

    void set_input_results(const std::vector<int> &results)
    {
        set_input_results(results.data(), results.size());
    }

    void set_input_bytes(const std::string &bytes)
    {
        std::vector<int> values;
        values.reserve(bytes.size());
        for (char ch : bytes)
        {
            values.push_back(static_cast<int>(static_cast<unsigned char>(ch)));
        }
        set_input_results(values);
    }

    void set_input_bytes(const unsigned char *bytes, size_t count)
    {
        std::vector<int> values;
        values.reserve(count);
        for (size_t i = 0U; i < count; ++i)
        {
            values.push_back(static_cast<int>(bytes[i]));
        }
        set_input_results(values);
    }

    void clear_input()
    {
        set_input_results(nullptr, 0U);
    }

    void set_read_char_nb_timeout_at(size_t call_index_1_based)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        read_char_nb_timeout_at_ = call_index_1_based;
    }

    void set_read_line_handler(ReadLineHandler handler)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        read_line_handler_ = std::move(handler);
    }

    void set_read_line_result(int result, const std::string &text = std::string())
    {
        auto state = std::make_shared<std::pair<std::string, int>>(text, result);
        set_read_line_handler(
            [state](prompt_platform_context *, cplat_line_buffer *line, size_t max_size) -> int
            {
                if (line == nullptr || max_size < 2U)
                {
                    return CPLAT_ERR_INVALID_ARGUMENT;
                }
                if (state->second != CPLAT_OK)
                {
                    return state->second;
                }
                if (state->first.size() + 1U > max_size)
                {
                    return CPLAT_ERR_LIMIT_EXCEEDED;
                }
                if (line->data == nullptr || line->size < state->first.size() + 1U)
                {
                    char *grown = static_cast<char *>(cplat_realloc(line->data, state->first.size() + 1U, 1U));
                    if (grown == nullptr)
                    {
                        return CPLAT_ERR_OUT_OF_MEMORY;
                    }
                    line->data = grown;
                    line->size = state->first.size() + 1U;
                }
                if (!state->first.empty())
                {
                    std::memcpy(line->data, state->first.data(), state->first.size());
                }
                line->data[state->first.size()] = '\0';
                line->len = state->first.size();
                return CPLAT_OK;
            });
    }

    void set_read_line_sequence(const std::vector<std::pair<int, std::string>> &responses)
    {
        auto index = std::make_shared<size_t>(0U);
        set_read_line_handler(
            [responses, index](prompt_platform_context *, cplat_line_buffer *line, size_t max_size) -> int
            {
                if (line == nullptr || max_size < 2U)
                {
                    return CPLAT_ERR_INVALID_ARGUMENT;
                }
                if (*index >= responses.size())
                {
                    return CPLAT_ERR_EOF;
                }
                const auto &item = responses[*index];
                (*index)++;
                if (item.first != CPLAT_OK)
                {
                    return item.first;
                }
                if (item.second.size() + 1U > max_size)
                {
                    return CPLAT_ERR_LIMIT_EXCEEDED;
                }
                if (line->data == nullptr || line->size < item.second.size() + 1U)
                {
                    char *grown = static_cast<char *>(cplat_realloc(line->data, item.second.size() + 1U, 1U));
                    if (grown == nullptr)
                    {
                        return CPLAT_ERR_OUT_OF_MEMORY;
                    }
                    line->data = grown;
                    line->size = item.second.size() + 1U;
                }
                if (!item.second.empty())
                {
                    std::memcpy(line->data, item.second.data(), item.second.size());
                }
                line->data[item.second.size()] = '\0';
                line->len = item.second.size();
                return CPLAT_OK;
            });
    }

    void clear_canceled(const prompt_platform_context *context)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        canceled_contexts_.erase(context);
    }

  private:
    int next_char_locked()
    {
        if (input_offset_ >= input_results_.size())
        {
            return PROMPT_PLATFORM_EOF;
        }
        return input_results_[input_offset_++];
    }

    void bind_defaults()
    {
        ON_CALL(mock_cplat_, prompt_platform_is_tty())
            .WillByDefault(Invoke(
                [this]() -> int
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    return is_tty_;
                }));
        ON_CALL(mock_cplat_, prompt_platform_get_size(_, _))
            .WillByDefault(Invoke(
                [this](int *cols_out, int *rows_out)
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (cols_out != nullptr)
                    {
                        *cols_out = cols_;
                    }
                    if (rows_out != nullptr)
                    {
                        *rows_out = rows_;
                    }
                }));
        ON_CALL(mock_cplat_, prompt_platform_enter_raw(_))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *context) -> int
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (enter_result_ == 0 && context != nullptr)
                    {
                        context->raw_active = 1;
                    }
                    return enter_result_;
                }));
        ON_CALL(mock_cplat_, prompt_platform_leave_raw(_))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *context) -> int
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (leave_result_ == 0 && context != nullptr)
                    {
                        context->raw_active = 0;
                    }
                    return leave_result_;
                }));
        ON_CALL(mock_cplat_, prompt_platform_read_char(_))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *context) -> int
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (context != nullptr && canceled_contexts_.count(context) != 0U)
                    {
                        return PROMPT_PLATFORM_CANCELED;
                    }
                    return next_char_locked();
                }));
        ON_CALL(mock_cplat_, prompt_platform_read_char_nb(_))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *context) -> int
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (context != nullptr && canceled_contexts_.count(context) != 0U)
                    {
                        return PROMPT_PLATFORM_CANCELED;
                    }
                    read_char_nb_calls_++;
                    if (read_char_nb_timeout_at_ != 0U && read_char_nb_calls_ == read_char_nb_timeout_at_)
                    {
                        return PROMPT_PLATFORM_TIMEOUT;
                    }
                    return next_char_locked();
                }));
        ON_CALL(mock_cplat_, prompt_platform_init_cancelable(_))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *) -> int
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    return init_result_;
                }));
        ON_CALL(mock_cplat_, prompt_platform_dispose(_))
            .WillByDefault(Invoke([](prompt_platform_context *) {}));
        ON_CALL(mock_cplat_, prompt_platform_stop_input(_))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *context) -> int
                {
                    if (context == nullptr)
                    {
                        return CPLAT_ERR_INVALID_ARGUMENT;
                    }
                    std::lock_guard<std::mutex> lock(mutex_);
                    canceled_contexts_.insert(context);
                    return CPLAT_OK;
                }));
        ON_CALL(mock_cplat_, prompt_platform_is_input_canceled(_))
            .WillByDefault(Invoke(
                [this](const prompt_platform_context *context) -> int
                {
                    if (context == nullptr)
                    {
                        return 0;
                    }
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (canceled_contexts_.count(context) != 0U)
                    {
                        return 1;
                    }
                    return 0;
                }));
        ON_CALL(mock_cplat_, prompt_platform_read_line(_, _, _))
            .WillByDefault(Invoke(
                [this](prompt_platform_context *context, cplat_line_buffer *line, size_t max_size) -> int
                {
                    ReadLineHandler handler;
                    {
                        std::lock_guard<std::mutex> lock(mutex_);
                        if (context != nullptr && canceled_contexts_.count(context) != 0U)
                        {
                            return CPLAT_ERR_CANCELED;
                        }
                        handler = read_line_handler_;
                    }
                    if (!handler)
                    {
                        return CPLAT_ERR_EOF;
                    }
                    return handler(context, line, max_size);
                }));
    }

    NiceMock<Mock_cplat> mock_cplat_;
    std::mutex mutex_;
    int is_tty_ = 0;
    int cols_ = 80;
    int rows_ = 24;
    int enter_result_ = 0;
    int leave_result_ = 0;
    int init_result_ = 0;
    std::vector<int> input_results_;
    size_t input_offset_ = 0U;
    size_t read_char_nb_calls_ = 0U;
    size_t read_char_nb_timeout_at_ = 0U;
    std::set<const prompt_platform_context *> canceled_contexts_;
    ReadLineHandler read_line_handler_;
};

inline void pinned_completion(const char *line, size_t cursor, cplat_prompt_completions *candidates, void *user_data)
{
    auto *calls = static_cast<int *>(user_data);
    (*calls)++;
    if (std::string(line) == "s")
    {
        (void)cplat_prompt_completions_add(candidates, 0U, "src/");
    }
    else if (std::string(line) == "src/")
    {
        (void)cplat_prompt_completions_add(candidates, cursor, "file ");
    }
}

#endif /* PINNED_PROMPT_TEST_SUPPORT_H */
