#ifndef ACCOUNT_SECURITY_WINDOWS_TEST_SUPPORT_H
#define ACCOUNT_SECURITY_WINDOWS_TEST_SUPPORT_H

#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    // testfw.h が using namespace std; を行う前に Windows SDK を取り込み、byte のあいまいさを避ける。
    #include <mock_aclapi.h>
    #include <sddl.h>

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/account/security_windows.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/runtime/process.h>

/** 書き換わったことが分かるように、出力先を埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** SID の文字列を返す。変換できない場合は "?" を返す。 */
inline std::wstring sid_text(PSID sid)
{
    LPWSTR text = nullptr;

    if (sid == nullptr || !ConvertSidToStringSidW(sid, &text))
    {
        return L"?";
    }

    const std::wstring result(text);
    (void)LocalFree(text);

    return result;
}

/** 実行ユーザー (このテストのプロセスのトークンのユーザー) の SID の文字列を、製品の処理を使わずに返す。 */
inline std::wstring current_user_text()
{
    HANDLE token = nullptr;
    alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE + sizeof(void *)];
    DWORD size = 0U;
    std::wstring text = L"?";

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return text;
    }

    if (GetTokenInformation(token, TokenUser, buffer, (DWORD)sizeof(buffer), &size))
    {
        text = sid_text(reinterpret_cast<TOKEN_USER *>(buffer)->User.Sid);
    }

    (void)CloseHandle(token);

    return text;
}

/** 許可の ACE の期待値を、aces_of() と同じ形で組み立てる。 */
inline std::wstring allow(DWORD mask, const std::wstring &sid)
{
    return L"type=0 flags=0 mask=" + std::to_wstring(mask) + L" sid=" + sid;
}

/** DACL のすべての ACE を、種別、フラグ、権利、SID の文字列にして、順に返す。 */
inline std::vector<std::wstring> aces_of(PACL dacl)
{
    std::vector<std::wstring> aces;

    for (DWORD i = 0U; dacl != nullptr && i < dacl->AceCount; i++)
    {
        void *ace = nullptr;

        if (!GetAce(dacl, i, &ace))
        {
            aces.push_back(L"?");
            continue;
        }

        ACCESS_ALLOWED_ACE *allowed = static_cast<ACCESS_ALLOWED_ACE *>(ace);
        aces.push_back(L"type=" + std::to_wstring(allowed->Header.AceType) + L" flags=" +
                       std::to_wstring(allowed->Header.AceFlags) + L" mask=" + std::to_wstring(allowed->Mask) +
                       L" sid=" + sid_text((PSID)&allowed->SidStart));
    }

    return aces;
}

/** SDDL からセキュリティ記述子を作る。`{U}` は実行ユーザーの SID に置き換える。LocalFree() で解放する。作れない場合は nullptr を返す。 */
inline PSECURITY_DESCRIPTOR make_descriptor(const wchar_t *sddl)
{
    std::wstring text(sddl);
    const std::wstring user = current_user_text();
    PSECURITY_DESCRIPTOR descriptor = nullptr;

    for (size_t position = text.find(L"{U}"); position != std::wstring::npos;
         position = text.find(L"{U}", position + user.size()))
    {
        text.replace(position, 3U, user);
    }

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(text.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
    {
        return nullptr;
    }

    return descriptor;
}

#endif /* PLATFORM_WINDOWS */

#endif /* ACCOUNT_SECURITY_WINDOWS_TEST_SUPPORT_H */
