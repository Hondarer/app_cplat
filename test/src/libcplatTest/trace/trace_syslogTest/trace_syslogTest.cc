#include <cplat/base/platform.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)

    #include <cstdlib>
    #include <cstdio>
    #include <ctime>
    #include <string>
    #include <thread>
    #include <atomic>
    #include <unistd.h>
    #include <syslog.h>
    #include <testfw.h>
    #include <cplat/trace/syslog.h>

class trace_syslogTest : public Test
{
};

// プロバイダーを初期化し、有効なハンドルが返されることの確認
TEST_F(trace_syslogTest, test_init_and_dispose)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_syslog_sink *handle = cplat_syslog_sink_create(
        "syslog_test",
        LOG_USER); // [手順] - ident "syslog_test" と facility LOG_USER を指定して cplat_syslog_sink_create() を呼び出す。
    cplat_syslog_sink_dispose(
        handle); // [手順] - 生成した syslog sink を指定して cplat_syslog_sink_dispose() を呼び出す。

    // Assert
    EXPECT_NE(nullptr,
              handle); // [確認_正常系] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。
}

// syslog sink の識別子を変更できることの確認
TEST_F(trace_syslogTest, rename_succeeds)
{
    // Arrange
    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("before", LOG_USER); // [状態] - 変更前の識別子を "before" とする。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int result = cplat_syslog_sink_rename(
        handle, "after"); // [手順] - 識別子 "after" を指定して cplat_syslog_sink_rename() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result); // [確認_正常系] - cplat_syslog_sink_rename() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_syslog_sink_dispose(handle);
}

// syslog sink の識別子変更が不正引数を拒否することの確認
TEST_F(trace_syslogTest, rename_rejects_invalid_arguments)
{
    // Arrange
    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int null_handle_result = cplat_syslog_sink_rename(
        nullptr, "after"); // [手順] - handle に nullptr を指定して cplat_syslog_sink_rename() を呼び出す。
    int null_ident_result = cplat_syslog_sink_rename(
        handle, nullptr); // [手順] - new_ident に nullptr を指定して cplat_syslog_sink_rename() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_handle_result); // [確認_異常系] - handle が nullptr の cplat_syslog_sink_rename() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_ident_result); // [確認_異常系] - new_ident が nullptr の cplat_syslog_sink_rename() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。

    // Cleanup
    cplat_syslog_sink_dispose(handle);
}

// INFO レベルでメッセージを書き込み、成功することの確認
TEST_F(trace_syslogTest, test_write_returns_zero)
{
    // Arrange
    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int result = cplat_syslog_sink_write(
        handle, LOG_INFO, nullptr,
        "test message"); // [手順] - LOG_INFO レベルと "test message" を指定して cplat_syslog_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result); // [確認_正常系] - cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_syslog_sink_dispose(handle);
}

// 全レベルで書き込みが成功することの確認
TEST_F(trace_syslogTest, test_write_all_levels)
{
    // Arrange
    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    // [手順] - CRIT、ERR、WARNING、INFO、DEBUG の各レベルを指定して cplat_syslog_sink_write() を呼び出す。
    int actual_ret_critical = cplat_syslog_sink_write(handle, LOG_CRIT, nullptr, "critical");
    int actual_ret_error = cplat_syslog_sink_write(handle, LOG_ERR, nullptr, "error");
    int actual_ret_warning = cplat_syslog_sink_write(handle, LOG_WARNING, nullptr, "warning");
    int actual_ret_info = cplat_syslog_sink_write(handle, LOG_INFO, nullptr, "info");
    int actual_ret_debug = cplat_syslog_sink_write(handle, LOG_DEBUG, nullptr, "debug");

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_critical); // [確認_正常系] - CRIT レベルでの cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_error); // [確認_正常系] - ERR レベルでの cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_warning); // [確認_正常系] - WARNING レベルでの cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_info); // [確認_正常系] - INFO レベルでの cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_debug); // [確認_正常系] - DEBUG レベルでの cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_syslog_sink_dispose(handle);
}

