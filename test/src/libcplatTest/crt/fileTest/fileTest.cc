#include "fileTestCommon.h"

#include <cstring>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/crt/native_path.h>
    #include <mock_windows.h>

    #include <cstddef>
    #include <cstdint>
    #include <cwchar>
    #include <string>
#endif /* PLATFORM_WINDOWS */

namespace
{
// file_id.c は fileIdTest だけが TEST_SRCS に指定するため、
// このテストでは volume と index の 16 バイトを比べる補助手順を mock_cplat の ON_CALL に設定する。
int compare_file_id_for_test(const cplat_file_id *left, const cplat_file_id *right)
{
    if (left == nullptr || right == nullptr)
    {
        return 0;
    }
    if (left->volume != right->volume)
    {
        return 0;
    }
    if (std::memcmp(left->index, right->index, sizeof(left->index)) != 0)
    {
        return 0;
    }
    return 1;
}

#if defined(PLATFORM_LINUX)
void set_file_id_for_test(cplat_file_id *id_out, uint64_t volume, uint64_t index)
{
    id_out->volume = volume;
    std::memcpy(&id_out->index[0], &index, sizeof(index));
    std::memset(&id_out->index[sizeof(index)], 0, sizeof(id_out->index) - sizeof(index));
}
#endif /* PLATFORM_LINUX */
} // namespace

class fileTest : public fileTestFixture
{
};

// 未オープンのハンドルに対する init と多重 close が安全であることの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, init_and_close_are_safe_for_unopened_handle)
{
    // Arrange
    cplat_file file; // [状態] - 未オープンのファイル ハンドルを用意する。

    // Pre-Assert

    // Act
    cplat_file_init(&file);           // [手順] - 初期化対象のハンドルを指定して cplat_file_init() を呼び出す。
    cplat_file_close(&file, nullptr); // [手順] - 未オープンのまま cplat_file_close() を呼び出す。
    cplat_file_close(&file, nullptr); // [手順] - 続けてもう一度 cplat_file_close() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(未オープンのハンドルに対する cplat_file_init() と多重の cplat_file_close() がクラッシュしないことの確認)
}

// 不正な引数で各関数が CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, invalid_arguments_fail)
{
    // Arrange
    cplat_file file;
    size_t size = 0;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを初期化して用意する。

    // Pre-Assert

    // Act
    int actual_ret_open_file = cplat_file_open(nullptr, "x", CPLAT_FILE_OPEN_CREATE, nullptr);
    int actual_ret_open_path = cplat_file_open(&file, nullptr, CPLAT_FILE_OPEN_CREATE, nullptr);
    int actual_ret_write = cplat_file_write(&file, "abc", 3, nullptr);
    int actual_ret_get_size_closed = cplat_file_get_size(&file, &size, nullptr);
    int actual_ret_get_size_file = cplat_file_get_size(nullptr, &size, nullptr);
    int actual_ret_get_size_out = cplat_file_get_size(&file, nullptr, nullptr);

    // Assert
    // [確認_異常系] - file が nullptr の cplat_file_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_open_file);
    // [確認_異常系] - path が nullptr の cplat_file_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_open_path);
    // [確認_異常系] - 未オープンの cplat_file_write() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_write);
    // [確認_異常系] - 未オープンの cplat_file_get_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_size_closed);
    // [確認_異常系] - file が nullptr の cplat_file_get_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_size_file);
    // [確認_異常系] - size が nullptr の cplat_file_get_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_size_out);
}

