#ifndef ACCOUNT_TOKEN_LINUX_TEST_SUPPORT_H
#define ACCOUNT_TOKEN_LINUX_TEST_SUPPORT_H

#include <testfw.h>
#include <mock_cplat.h>
#include <mock_grp.h>
#include <mock_pwd.h>

#include <cplat/account/account.h>
#include <cplat/account/account_internal.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/base/result_internal.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <grp.h>
#include <pwd.h>
#include <sys/types.h>

using testing::_;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

/** 確保の失敗を起こす呼び出しの番号 (1 始まり)。0 の場合は失敗させない。 */
extern int g_fail_at;

/** cplat_calloc() と cplat_strdup() の呼び出し回数。 */
extern int g_allocation_calls;

/** 確保して、まだ cplat_free() していない領域の数。 */
extern int g_live_allocations;

/** grouplist_too_small() が記録する、1 回目の要素数。 */
extern int g_first_ngroups;

namespace
{

/** getpwuid_r() の mock が返すユーザーの uid。 */
constexpr uid_t kAliceUid = 1234;

/** getpwuid_r() の mock が返すユーザーの主グループ。 */
constexpr gid_t kAliceGid = 100;

/** 出力先を埋める値。書き換えられたかの判定に使う。 */
constexpr uint8_t kFillByte = 0xA5U;

/** 確保の記録を初期化する。 */
void reset_allocation_tracking(int fail_at)
{
    g_fail_at = fail_at;
    g_allocation_calls = 0;
    g_live_allocations = 0;
}

/** 呼び出し回数を進め、この呼び出しで失敗させるかを返す。 */
bool should_fail_allocation()
{
    g_allocation_calls++;

    return g_fail_at != 0 && g_allocation_calls == g_fail_at;
}

/** cplat_calloc() の mock の動作。失敗の指定がなければ実関数へ委譲し、生きている領域を数える。 */
void *tracked_calloc(size_t count, size_t size)
{
    void *ptr = nullptr;

    if (should_fail_allocation())
    {
        return nullptr;
    }

    ptr = delegate_real_cplat_calloc(count, size);
    if (ptr != nullptr)
    {
        g_live_allocations++;
    }

    return ptr;
}

/** cplat_strdup() の mock の動作。失敗の指定がなければ実関数へ委譲し、生きている領域を数える。 */
char *tracked_strdup(const char *src)
{
    char *ptr = nullptr;

    if (should_fail_allocation())
    {
        return nullptr;
    }

    ptr = delegate_real_cplat_strdup(src);
    if (ptr != nullptr)
    {
        g_live_allocations++;
    }

    return ptr;
}

/** cplat_free() の mock の動作。実関数へ委譲し、生きている領域を数える。 */
void tracked_free(void *ptr)
{
    if (ptr != nullptr)
    {
        g_live_allocations--;
    }

    delegate_real_cplat_free(ptr);
}

/** 確保と解放の記録を、cplat の mock へ設定する。 */
void install_allocation_tracking(NiceMock<Mock_cplat> &mock_cplat, int fail_at)
{
    reset_allocation_tracking(fail_at);
    ON_CALL(mock_cplat, cplat_calloc(_, _)).WillByDefault(Invoke(tracked_calloc));
    ON_CALL(mock_cplat, cplat_strdup(_)).WillByDefault(Invoke(tracked_strdup));
    ON_CALL(mock_cplat, cplat_free(_)).WillByDefault(Invoke(tracked_free));
}

/** 4 [byte] の数値の識別子を作る。 */
cplat_account_id make_number_id(uint32_t number, cplat_account_kind kind)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_number(number, kind, &id);

    return id;
}

/** トークンの出力先を、書き換えられたかが分かる値にする。 */
cplat_account_token *make_filled_token_pointer()
{
    return reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x1000U));
}

/** getpwuid_r() の mock の動作。uid 1234 の "alice" (gid 100、ホスト /home/alice、シェル /bin/bash) が見つかる。 */
int pwuid_found(const char *, int, const char *, uid_t uid, struct passwd *pwd, char *buf, size_t buflen,
                struct passwd **result)
{
    const char *name = "alice";
    const char *home = "/home/alice";
    const char *shell = "/bin/bash";
    size_t offset = 0U;

    std::memset(pwd, 0, sizeof(*pwd));
    pwd->pw_name = buf + offset;
    std::strncpy(buf + offset, name, buflen - offset - 1U);
    offset += std::strlen(name) + 1U;
    pwd->pw_dir = buf + offset;
    std::strncpy(buf + offset, home, buflen - offset - 1U);
    offset += std::strlen(home) + 1U;
    pwd->pw_shell = buf + offset;
    std::strncpy(buf + offset, shell, buflen - offset - 1U);
    pwd->pw_uid = uid;
    pwd->pw_gid = kAliceGid;
    *result = pwd;

    return 0;
}

/** getgrouplist() の mock の動作。補助グループ 3 個 (100、200、300) を返す。 */
int grouplist_three(const char *, int, const char *, const char *, gid_t, gid_t *groups, int *ngroups)
{
    groups[0] = 100;
    groups[1] = 200;
    groups[2] = 300;
    *ngroups = 3;

    return 3;
}

/** getgrouplist() の mock の動作。1 回目の要素数 (32) を記録し、-1 と要素数 40 を返す。 */
int grouplist_too_small(const char *, int, const char *, const char *, gid_t, gid_t *, int *ngroups)
{
    g_first_ngroups = *ngroups;
    *ngroups = 40;

    return -1;
}

} // namespace

#endif /* ACCOUNT_TOKEN_LINUX_TEST_SUPPORT_H */