// SYSLOG_TEST_FD 経路ではタイムスタンプ付き 1 行が書き込まれることの確認
TEST_F(trace_syslogTest, test_write_to_test_fd_prefixes_timestamp)
{
    // Arrange
    int pipe_fds[2];
    char fd_text[32];
    char actual[256];
    char expected[256];
    ssize_t nread;
    const char *saved_tz = getenv("TZ");
    const char *saved_fd = getenv("SYSLOG_TEST_FD");
    std::string saved_tz_value;
    std::string saved_fd_value;
    if (saved_tz != nullptr)
    {
        saved_tz_value = saved_tz;
    }
    if (saved_fd != nullptr)
    {
        saved_fd_value = saved_fd;
    }
    cplat_utc_time timestamp = {
        1412916640LL, 0}; // [状態] - 明示タイムスタンプを 2014-10-10T13:50:40+09:00 相当の {1412916640, 0} とする。

    ASSERT_EQ(0, pipe(pipe_fds));                // [状態] - パイプを生成する。
                                                 // [状態確認] - pipe() の戻り値が 0 であること。
    ASSERT_EQ(0, setenv("TZ", "Asia/Tokyo", 1)); // [状態] - TZ を Asia/Tokyo とする。
    // [状態確認] - TZ に対する setenv() の戻り値が 0 であること。
    tzset();                                               // [状態] - タイム ゾーンを Asia/Tokyo とする。
    snprintf(fd_text, sizeof(fd_text), "%d", pipe_fds[1]); // [状態] - テスト用 FD をパイプの書き込み側とする。
    ASSERT_EQ(0, setenv("SYSLOG_TEST_FD", fd_text,
                        1)); // [状態] - SYSLOG_TEST_FD をパイプの書き込み側とする。
                             // [状態確認] - SYSLOG_TEST_FD に対する setenv() の戻り値が 0 であること。

    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int actual_ret_syslog_sink_write = cplat_syslog_sink_write(
        handle, LOG_INFO, &timestamp,
        "test message"); // [手順] - 明示タイムスタンプと "test message" を指定して cplat_syslog_sink_write() を呼び出す。

    close(pipe_fds[1]);
    pipe_fds[1] = -1;
    nread = read(pipe_fds[0], actual, sizeof(actual) - 1); // [手順] - パイプの読み取り側を指定して read() を呼び出す。
    ASSERT_GT(nread, 0);
    // [状態確認] - read() の戻り値が 0 より大きいこと。
    actual[nread] = '\0';

    snprintf(expected, sizeof(expected), "2014-10-10T13:50:40.000+09:00 <14>syslog_test[%d]: test message\n",
             (int)getpid());
    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_syslog_sink_write); // [確認_正常系] - cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        expected,
        actual); // [確認_正常系] - actual が expected であること。(ISO 8601 タイムスタンプ付きの 1 行が書き込まれたことの確認)

    // Cleanup
    cplat_syslog_sink_dispose(handle);
    close(pipe_fds[0]);
    if (saved_fd != nullptr)
    {
        setenv("SYSLOG_TEST_FD", saved_fd_value.c_str(), 1);
    }
    else
    {
        unsetenv("SYSLOG_TEST_FD");
    }
    if (saved_tz != nullptr)
    {
        setenv("TZ", saved_tz_value.c_str(), 1);
    }
    else
    {
        unsetenv("TZ");
    }
    tzset();
}

