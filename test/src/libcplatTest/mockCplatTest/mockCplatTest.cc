#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/account/account_internal.h>
#include <cplat/console/console_internal.h>
#include <cplat/crt/file_id_internal.h>
#include <cplat/prompt/prompt_platform.h>
#include <cplat/regex/regex_utf8.h>
#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/security_windows.h>
#elif defined(PLATFORM_LINUX)
    #include <cplat/crt/owner_only_file_linux.h>
#endif /* PLATFORM_ */

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// mock_cplat の API の表に書いた全関数について、既定の動作と、差し替えた動作を確かめる。
//
// 実関数には、プロセスを終了する関数や、不正な引数を受け付けない関数がある。
// このため、共有ライブラリからシンボルを取得する処理を、このファイルの定義に置き換え、
// 同じ型の記録用の関数を返す。表の名前と型が実際の共有ライブラリと一致することは、exportTest が確かめる。

namespace
{

// 表の関数の番号。
enum function_id
{
#define MOCK_CPLAT_RET(type, name, params, args) ID_##name,
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET
#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) ID_##name,
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC
    INTERNAL_START, // これより後は、共有ライブラリの関数を呼ばない内部の関数。
#define MOCK_CPLAT_INTERNAL_RET(type, name, params, args, default_value) ID_##name,
#define MOCK_CPLAT_INTERNAL_VOID(type, name, params, args)               ID_##name,
#include <mock_cplat_internal_api_table.h>
#undef MOCK_CPLAT_INTERNAL_VOID
#undef MOCK_CPLAT_INTERNAL_RET
    FUNCTION_COUNT
};

// 記録用の関数が返す値。どちらの関数の戻り値が返ったかを区別する。
constexpr int REAL_VALUE = 1;
constexpr int OVERRIDE_VALUE = 2;

// 実関数の代わりの関数と、差し替えた動作が呼ばれた順の、関数の番号。
std::vector<int> real_calls;
std::vector<int> override_calls;

// 数値、列挙型、ポインターは number から作り、構造体は既定値にする。
template <typename T> T make_value([[maybe_unused]] const int number)
{
    if constexpr (std::is_pointer_v<T>)
    {
        return reinterpret_cast<T>(static_cast<std::uintptr_t>(number));
    }
    else if constexpr (std::is_scalar_v<T>)
    {
        return static_cast<T>(number);
    }
    else
    {
        return T{};
    }
}

// 呼ばれたことを calls に記録し、number から作った値を返す関数。
template <std::vector<int> &calls, int id, int number, typename Function> struct recorder;

template <std::vector<int> &calls, int id, int number, typename R, typename... Arguments>
struct recorder<calls, id, number, R(CPLAT_API *)(Arguments...)>
{
    static R CPLAT_API call(Arguments...)
    {
        calls.push_back(id);

        if constexpr (!std::is_void_v<R>)
        {
            return make_value<R>(number);
        }
    }
};

template <std::vector<int> &calls, int id, int number, typename R, typename... Arguments>
struct recorder<calls, id, number, R(CPLAT_API *)(Arguments..., ...)>
{
    static R CPLAT_API call(Arguments..., ...)
    {
        calls.push_back(id);

        return make_value<R>(number);
    }
};

// 既定値で初期化した引数。参照を受け取る関数にも渡せるよう、静的記憶域に置く。
template <typename Argument> std::decay_t<Argument> &default_argument()
{
    static std::decay_t<Argument> value{};

    return value;
}

// 戻り値が number から作った値と一致するかを返す。構造体は比べずに true を返す。
template <typename R> bool is_value_of([[maybe_unused]] const R &actual, [[maybe_unused]] const int number)
{
    if constexpr (std::is_scalar_v<R>)
    {
        return actual == make_value<R>(number);
    }
    else
    {
        return true;
    }
}

// 既定値の引数で関数を呼び、戻り値が number から作った値と一致するかを返す。戻り値がなければ true を返す。
template <typename R, typename... Arguments>
bool call_function(R(CPLAT_API *function)(Arguments...), [[maybe_unused]] const int number)
{
    if constexpr (std::is_void_v<R>)
    {
        function(default_argument<Arguments>()...);
        return true;
    }
    else
    {
        return is_value_of<R>(function(default_argument<Arguments>()...), number);
    }
}

template <typename R, typename... Arguments>
bool call_function(R(CPLAT_API *function)(Arguments..., ...), const int number)
{
    return is_value_of<R>(function(default_argument<Arguments>()...), number);
}

// 表の 1 行。
struct function_case
{
    const char *name;
    int id;
    int default_number;                     // 既定の動作で返る値。
    bool (*call)(int number);               // 関数を呼び、戻り値が number から作った値かを返す。
    void (*set_override)(Mock_cplat &mock); // 記録用の関数に差し替える。
};

#define FUNCTION_CASE(type, name, params, default_number) \
    {#name, ID_##name, default_number, [](int number) { return call_function(&name, number); }, \
     [](Mock_cplat &mock) \
     { \
         ON_CALL(mock, name) \
             .WillByDefault(recorder<override_calls, ID_##name, OVERRIDE_VALUE, type(CPLAT_API *) params>::call); \
     }},

// 戻らない cplat_abort_at() は、個別に確かめる。
const function_case FUNCTION_CASES[] = {
#define MOCK_CPLAT_RET(type, name, params, args) FUNCTION_CASE(type, name, params, REAL_VALUE)
#define MOCK_CPLAT_VOID                          MOCK_CPLAT_RET
#define MOCK_CPLAT_NORETURN(type, name, params, args)
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_NORETURN
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET
#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) FUNCTION_CASE(type, name, mock_params, REAL_VALUE)
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC
#define MOCK_CPLAT_INTERNAL_RET(type, name, params, args, default_value) \
    FUNCTION_CASE(type, name, params, static_cast<int>(default_value))
#define MOCK_CPLAT_INTERNAL_VOID(type, name, params, args) FUNCTION_CASE(type, name, params, 0)
#include <mock_cplat_internal_api_table.h>
#undef MOCK_CPLAT_INTERNAL_VOID
#undef MOCK_CPLAT_INTERNAL_RET
};

// 名前の異なる実関数へ委譲する関数。mock を登録していない場合と、登録した場合の両方に当てはまる。
const std::map<int, int> FORWARDED_IDS = {
    {ID_cplat_path_concat_n, ID_cplat_vpath_concat_n},
    {ID_cplat_path_join_n, ID_cplat_vpath_join_n},
    {ID_cplat_sscanf, ID_cplat_vsscanf},
    {ID_cplat_string_catalog_format, ID_cplat_string_catalog_vformat},
    {ID_cplat_string_catalog_filter_slot_format, ID_cplat_string_catalog_filter_slot_vformat},
    {ID_cplat_pinned_prompt_readline_fmt_at, ID_cplat_pinned_prompt_readline_at},
    {ID_cplat_prompt_readline_fmt_at, ID_cplat_prompt_readline_at},
};

// メソッドが展開した後の文字列を受け取るため、mock を登録した場合だけ、可変長引数の実関数へ委譲する関数。
const std::map<int, int> EXPANDED_IDS = {
    {ID_cplat_vopen_fmt, ID_cplat_open_fmt},     {ID_cplat_vsnprintf, ID_cplat_snprintf},
    {ID_cplat_vfprintf, ID_cplat_fprintf},       {ID_cplat_vfopen_fmt, ID_cplat_fopen_fmt},
    {ID_cplat_vremove_fmt, ID_cplat_remove_fmt}, {ID_cplat_vstat_fmt, ID_cplat_stat_fmt},
    {ID_cplat_vmkdir_fmt, ID_cplat_mkdir_fmt},   {ID_cplat_vaccess_fmt, ID_cplat_access_fmt},
};

// 既定の動作で呼ばれる実関数の番号を返す。
std::vector<int> expected_real_calls(const function_case &item, const bool is_mock_registered)
{
    if (item.id > INTERNAL_START)
    {
        return {};
    }

    const auto forwarded = FORWARDED_IDS.find(item.id);
    if (forwarded != FORWARDED_IDS.end())
    {
        return {forwarded->second};
    }

    const auto expanded = EXPANDED_IDS.find(item.id);
    if (is_mock_registered && expanded != EXPANDED_IDS.end())
    {
        return {expanded->second};
    }

    return {item.id};
}

void call_abort_at()
{
    cplat_abort_at(CPLAT_ABORT_KIND_ASSERTION_FAILED, "message", "sample.c", 42, "sample_function");
}

// cplat_abort_at() の実関数の代わりの関数。呼び出し元の関数名を標準エラー出力へ出して戻る。
void CPLAT_API print_real_abort_at(cplat_abort_kind, const char *, const char *, int, const char *function)
{
    std::fprintf(stderr, "real called from %s\n", function);
}

// cplat_abort_at() の差し替えた動作。呼び出し元の関数名を標準エラー出力へ出して戻る。
void print_override_abort_at(cplat_abort_kind, const char *, const char *, int, const char *function)
{
    std::fprintf(stderr, "override called from %s\n", function);
}

// 実関数の代わりに返す、記録用の関数の一覧。
const std::map<std::string, void *> &real_functions()
{
    static const std::map<std::string, void *> functions = {
#define REAL_FUNCTION(type, name, params) \
    {#name, reinterpret_cast<void *>(recorder<real_calls, ID_##name, REAL_VALUE, type(CPLAT_API *) params>::call)},
#define MOCK_CPLAT_RET(type, name, params, args)      REAL_FUNCTION(type, name, params)
#define MOCK_CPLAT_VOID                               MOCK_CPLAT_RET
#define MOCK_CPLAT_NORETURN(type, name, params, args) {#name, reinterpret_cast<void *>(print_real_abort_at)},
#include <mock_cplat_api_table.h>
#undef MOCK_CPLAT_NORETURN
#undef MOCK_CPLAT_VOID
#undef MOCK_CPLAT_RET
#define MOCK_CPLAT_VARIADIC(type, name, params, mock_params) REAL_FUNCTION(type, name, params)
#include <mock_cplat_variadic_api_table.h>
#undef MOCK_CPLAT_VARIADIC
#undef REAL_FUNCTION
    };

    return functions;
}

} // namespace

// testfw の定義の代わりに、記録用の関数を返す。testfw の定義は、ほかから参照されないためリンクされない。
namespace testing
{

SharedSymbolResult tryResolveSharedSymbol(const std::string &lib_name, const std::string &symbol_name)
{
    SharedSymbolResult result;
    const auto function = real_functions().find(symbol_name);

    if (lib_name == kLibCplatName && function != real_functions().end())
    {
        result.symbol = function->second;
    }

    return result;
}

void *resolveSharedSymbolOrExit(const std::string &lib_name, const std::string &symbol_name)
{
    const SharedSymbolResult result = tryResolveSharedSymbol(lib_name, symbol_name);

    if (result.symbol == nullptr)
    {
        std::fprintf(stderr, "unexpected symbol: %s!%s\n", lib_name.c_str(), symbol_name.c_str());
        std::exit(EXIT_FAILURE);
    }

    return result.symbol;
}

} // namespace testing

class mockCplatTest : public Test
{
  protected:
    // [サブ手順 名前=mockCplatTest.SetUp]
    void SetUp() override
    {
        resetTraceLevel();
        real_calls.clear();     // [状態] - 実関数の代わりの関数の呼び出しの記録を空にする。
        override_calls.clear(); // [状態] - 差し替えた動作の呼び出しの記録を空にする。
    }
    // [サブ手順終了]

    void TearDown() override
    {
        resetTraceLevel();
    }
};

// mock を登録していない場合に、表の全関数が実関数へ委譲することの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, every_function_delegates_without_mock)
{
    // Arrange

    // Pre-Assert

    for (const function_case &item : FUNCTION_CASES)
    {
        SCOPED_TRACE(item.name);
        real_calls.clear();

        // Act
        bool is_default_value = item.call(item.default_number); // [手順] - 表の関数を 1 個呼び出す。

        // Assert
        EXPECT_TRUE(is_default_value); // [確認_正常系] - 実関数の戻り値、または内部の関数の既定の値が返ること。

        // [確認_正常系] - 対応する実関数だけが 1 回呼ばれること。
        EXPECT_EQ(expected_real_calls(item, false), real_calls);
    }
}

// mock の既定の動作で、表の全関数が実関数へ委譲することの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, every_function_delegates_with_default_action)
{
    // Arrange
    NiceMock<Mock_cplat> mock; // [状態] - 既定動作の mock を登録する。

    // Pre-Assert

    for (const function_case &item : FUNCTION_CASES)
    {
        SCOPED_TRACE(item.name);
        real_calls.clear();

        // Act
        bool is_default_value = item.call(item.default_number); // [手順] - 表の関数を 1 個呼び出す。

        // Assert
        EXPECT_TRUE(is_default_value); // [確認_正常系] - 実関数の戻り値、または内部の関数の既定の値が返ること。

        // [確認_正常系] - 対応する実関数だけが 1 回呼ばれること。
        EXPECT_EQ(expected_real_calls(item, true), real_calls);
    }
}

// 表の全関数で、差し替えた動作が使われることの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, every_function_uses_overridden_action)
{
    // Arrange
    NiceMock<Mock_cplat> mock;

    for (const function_case &item : FUNCTION_CASES)
    {
        item.set_override(mock); // [状態] - 表の全関数を、記録用の関数に差し替える。
    }

    // Pre-Assert

    for (const function_case &item : FUNCTION_CASES)
    {
        SCOPED_TRACE(item.name);
        override_calls.clear();

        // Act
        bool is_override_value = item.call(OVERRIDE_VALUE); // [手順] - 表の関数を 1 個呼び出す。

        // Assert
        EXPECT_TRUE(is_override_value);                       // [確認_正常系] - 差し替えた関数の戻り値が返ること。
        EXPECT_EQ(std::vector<int>{item.id}, override_calls); // [確認_正常系] - 差し替えた関数だけが 1 回呼ばれること。
        EXPECT_TRUE(real_calls.empty());                      // [確認_正常系] - 実関数が呼ばれないこと。
    }
}

// 表の全関数の呼び出しを、関数名で始まる 1 行で記録することの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, every_function_is_recorded_by_name)
{
    // Arrange

    // Pre-Assert

    for (const function_case &item : FUNCTION_CASES)
    {
        SCOPED_TRACE(item.name);
        resetTraceLevel();
        setTraceLevel(item.name, TRACE_INFO); // [状態] - 呼び出す関数だけを記録の対象にする。
        testing::internal::CaptureStdout();

        // Act
        (void)item.call(0);                                                 // [手順] - 表の関数を 1 個呼び出す。
        std::string actual_output = testing::internal::GetCapturedStdout(); // [手順] - 標準出力の内容を取得する。

        // Assert
        const std::string expected_start = std::string("  > ") + item.name;
        const std::size_t name_end = expected_start.size();
        EXPECT_EQ(expected_start, actual_output.substr(0, name_end)); // [確認_正常系] - 関数名を記録すること。

        // [確認_正常系] - 関数名の直後が、引数の前の空白、または行末であること。
        EXPECT_TRUE(actual_output.substr(name_end, 1) == " " || actual_output.substr(name_end, 1) == "\n");
        EXPECT_EQ(actual_output.size() - 1, actual_output.find('\n')); // [確認_正常系] - 1 行だけを記録すること。
    }
}

// 印を付けた文字列の中身を記録しないことの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, marked_text_is_recorded_as_address)
{
    // Arrange
    const char text[] = {'t', 'e', 'x', 't'}; // [状態] - 終端の NUL がない文字列を用意する。
    char destination[8] = {};
    std::ostringstream expected;
    expected << std::hex << "  > cplat_strncpy 0x" << reinterpret_cast<std::uintptr_t>(destination) << ", 8, 0x"
             << reinterpret_cast<std::uintptr_t>(text) << ", 4 -> 1\n";
    setTraceLevel("cplat_strncpy", TRACE_DETAIL); // [状態] - cplat_strncpy() の戻り値も記録の対象にする。
    testing::internal::CaptureStdout();

    // Pre-Assert

    // Act
    // [手順] - 長さを指定して cplat_strncpy() を呼び出し、標準出力の内容を取得する。
    (void)cplat_strncpy(destination, sizeof(destination), text, sizeof(text));
    std::string actual_output = testing::internal::GetCapturedStdout();

    // Assert
    EXPECT_EQ(expected.str(), actual_output); // [確認_正常系] - 印を付けた文字列は、アドレスだけを記録すること。
}

// 書式を受け取る関数が、組み立てた後の文字列を記録し、メソッドへ渡すことの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, formatted_text_is_passed_and_recorded)
{
    // Arrange
    NiceMock<Mock_cplat> mock;
    setTraceLevel("cplat_remove_fmt", TRACE_DETAIL); // [状態] - cplat_remove_fmt() の戻り値も記録の対象にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 書式を展開した file-7% を指定して、cplat_remove_fmt() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_remove_fmt() から CPLAT_OK を返す。
    EXPECT_CALL(mock, cplat_remove_fmt(nullptr, StrEq("file-7%"))).WillOnce(Return(CPLAT_OK));

    // Act
    testing::internal::CaptureStdout();
    int rc = cplat_remove_fmt(nullptr, "%s-%d%%", "file", 7);           // [手順] - 書式と引数を指定して呼び出す。
    std::string actual_output = testing::internal::GetCapturedStdout(); // [手順] - 標準出力の内容を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - cplat_remove_fmt() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - 展開した文字列を記録すること。
    EXPECT_EQ("  > cplat_remove_fmt 0x0, file-7% -> 0\n", actual_output);
}

// 戻らない関数が、実関数へ委譲し、実関数から戻った場合も終了することの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, abort_at_terminates_without_mock)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 記録用の関数へ委譲する条件で cplat_abort_at() を呼び出す。

    // Assert
    // [確認_異常系] - 記録用の関数が呼び出し元の関数名を出力した後に、プロセスが終了すること。
    EXPECT_DEATH(call_abort_at(), "real called from sample_function");
}

// 戻らない関数が、差し替えた動作を使い、差し替えた動作から戻った場合も終了することの確認
// [サブ手順参照 名前=mockCplatTest.SetUp]
TEST_F(mockCplatTest, abort_at_terminates_after_overridden_action)
{
    // Arrange
    NiceMock<Mock_cplat> mock;

    // [状態] - cplat_abort_at() を、呼び出し元の関数名を標準エラー出力へ出して戻る動作に差し替える。
    ON_CALL(mock, cplat_abort_at(_, _, _, _, _)).WillByDefault(print_override_abort_at);

    // Pre-Assert

    // Act
    // [手順] - 差し替えた動作で cplat_abort_at() を呼び出す。

    // Assert
    // [確認_異常系] - 差し替えた動作が呼び出し元の関数名を出力した後に、プロセスが終了すること。
    EXPECT_DEATH(call_abort_at(), "override called from sample_function");
}