// 負のフラグでオープンすると CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, open_rejects_negative_flags)
{
    // Arrange
    cplat_file file;
    cplat_error detail;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert

    // Act
    int result = cplat_file_open(&file, kPath, -1,
                                 &detail); // [手順] - 負のフラグを指定して cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - 負のフラグに対する cplat_file_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
    // [確認_異常系] - 負のフラグに対する cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}

// 同一性 ID 取得が不正な引数で CPLAT_ERR_INVALID_ARGUMENT を、存在しないパスで CPLAT_ERR_NOT_FOUND を返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, file_id_invalid_arguments_fail)
{
    // Arrange
    cplat_file file;
    cplat_file_id id;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを初期化して用意する。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - stat() が "missing.dat" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - stat() から、errno に ENOENT を設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat_, stat(_, _, _, StrEq("missing.dat"), _))
        .WillOnce(DoAll(Assign(&errno, ENOENT), Return(-1)));
#endif /* PLATFORM_LINUX */

    // Act
    int actual_ret_get_id_closed = cplat_file_get_id(&file, &id, nullptr);
    int actual_ret_get_id_file = cplat_file_get_id(nullptr, &id, nullptr);
    int actual_ret_get_path_null = cplat_file_get_path_id(nullptr, &id, nullptr);
    int actual_ret_get_path_missing = cplat_file_get_path_id("missing.dat", &id, nullptr);
    int actual_ret_get_path_id = cplat_file_get_path_id("x", nullptr, nullptr);

    // Assert
    // [確認_異常系] - 未オープンの cplat_file_get_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_id_closed);
    // [確認_異常系] - file が nullptr の cplat_file_get_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_id_file);
    // [確認_異常系] - path が nullptr の cplat_file_get_path_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_path_null);
    // [確認_異常系] - 存在しないパスの cplat_file_get_path_id() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_get_path_missing);
    // [確認_異常系] - id が nullptr の cplat_file_get_path_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get_path_id);
}

// CREATE_NEW を CREATE なしで指定すると CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, create_new_without_create_fails)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert

    // Act
    int actual_ret_file_open = cplat_file_open(
        &file, kPath, CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_READ | CPLAT_FILE_OPEN_WRITE,
        nullptr); // [手順] - CREATE を指定せず CREATE_NEW | READ | WRITE を指定して cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - CREATE なしの CREATE_NEW に対する cplat_file_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_file_open);
}

// cplat_file_set_size が不正な引数で CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, set_size_invalid_arguments_fail)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを初期化して用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_set_size(&file, 16, nullptr);

    // Assert
    // [確認_異常系] - 未オープンの cplat_file_set_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// cplat_file_read が不正な引数で CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, read_invalid_arguments_fail)
{
    // Arrange
    cplat_file file;
    char buf[16] = {0};
    size_t read_len = 0;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを初期化して用意する。

    // Pre-Assert

    // Act
    int actual_ret_not_open =
        cplat_file_read(&file, buf, sizeof(buf), &read_len,
                        nullptr); // [手順] - 未オープンのハンドルを指定して cplat_file_read() を呼び出す。

    // Assert
    // [確認_異常系] - 未オープンのハンドルを渡した cplat_file_read() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_not_open);
}

#if defined(PLATFORM_LINUX)