// 不正な明示タイムスタンプ指定時に現在時刻へ代替して出力しつつ -1 を返すことの確認
TEST_F(trace_syslogTest, test_write_to_test_fd_falls_back_from_invalid_explicit_timestamp)
{
    // Arrange
    int pipe_fds[2];
    char fd_text[32];
    char actual[256];
    char expected[256];
    ssize_t nread;
    const char *saved_tz = getenv("TZ");
    const char *saved_fd = getenv("SYSLOG_TEST_FD");
    std::string saved_tz_value;
    std::string saved_fd_value;
    if (saved_tz != nullptr)
    {
        saved_tz_value = saved_tz;
    }
    if (saved_fd != nullptr)
    {
        saved_fd_value = saved_fd;
    }
    cplat_utc_time invalid_timestamp = {1714100645LL,
                                        1000000000}; // [状態] - nsec が 10 億の不正な明示タイムスタンプを用意する。

    ASSERT_EQ(0, pipe(pipe_fds));                // [状態] - パイプを生成する。
                                                 // [状態確認] - pipe() の戻り値が 0 であること。
    ASSERT_EQ(0, setenv("TZ", "Asia/Tokyo", 1)); // [状態] - TZ を Asia/Tokyo とする。
    // [状態確認] - TZ に対する setenv() の戻り値が 0 であること。
    tzset();                                               // [状態] - タイム ゾーンを Asia/Tokyo とする。
    snprintf(fd_text, sizeof(fd_text), "%d", pipe_fds[1]); // [状態] - テスト用 FD をパイプの書き込み側とする。
    ASSERT_EQ(0, setenv("SYSLOG_TEST_FD", fd_text,
                        1)); // [状態] - SYSLOG_TEST_FD をパイプの書き込み側とする。
                             // [状態確認] - SYSLOG_TEST_FD に対する setenv() の戻り値が 0 であること。

    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int actual_ret_syslog_sink_write = cplat_syslog_sink_write(
        handle, LOG_INFO, &invalid_timestamp,
        "invalid ts"); // [手順] - 不正な明示タイムスタンプと "invalid ts" を指定して cplat_syslog_sink_write() を呼び出す。

    close(pipe_fds[1]);
    pipe_fds[1] = -1;
    nread = read(pipe_fds[0], actual, sizeof(actual) - 1); // [手順] - パイプの読み取り側を指定して read() を呼び出す。
    ASSERT_GT(nread, 0);
    // [状態確認] - read() の戻り値が 0 より大きいこと。
    actual[nread] = '\0';

    snprintf(expected, sizeof(expected), "<14>syslog_test[%d]: invalid ts\n", (int)getpid());
    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret_syslog_sink_write); // [確認_異常系] - cplat_syslog_sink_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_NE(
        std::string::npos,
        std::string(actual).find(
            expected)); // [確認_異常系] - expected を探した std::string(actual).find() の戻り値が std::string::npos 以外であること。(syslog 本文が出力されたことの確認)
    EXPECT_NE(
        '<',
        actual
            [0]); // [確認_異常系] - actual[0] が '<' 以外であること。(先頭に現在時刻のタイムスタンプが付与されたことの確認)

    // Cleanup
    cplat_syslog_sink_dispose(handle);
    close(pipe_fds[0]);
    if (saved_fd != nullptr)
    {
        setenv("SYSLOG_TEST_FD", saved_fd_value.c_str(), 1);
    }
    else
    {
        unsetenv("SYSLOG_TEST_FD");
    }
    if (saved_tz != nullptr)
    {
        setenv("TZ", saved_tz_value.c_str(), 1);
    }
    else
    {
        unsetenv("TZ");
    }
    tzset();
}

