#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/base/result.h>
#include <cplat/clock/utc_time.h>
#include <cplat/crt/file.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/sys/stat.h>

namespace
{

const char kPath[] = "stat_timestamp.dat";

cplat_utc_time make_timestamp(time_t tv_sec, int64_t tv_nsec)
{
    cplat_utc_time timestamp;

    timestamp.tv_sec = tv_sec;
    timestamp.tv_nsec = tv_nsec;
    return timestamp;
}

// [サブ手順 名前=sysStatTimestampTest.create_file]
void create_file(const char *path)
{
    FILE *stream = cplat_fopen(path, "wb", nullptr);

    ASSERT_NE(nullptr, stream);
    // [状態確認] - cplat_fopen() の戻り値が nullptr 以外であること。
    ASSERT_EQ(1U, cplat_fwrite("x", 1U, 1U, stream, nullptr));
    // [状態確認] - cplat_fwrite() の戻り値が 1U であること。
    ASSERT_EQ(CPLAT_OK, cplat_fclose(stream, nullptr));
    // [状態確認] - cplat_fclose() の戻り値が CPLAT_OK であること。
}
// [サブ手順終了]

} // namespace

class sysStatTimestampTest : public Test
{
  protected:
    // [サブ手順 名前=sysStatTimestampTest.SetUp]
    void SetUp() override
    {
        (void)cplat_remove(kPath, nullptr);
        // [サブ手順参照 名前=sysStatTimestampTest.create_file]
        create_file(kPath);
    }
    // [サブ手順終了]

    // [サブ手順 名前=sysStatTimestampTest.TearDown]
    void TearDown() override
    {
        (void)cplat_remove(kPath, nullptr);
    }
    // [サブ手順終了]
};

/*
 *  _wstat64 が成功したあと GetFileAttributesExW が失敗する経路は、対象パスが
 *  二つの呼び出しの間に消える競合など一時的な状態であり、安定して注入できない。
 *  失敗時は _wstat64 の時刻欄を残して CPLAT_OK を返す。
 */

// 設定した最終更新日時の秒部が cplat_stat の st_mtime と一致することの確認
// [サブ手順参照 名前=sysStatTimestampTest.SetUp]
TEST_F(sysStatTimestampTest, seconds_agree_with_set_modified_timestamp)
{
    // Arrange
    const cplat_utc_time expected = make_timestamp(1300000000, 250000000); // [状態] - サブ秒を含む時刻を用意する。
    cplat_file_stat_t file_stat;

    ASSERT_EQ(CPLAT_OK, cplat_file_set_path_modified_timestamp(kPath, &expected, nullptr));
    // [状態確認] - cplat_file_set_path_modified_timestamp() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret_stat =
        cplat_stat(&file_stat, nullptr, kPath); // [手順] - ファイルのパスを指定して cplat_stat() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_stat); // [確認_正常系] - cplat_stat() の戻り値が CPLAT_OK であること。
    // st_mtime が設定した秒部と一致すること。
    EXPECT_EQ(expected.tv_sec, static_cast<time_t>(file_stat.st_mtime));
    // [確認_正常系] - file_stat.st_mtime が expected.tv_sec と一致すること。
}
// [サブ手順参照 名前=sysStatTimestampTest.TearDown]
