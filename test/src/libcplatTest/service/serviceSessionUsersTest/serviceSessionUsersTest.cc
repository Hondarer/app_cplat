#include <testfw.h>
#include <mock_cplat.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <cplat/service/service.h>
#include <cplat/service/service_session_users.h>

using testing::_;
using testing::NiceMock;
using testing::Return;

namespace
{

/** 領域の初期の件数。 */
constexpr size_t k_initial_capacity = 16U;

cplat_session_id make_session_id(const char *text)
{
    cplat_session_id id;

    std::memset(&id, 0, sizeof(id));
    (void)std::snprintf(id.text, sizeof(id.text), "%s", text);
    return id;
}

cplat_account_id make_user_id(const uint32_t uid)
{
    cplat_account_id id;

    std::memset(&id, 0, sizeof(id));
    id.kind = CPLAT_ACCOUNT_KIND_USER;
    id.size = 4U;
    std::memcpy(id.value, &uid, sizeof(uid));
    return id;
}

class serviceSessionUsersTest : public ::testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat;

    void SetUp() override
    {
        cplat_internal_service_session_users_clear();
    }

    void TearDown() override
    {
        cplat_internal_service_session_users_clear();
    }
};

} // namespace

// put した記録を、ユーザーとフラグを含めて get できることの確認
TEST_F(serviceSessionUsersTest, put_and_get_returns_user_and_flags)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id user = make_user_id(1000U);
    cplat_account_id actual_user = {};
    unsigned int actual_flags = 0U;

    // Pre-Assert

    // Act
    int put_ret = cplat_internal_service_session_users_put(
        &session_id, &user, CPLAT_SERVICE_EVENT_FLAG_REMOTE); // [手順] - 記録を追加する。
    int get_ret =
        cplat_internal_service_session_users_get(&session_id, &actual_user, &actual_flags); // [手順] - 記録を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, put_ret); // [確認_正常系] - put の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, get_ret); // [確認_正常系] - get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&user, &actual_user,
                             sizeof(user))); // [確認_正常系] - 取得したユーザーが記録した値と一致すること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_FLAG_REMOTE,
              actual_flags); // [確認_正常系] - 取得したフラグが記録した値と一致すること。
}

// 同じセッション識別子の put が、記録を上書きすることの確認
TEST_F(serviceSessionUsersTest, put_overwrites_existing_record)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_account_id first_user = make_user_id(1000U);
    cplat_account_id second_user = make_user_id(2000U);
    cplat_account_id actual_user = {};
    unsigned int actual_flags = 0xFFFFFFFFU;

    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(
                            &session_id, &first_user,
                            CPLAT_SERVICE_EVENT_FLAG_REMOTE)); // [状態確認] - 1 回目の記録が成功すること。

    // Pre-Assert

    // Act
    int put_ret = cplat_internal_service_session_users_put(&session_id, &second_user,
                                                           0U); // [手順] - 同じセッション識別子で 2 回目の記録をする。
    int get_ret =
        cplat_internal_service_session_users_get(&session_id, &actual_user, &actual_flags); // [手順] - 記録を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, put_ret); // [確認_正常系] - 2 回目の put の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, get_ret); // [確認_正常系] - get の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&second_user, &actual_user,
                             sizeof(second_user))); // [確認_正常系] - 取得したユーザーが 2 回目の値であること。
    EXPECT_EQ(0U, actual_flags);                    // [確認_正常系] - 取得したフラグが 2 回目の値であること。
}

// remove した記録が NOT_FOUND になり、ほかの記録が残ることの確認
TEST_F(serviceSessionUsersTest, remove_makes_record_not_found)
{
    // Arrange
    cplat_session_id removed_id = make_session_id("c1");
    cplat_session_id kept_id = make_session_id("c2");
    cplat_account_id removed_user = make_user_id(1000U);
    cplat_account_id kept_user = make_user_id(2000U);
    cplat_account_id actual_user = {};

    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(&removed_id, &removed_user,
                                                                 0U)); // [状態確認] - 除く対象の記録が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(&kept_id, &kept_user,
                                                                 0U)); // [状態確認] - 残す対象の記録が成功すること。

    // Pre-Assert

    // Act
    cplat_internal_service_session_users_remove(&removed_id); // [手順] - 1 件を除く。
    int removed_ret =
        cplat_internal_service_session_users_get(&removed_id, &actual_user, nullptr); // [手順] - 除いた記録を取得する。
    int kept_ret =
        cplat_internal_service_session_users_get(&kept_id, &actual_user, nullptr); // [手順] - 残した記録を取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, removed_ret); // [確認_正常系] - 除いた記録の get が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_OK, kept_ret);               // [確認_正常系] - 残した記録の get が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&kept_user, &actual_user,
                             sizeof(kept_user))); // [確認_正常系] - 残した記録のユーザーが記録した値と一致すること。

    // Act_2
    cplat_internal_service_session_users_remove(&removed_id); // [手順] - 記録のない識別子を除く。
    kept_ret =
        cplat_internal_service_session_users_get(&kept_id, &actual_user, nullptr); // [手順] - 残した記録を取得する。

    // Assert_2
    EXPECT_EQ(CPLAT_OK,
              kept_ret); // [確認_正常系] - 記録のない識別子の remove の後も、残した記録の get が CPLAT_OK であること。
}

