#include <testfw.h>
#include <cplat/crt/path.h>

class pathIsAbsoluteTest : public Test
{
};

// NULL を渡した場合に 0 が返ることを確認する。
TEST_F(pathIsAbsoluteTest, returns_zero_for_null)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(nullptr); // [手順] - cplat_path_is_absolute() に NULL を渡す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// 空文字列を渡した場合に 0 が返ることを確認する。
TEST_F(pathIsAbsoluteTest, returns_zero_for_empty_string)
{
    // Arrange
    const char *path = ""; // [状態] - 空文字列のパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

#if defined(PLATFORM_LINUX)

// Linux: '/' で始まるパスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, linux_slash_prefix_is_absolute)
{
    // Arrange
    const char *path = "/usr/bin"; // [状態] - '/' で始まるパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Linux: ルートのみのパスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, linux_root_only_is_absolute)
{
    // Arrange
    const char *path = "/"; // [状態] - ルートのみのパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Linux: 相対パスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, linux_relative_path_is_not_absolute)
{
    // Arrange
    const char *path = "usr/bin"; // [状態] - '/' で始まらないパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Linux: '.' で始まる相対パスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, linux_dot_relative_path_is_not_absolute)
{
    // Arrange
    const char *path = "./config"; // [状態] - '.' で始まる相対パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Linux: '..' で始まる相対パスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, linux_dotdot_relative_path_is_not_absolute)
{
    // Arrange
    const char *path = "../parent"; // [状態] - '..' で始まる相対パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Linux: Windows 形式のドライブ付きパスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, linux_windows_drive_path_is_not_absolute)
{
    // Arrange
    const char *path = "C:\\Windows"; // [状態] - Windows 形式のドライブ付きパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

#elif defined(PLATFORM_WINDOWS)

// Windows: 'X:\' で始まるドライブ付きパスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_drive_backslash_is_absolute)
{
    // Arrange
    const char *path = "C:\\Windows"; // [状態] - 'C:\' で始まるパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: 'X:/' で始まるドライブ付きパスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_drive_slash_is_absolute)
{
    // Arrange
    const char *path = "D:/data"; // [状態] - 'D:/' で始まるパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: 小文字のドライブ文字を持つパスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_lowercase_drive_is_absolute)
{
    // Arrange
    const char *path = "c:\\temp"; // [状態] - 小文字の 'c:\' で始まるパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: '\\' で始まる UNC パスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_unc_backslash_is_absolute)
{
    // Arrange
    const char *path = "\\\\server\\share"; // [状態] - '\\' で始まる UNC パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: '//' で始まる UNC パスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_unc_slash_is_absolute)
{
    // Arrange
    const char *path = "//server/share"; // [状態] - '//' で始まる UNC パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: '\\?\' で始まる拡張パスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_extended_path_backslash_question_is_absolute)
{
    // Arrange
    const char *path = "\\\\?\\C:\\long\\path"; // [状態] - '\\?\' で始まる拡張パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: '//?/' で始まる拡張パスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_extended_path_slash_question_is_absolute)
{
    // Arrange
    const char *path = "//?/C:/long/path"; // [状態] - '//?/' で始まる拡張パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: '\\.\' で始まるデバイス パスが絶対パスであることを確認する。
TEST_F(pathIsAbsoluteTest, windows_device_path_is_absolute)
{
    // Arrange
    const char *path = "\\\\.\\PhysicalDrive0"; // [状態] - '\\.\' で始まるデバイス パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 1 であること。
}

// Windows: '\foo' (現在のドライブのルートからの相対) が絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_drive_root_relative_backslash_is_not_absolute)
{
    // Arrange
    const char *path = "\\foo"; // [状態] - '\foo' のパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: '/foo' (現在のドライブのルートからの相対) が絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_drive_root_relative_slash_is_not_absolute)
{
    // Arrange
    const char *path = "/foo"; // [状態] - '/foo' のパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: 'C:foo' (ドライブ相対) が絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_drive_relative_is_not_absolute)
{
    // Arrange
    const char *path = "C:foo"; // [状態] - 'C:foo' (ドライブ相対) のパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: 'C:' だけが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_drive_only_is_not_absolute)
{
    // Arrange
    const char *path = "C:"; // [状態] - 'C:' だけのパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: 通常の相対パスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_relative_path_is_not_absolute)
{
    // Arrange
    const char *path = "foo\\bar"; // [状態] - 通常の相対パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: '.' で始まる相対パスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_dot_relative_path_is_not_absolute)
{
    // Arrange
    const char *path = ".\\config"; // [状態] - '.' で始まる相対パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: '..' で始まる相対パスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_dotdot_relative_path_is_not_absolute)
{
    // Arrange
    const char *path = "..\\parent"; // [状態] - '..' で始まる相対パスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

// Windows: ドライブ文字以外 (数字) で始まるパスが絶対パスではないことを確認する。
TEST_F(pathIsAbsoluteTest, windows_non_drive_letter_is_not_absolute)
{
    // Arrange
    const char *path = "1:\\data"; // [状態] - 数字の後に ':' が続くパスを用意する。

    // Pre-Assert

    // Act
    int actual = cplat_path_is_absolute(path); // [手順] - cplat_path_is_absolute() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual); // [確認_正常系] - cplat_path_is_absolute() の戻り値が 0 であること。
}

#endif /* PLATFORM_ */
