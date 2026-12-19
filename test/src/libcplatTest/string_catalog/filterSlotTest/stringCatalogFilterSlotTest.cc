#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
/* テスト対象が使用する標準ライブラリ関数の mock。Windows で実装オブジェクトを取り込むため、ヘッダーを取り込む */
#include <mock_stdio.h>
#include <mock_stdlib.h>
#include <mock_string.h>

#include "filter_test_catalog.h"

#include <cplat/base/result.h>
#include <cplat/crt/string.h>
#include <cplat/string_catalog/filter.h>
#include <cplat/string_catalog/string_catalog.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

using testing::_;
using testing::NiceMock;
using testing::Return;

namespace
{
/** テストで使用する行数の上限です。 */
const size_t kLineCapacity = 4U;

/** テストで使用する行の容量 [byte] (終端 NUL を含む) です。 */
const size_t kLineSize = 64U;

/**
 *  可変長引数を組み立てて、cplat_string_catalog_filter_slot_vformat へ中継します。
 *
 *  `va_start` の直前の名前付き引数を持たせるため、メンバー関数ではなく通常の関数とします。
 */
int call_slot_vformat(cplat_string_catalog_filter_slot *slot, char *dest, size_t dest_size, int *matched_out,
                      int string_key, ...)
{
    va_list args;
    int ret;

    va_start(args, string_key);
    ret = cplat_string_catalog_filter_slot_vformat(slot, dest, dest_size, matched_out, string_key, args);
    va_end(args);

    return ret;
}
} // namespace

class stringCatalogFilterSlotTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat;

    /** 組み立てた文字列の格納先です。 */
    char dest[64];

    /** 作成したスロットです。 */
    cplat_string_catalog_filter_slot *slot = nullptr;

    // [サブ手順 名前=stringCatalogFilterSlotTest.SetUp]
    void SetUp() override
    {
        memset(dest, 0, sizeof(dest));
        cplat_string_catalog_set_language(CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL);
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterSlotTest.TearDown]
    void TearDown() override
    {
        cplat_string_catalog_filter_slot_dispose(&slot);
    }
    // [サブ手順終了]
};

