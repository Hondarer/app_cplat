#include <testfw.h>
#include <mock_cplat.h>
extern "C"
{
#include "bench_case.h"
}

// 読み取り終了処理だけを検証するため、書き込み用の依存関数を fake として定義する。
extern "C" void bench_fill_record(size_t, bench_record *)
{
    ADD_FAILURE() << "unexpected record write";
}

// stdio の測定終了時のクローズ失敗を測定成功としないことの確認
TEST(benchStdioTest, stdio_close_failure_is_measurement_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock;
    bench_context context = {};
    context.path = "test.bin";
    bench_case job = {};
    job.api = BENCH_API_STDIO_REC;
    job.pattern = BENCH_PATTERN_SEQ_READ;
    FILE *stream = reinterpret_cast<FILE *>(uintptr_t{1});

    // Pre-Assert
    EXPECT_CALL(mock, cplat_fopen(_, _, _))
        .WillOnce(Return(stream)); // [Pre-Assert確認_正常系] - cplat_fopen() が 1 回呼び出されること。
                                   // [Pre-Assert手順] - cplat_fopen() からセンチネルのストリームを返す。
    EXPECT_CALL(mock, cplat_fclose(stream, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - センチネルのストリームを指定した cplat_fclose() が 1 回呼び出されること。
                                 // [Pre-Assert手順] - cplat_fclose() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int result = bench_stdio_iterate(&context, &job); // [手順] - bench_stdio_iterate() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - bench_stdio_iterate() の戻り値が -1 であること。
}
