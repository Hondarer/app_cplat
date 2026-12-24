#include "ownerOnlyIntegrationTestSupport.h"

#include <cplat/base/result.h>
#include <cplat/crt/file.h>
#include <cplat/runtime/process.h>

class ownerOnlyFileIntegrationTest : public Test
{
  protected:
    // [サブ手順 名前=ownerOnlyFileIntegrationTest.SetUp]
    void SetUp() override
    {
        path_ = "ownerOnlyFileIntegrationTest-" + std::to_string(cplat_process_get_pid()) + ".dat";
        remove_file(path_); // [状態] - 前回の実行のファイルを削除する。
        cplat_file_init(&file_);
    }
    // [サブ手順終了]

    // [サブ手順 名前=ownerOnlyFileIntegrationTest.TearDown]
    void TearDown() override
    {
        (void)cplat_file_close(&file_, nullptr); // [手順] - ファイルを閉じる。
        remove_file(path_);                      // [手順] - ファイルを削除する。
    }
    // [サブ手順終了]

    std::string path_;
    cplat_file file_;
};

// 所有者限定で作成したファイルの権限が、定めた主体だけに限られることの確認
// [サブ手順参照 名前=ownerOnlyFileIntegrationTest.SetUp]
TEST_F(ownerOnlyFileIntegrationTest, owner_only_file_has_exact_protection)
{
    // Arrange
    const std::string expected = owner_only_protection(false); // [状態] - 所有者限定の権限を期待値とする。

    // Pre-Assert

    // Act
    const int actual_ret = cplat_file_open(&file_, path_.c_str(),
                                           CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_WRITE |
                                               CPLAT_FILE_OPEN_OWNER_ONLY,
                                           nullptr); // [手順] - 所有者限定でファイルを新しく作る。
    const std::string actual = protection_of(path_); // [手順] - 作成したファイルの権限を、OS の関数で読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(expected, actual);     // [確認_正常系] - 権限が期待値と完全に一致すること。
}
// [サブ手順参照 名前=ownerOnlyFileIntegrationTest.TearDown]

// 所有者限定を指定しない場合に、所有者限定の権限にならないことの確認 (期待値が常に一致する検査でないことの確認)
// [サブ手順参照 名前=ownerOnlyFileIntegrationTest.SetUp]
TEST_F(ownerOnlyFileIntegrationTest, plain_file_does_not_have_owner_only_protection)
{
    // Arrange
    const std::string owner_only = owner_only_protection(false); // [状態] - 所有者限定の権限を求める。

    // Pre-Assert

    // Act
    const int actual_ret = cplat_file_open(&file_, path_.c_str(), CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_WRITE,
                                           nullptr); // [手順] - 所有者限定を指定せずにファイルを作る。
    const std::string actual = protection_of(path_); // [手順] - 作成したファイルの権限を、OS の関数で読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - cplat_file_open() の戻り値が CPLAT_OK であること。
    EXPECT_NE(std::string("?"), actual); // [確認_正常系] - 権限を読めること。
    EXPECT_NE(owner_only, actual);       // [確認_正常系] - 権限が、所有者限定と異なること。
}
// [サブ手順参照 名前=ownerOnlyFileIntegrationTest.TearDown]