// 追記オープンで既存サイズが fstat から報告されることの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, append_open_reports_existing_size)
{
    // Arrange
    cplat_file file;
    size_t size = 0;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_WRONLY | O_CREAT | O_APPEND | kWriteThroughFlag、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_WRONLY | O_CREAT | O_APPEND | kWriteThroughFlag, 0644))
        .WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、サイズ 5 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 5, 1, 1);
                return 0;
            });

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_APPEND | CPLAT_FILE_OPEN_WRITE_THROUGH,
                        nullptr); // [手順] - CREATE | APPEND | WRITE_THROUGH を指定して cplat_file_open() を呼び出す。
    int actual_ret_file_get_size =
        cplat_file_get_size(&file, &size, nullptr); // [手順] - cplat_file_get_size() を呼び出す。

    // Assert
    // [確認_正常系] - CREATE | APPEND | WRITE_THROUGH の cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open);
    // [確認_正常系] - cplat_file_get_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_size);
    // [確認_正常系] - size が 5 であること。(fstat() が設定したサイズ 5 が報告されたことの確認)
    EXPECT_EQ((size_t)5, size);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// TRUNCATE 付きオープンが O_TRUNC を渡し、サイズ 0 を報告することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, truncate_open_resets_existing_file_size)
{
    // Arrange
    cplat_file file;
    size_t size = 99; // [状態] - サイズの受け取り先を初期値 99 とする。

    cplat_file_init(&file);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | kWriteThroughFlag、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_fcntl_,
                open(_, _, _, StrEq(kPath), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | kWriteThroughFlag, 0644))
        .WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、サイズ 0 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 0, 1, 1);
                return 0;
            });

    // Act
    int actual_ret_file_open = cplat_file_open(
        &file, kPath,
        CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_TRUNCATE | CPLAT_FILE_OPEN_APPEND | CPLAT_FILE_OPEN_WRITE_THROUGH,
        nullptr); // [手順] - TRUNCATE を含むフラグを指定して cplat_file_open() を呼び出す。
    int actual_ret_file_get_size =
        cplat_file_get_size(&file, &size, nullptr); // [手順] - cplat_file_get_size() を呼び出す。

    // Assert
    // [確認_正常系] - TRUNCATE 付き cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open);
    // [確認_正常系] - cplat_file_get_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_size);
    // [確認_正常系] - size が 0 であること。(fstat() が設定したサイズ 0 が報告されたことの確認)
    EXPECT_EQ((size_t)0, size);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// 書き込み後の再オープンで追記 write が呼ばれることの確認 (マルチ フェーズ テスト)
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, write_then_reopen_appends)
{
    // Arrange
    cplat_file file;
    size_t size = 0;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | kWriteThroughFlag、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から kFakeFd を返す。
    EXPECT_CALL(mock_fcntl_,
                open(_, _, _, StrEq(kPath), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | kWriteThroughFlag, 0644))
        .WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - write() が kFakeFd、3u を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - write() から 3 を返す。
    EXPECT_CALL(mock_unistd_, write(_, _, _, kFakeFd, _, 3u)).WillOnce(Return(3));
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、サイズ 3 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 3, 1, 1);
                return 0;
            });

    // Act
    int actual_ret_file_open = cplat_file_open(
        &file, kPath,
        CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_TRUNCATE | CPLAT_FILE_OPEN_APPEND | CPLAT_FILE_OPEN_WRITE_THROUGH,
        nullptr); // [手順] - 新規作成となるパスを指定して cplat_file_open() を呼び出す。
    int actual_ret_file_write = cplat_file_write(
        &file, "abc", 3, nullptr); // [手順] - "abc" と長さ 3 を指定して cplat_file_write() を呼び出す。
    int actual_ret_file_get_size = cplat_file_get_size(&file, &size, nullptr);

    // Assert
    // [確認_正常系] - 新規作成の cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open);
    // [確認_正常系] - "abc" を渡した cplat_file_write() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_write);
    // [確認_正常系] - 書き込み後の cplat_file_get_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_size);
    // [確認_正常系] - size が 3 であること。(fstat() が設定したサイズ 3 が報告されたことの確認)
    EXPECT_EQ((size_t)3, size);

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_WRONLY | O_CREAT | O_APPEND | kWriteThroughFlag、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から kFakeFd を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_WRONLY | O_CREAT | O_APPEND | kWriteThroughFlag, 0644))
        .WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - write() が kFakeFd、3u を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - write() から書き込み長 3 を返す。
    EXPECT_CALL(mock_unistd_, write(_, _, _, kFakeFd, _, 3u)).WillOnce(Return(3));

    // Act_2
    (void)cplat_file_close(&file, nullptr);
    int actual_ret_file_open_2 =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_APPEND | CPLAT_FILE_OPEN_WRITE_THROUGH,
                        nullptr); // [手順] - クローズ後に追記モードを指定して cplat_file_open() を呼び出す。
    int actual_ret_file_write_2 = cplat_file_write(
        &file, "def", 3, nullptr); // [手順] - "def" と長さ 3 を指定して cplat_file_write() を呼び出す。

    // Assert_2
    // [確認_正常系] - 再オープンの cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open_2);
    // [確認_正常系] - "def" を渡した cplat_file_write() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_write_2);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// ハンドル由来とパス由来のファイル同一性 ID が一致することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, file_id_matches_between_handle_and_path)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file file;
    cplat_file_id handle_id;
    cplat_file_id path_id;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。
    // [状態] - cplat_internal_file_id_equals() から、volume と index の比較の結果を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_file_id_equals(_, _))
        .WillByDefault(compare_file_id_for_test);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_file_id_from_handle() から、volume 11、index 22 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeFd, _, _))
        .WillOnce(
            [](int, cplat_file_id *id_out, cplat_error *)
            {
                set_file_id_for_test(id_out, 11U, 22U);
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - stat() が kPath と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - stat() から、volume 11、index 22 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, stat(_, _, _, StrEq(kPath), _))
        .WillOnce(
            [](const char *, int, const char *, const char *, struct stat *st)
            {
                fill_stat(st, 0, 11, 22);
                return 0;
            });

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_APPEND | CPLAT_FILE_OPEN_WRITE_THROUGH,
                        nullptr);              // [手順] - cplat_file_open() を呼び出す。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open); // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    int actual_ret_file_get_id =
        cplat_file_get_id(&file, &handle_id, nullptr); // [手順] - ハンドルを指定して cplat_file_get_id() を呼び出す。
    int actual_ret_file_get_path_id = cplat_file_get_path_id(
        kPath, &path_id, nullptr); // [手順] - パスを指定して cplat_file_get_path_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_id); // [確認_正常系] - cplat_file_get_id() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_file_get_path_id() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_path_id);
    // [確認_正常系] - cplat_file_id_equals() の戻り値が 1 であること。(handle_id と path_id が一致することの確認)
    EXPECT_EQ(1, cplat_file_id_equals(&handle_id, &path_id));

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// パス側の stat が別実体を返したとき同一性 ID が一致しないことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, file_id_differs_when_path_stat_differs)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file file;
    cplat_file_id handle_id;
    cplat_file_id path_id;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。
    // [状態] - cplat_internal_file_id_equals() から、volume と index の比較の結果を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_file_id_equals(_, _))
        .WillByDefault(compare_file_id_for_test);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_file_id_from_handle() から、volume 11、index 22 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeFd, _, _))
        .WillOnce(
            [](int, cplat_file_id *id_out, cplat_error *)
            {
                set_file_id_for_test(id_out, 11U, 22U);
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - stat() が kPath と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - stat() から、ハンドル側と異なる index 33 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, stat(_, _, _, StrEq(kPath), _))
        .WillOnce(
            [](const char *, int, const char *, const char *, struct stat *st)
            {
                fill_stat(st, 0, 11, 33);
                return 0;
            });

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_APPEND | CPLAT_FILE_OPEN_WRITE_THROUGH,
                        nullptr);              // [手順] - cplat_file_open() を呼び出す。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open); // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    int actual_ret_file_get_id =
        cplat_file_get_id(&file, &handle_id, nullptr); // [手順] - ハンドルを指定して cplat_file_get_id() を呼び出す。
    int actual_ret_file_get_path_id = cplat_file_get_path_id(
        kPath, &path_id, nullptr); // [手順] - パスを指定して cplat_file_get_path_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_id); // [確認_正常系] - cplat_file_get_id() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_file_get_path_id() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_path_id);
    // [確認_正常系] - cplat_file_id_equals() の戻り値が 0 であること。(handle_id と path_id が一致しないことの確認)
    EXPECT_EQ(0, cplat_file_id_equals(&handle_id, &path_id));

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// READ/WRITE フラグを指定しない場合に、既定で書き込み専用としてオープンすることの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, default_access_remains_write_only)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_WRONLY | O_CREAT、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_WRONLY | O_CREAT, 0644)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - write() が kFakeFd、3u を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - write() から書き込み長 3 を返す。
    EXPECT_CALL(mock_unistd_, write(_, _, _, kFakeFd, _, 3u)).WillOnce(Return(3));

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE,
                        nullptr); // [手順] - READ/WRITE を指定せず CREATE のみを指定して cplat_file_open() を呼び出す。
    int actual_ret_file_write = cplat_file_write(
        &file, "abc", 3, nullptr); // [手順] - "abc" と長さ 3 を指定して cplat_file_write() を呼び出す。

    // Assert
    // [確認_正常系] - READ/WRITE 無指定の cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open);
    // [確認_正常系] - 既定 (書き込み専用) の cplat_file_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_file_write);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// CPLAT_FILE_OPEN_WRITE のみを指定した場合に書き込み可能であることの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, explicit_write_only_open_allows_write)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_WRONLY | O_CREAT、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_WRONLY | O_CREAT, 0644)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - write() が kFakeFd、3u を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - write() から書き込み長 3 を返す。
    EXPECT_CALL(mock_unistd_, write(_, _, _, kFakeFd, _, 3u)).WillOnce(Return(3));

    // Act
    int open_result = cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_WRITE,
                                      nullptr); // [手順] - CREATE | WRITE を指定して cplat_file_open() を呼び出す。
    int write_result =
        cplat_file_write(&file, "abc", 3u,
                         nullptr); // [手順] - オープンしたファイルに 3 バイトを指定して cplat_file_write() を呼び出す。

    // Assert
    // [確認_正常系] - CREATE | WRITE の cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, open_result);
    // [確認_正常系] - WRITE のみでオープンした cplat_file_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, write_result);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// CPLAT_FILE_OPEN_READ のみを指定した場合に書き込みが失敗することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, read_only_open_rejects_write)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_RDONLY、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_RDONLY, 0644)).WillOnce(Return(kFakeFd));
    EXPECT_CALL(mock_unistd_, write(_, _, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - write() が呼び出されないこと。(読み取り専用でオープンした後は write() へ進まないことの確認)

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_READ,
                        nullptr); // [手順] - CPLAT_FILE_OPEN_READ のみを指定して cplat_file_open() を呼び出す。
    int actual_ret_file_write =
        cplat_file_write(&file, "x", 1, nullptr); // [手順] - 1 バイトを指定して cplat_file_write() を呼び出す。

    // Assert
    // [確認_正常系] - 読み取り専用の cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open);
    // [確認_異常系] - 読み取り専用ハンドルへの cplat_file_write() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret_file_write);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// CPLAT_FILE_OPEN_READ が存在しないファイルに対して失敗することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, read_only_open_fails_for_missing_file)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - open() が kPath と等しい文字列、O_RDONLY、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、errno に ENOENT を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_RDONLY, 0644))
        .WillOnce(DoAll(Assign(&errno, ENOENT), Return(-1)));

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_READ,
                        nullptr); // [手順] - CREATE を伴わず READ のみを指定して cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - 存在しないファイルに対する cplat_file_open() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret_file_open);
}