// 17 件目の put で領域が広がり、17 件すべてを get できることの確認
TEST_F(serviceSessionUsersTest, put_grows_storage_and_keeps_all_records)
{
    // Arrange
    char text[16];
    cplat_session_id session_id;
    cplat_account_id user;
    cplat_account_id actual_user;
    unsigned int actual_flags;
    int put_results[17] = {};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_realloc(_, k_initial_capacity, _))
        .Times(1); // [Pre-Assert確認_正常系] - 初回の確保が 16 件分で 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_realloc(_, k_initial_capacity * 2U, _))
        .Times(1); // [Pre-Assert確認_正常系] - 17 件目で 32 件分の再確保が 1 回呼び出されること。

    // Act
    for (uint32_t index = 0U; index < 17U; index++)
    {
        std::snprintf(text, sizeof(text), "s%u", index);
        session_id = make_session_id(text);
        user = make_user_id(1000U + index);
        put_results[index] =
            cplat_internal_service_session_users_put(&session_id, &user, index); // [手順] - 17 件を記録する。
    }

    // Assert
    for (uint32_t index = 0U; index < 17U; index++)
    {
        std::snprintf(text, sizeof(text), "s%u", index);
        session_id = make_session_id(text);
        user = make_user_id(1000U + index);
        actual_flags = 0xFFFFFFFFU;
        EXPECT_EQ(CPLAT_OK, put_results[index]); // [確認_正常系 回数=17] - 各件の put の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, cplat_internal_service_session_users_get(
                                &session_id, &actual_user,
                                &actual_flags)); // [確認_正常系 回数=17] - 各件の get が CPLAT_OK であること。
        EXPECT_EQ(0, std::memcmp(&user, &actual_user,
                                 sizeof(user))); // [確認_正常系 回数=17] - 各件のユーザーが記録した値と一致すること。
        EXPECT_EQ(index, actual_flags);          // [確認_正常系 回数=17] - 各件のフラグが記録した値と一致すること。
    }
}

// 領域の拡張に失敗した場合に OUT_OF_MEMORY を返し、既存の 16 件が残ることの確認
TEST_F(serviceSessionUsersTest, put_returns_out_of_memory_and_keeps_existing_records)
{
    // Arrange
    char text[16];
    cplat_session_id session_id;
    cplat_account_id user;
    cplat_account_id actual_user;
    bool all_recorded = true;

    for (uint32_t index = 0U; index < 16U; index++)
    {
        std::snprintf(text, sizeof(text), "s%u", index);
        session_id = make_session_id(text);
        user = make_user_id(1000U + index);
        if (cplat_internal_service_session_users_put(&session_id, &user, 0U) != CPLAT_OK)
        {
            all_recorded = false;
        }
    }

    ASSERT_TRUE(all_recorded); // [状態確認] - 16 件の記録がすべて成功すること。

    cplat_session_id extra_id = make_session_id("extra");
    cplat_account_id extra_user = make_user_id(9999U);

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_realloc(_, k_initial_capacity * 2U, _))
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - 17 件目で 32 件分の再確保が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から nullptr を返す。

    // Act
    int put_ret = cplat_internal_service_session_users_put(&extra_id, &extra_user, 0U); // [手順] - 17 件目を記録する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, put_ret); // [確認_異常系] - put の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_internal_service_session_users_get(
                                       &extra_id, &actual_user,
                                       nullptr)); // [確認_異常系] - 17 件目の get が CPLAT_ERR_NOT_FOUND であること。

    for (uint32_t index = 0U; index < 16U; index++)
    {
        std::snprintf(text, sizeof(text), "s%u", index);
        session_id = make_session_id(text);
        user = make_user_id(1000U + index);
        EXPECT_EQ(CPLAT_OK, cplat_internal_service_session_users_get(
                                &session_id, &actual_user,
                                nullptr)); // [確認_異常系 回数=16] - 既存の各件の get が CPLAT_OK であること。
        EXPECT_EQ(
            0, std::memcmp(&user, &actual_user,
                           sizeof(user))); // [確認_異常系 回数=16] - 既存の各件のユーザーが記録した値と一致すること。
    }
}

