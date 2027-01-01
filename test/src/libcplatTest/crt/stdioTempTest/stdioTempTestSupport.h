#ifndef STDIO_TEMP_TEST_SUPPORT_H
#define STDIO_TEMP_TEST_SUPPORT_H

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/macro.h>
#include <cplat/base/platform.h>
#include <cplat/crt/stdio.h>
#include <cerrno>
#include <cstring>

#if defined(PLATFORM_LINUX)
    #include <fcntl.h>
    #include <mock_stdio.h>
    #include <mock_unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/temp_dir_internal.h>
    #include <mock_stdio.h>
    #include <mock_windows.h>
    #include <cstdint>
    #include <cwchar>
    #include <string>
    #include <vector>
#endif /* PLATFORM_ */

using testing::_;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

#if defined(PLATFORM_WINDOWS)

namespace
{

// 実在の一時ディレクトリの配下に、長さが dir_wchar_len 文字以上 (区切りを含まない) の作業用のディレクトリを作る。
// 破棄で、作ったディレクトリを削除する。
class TempWorkDir
{
  public:
    explicit TempWorkDir(size_t dir_wchar_len)
    {
        constexpr size_t kBaseWcharCount = MAX_PATH + 2U;
        wchar_t base[kBaseWcharCount] = {};
        const DWORD base_wchar_len = GetTempPathW(static_cast<DWORD>(CPLAT_COUNTOF(base)), base);
        if (base_wchar_len == 0U)
        {
            return;
        }

        std::wstring dir = std::wstring(base) + L"cplat_stdio_temp_" + std::to_wstring(GetCurrentProcessId());
        if (!create_dir(dir))
        {
            return;
        }

        while (dir.size() < dir_wchar_len)
        {
            const size_t remaining = dir_wchar_len - dir.size() - 1U;
            const size_t take = remaining < 50U ? remaining : 50U;
            if (take == 0U)
            {
                break;
            }

            dir += L"\\" + std::wstring(take, L'd');
            if (!create_dir(dir))
            {
                return;
            }
        }

        dir_ = dir;
    }

    ~TempWorkDir()
    {
        for (auto it = created_.rbegin(); it != created_.rend(); ++it)
        {
            (void)RemoveDirectoryW((L"\\\\?\\" + *it).c_str());
        }
    }

    TempWorkDir(const TempWorkDir &) = delete;
    TempWorkDir &operator=(const TempWorkDir &) = delete;

    // 用意したディレクトリ (末尾の区切りを含まない)。用意できなかった場合は空。
    const std::wstring &dir() const
    {
        return dir_;
    }

    // 用意したディレクトリが空であれば true を返す (作成した一時ファイルが削除されたことの確認に使う)。
    bool is_empty() const
    {
        WIN32_FIND_DATAW data;
        const std::wstring pattern = L"\\\\?\\" + dir_ + L"\\*";
        HANDLE find = FindFirstFileW(pattern.c_str(), &data);
        bool empty = true;

        if (find == INVALID_HANDLE_VALUE)
        {
            return true;
        }

        do
        {
            if (std::wcscmp(data.cFileName, L".") != 0 && std::wcscmp(data.cFileName, L"..") != 0)
            {
                empty = false;
            }
        } while (FindNextFileW(find, &data));

        (void)FindClose(find);

        return empty;
    }

  private:
    bool create_dir(const std::wstring &dir)
    {
        if (!CreateDirectoryW((L"\\\\?\\" + dir).c_str(), nullptr))
        {
            return false;
        }

        created_.push_back(dir);

        return true;
    }

    std::vector<std::wstring> created_;
    std::wstring dir_;
};

std::string to_utf8_with_slashes(const std::wstring &text)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<size_t>(size > 0 ? size : 1), '\0');

    if (size > 0)
    {
        (void)WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &result[0], size, nullptr, nullptr);
    }

    result.resize(std::strlen(result.c_str()));

    for (char &ch : result)
    {
        if (ch == '\\')
        {
            ch = '/';
        }
    }

    return result;
}

std::wstring utf8_path_to_backslash_wide(const char *path)
{
    const int capacity = MultiByteToWideChar(CP_UTF8, 0, path, -1, nullptr, 0);
    std::wstring wide(static_cast<size_t>(capacity > 0 ? capacity : 1), L'\0');

    if (capacity > 0)
    {
        (void)MultiByteToWideChar(CP_UTF8, 0, path, -1, &wide[0], capacity);
    }

    wide.resize(std::wcslen(wide.c_str()));

    for (wchar_t &ch : wide)
    {
        if (ch == L'/')
        {
            ch = L'\\';
        }
    }

    return wide;
}

// path が "<dir_utf8>/<prefix>" に続く 16 進 16 文字と ".tmp" であるかを判定する。
bool is_temp_file_path(const std::string &path, const std::string &dir_utf8, const std::string &prefix)
{
    const std::string head = dir_utf8 + "/" + prefix;
    if (path.size() != head.size() + 16U + 4U || path.compare(0, head.size(), head) != 0)
    {
        return false;
    }

    for (size_t i = head.size(); i < head.size() + 16U; ++i)
    {
        if (std::strchr("0123456789abcdef", path[i]) == nullptr)
        {
            return false;
        }
    }

    return path.compare(head.size() + 16U, 4U, ".tmp") == 0;
}

} // namespace

#endif /* PLATFORM_WINDOWS */

#endif /* STDIO_TEMP_TEST_SUPPORT_H */