// NULL 引数が安全に無視されることの確認
TEST_F(trace_syslogTest, test_null_arguments_are_safe)
{
    // Arrange
    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。

    // Pre-Assert

    // Act
    cplat_syslog_sink_dispose(
        nullptr); // [手順] - handle に nullptr を指定して cplat_syslog_sink_dispose() を呼び出す。

    cplat_syslog_sink *actual_ret_create = cplat_syslog_sink_create(
        nullptr, LOG_USER); // [手順] - ident に nullptr を指定して cplat_syslog_sink_create() を呼び出す。
    int actual_ret_null_handle = cplat_syslog_sink_write(
        nullptr, LOG_INFO, nullptr,
        "test message"); // [手順] - handle に nullptr を指定して cplat_syslog_sink_write() を呼び出す。
    int actual_ret_null_message = cplat_syslog_sink_write(
        handle, LOG_INFO, nullptr,
        nullptr); // [手順] - message に nullptr を指定して cplat_syslog_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        nullptr,
        actual_ret_create); // [確認_異常系] - nullptr ident に対する cplat_syslog_sink_create() の戻り値が nullptr であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_null_handle); // [確認_異常系] - nullptr ハンドルに対する cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_null_message); // [確認_異常系] - nullptr message に対する cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_syslog_sink_dispose(handle);
}

// SYSLOG_TEST_FD は生成時に確定し、生成後の環境変数の変更が書き込み先に影響しないことの確認
TEST_F(trace_syslogTest, test_fd_is_fixed_at_create)
{
    // Arrange
    int pipe_fds[2];
    char fd_text[32];
    char actual[256];
    char expected[256];
    ssize_t nread;
    const char *saved_fd = getenv("SYSLOG_TEST_FD");
    std::string saved_fd_value;
    if (saved_fd != nullptr)
    {
        saved_fd_value = saved_fd;
    }

    ASSERT_EQ(0, pipe(pipe_fds));                          // [状態] - パイプを生成する。
                                                           // [状態確認] - pipe() の戻り値が 0 であること。
    snprintf(fd_text, sizeof(fd_text), "%d", pipe_fds[1]); // [状態] - テスト用 FD をパイプの書き込み側とする。
    ASSERT_EQ(0, setenv("SYSLOG_TEST_FD", fd_text,
                        1)); // [状態] - SYSLOG_TEST_FD をパイプの書き込み側とする。
                             // [状態確認] - SYSLOG_TEST_FD に対する setenv() の戻り値が 0 であること。

    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。
    ASSERT_EQ(0, setenv("SYSLOG_TEST_FD", "-1",
                        1)); // [状態] - 生成後に SYSLOG_TEST_FD を書き込み先のない値へ変更する。
                             // [状態確認] - SYSLOG_TEST_FD に対する setenv() の戻り値が 0 であること。

    // Pre-Assert

    // Act
    int actual_ret_syslog_sink_write = cplat_syslog_sink_write(
        handle, LOG_INFO, nullptr,
        "fixed message"); // [手順] - タイムスタンプに nullptr と "fixed message" を指定して cplat_syslog_sink_write() を呼び出す。

    close(pipe_fds[1]);
    pipe_fds[1] = -1;
    nread = read(pipe_fds[0], actual, sizeof(actual) - 1); // [手順] - パイプの読み取り側を指定して read() を呼び出す。
    ASSERT_GT(nread, 0);
    // [状態確認] - read() の戻り値が 0 より大きいこと。
    actual[nread] = '\0';

    snprintf(expected, sizeof(expected), "<14>syslog_test[%d]: fixed message\n", (int)getpid());
    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_syslog_sink_write); // [確認_正常系] - cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        expected,
        actual); // [確認_正常系] - actual が expected であること。(生成時の FD へ 1 行が書き込まれたことの確認)

    // Cleanup
    cplat_syslog_sink_dispose(handle);
    close(pipe_fds[0]);
    if (saved_fd != nullptr)
    {
        setenv("SYSLOG_TEST_FD", saved_fd_value.c_str(), 1);
    }
    else
    {
        unsetenv("SYSLOG_TEST_FD");
    }
}

