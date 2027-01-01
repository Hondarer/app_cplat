#ifndef OWNER_ONLY_INTEGRATION_TEST_SUPPORT_H
#define OWNER_ONLY_INTEGRATION_TEST_SUPPORT_H

#include <cplat/base/platform.h>
#if defined(PLATFORM_WINDOWS)
    // testfw.h が using namespace std; を行う前に Windows SDK を取り込み、byte のあいまいさを避ける。
    #include <cplat/base/windows_sdk.h>
    #include <sddl.h>
#elif defined(PLATFORM_LINUX)
    #include <sys/stat.h>
    #include <unistd.h>
#endif /* PLATFORM_ */

#include <testfw.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#if defined(PLATFORM_LINUX)

/** ファイルの所有者とモードを、"uid=<所有者> mode=<8 進>" の形で返す。読めない場合は "?" を返す。 */
inline std::string protection_of(const std::string &path)
{
    struct stat st;
    char text[64];

    if (stat(path.c_str(), &st) != 0)
    {
        return "?";
    }

    (void)std::snprintf(text, sizeof(text), "uid=%u mode=%o", static_cast<unsigned int>(st.st_uid),
                        static_cast<unsigned int>(st.st_mode & 07777));

    return text;
}

/** 所有者限定のファイルの、protection_of() の期待値を返す。Linux では owner_is_user を使わない。 */
inline std::string owner_only_protection(bool owner_is_user)
{
    char text[64];

    (void)owner_is_user;
    (void)std::snprintf(text, sizeof(text), "uid=%u mode=600", static_cast<unsigned int>(geteuid()));

    return text;
}

/** ファイルを、ほかのユーザーが読める権限に変える。 */
inline bool share_file(const std::string &path)
{
    return chmod(path.c_str(), 0644) == 0;
}

/** ファイルがあるかを返す。 */
inline bool file_exists(const std::string &path)
{
    return access(path.c_str(), F_OK) == 0;
}

/** ファイルを削除する。 */
inline void remove_file(const std::string &path)
{
    (void)unlink(path.c_str());
}

#elif defined(PLATFORM_WINDOWS)

/** SID の文字列を返す。変換できない場合は "?" を返す。 */
inline std::string sid_to_text(PSID sid)
{
    LPSTR text = nullptr;

    if (sid == nullptr || !ConvertSidToStringSidA(sid, &text))
    {
        return "?";
    }

    const std::string result(text);
    (void)LocalFree(text);

    return result;
}

/** このテストのプロセスのトークンのユーザーの SID の文字列を返す。 */
inline std::string process_user_text()
{
    HANDLE token = nullptr;
    alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE + sizeof(void *)];
    DWORD size = 0U;
    std::string text = "?";

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return text;
    }

    if (GetTokenInformation(token, TokenUser, buffer, static_cast<DWORD>(sizeof(buffer)), &size))
    {
        text = sid_to_text(reinterpret_cast<TOKEN_USER *>(buffer)->User.Sid);
    }

    (void)CloseHandle(token);

    return text;
}

/** 許可の一覧を並べ替えてつなぐ。 */
inline std::string join_aces(std::vector<std::string> aces)
{
    std::string text;

    std::sort(aces.begin(), aces.end());

    for (const std::string &ace : aces)
    {
        text += " [" + ace + "]";
    }

    return text;
}

/** 許可の 1 件を文字列にする。 */
inline std::string ace_text(unsigned int type, unsigned int flags, unsigned long mask, const std::string &sid)
{
    return "type=" + std::to_string(type) + " flags=" + std::to_string(flags) + " mask=" + std::to_string(mask) +
           " sid=" + sid;
}