// 読み書きロックの作成に失敗した場合、作成関数の結果コードを返し、スロットを返さないことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_returns_rwlock_create_result)
{
    // Arrange
    int actual_ret;
    // [状態] - 格納先を非 nullptr の値で初期化する。
    slot = reinterpret_cast<cplat_string_catalog_filter_slot *>(static_cast<uintptr_t>(0x1));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_local_rwlock_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_rwlock_create() から、読み書きロックの作成結果として CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_local_rwlock_create(_)).WillOnce(Return(CPLAT_ERR_UNKNOWN));
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_local_lock_create() が呼び出されないこと。

    // Act
    // [手順] - cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr, kLineCapacity,
                                                         kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// ミューテックスの作成に失敗した場合、作成関数の結果コードを返し、スロットを返さないことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_returns_lock_create_result)
{
    // Arrange
    int actual_ret;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_local_lock_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_create() から、ミューテックスの作成結果として CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_)).WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    EXPECT_CALL(mock_cplat, cplat_local_rwlock_dispose(_))
        .Times(1); // [Pre-Assert確認_異常系] - cplat_local_rwlock_dispose() が 1 回呼び出されること。

    // Act
    // [手順] - cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr, kLineCapacity,
                                                         kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 判定のための読み書きロックを取得できた場合、文字列を組み立てることの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, vformat_formats_when_lock_succeeds)
{
    // Arrange
    int actual_ret;
    int actual_matched = 1;
    // [状態] - スロットを作成する。
    // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr,
                                                                kLineCapacity, kLineSize, &slot));

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_rwlock_lock_shared(_, _))
        .Times(1); // [Pre-Assert確認_正常系] - cplat_local_rwlock_lock_shared() が 1 回呼び出されること。

    // Act
    // [手順] - 条件のないスロットを指定して call_slot_vformat() を呼び出す。
    actual_ret =
        call_slot_vformat(slot, dest, sizeof(dest), &actual_matched, FILTER_TEST_CATALOG_KEY_NUMBER, (int32_t)7);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - call_slot_vformat() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - actual_matched が 0 であること。(条件がないため不一致であることの確認)
    EXPECT_EQ(0, actual_matched);
    // [確認_正常系] - dest が "number 7" であること。(不一致でも文字列を組み立てることの確認)
    EXPECT_STREQ("number 7", dest);
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// カタログに存在しない文字列キーは判定せず、文字列の組み立てへ進むことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, vformat_skips_lock_for_missing_key)
{
    // Arrange
    int actual_ret;
    int actual_matched = 1;
    // [状態] - スロットを作成する。
    // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr,
                                                                kLineCapacity, kLineSize, &slot));

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_rwlock_lock_shared(_, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_local_rwlock_lock_shared() が呼び出されないこと。

    // Act
    // [手順] - 存在しない文字列キーを指定して call_slot_vformat() を呼び出す。
    actual_ret = call_slot_vformat(slot, dest, sizeof(dest), &actual_matched, FILTER_TEST_CATALOG_KEY_MISSING);

    // Assert
    // [確認_異常系] - call_slot_vformat() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    EXPECT_EQ(0, actual_matched); // [確認_異常系] - actual_matched が 0 であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 確認を通らないカタログでは、確認の結果コードを返し、スロットを返さないことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_rejects_malformed_catalog)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    // [手順] - 短い説明が未定義のカタログを指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_malformed_catalog(), nullptr, 0U, nullptr,
                                                         kLineCapacity, kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_MALFORMED_DEFINITION, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 名前解決テーブルに NULL の名前がある場合は拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_rejects_null_key_name)
{
    // Arrange
    const cplat_string_catalog_filter_key_name key_names[] = {{nullptr, FILTER_TEST_CATALOG_KEY_NUMBER, 0U}};
    int actual_ret;

    // Pre-Assert

    // Act
    // [手順] - nullptr の名前を持つテーブルを指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), key_names, 1U, nullptr, kLineCapacity,
                                                         kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 名前解決テーブルにカタログに存在しない文字列キーがある場合は拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_rejects_missing_key_in_key_names)
{
    // Arrange
    const cplat_string_catalog_filter_key_name key_names[] = {{"KEY_MISSING", FILTER_TEST_CATALOG_KEY_MISSING, 0U}};
    int actual_ret;

    // Pre-Assert

    // Act
    // [手順] - カタログに存在しない文字列キーを持つテーブルを指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), key_names, 1U, nullptr, kLineCapacity,
                                                         kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 名前解決テーブルに重複する名前がある場合は拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_rejects_duplicate_key_name)
{
    // Arrange
    const cplat_string_catalog_filter_key_name key_names[] = {{"KEY_NUMBER", FILTER_TEST_CATALOG_KEY_NUMBER, 0U},
                                                              {"KEY_NUMBER", FILTER_TEST_CATALOG_KEY_NUMBER, 0U}};
    int actual_ret;

    // Pre-Assert

    // Act
    // [手順] - 同じ名前が 2 つあるテーブルを指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), key_names, 2U, nullptr, kLineCapacity,
                                                         kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 異なる名前が同じ文字列キーを指す名前解決テーブルは受け付けることの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_accepts_aliases_for_same_key)
{
    // Arrange
    const cplat_string_catalog_filter_key_name key_names[] = {{"KEY_NUMBER", FILTER_TEST_CATALOG_KEY_NUMBER, 0U},
                                                              {"KEY_NUMBER_ALIAS", FILTER_TEST_CATALOG_KEY_NUMBER, 0U}};
    int actual_ret;

    // Pre-Assert

    // Act
    // [手順] - 別名を持つテーブルを指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), key_names, 2U, nullptr, kLineCapacity,
                                                         kLineSize, &slot);

    // Assert
    // [確認_正常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_NE(nullptr, slot); // [確認_正常系] - slot が nullptr 以外であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 項目数が 0 で配列が NULL のカタログは、何もしないカタログとして受け付けることの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_accepts_empty_catalog)
{
    // Arrange
    const cplat_string_catalog empty_catalog = {nullptr, nullptr, 0, 0};
    cplat_string_catalog_filter_state actual_state = CPLAT_STRING_CATALOG_FILTER_STATE_ALWAYS_MATCH;
    int actual_create_ret;
    int actual_test_ret;

    // Pre-Assert

    // Act
    // [手順] - 空のカタログを指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_create_ret =
        cplat_string_catalog_filter_slot_create(&empty_catalog, nullptr, 0U, nullptr, kLineCapacity, kLineSize, &slot);
    // [手順] - 文字列キーを指定して cplat_string_catalog_filter_slot_test() を呼び出す。
    actual_test_ret = cplat_string_catalog_filter_slot_test(slot, FILTER_TEST_CATALOG_KEY_NUMBER, &actual_state);

    // Assert
    // [確認_正常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_create_ret);
    EXPECT_NE(nullptr, slot); // [確認_正常系] - slot が nullptr 以外であること。
    // [確認_正常系] - cplat_string_catalog_filter_slot_test() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_test_ret);
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// スロットの作成に使用したカタログを返すことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, get_catalog_returns_creation_catalog)
{
    // Arrange
    const cplat_string_catalog *actual_catalog;

    // [状態] - スロットを作成する。
    // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr,
                                                                kLineCapacity, kLineSize, &slot));

    // Pre-Assert

    // Act
    // [手順] - cplat_string_catalog_filter_slot_get_catalog() を呼び出す。
    actual_catalog = cplat_string_catalog_filter_slot_get_catalog(slot);

    // Assert
    // [確認_正常系] - cplat_string_catalog_filter_slot_get_catalog() の戻り値が filter_test_catalog() の戻り値と一致すること。
    EXPECT_EQ(filter_test_catalog(), actual_catalog);
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// スロットが NULL の場合は NULL を返すことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, get_catalog_returns_null_for_null_slot)
{
    // Arrange
    const cplat_string_catalog *actual_catalog;

    // Pre-Assert

    // Act
    // [手順] - nullptr を指定して cplat_string_catalog_filter_slot_get_catalog() を呼び出す。
    actual_catalog = cplat_string_catalog_filter_slot_get_catalog(nullptr);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_get_catalog() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, actual_catalog);
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 格納先が NULL の場合は、判定せずに CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, vformat_rejects_null_dest)
{
    // Arrange
    int actual_ret;
    int actual_matched = 1;
    // [状態] - スロットを作成する。
    // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr,
                                                                kLineCapacity, kLineSize, &slot));

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_rwlock_lock_shared(_, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_local_rwlock_lock_shared() が呼び出されないこと。

    // Act
    // [手順] - 格納先に nullptr を指定して call_slot_vformat() を呼び出す。
    actual_ret =
        call_slot_vformat(slot, nullptr, sizeof(dest), &actual_matched, FILTER_TEST_CATALOG_KEY_NUMBER, (int32_t)7);

    // Assert
    // [確認_異常系] - call_slot_vformat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0, actual_matched); // [確認_異常系] - actual_matched が 0 であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// slot または matched_out が NULL の場合も、vformat と format が有効な格納先へ空文字列を格納することの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, vformat_and_format_clear_dest_when_slot_or_matched_out_is_null)
{
    // Arrange
    char null_slot_dest[16];
    char null_matched_dest[16];
    char format_dest[16];
    int actual_matched = 1;
    // [状態] - スロットを作成する。
    // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, nullptr,
                                                                kLineCapacity, kLineSize, &slot));
    memset(null_slot_dest, 'X', sizeof(null_slot_dest)); // [状態] - 格納先へ、書き換わったことが分かる値を入れる。
    memset(null_matched_dest, 'X',
           sizeof(null_matched_dest));             // [状態] - 格納先へ、書き換わったことが分かる値を入れる。
    memset(format_dest, 'X', sizeof(format_dest)); // [状態] - 格納先へ、書き換わったことが分かる値を入れる。

    // Pre-Assert

    // Act
    // [手順] - slot に nullptr を指定して call_slot_vformat() を呼び出す。
    int actual_null_slot = call_slot_vformat(nullptr, null_slot_dest, sizeof(null_slot_dest), &actual_matched,
                                             FILTER_TEST_CATALOG_KEY_NUMBER, (int32_t)7);
    // [手順] - matched_out に nullptr を指定して call_slot_vformat() を呼び出す。
    int actual_null_matched = call_slot_vformat(slot, null_matched_dest, sizeof(null_matched_dest), nullptr,
                                                FILTER_TEST_CATALOG_KEY_NUMBER, (int32_t)7);
    // [手順] - slot と matched_out に nullptr を指定して cplat_string_catalog_filter_slot_format() を呼び出す。
    int actual_format = cplat_string_catalog_filter_slot_format(nullptr, format_dest, sizeof(format_dest), nullptr,
                                                                FILTER_TEST_CATALOG_KEY_NUMBER, (int32_t)7);

    // Assert
    // [確認_異常系] - slot が nullptr の call_slot_vformat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_slot);
    EXPECT_EQ(0, actual_matched);       // [確認_異常系] - actual_matched が 0 であること。
    EXPECT_EQ('\0', null_slot_dest[0]); // [確認_異常系] - null_slot_dest が空文字列であること。
    // [確認_異常系] - matched_out が nullptr の call_slot_vformat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_matched);
    EXPECT_EQ('\0', null_matched_dest[0]); // [確認_異常系] - null_matched_dest が空文字列であること。
    // [確認_異常系] - cplat_string_catalog_filter_slot_format() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_format);
    EXPECT_EQ('\0', format_dest[0]); // [確認_異常系] - format_dest が空文字列であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]

// 分類値の名前に不正な設定がある場合は拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterSlotTest.SetUp]
TEST_F(stringCatalogFilterSlotTest, create_rejects_invalid_category_names)
{
    // Arrange
    const char *const names_with_null[] = {"CRITICAL", nullptr};
    const cplat_string_catalog_filter_category_names invalid_names = {names_with_null, 2U, "レベル", "the level"};
    int actual_ret;

    // Pre-Assert

    // Act
    // [手順] - nullptr の名前を含む設定を指定して cplat_string_catalog_filter_slot_create() を呼び出す。
    actual_ret = cplat_string_catalog_filter_slot_create(filter_test_catalog(), nullptr, 0U, &invalid_names,
                                                         kLineCapacity, kLineSize, &slot);

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, slot); // [確認_異常系] - slot が nullptr であること。
}
// [サブ手順参照 名前=stringCatalogFilterSlotTest.TearDown]