// clear の後に、すべての記録がなくなることの確認
TEST_F(serviceSessionUsersTest, clear_removes_all_records)
{
    // Arrange
    cplat_session_id first_id = make_session_id("c1");
    cplat_session_id second_id = make_session_id("c2");
    cplat_account_id user = make_user_id(1000U);
    cplat_account_id actual_user = {};

    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(&first_id, &user,
                                                                 0U)); // [状態確認] - 1 件目の記録が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(&second_id, &user,
                                                                 0U)); // [状態確認] - 2 件目の記録が成功すること。

    // Pre-Assert

    // Act
    cplat_internal_service_session_users_clear(); // [手順] - すべての記録を除く。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_internal_service_session_users_get(
                                       &first_id, &actual_user,
                                       nullptr)); // [確認_正常系] - 1 件目の get が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_internal_service_session_users_get(
                                       &second_id, &actual_user,
                                       nullptr)); // [確認_正常系] - 2 件目の get が CPLAT_ERR_NOT_FOUND であること。

    // Act_2
    int put_ret = cplat_internal_service_session_users_put(&first_id, &user, 0U); // [手順] - clear の後に記録する。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, put_ret); // [確認_正常系] - clear の後の put の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              cplat_internal_service_session_users_get(
                  &first_id, &actual_user, nullptr)); // [確認_正常系] - clear の後に記録した値を get できること。
}

// NULL と空の引数を拒否し、出力を書き換えないことの確認
TEST_F(serviceSessionUsersTest, null_arguments_are_rejected)
{
    // Arrange
    cplat_session_id session_id = make_session_id("c1");
    cplat_session_id empty_id = make_session_id("");
    cplat_account_id user = make_user_id(1000U);
    cplat_account_id actual_user = make_user_id(7U);
    cplat_account_id untouched_user = actual_user;

    ASSERT_EQ(CPLAT_OK, cplat_internal_service_session_users_put(
                            &session_id, &user, 0U)); // [状態確認] - 取得の確認に使う記録が成功すること。

    // Pre-Assert

    // Act
    int put_null_session = cplat_internal_service_session_users_put(
        nullptr, &user, 0U); // [手順] - セッション識別子に nullptr を指定して put を呼び出す。
    int put_null_user = cplat_internal_service_session_users_put(
        &session_id, nullptr, 0U); // [手順] - ユーザーに nullptr を指定して put を呼び出す。
    int put_empty_session = cplat_internal_service_session_users_put(
        &empty_id, &user, 0U); // [手順] - 空のセッション識別子を指定して put を呼び出す。
    int get_null_session = cplat_internal_service_session_users_get(
        nullptr, &actual_user, nullptr); // [手順] - セッション識別子に nullptr を指定して get を呼び出す。
    int get_null_user = cplat_internal_service_session_users_get(
        &session_id, nullptr, nullptr); // [手順] - ユーザーの格納先に nullptr を指定して get を呼び出す。
    cplat_internal_service_session_users_remove(nullptr); // [手順] - nullptr を指定して remove を呼び出す。
    int get_without_flags = cplat_internal_service_session_users_get(
        &session_id, &actual_user, nullptr); // [手順] - フラグの格納先に nullptr を指定して get を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        put_null_session); // [確認_異常系] - セッション識別子が nullptr の put が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              put_null_user); // [確認_異常系] - ユーザーが nullptr の put が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        put_empty_session); // [確認_異常系] - セッション識別子が空の put が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        get_null_session); // [確認_異常系] - セッション識別子が nullptr の get が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        get_null_user); // [確認_異常系] - ユーザーの格納先が nullptr の get が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_OK,
        get_without_flags); // [確認_正常系] - フラグの格納先が nullptr の get が CPLAT_OK であること。(remove(nullptr) の後も記録が残ることの確認)
    EXPECT_NE(0,
              std::memcmp(
                  &untouched_user, &actual_user,
                  sizeof(actual_user))); // [確認_正常系] - フラグの格納先が nullptr の get がユーザーを書き換えること。
}
