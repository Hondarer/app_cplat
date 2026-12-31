#include <cplat/base/platform.h>
#include <testfw.h>
#include <mock_trace.h>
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
#include <cstdlib>

// 公開の関数を、表から定義する。
//
// - delegate_real_<関数> は、共有ライブラリの実関数を呼ぶ。
// - <関数> は、mock が登録されていればメソッドを、なければ実関数を呼び、呼び出しを記録する。

#define MOCK_CPLAT_EXPAND(...) __VA_ARGS__

#define MOCK_CPLAT_REAL(name) reinterpret_cast<decltype(&name)>(resolveSharedSymbolOrExit(kLibCplatName, #name))

#define MOCK_CPLAT_RET(type, name, params, args) \
    type delegate_real_##name params \
    { \
        static const auto real_fn = MOCK_CPLAT_REAL(name); \
        return real_fn args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) args; \
        type mock_ret; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            mock_ret = mock_call->name args; \
        } \
        else \
        { \
            mock_ret = delegate_real_##name args; \
        } \
        trace.finish(mock_ret); \
        return mock_ret; \
    }

#define MOCK_CPLAT_VOID(type, name, params, args) \
    type delegate_real_##name params \
    { \
        static const auto real_fn = MOCK_CPLAT_REAL(name); \
        real_fn args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) args; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            mock_call->name args; \
        } \
        else \
        { \
            delegate_real_##name args; \
        } \
        trace.finish(); \
    }

// 戻らない関数は、呼び出す前に記録する。
// 公開ヘッダーが戻らない関数として宣言しているため、mock から戻った場合も終了する。
#define MOCK_CPLAT_NORETURN(type, name, params, args) \
    type delegate_real_##name params \
    { \
        static const auto real_fn = MOCK_CPLAT_REAL(name); \
        real_fn args; \
    } \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        testfw::MockTraceFunction(#name) args.finish(); \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            mock_call->name args; \
        } \
        else \
        { \
            delegate_real_##name args; \
        } \
        abort(); \
    }

#include <mock_cplat_api_table.h>

// 内部の関数を、表から定義する。
// 共有ライブラリから公開していないため、mock が登録されていなければ、表に書いた値を返す。

#define MOCK_CPLAT_INTERNAL_RET(type, name, params, args, default_value) \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) args; \
        type mock_ret = default_value; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            mock_ret = mock_call->name args; \
        } \
        trace.finish(mock_ret); \
        return mock_ret; \
    }

#define MOCK_CPLAT_INTERNAL_VOID(type, name, params, args) \
    MOCK_WEAK_IMPL(type, name, MOCK_CPLAT_EXPAND params) \
    { \
        const testfw::MockTrace trace = testfw::MockTraceFunction(#name) args; \
        if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call) \
        { \
            mock_call->name args; \
        } \
        trace.finish(); \
    }

#include <mock_cplat_internal_api_table.h>