// SYSLOG_TEST_FD を FD として解釈できない場合も、書き込みが成功扱いになることの確認
TEST_F(trace_syslogTest, test_fd_invalid_value_is_ignored)
{
    // Arrange
    const char *saved_fd = getenv("SYSLOG_TEST_FD");
    std::string saved_fd_value;
    if (saved_fd != nullptr)
    {
        saved_fd_value = saved_fd;
    }

    ASSERT_EQ(0, setenv("SYSLOG_TEST_FD", "not-a-number",
                        1)); // [状態] - SYSLOG_TEST_FD を FD として解釈できない値とする。
                             // [状態確認] - SYSLOG_TEST_FD に対する setenv() の戻り値が 0 であること。

    cplat_syslog_sink *handle =
        cplat_syslog_sink_create("syslog_test", LOG_USER); // [状態] - 初期化済みの syslog sink を用意する。
    ASSERT_NE(nullptr,
              handle); // [状態確認] - cplat_syslog_sink_create() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int actual_ret_syslog_sink_write = cplat_syslog_sink_write(
        handle, LOG_INFO, nullptr,
        "ignored message"); // [手順] - "ignored message" を指定して cplat_syslog_sink_write() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_syslog_sink_write); // [確認_正常系] - cplat_syslog_sink_write() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_syslog_sink_dispose(handle);
    if (saved_fd != nullptr)
    {
        setenv("SYSLOG_TEST_FD", saved_fd_value.c_str(), 1);
    }
    else
    {
        unsetenv("SYSLOG_TEST_FD");
    }
}

// 名前変更と送信を同時に行っても識別子が壊れないことの確認
TEST_F(trace_syslogTest, concurrent_rename_and_write_preserve_complete_identifiers)
{
    // Arrange
    FILE *stream = tmpfile();
    ASSERT_NE(nullptr, stream); // [状態確認] - 一時出力先を作成できること。
    const char *previous = getenv("SYSLOG_TEST_FD");
    const bool had_previous = previous != nullptr;
    const std::string saved = had_previous ? previous : "";
    char fd_text[32];
    snprintf(fd_text, sizeof(fd_text), "%d", fileno(stream));
    setenv("SYSLOG_TEST_FD", fd_text, 1);
    cplat_syslog_sink *sink = cplat_syslog_sink_create("before", LOG_USER);
    ASSERT_NE(nullptr, sink);   // [状態確認] - 出力先を設定できること。
    std::atomic<int> errors{0}; // [状態] - 各スレッドの結果を集約する。

    // Pre-Assert

    // Act
    std::thread writer(
        [&]
        {
            for (int i = 0; i < 1000; ++i)
            {
                if (cplat_syslog_sink_write(sink, LOG_INFO, nullptr, "message") != CPLAT_OK)
                {
                    ++errors;
                }
            }
        });
    std::thread renamer(
        [&]
        {
            for (int i = 0; i < 1000; ++i)
            {
                if (cplat_syslog_sink_rename(sink, i % 2 == 0 ? "after" : "before") != CPLAT_OK)
                {
                    ++errors;
                }
            }
        }); // [手順] - 送信と名前変更を並行して繰り返す。
    writer.join();
    renamer.join();
    rewind(stream);
    int lines = 0;
    int invalid_lines = 0;
    char line[256];
    while (fgets(line, sizeof(line), stream) != nullptr)
    {
        ++lines;
        if (strstr(line, "before[") == nullptr && strstr(line, "after[") == nullptr)
        {
            ++invalid_lines;
        }
    }

    // Assert
    EXPECT_EQ(0, errors.load()); // [確認_正常系] - 並行操作に成功すること。
    EXPECT_EQ(1000, lines);      // [確認_正常系] - lines が 1000 であること。(全行を読み取ったことの確認)
    EXPECT_EQ(0, invalid_lines); // [確認_正常系] - 変更前または変更後の完全な識別子が出力されること。

    // Cleanup
    cplat_syslog_sink_dispose(sink);
    fclose(stream);
    if (had_previous)
    {
        setenv("SYSLOG_TEST_FD", saved.c_str(), 1);
    }
    else
    {
        unsetenv("SYSLOG_TEST_FD");
    }
}

#endif /* PLATFORM_ */