// READ | WRITE を指定した場合に読み書き両用でオープンできることの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, read_write_open_allows_write_and_reports_size)
{
    // Arrange
    cplat_file file;
    size_t size = 0;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_RDWR | O_CREAT、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から kFakeFd を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_RDWR | O_CREAT, 0644)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系] - write() が kFakeFd、5u を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - write() から 5 を返す。
    EXPECT_CALL(mock_unistd_, write(_, _, _, kFakeFd, _, 5u)).WillOnce(Return(5));
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、サイズ 5 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 5, 1, 1);
                return 0;
            });

    // Act
    int actual_ret_file_open =
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_READ | CPLAT_FILE_OPEN_WRITE,
                        nullptr); // [手順] - CREATE | READ | WRITE を指定して cplat_file_open() を呼び出す。
    int actual_ret_file_write = cplat_file_write(
        &file, "abcde", 5, nullptr); // [手順] - "abcde" と長さ 5 を指定して cplat_file_write() を呼び出す。
    int actual_ret_file_get_size =
        cplat_file_get_size(&file, &size, nullptr); // [手順] - cplat_file_get_size() を呼び出す。

    // Assert
    // [確認_正常系] - CREATE | READ | WRITE の cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_open);
    // [確認_正常系] - 読み書き両用ハンドルへの cplat_file_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_file_write);
    // [確認_正常系] - cplat_file_get_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_file_get_size);
    // [確認_正常系] - size が 5 であること。(fstat() が設定したサイズ 5 が報告されたことの確認)
    EXPECT_EQ((size_t)5, size);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// CREATE | CREATE_NEW で新規ファイルの作成に成功することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, create_new_succeeds_for_absent_file)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が kPath と等しい文字列、O_RDWR | O_CREAT | O_EXCL、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_RDWR | O_CREAT | O_EXCL, 0644)).WillOnce(Return(kFakeFd));

    // Act
    int actual_ret_file_open = cplat_file_open(
        &file, kPath,
        CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_READ | CPLAT_FILE_OPEN_WRITE,
        nullptr); // [手順] - CREATE | CREATE_NEW | READ | WRITE を指定して cplat_file_open() を呼び出す。

    // Assert
    // [確認_正常系] - 存在しないファイルへの CREATE_NEW の cplat_file_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_file_open);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// CREATE | CREATE_NEW が既存ファイルに対して失敗することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, create_new_fails_for_existing_file)
{
    // Arrange
    cplat_file file;

    cplat_file_init(&file); // [状態] - 未オープンのハンドルを用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - open() が kPath と等しい文字列、O_RDWR | O_CREAT | O_EXCL、0644 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、errno に EEXIST を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, open(_, _, _, StrEq(kPath), O_RDWR | O_CREAT | O_EXCL, 0644))
        .WillOnce(DoAll(Assign(&errno, EEXIST), Return(-1)));

    // Act
    int actual_ret_file_open = cplat_file_open(
        &file, kPath,
        CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_READ | CPLAT_FILE_OPEN_WRITE,
        nullptr); // [手順] - 既存ファイルに対して CREATE | CREATE_NEW を指定して cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - 既存ファイルに対する CREATE_NEW の cplat_file_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_file_open);
}

