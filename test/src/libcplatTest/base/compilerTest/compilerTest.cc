#include <testfw.h>

#include <cplat/base/compiler.h>

#include <cstddef>
#include <type_traits>

namespace
{
struct countofEntry
{
    int id;
    int value;
};
} // namespace

class compilerTest : public Test
{
};

// 要素の型ごとに、CPLAT_COUNTOF が宣言した要素数を返すことの確認
TEST_F(compilerTest, countof_returns_declared_element_count)
{
    // Arrange
    int int_array[5] = {0};
    wchar_t wchar_array[7] = {0};
    countofEntry struct_array[3] = {};
    const char *pointer_array[4] = {nullptr};

    // Pre-Assert

    // Act
    // [手順] - 要素の型が異なる配列に CPLAT_COUNTOF を適用する。
    size_t int_count = CPLAT_COUNTOF(int_array);
    size_t wchar_count = CPLAT_COUNTOF(wchar_array);
    size_t struct_count = CPLAT_COUNTOF(struct_array);
    size_t pointer_count = CPLAT_COUNTOF(pointer_array);

    // Assert
    EXPECT_EQ(5U, int_count);     // [確認_正常系] - int の配列で宣言した要素数 5 を返すこと。
    EXPECT_EQ(7U, wchar_count);   // [確認_正常系] - wchar_t の配列で宣言した要素数 7 を返すこと。
    EXPECT_EQ(3U, struct_count);  // [確認_正常系] - 構造体の配列で宣言した要素数 3 を返すこと。
    EXPECT_EQ(4U, pointer_count); // [確認_正常系] - ポインターの配列で宣言した要素数 4 を返すこと。
}

// 2 次元の配列で、最も外側の要素数 (行の数) を返し、行を渡すと列の数を返すことの確認
TEST_F(compilerTest, countof_returns_row_count_and_column_count_for_two_dimensional_array)
{
    // Arrange
    int matrix[3][4] = {{0}};

    // Pre-Assert

    // Act
    // [手順] - 2 次元の配列と、その 1 行目に CPLAT_COUNTOF を適用する。
    size_t row_count = CPLAT_COUNTOF(matrix);
    size_t column_count = CPLAT_COUNTOF(matrix[0]);

    // Assert
    EXPECT_EQ(3U, row_count);    // [確認_正常系] - 2 次元の配列で行の数 3 を返すこと。
    EXPECT_EQ(4U, column_count); // [確認_正常系] - 行を渡すと列の数 4 を返すこと。
}

// 結果が整数定数式として、static_assert と配列の要素数に使えることの確認
TEST_F(compilerTest, countof_is_usable_as_integral_constant_expression)
{
    // Arrange
    static const int table[6] = {0};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - static_assert で要素数 6 と比較でき、コンパイルが通ること。
    static_assert(CPLAT_COUNTOF(table) == 6U, "CPLAT_COUNTOF must be an integral constant expression");

    // Act
    // [手順] - CPLAT_COUNTOF の結果を配列の要素数に使って、別の配列を宣言する。
    /* 文字列の大きさの例外: array-size-expression - CPLAT_COUNTOF が整数定数式であることを、配列の要素数へ直接書いて確かめる試験であり、文字列の容量ではない。 */
    char derived[CPLAT_COUNTOF(table)] = {0};

    // Assert
    EXPECT_EQ(6U, sizeof(derived)); // [確認_正常系] - 結果を要素数にした char の配列が 6 [byte] になること。
}

// 結果の型が size_t であることの確認
TEST_F(compilerTest, countof_result_type_is_size_t)
{
    // Arrange
    int values[2] = {0};

    // Pre-Assert

    // Act
    // [手順] - CPLAT_COUNTOF の結果の型を調べる。
    bool is_size_t = std::is_same<decltype(CPLAT_COUNTOF(values)), size_t>::value;

    // Assert
    EXPECT_TRUE(is_size_t); // [確認_正常系] - 結果の型が size_t であること。
}
