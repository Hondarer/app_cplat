#include <testfw.h>
#include "../../cplat_test_timespan.h"
#include <mock_stdio.h>
#include <mock_cplat.h>
#include "etw-viewer.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

using testing::_;
using testing::HasSubstr;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

namespace
{

static int emulate_cplat_strncpy(char *dest, size_t dest_size, const char *src, size_t count)
{
    size_t i;

    if (dest == nullptr || dest_size == 0U || src == nullptr)
    {
        return -1;
    }

    for (i = 0; i < count && i + 1U < dest_size && src[i] != '\0'; i++)
    {
        dest[i] = src[i];
    }
    dest[i] = '\0';
    return 0;
}

static int emulate_cplat_local_time_format_rfc3339(cplat_local_time *timestamp, int, char *dest, size_t dest_size)
{
    const char *text;

    if (dest == nullptr || dest_size == 0U)
    {
        return -1;
    }
    if (timestamp != nullptr && timestamp->utc.tv_sec == 0 && timestamp->utc.tv_nsec == 0)
    {
        text = "1970-01-01T09:00:00.000+09:00";
    }
    else
    {
        text = "2000-01-01T00:00:00.000+09:00";
    }

    return emulate_cplat_strncpy(dest, dest_size, text, strlen(text));
}

} // namespace

class etw_viewerTest : public Test
{
  protected:
    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;

    // [サブ手順 名前=etw_viewerTest.SetUp]
    void SetUp() override
    {
        // [状態] - cplat_strncpy() から、引数が不正なら -1、それ以外は渡された文字列を出力先へ複写して 0 を返すように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_strncpy(_, _, _, _)).WillByDefault(emulate_cplat_strncpy);
        // [状態] - cplat_local_time_format_rfc3339() から、出力先が不正なら -1、それ以外は固定の時刻文字列を書き込んで 0 を返すように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_local_time_format_rfc3339(_, _, _, _))
            .WillByDefault(emulate_cplat_local_time_format_rfc3339);
    }
    // [サブ手順終了]
};

#if defined(PLATFORM_WINDOWS)

// pid フィルター引数が session 開始の context へ伝わることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_accepts_pid_filter)
{
    // Arrange
    int argc = 3;
    const char *argv[] = {"etw-viewer", "--pid", "4321"}; // [状態] - main() に与える引数を "--pid 4321" とする。
    etw_viewer_context captured_context{};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());
    // [Pre-Assert確認_正常系] - cplat_etw_session_check_access() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_etw_session_check_access() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_check_access()).WillOnce(Return(CPLAT_OK));
    // [Pre-Assert確認_正常系] - cplat_etw_session_start() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_etw_session_start() から、渡された context を捕捉して CPLAT_ERR_INVALID_ARGUMENT を返す。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_start(_, _, _, _, _))
        .WillOnce(Invoke(
            [&captured_context](const char *, const char *, cplat_etw_event_fn, void *context,
                                cplat_etw_session **session_out)
            {
                captured_context = *static_cast<const etw_viewer_context *>(context);
                *session_out = nullptr;
                return CPLAT_ERR_INVALID_ARGUMENT;
            }));

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - pid フィルターを指定して __real_main() を呼び出す。

    // Assert
    // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。(session 開始の失敗が終了コードへ伝わることの確認)
    EXPECT_NE(EXIT_SUCCESS, rc);
    // [確認_正常系] - captured_context.has_process_id_filter が 1 であること。(pid フィルターが有効であることの確認)
    EXPECT_EQ(1, captured_context.has_process_id_filter);
    // [確認_正常系] - captured_context.process_id_filter が 4321 であること。(コマンド ラインで指定した pid が context へ伝わったことの確認)
    EXPECT_EQ((uint32_t)4321, captured_context.process_id_filter);
}