// cplat_file_set_size が ftruncate に拡張と縮小のサイズを渡すことの確認 (マルチ フェーズ テスト)
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, set_size_extends_and_truncates_file)
{
    // Arrange
    cplat_file file;
    size_t size = 0;

    cplat_file_init(&file);
    // [状態] - CREATE | READ | WRITE でオープンする。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(
        CPLAT_OK,
        cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_READ | CPLAT_FILE_OPEN_WRITE, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ftruncate() が kFakeFd、128 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ftruncate() から 0 を返す。
    EXPECT_CALL(mock_unistd_, ftruncate(_, _, _, kFakeFd, 128)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、サイズ 128 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 128, 1, 1);
                return 0;
            });

    // Act
    int actual_ret_set_size_1 = cplat_file_set_size(
        &file, 128, nullptr); // [手順] - 128 バイトへの拡張を指定して cplat_file_set_size() を呼び出す。
    int actual_ret_get_size_1 = cplat_file_get_size(&file, &size, nullptr);

    // Assert
    // [確認_正常系] - 128 バイトへ拡張する cplat_file_set_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_set_size_1);
    // [確認_正常系] - 1 回目の cplat_file_get_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_get_size_1);
    // [確認_正常系] - size が 128 であること。(fstat() が設定したサイズ 128 が報告されたことの確認)
    EXPECT_EQ((size_t)128, size);

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - ftruncate() が kFakeFd、16 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ftruncate() から 0 を返す。
    EXPECT_CALL(mock_unistd_, ftruncate(_, _, _, kFakeFd, 16)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fstat() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、サイズ 16 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_stat_, fstat(_, _, _, kFakeFd, _))
        .WillOnce(
            [](const char *, int, const char *, int, struct stat *st)
            {
                fill_stat(st, 16, 1, 1);
                return 0;
            });

    // Act_2
    int actual_ret_set_size_2 = cplat_file_set_size(
        &file, 16, nullptr); // [手順] - 16 バイトへの縮小を指定して cplat_file_set_size() を呼び出す。
    int actual_ret_get_size_2 = cplat_file_get_size(&file, &size, nullptr);

    // Assert_2
    // [確認_正常系] - 16 バイトへ縮小する cplat_file_set_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_set_size_2);
    // [確認_正常系] - 2 回目の cplat_file_get_size() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_get_size_2);
    // [確認_正常系] - size が 16 であること。(fstat() が設定したサイズ 16 が報告されたことの確認)
    EXPECT_EQ((size_t)16, size);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// cplat_file_read が read の返却バッファーを呼び出し元へ渡すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, read_returns_written_content)
{
    // Arrange
    cplat_file file;
    char buf[16] = {0};
    size_t read_len = 0;

    cplat_file_init(&file);
    // [状態] - READ でオープンする。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_READ, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - read() が kFakeFd、sizeof(buf) を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - read() から、"abcde" を書き込んで 5 を返す。
    EXPECT_CALL(mock_unistd_, read(_, _, _, kFakeFd, _, sizeof(buf)))
        .WillOnce(
            [](const char *, int, const char *, int, void *out, size_t)
            {
                memcpy(out, "abcde", 6);
                return 5;
            });

    // Act
    int actual_ret_read = cplat_file_read(&file, buf, sizeof(buf), &read_len,
                                          nullptr); // [手順] - 16 バイトを要求して cplat_file_read() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_read); // [確認_正常系] - cplat_file_read() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - read_len が 5 であること。(read() が返した長さ 5 が報告されたことの確認)
    EXPECT_EQ((size_t)5, read_len);
    EXPECT_STREQ("abcde", buf); // [確認_正常系] - buf が "abcde" であること。

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// cplat_file_read がファイル終端で 0 バイトを返すことの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, read_at_end_of_file_returns_zero_length)
{
    // Arrange
    cplat_file file;
    char buf[16] = {0};
    size_t read_len = 0;

    cplat_file_init(&file);
    // [状態] - READ でオープンする。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_READ, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - read() が kFakeFd、sizeof(buf) を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - read() から 1 回目は 2 バイト、2 回目は 0 を返す。
    EXPECT_CALL(mock_unistd_, read(_, _, _, kFakeFd, _, sizeof(buf)))
        .WillOnce(
            [](const char *, int, const char *, int, void *out, size_t)
            {
                memcpy(out, "ab", 3);
                return 2;
            })
        .WillOnce(Return(0));

    // Act
    int actual_ret_read = cplat_file_read(&file, buf, sizeof(buf), &read_len, nullptr);
    size_t first_len = read_len;
    int actual_ret_read_eof = cplat_file_read(&file, buf, sizeof(buf), &read_len,
                                              nullptr); // [手順] - 終端到達後に再度 cplat_file_read() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret_read); // [確認_正常系] - 1 回目の cplat_file_read() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - first_len が 2 であること。(1 回目の read() が返した長さ 2 が報告されたことの確認)
    ASSERT_EQ((size_t)2, first_len);
    // [確認_正常系] - 終端到達後の cplat_file_read() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_read_eof);
    // [確認_正常系] - read_len が 0 であること。(ファイル終端で 2 回目の読み取りバイト数が 0 であることの確認)
    EXPECT_EQ((size_t)0, read_len);

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

// cplat_file_flush が fsync 成功を結果コードへ反映することの確認
// [サブ手順参照 名前=fileTestFixture.SetUp]
TEST_F(fileTest, flush_reports_success)
{
    // Arrange
    cplat_file file;
    cplat_error detail;

    cplat_file_init(&file);
    // [状態] - CREATE | TRUNCATE でオープンする。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_open(&file, kPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_TRUNCATE, nullptr));
    // [状態] - "data" 4 バイトを書き込む。
    // [状態確認] - cplat_file_write() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_write(&file, "data", 4, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fsync() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fsync() から 0 を返す。
    EXPECT_CALL(mock_unistd_, fsync(_, _, _, kFakeFd)).WillOnce(Return(0));

    // Act
    int result =
        cplat_file_flush(&file, &detail); // [手順] - 書き込み済みハンドルを指定して cplat_file_flush() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_file_flush() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, cplat_error_get_domain(&detail));

    // Cleanup
    (void)cplat_file_close(&file, nullptr);
}

#elif defined(PLATFORM_WINDOWS)

namespace
{

const HANDLE kFakeHandle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1234));
const size_t kExtendedThreshold = CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD;

std::string make_drive_path_utf8(size_t total_len)
{
    return "C:\\" + std::string(total_len - 3U, 'a');
}

std::wstring make_drive_path_w(size_t total_len)
{
    return L"C:\\" + std::wstring(total_len - 3U, L'a');
}

std::string make_unc_path_utf8(size_t total_len)
{
    const std::string head = "\\\\server\\share\\";
    return head + std::string(total_len - head.size(), 'u');
}

std::wstring make_unc_path_w(size_t total_len)
{
    const std::wstring head = L"\\\\server\\share\\";
    return head + std::wstring(total_len - head.size(), L'u');
}

void fill_fake_file_id_windows(cplat_file_id *id_out, uint64_t volume, uint64_t index)
{
    id_out->volume = volume;
    std::memcpy(&id_out->index[0], &index, sizeof(index));
    std::memset(&id_out->index[sizeof(index)], 0, sizeof(id_out->index) - sizeof(index));
}

// GetFullPathNameW の差し替え。渡された絶対パスを Win32 の契約どおりにそのまま返す。
DWORD echo_get_full_path_name(const char *, const int, const char *, LPCWSTR file_name, DWORD buffer_capacity,
                              LPWSTR buffer, LPWSTR *)
{
    const DWORD needed = static_cast<DWORD>(std::wcslen(file_name) + 1U);

    if (buffer == nullptr || buffer_capacity < needed)
    {
        return needed;
    }

    std::memcpy(buffer, file_name, static_cast<size_t>(needed) * sizeof(wchar_t));
    return needed - 1U;
}

// [サブ手順 名前=fileTest.setup_windows_path_id_mocks]
void setup_windows_path_id_mocks(Mock_cplat &mock_cplat, Mock_windows &mock_windows)
{
    // [状態] - GetFullPathNameW() が入力の絶対パスをそのまま返すように既定動作を設定する。
    ON_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _))
        .WillByDefault(echo_get_full_path_name);
    // [状態] - CloseHandle() が偽のハンドルに対して TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle)).WillByDefault(Return(TRUE));
    // [状態] - cplat_internal_file_id_from_handle() が既知の識別子を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .WillByDefault(
            [](HANDLE, cplat_file_id *id_out, cplat_error *)
            {
                fill_fake_file_id_windows(id_out, 11U, 22U);
                return CPLAT_OK;
            });
}
// [サブ手順終了]

} // namespace

