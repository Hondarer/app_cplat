#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include <cplat/trace/tracer.h>
#include <cplat/trace/trace_file.h>
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdint>

#include <cplat/trace/tracer_internal.h>
#include "traceSyncMock.h"

#if defined(PLATFORM_LINUX)
    #include <syslog.h>
#endif

using testing::_;
using testing::AtLeast;
using testing::HasSubstr;
using testing::MatchesRegex;
using testing::NiceMock;
using testing::NotNull;
using testing::Return;
using testing::StrEq;

// 16 進トレースのマクロが副作用のあるメッセージ引数を 1 回だけ評価することの確認
TEST(tracerResidualTest, hex_macro_evaluates_message_once)
{
    // Arrange
    int evaluations = 0;
    const unsigned char data = 1;
    auto message = [&]()
    {
        ++evaluations;
        return "message";
    };

    // Pre-Assert

    // Act
    int result = cplat_tracer_write_hex(nullptr, CPLAT_TRACE_LEVEL_INFO, nullptr, &data, sizeof(data),
                                        message()); // [手順] - 副作用のあるメッセージを渡す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - NULL tracer の出力省略が成功すること。
    EXPECT_EQ(1, evaluations);   // [確認_正常系] - メッセージ式の評価が 1 回であること。
}