// 数値でない pid 指定が拒否されることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_rejects_invalid_pid)
{
    // Arrange
    int argc = 3;
    const char *argv[] = {"etw-viewer", "--pid",
                          "abc"}; // [状態] - main() に与える引数を数値でない "--pid abc" とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - 不正な pid を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 負値とプロセス ID の範囲を超える値が拒否されることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_rejects_out_of_range_pid)
{
    // Arrange
    const char *invalid[] = {"-1", "4294967296", "18446744073709551616", "123x"};
    int results[4] = {0};
    size_t index = 0;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 不正な PID でセッションを開始しないこと。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_start(_, _, _, _, _)).Times(0);

    // Act
    for (const char *text : invalid)
    {
        const char *args[] = {"etw-viewer", "--pid", text};
        results[index++] = __real_main(3, const_cast<char **>(args));
        // [手順] - 負値、32 ビット超過、64 ビット超過、数値に続く不正文字を PID として指定する。
    }

    // Assert
    for (int result : results)
    {
        EXPECT_NE(EXIT_SUCCESS, result); // [確認_異常系 回数=4] - 不正な PID が拒否されること。
    }
}

// 既定 session 名に process id が埋め込まれることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, build_default_session_name_formats_process_id)
{
    // Arrange
    char buffer[ETW_VIEWER_SESSION_NAME_SIZE];

    // Pre-Assert

    // Act
    int rc = etw_viewer_build_default_session_name(
        4321UL, buffer,
        sizeof(buffer)); // [手順] - PID 4321 を指定して etw_viewer_build_default_session_name() を呼び出す。

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - etw_viewer_build_default_session_name() の戻り値が 0 であること。
    EXPECT_STREQ("etw-viewer_4321", buffer); // [確認_正常系] - buffer が "etw-viewer_4321" であること。
}

// FILETIME がローカル ISO 8601 文字列へ変換されることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, format_timestamp_utc_formats_filetime)
{
    // Arrange
    char buffer[64];

    // Pre-Assert

    // Act
    int rc = etw_viewer_format_timestamp_utc(
        116444736000000000LL, buffer,
        sizeof(buffer)); // [手順] - FILETIME epoch を指定して etw_viewer_format_timestamp_utc() を呼び出す。

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - etw_viewer_format_timestamp_utc() の戻り値が 0 であること。
    // [確認_正常系] - buffer が "1970-01-01T09:00:00.000+09:00" であること。
    EXPECT_STREQ("1970-01-01T09:00:00.000+09:00", buffer);
}

// Service ありイベントが syslog 互換形式で表示されることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, handle_event_prints_service_and_message)
{
    // Arrange
    cplat_etw_event event = {4, 1234U, "Trace", "worker-7", "started", 116444736000000000LL};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - printf() が "1970-01-01T09:00:00.000+09:00 <I>worker-7[1234]: started\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("1970-01-01T09:00:00.000+09:00 <I>worker-7[1234]: started\n")))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fflush() が 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, _)).WillOnce(Return(0));

    // Act
    etw_viewer_handle_event(
        &event, nullptr); // [手順] - Service ありのイベントを指定して etw_viewer_handle_event() を呼び出す。

    // Assert
}

// Service なしイベントが既定 tag で表示されることの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, handle_event_prints_message_without_service)
{
    // Arrange
    cplat_etw_event event = {3, 5678U, "Trace", nullptr, "degraded", 116444736000000000LL};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - printf() が "1970-01-01T09:00:00.000+09:00 <W>cplat.tracer[5678]: degraded\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("1970-01-01T09:00:00.000+09:00 <W>cplat.tracer[5678]: degraded\n")))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fflush() が 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, _)).WillOnce(Return(0));

    // Act
    etw_viewer_handle_event(
        &event, nullptr); // [手順] - Service なしのイベントを指定して etw_viewer_handle_event() を呼び出す。

    // Assert
}