/** セキュリティ記述子の所有者、継承の停止の有無、すべての許可を文字列で返す。読めない場合は "?" を返す。 */
inline std::string descriptor_text(PSECURITY_DESCRIPTOR descriptor)
{
    SECURITY_DESCRIPTOR_CONTROL control = 0U;
    DWORD revision = 0U;
    PSID owner = nullptr;
    PACL dacl = nullptr;
    BOOL present = FALSE;
    BOOL defaulted = FALSE;
    std::vector<std::string> aces;

    if (!GetSecurityDescriptorControl(descriptor, &control, &revision) ||
        !GetSecurityDescriptorOwner(descriptor, &owner, &defaulted) ||
        !GetSecurityDescriptorDacl(descriptor, &present, &dacl, &defaulted) || dacl == nullptr)
    {
        return "?";
    }

    for (DWORD i = 0U; i < dacl->AceCount; i++)
    {
        void *ace = nullptr;

        if (!GetAce(dacl, i, &ace))
        {
            return "?";
        }

        ACCESS_ALLOWED_ACE *allowed = static_cast<ACCESS_ALLOWED_ACE *>(ace);
        aces.push_back(ace_text(allowed->Header.AceType, allowed->Header.AceFlags, allowed->Mask,
                                sid_to_text((PSID)&allowed->SidStart)));
    }

    return "owner=" + sid_to_text(owner) + " protected=" + ((control & SE_DACL_PROTECTED) != 0 ? "1" : "0") +
           join_aces(aces);
}

/** ファイルの所有者と許可を、descriptor_text() の形で返す。読めない場合は "?" を返す。 */
inline std::string protection_of(const std::string &path)
{
    alignas(SECURITY_DESCRIPTOR) BYTE buffer[4096];
    DWORD needed = 0U;

    if (!GetFileSecurityA(path.c_str(), OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, buffer,
                          static_cast<DWORD>(sizeof(buffer)), &needed))
    {
        return "?";
    }

    return descriptor_text(buffer);
}

/** ハンドルが指す資源の所有者と許可を、descriptor_text() の形で返す。読めない場合は "?" を返す。 */
inline std::string protection_of_handle(HANDLE handle)
{
    alignas(SECURITY_DESCRIPTOR) BYTE buffer[4096];
    DWORD needed = 0U;

    if (!GetKernelObjectSecurity(handle, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, buffer,
                                 static_cast<DWORD>(sizeof(buffer)), &needed))
    {
        return "?";
    }

    return descriptor_text(buffer);
}

/** 所有者を設定しない場合の、新しいファイルの所有者 (トークンの既定の所有者) の SID の文字列を返す。 */
inline std::string default_owner_text()
{
    HANDLE token = nullptr;
    alignas(TOKEN_OWNER) BYTE buffer[sizeof(TOKEN_OWNER) + SECURITY_MAX_SID_SIZE + sizeof(void *)];
    DWORD size = 0U;
    std::string text = "?";

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return text;
    }

    if (GetTokenInformation(token, TokenOwner, buffer, static_cast<DWORD>(sizeof(buffer)), &size))
    {
        text = sid_to_text(reinterpret_cast<TOKEN_OWNER *>(buffer)->Owner);
    }

    (void)CloseHandle(token);

    return text;
}

/** 所有者限定の資源の、protection_of() の期待値を返す。owner_is_user が偽の場合の所有者は、OS の既定とする。 */
inline std::string owner_only_protection(bool owner_is_user)
{
    const std::string user = process_user_text();

    return "owner=" + (owner_is_user ? user : default_owner_text()) + " protected=1" +
           join_aces({ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_ALL_ACCESS, user),
                      ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_ALL_ACCESS, "S-1-5-18"),
                      ace_text(ACCESS_ALLOWED_ACE_TYPE, 0U, FILE_ALL_ACCESS, "S-1-5-32-544")});
}

/** ファイルを、実行ユーザーのほかに Everyone が読める権限に変える。 */
inline bool share_file(const std::string &path)
{
    const std::string sddl = "D:P(A;;FA;;;" + process_user_text() + ")(A;;FR;;;WD)";
    PSECURITY_DESCRIPTOR descriptor = nullptr;

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorA(sddl.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
    {
        return false;
    }

    const BOOL changed =
        SetFileSecurityA(path.c_str(), DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, descriptor);
    (void)LocalFree(descriptor);

    return changed != FALSE;
}

/** ファイルがあるかを返す。 */
inline bool file_exists(const std::string &path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

/** ファイルを削除する。 */
inline void remove_file(const std::string &path)
{
    (void)DeleteFileA(path.c_str());
}

#endif /* PLATFORM_ */

#endif /* OWNER_ONLY_INTEGRATION_TEST_SUPPORT_H */
