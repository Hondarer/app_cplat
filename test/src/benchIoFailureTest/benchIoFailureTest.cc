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
TEST(benchIoFailureTest, stdio_close_failure_is_measurement_failure)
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

// mmap の反復中の解放失敗を測定成功としないことの確認
TEST(benchIoFailureTest, mmap_iteration_detach_failure_is_measurement_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock;
    bench_context context = {};
    context.path = "test.bin";
    bench_case job = {};
    job.api = BENCH_API_MMAP_EACH;
    job.pattern = BENCH_PATTERN_SEQ_READ;
    cplat_mmap *map = reinterpret_cast<cplat_mmap *>(uintptr_t{1});
    bench_record record = {};

    // Pre-Assert
    EXPECT_CALL(mock, cplat_mmap_attach(_, _, _, _, _))
        .WillOnce(testing::DoAll(
            testing::SetArgPointee<3>(map),
            Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_mmap_attach() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_mmap_attach() から、出力引数にセンチネルの対応付けを設定して CPLAT_OK を返す。
    EXPECT_CALL(mock, cplat_mmap_get_address(map))
        .WillOnce(Return(
            &record)); // [Pre-Assert確認_正常系] - センチネルの対応付けを指定した cplat_mmap_get_address() が 1 回呼び出されること。
                       // [Pre-Assert手順] - cplat_mmap_get_address() から有効なレコードのアドレスを返す。
    EXPECT_CALL(mock, cplat_mmap_detach(map, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - センチネルの対応付けを指定した cplat_mmap_detach() が 1 回呼び出されること。
                                 // [Pre-Assert手順] - cplat_mmap_detach() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int result = bench_mmap_iterate(&context, &job); // [手順] - bench_mmap_iterate() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - bench_mmap_iterate() の戻り値が -1 であること。
}

// 保持した mmap の終了時の解放失敗を呼び出し元へ返すことの確認
TEST(benchIoFailureTest, mmap_teardown_failure_clears_owned_state)
{
    // Arrange
    NiceMock<Mock_cplat> mock;
    bench_context context = {};
    context.path = "test.bin";
    bench_case job = {};
    job.api = BENCH_API_MMAP_ONCE;
    cplat_mmap *map = reinterpret_cast<cplat_mmap *>(uintptr_t{1});

    // Pre-Assert
    EXPECT_CALL(mock, cplat_mmap_attach(_, _, _, _, _))
        .WillOnce(testing::DoAll(
            testing::SetArgPointee<3>(map),
            Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_mmap_attach() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_mmap_attach() から、出力引数にセンチネルの対応付けを設定して CPLAT_OK を返す。
    ASSERT_EQ(0, bench_mmap_setup(&context, &job)); // [状態] - bench_mmap_setup() で対応付けを保持させる。
                                                    // [状態確認] - bench_mmap_setup() の戻り値が 0 であること。
    EXPECT_CALL(mock, cplat_mmap_detach(map, _))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - 保持した対応付けを指定した cplat_mmap_detach() が 1 回呼び出されること。
                                 // [Pre-Assert手順] - cplat_mmap_detach() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int result = bench_mmap_teardown(&context, &job); // [手順] - bench_mmap_teardown() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - bench_mmap_teardown() の戻り値が -1 であること。
    EXPECT_EQ(
        nullptr,
        context.state); // [確認_異常系] - context.state が nullptr であること。(解放済みの状態を保持しないことの確認)
}