// cplat_file_get_path_id() が、しきい値未満のドライブの絶対パスを接頭辞なしで CreateFileW() へ渡すことの確認 (Windows)
// [サブ手順参照 名前=fileTest.setup_windows_path_id_mocks]
TEST_F(fileTest, get_path_id_drive_path_below_threshold_has_no_extended_prefix)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id = {};
    cplat_error detail;
    const size_t path_len = kExtendedThreshold - 1U;
    // [状態] - しきい値未満 (247 文字) のドライブ絶対パスを用意する。
    const std::string path = make_drive_path_utf8(path_len);
    const std::wstring expected = make_drive_path_w(path_len);
    setup_windows_path_id_mocks(mock_cplat, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が接頭辞なしのパスと所定のフラグを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected.c_str()), FILE_READ_ATTRIBUTES,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .WillOnce(Return(kFakeHandle));
    EXPECT_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle))
        .Times(1); // [Pre-Assert確認_正常系] - CloseHandle() が 1 回呼び出されること。

    // Act
    int actual_ret = cplat_file_get_path_id(
        path.c_str(), &id, &detail); // [手順] - しきい値未満のドライブ絶対パスで cplat_file_get_path_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_get_path_id() の戻り値が CPLAT_OK であること。
}

// cplat_file_get_path_id() が、しきい値以上のドライブの絶対パスに \\?\ を付けて CreateFileW() へ渡すことの確認 (Windows)
// [サブ手順参照 名前=fileTest.setup_windows_path_id_mocks]
TEST_F(fileTest, get_path_id_drive_path_at_threshold_uses_extended_prefix)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id = {};
    cplat_error detail;
    // [状態] - しきい値 (248 文字) のドライブ絶対パスを用意する。
    const std::string path = make_drive_path_utf8(kExtendedThreshold);
    const std::wstring expected = L"\\\\?\\" + make_drive_path_w(kExtendedThreshold);
    setup_windows_path_id_mocks(mock_cplat, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が \\?\ を前置したパスと所定のフラグを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected.c_str()), FILE_READ_ATTRIBUTES,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .WillOnce(Return(kFakeHandle));
    EXPECT_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle))
        .Times(1); // [Pre-Assert確認_正常系] - CloseHandle() が 1 回呼び出されること。

    // Act
    // [手順] - しきい値の長さのドライブ絶対パスで cplat_file_get_path_id() を呼び出す。
    int actual_ret = cplat_file_get_path_id(path.c_str(), &id, &detail);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_get_path_id() の戻り値が CPLAT_OK であること。
}