// Trace 以外のイベントが表示されないことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, handle_event_skips_non_trace_event)
{
    // Arrange
    cplat_etw_event event = {5, 9012U, "EventMetadata", nullptr, nullptr, 116444736000000000LL};

    // Pre-Assert
    EXPECT_CALL(mock_stdio_, printf(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - printf() が呼び出されないこと。(Trace 以外のイベントを表示しないことの確認)
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - fflush() が呼び出されないこと。(Trace 以外のイベントを flush しないことの確認)

    // Act
    etw_viewer_handle_event(&event,
                            nullptr); // [手順] - Trace 以外のイベントを指定して etw_viewer_handle_event() を呼び出す。

    // Assert
}

// pid フィルター不一致のイベントが表示されないことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, handle_event_skips_non_matching_pid_filter)
{
    // Arrange
    cplat_etw_event event = {4, 2222U, "Trace", nullptr, "filtered", 116444736000000000LL};
    etw_viewer_context context = {1111U, 1};

    // Pre-Assert
    EXPECT_CALL(mock_stdio_, printf(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - printf() が呼び出されないこと。(pid が一致しないイベントを出力しないことの確認)
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - fflush() が呼び出されないこと。(pid が一致しないイベントを flush しないことの確認)

    // Act
    etw_viewer_handle_event(
        &event,
        &context); // [手順] - pid フィルターと一致しないイベントを指定して etw_viewer_handle_event() を呼び出す。

    // Assert
}

// 未対応オプション指定時に main() が失敗終了することの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_rejects_invalid_arguments)
{
    // Arrange
    int argc = 2;
    const char *argv[] = {"etw-viewer",
                          "--unknown"}; // [状態] - main() に与える引数を未対応オプション "--unknown" とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - 不正な引数を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// help オプション指定時に usage を表示して正常終了することの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_prints_usage_on_help)
{
    // Arrange
    const char *argv[] = {"etw-viewer", "-h"}; // [状態] - main() に与える引数を "-h" のみとする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());

    // Act
    int rc = __real_main(2, (char **)&argv); // [手順] - help オプションを指定して __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}

// 権限不足の場合に案内メッセージを表示して失敗終了することの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_stops_when_access_is_denied)
{
    // Arrange
    int argc = 1;
    const char *argv[] = {"etw-viewer"}; // [状態] - main() に与える引数をプログラム名のみとする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());
    // [Pre-Assert確認_異常系] - cplat_etw_session_check_access() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_etw_session_check_access() から CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_check_access()).WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    // [Pre-Assert確認_異常系] - fprintf() が "Performance Log Users" を含む文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fprintf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("Performance Log Users"))).WillOnce(Return(0));

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - 権限不足の状態で __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    const char *argv[] = {"etw-viewer", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_argparser_print_usage() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_argparser_print_usage() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_argparser_print_usage(stdout)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - 使い方の表示が失敗する状態で --help を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    const char *argv[] = {"etw-viewer", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fflush() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から EOF を返す。
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, stdout)).WillOnce(Return(EOF));

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - フラッシュが失敗する状態で --help を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    const char *argv[] = {"etw-viewer", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ferror() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ferror() から 1 を返す。
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, stdout)).WillOnce(Return(1));

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - ストリームのエラーがある状態で --help を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// イベントの表示の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_returns_failure_when_final_flush_fails)
{
    // Arrange
    cplat_shutdown_fn captured_callback = nullptr;
    void *captured_callback_context = nullptr;
    cplat_etw_session *session = reinterpret_cast<cplat_etw_session *>(static_cast<uintptr_t>(0x4321));
    ON_CALL(mock_cplat_, cplat_etw_session_check_access())
        .WillByDefault(Return(CPLAT_OK)); // [状態] - cplat_etw_session_check_access() から CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_shutdown_request_register(_, _))
        .WillByDefault(Invoke(
            [&captured_callback, &captured_callback_context](cplat_shutdown_fn callback, void *context)
            {
                captured_callback = callback;
                captured_callback_context = context;
                return CPLAT_OK;
            })); // [状態] - cplat_shutdown_request_register() から、渡されたコールバックを捕えて CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_etw_session_start(_, _, _, _, _))
        .WillByDefault(Invoke(
            [session](const char *, const char *, cplat_etw_event_fn, void *, cplat_etw_session **session_out)
            {
                *session_out = session;
                return CPLAT_OK;
            })); // [状態] - cplat_etw_session_start() から、偽のセッションを格納して CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_sleep(_))
        .WillByDefault(Invoke(
            [&captured_callback, &captured_callback_context](cplat_timespan)
            {
                cplat_shutdown_event event = {CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT,
                                              CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE, 0};
                captured_callback(&event, captured_callback_context);
                return CPLAT_OK;
            })); // [状態] - cplat_sleep() から、捕えた終了要求のコールバックを呼び出して CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_etw_session_stop(session))
        .WillByDefault(Return()); // [状態] - cplat_etw_session_stop() から戻る。
    const char *argv[] = {"etw-viewer"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fflush() が stdout を指定して 1 回以上呼び出されること。
    // [Pre-Assert手順] - fflush() から EOF を返す。
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, stdout)).WillRepeatedly(Return(EOF));

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc,
        (char **)&argv); // [手順] - フラッシュが失敗する状態で、成功の経路の引数を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// イベントの表示の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_returns_failure_when_final_stream_has_error)
{
    // Arrange
    cplat_shutdown_fn captured_callback = nullptr;
    void *captured_callback_context = nullptr;
    cplat_etw_session *session = reinterpret_cast<cplat_etw_session *>(static_cast<uintptr_t>(0x4321));
    ON_CALL(mock_cplat_, cplat_etw_session_check_access())
        .WillByDefault(Return(CPLAT_OK)); // [状態] - cplat_etw_session_check_access() から CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_shutdown_request_register(_, _))
        .WillByDefault(Invoke(
            [&captured_callback, &captured_callback_context](cplat_shutdown_fn callback, void *context)
            {
                captured_callback = callback;
                captured_callback_context = context;
                return CPLAT_OK;
            })); // [状態] - cplat_shutdown_request_register() から、渡されたコールバックを捕えて CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_etw_session_start(_, _, _, _, _))
        .WillByDefault(Invoke(
            [session](const char *, const char *, cplat_etw_event_fn, void *, cplat_etw_session **session_out)
            {
                *session_out = session;
                return CPLAT_OK;
            })); // [状態] - cplat_etw_session_start() から、偽のセッションを格納して CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_sleep(_))
        .WillByDefault(Invoke(
            [&captured_callback, &captured_callback_context](cplat_timespan)
            {
                cplat_shutdown_event event = {CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT,
                                              CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE, 0};
                captured_callback(&event, captured_callback_context);
                return CPLAT_OK;
            })); // [状態] - cplat_sleep() から、捕えた終了要求のコールバックを呼び出して CPLAT_OK を返す。
    ON_CALL(mock_cplat_, cplat_etw_session_stop(session))
        .WillByDefault(Return()); // [状態] - cplat_etw_session_stop() から戻る。
    const char *argv[] = {"etw-viewer"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ferror() が stdout を指定して 1 回以上呼び出されること。
    // [Pre-Assert手順] - ferror() から 1 を返す。
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, stdout)).WillRepeatedly(Return(1));

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc,
        (char *
             *)&argv); // [手順] - ストリームのエラーがある状態で、成功の経路の引数を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// --pid abc と --pid 4294967296 で ETW セッション開始前に error: の検証メッセージが出力されることの確認
TEST_F(etw_viewerTest, main_prints_validation_error_messages_for_invalid_and_out_of_range_pid)
{
    // Arrange
    const char *abc_argv[] = {"etw-viewer", "--pid", "abc"};
    const char *range_argv[] = {"etw-viewer", "--pid", "4294967296"};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .Times(2); // [Pre-Assert確認_正常系] - cplat_console_init() が 2 回呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_start(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_etw_session_start() が呼び出されないこと。

    // Act
    testing::internal::CaptureStderr();
    int rc_abc =
        __real_main(3, const_cast<char **>(abc_argv)); // [手順] - --pid に abc を指定して __real_main() を呼び出す。
    std::string err_abc = testing::internal::GetCapturedStderr();

    // Assert
    // [確認_異常系] - "abc" を指定した __real_main() の戻り値が EXIT_SUCCESS 以外であること。
    EXPECT_NE(EXIT_SUCCESS, rc_abc);
    EXPECT_THAT(err_abc, HasSubstr("error: ")); // [確認_異常系] - err_abc が "error: " を含む文字列であること。
    // [確認_異常系] - err_abc が "must be an integer" を含む文字列であること。
    EXPECT_THAT(err_abc, HasSubstr("must be an integer"));

    // Act_2
    testing::internal::CaptureStderr();
    int rc_range = __real_main(
        3, const_cast<char **>(range_argv)); // [手順] - --pid に 4294967296 を指定して __real_main() を呼び出す。
    std::string err_range = testing::internal::GetCapturedStderr();

    // Assert_2
    // [確認_異常系] - "4294967296" を指定した __real_main() の戻り値が EXIT_SUCCESS 以外であること。
    EXPECT_NE(EXIT_SUCCESS, rc_range);
    EXPECT_THAT(err_range, HasSubstr("error: ")); // [確認_異常系] - err_range が "error: " を含む文字列であること。
    // [確認_異常系] - err_range が "value of '--pid' must be at most 4294967295" を含む文字列であること。
    EXPECT_THAT(err_range, HasSubstr("value of '--pid' must be at most 4294967295"));
}

// --pid の上限の値と 0 を「指定あり」として受け付け、--pid を指定しない場合は絞り込みなしで動作することの確認
// [サブ手順参照 名前=etw_viewerTest.SetUp]
TEST_F(etw_viewerTest, main_distinguishes_specified_pid_from_omitted_pid)
{
    // Arrange
    // [状態] - --pid に上限の 4294967295 を指定する引数、0 を指定する引数、--pid を指定しない引数を用意する。
    const char *max_argv[] = {"etw-viewer", "--pid", "4294967295"};
    const char *zero_argv[] = {"etw-viewer", "--pid", "0"};
    const char *omitted_argv[] = {"etw-viewer"};
    etw_viewer_context captured_contexts[3] = {};
    size_t captured_count = 0U;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_etw_session_check_access() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_etw_session_check_access() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_check_access()).Times(3).WillRepeatedly(Return(CPLAT_OK));
    // [Pre-Assert確認_正常系] - cplat_etw_session_start() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_etw_session_start() から、渡された context を捕捉して CPLAT_ERR_INVALID_ARGUMENT を返す。
    EXPECT_CALL(mock_cplat_, cplat_etw_session_start(_, _, _, _, _))
        .Times(3)
        .WillRepeatedly(Invoke(
            [&captured_contexts, &captured_count](const char *, const char *, cplat_etw_event_fn, void *context,
                                                  cplat_etw_session **session_out)
            {
                captured_contexts[captured_count++] = *static_cast<const etw_viewer_context *>(context);
                *session_out = nullptr;
                return CPLAT_ERR_INVALID_ARGUMENT;
            }));

    // Act
    // [手順] - --pid 4294967295 を指定して __real_main() を呼び出す。
    (void)__real_main(3, const_cast<char **>(max_argv));
    // [手順] - --pid 0 を指定して __real_main() を呼び出す。
    (void)__real_main(3, const_cast<char **>(zero_argv));
    // [手順] - --pid を指定せずに __real_main() を呼び出す。
    (void)__real_main(1, const_cast<char **>(omitted_argv));

    // Assert
    ASSERT_EQ(3U, captured_count); // [確認_正常系] - セッションの開始が 3 回行われたこと。
    // [確認_正常系] - --pid 4294967295 の has_process_id_filter が 1 であること。
    EXPECT_EQ(1, captured_contexts[0].has_process_id_filter);
    // [確認_正常系] - --pid 4294967295 の process_id_filter が UINT32_MAX であること。
    EXPECT_EQ(UINT32_MAX, captured_contexts[0].process_id_filter);
    // [確認_正常系] - --pid 0 の has_process_id_filter が 1 であること。(0 を「指定あり」として扱うことの確認)
    EXPECT_EQ(1, captured_contexts[1].has_process_id_filter);
    // [確認_正常系] - --pid 0 の process_id_filter が 0 であること。
    EXPECT_EQ(0U, captured_contexts[1].process_id_filter);
    // [確認_正常系] - --pid を指定しない場合の has_process_id_filter が 0 であること。(絞り込みなしで動作することの確認)
    EXPECT_EQ(0, captured_contexts[2].has_process_id_filter);
}

#endif