// cplat_file_get_path_id() が、しきい値以上の UNC 絶対パスに \\?\UNC\ を付けて CreateFileW() へ渡すことの確認 (Windows)
// [サブ手順参照 名前=fileTest.setup_windows_path_id_mocks]
TEST_F(fileTest, get_path_id_unc_path_at_threshold_uses_extended_unc_prefix)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    cplat_file_id id = {};
    cplat_error detail;
    // [状態] - しきい値 (248 文字) の UNC 絶対パスを用意する。
    const std::string path = make_unc_path_utf8(kExtendedThreshold);
    const std::wstring expected = L"\\\\?\\UNC\\" + make_unc_path_w(kExtendedThreshold).substr(2U);
    setup_windows_path_id_mocks(mock_cplat, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が \\?\UNC\ を前置したパスと所定のフラグを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected.c_str()), FILE_READ_ATTRIBUTES,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .WillOnce(Return(kFakeHandle));
    EXPECT_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle))
        .Times(1); // [Pre-Assert確認_正常系] - CloseHandle() が 1 回呼び出されること。

    // Act
    int actual_ret = cplat_file_get_path_id(
        path.c_str(), &id, &detail); // [手順] - しきい値の長さの UNC 絶対パスで cplat_file_get_path_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_get_path_id() の戻り値が CPLAT_OK であること。
}

#endif /* PLATFORM_ */
