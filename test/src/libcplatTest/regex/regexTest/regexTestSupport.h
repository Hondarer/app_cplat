#ifndef REGEX_TEST_SUPPORT_H
#define REGEX_TEST_SUPPORT_H

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/regex/regex_utf8.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

using testing::_;
using testing::Invoke;
using testing::NiceMock;

/**
 *  @brief          regexTest / regexCoverageTest 専用の regex_utf8.h の内部関数の mock 補助手順です。
 *
 *  regex_utf8.cc の直接試験は regexUtf8Test が単独で担うため、
 *  regexTest では mock_cplat の弱リンク内部関数 mock に ON_CALL を設定して UTF-8 変換と
 *  オフセット写像の依存を置き換えます。
 *
 *  保持する状態:
 *  - mock_cplat_: NiceMock<Mock_cplat> の単一インスタンス
 *
 *  初期化条件:
 *  - 各テスト ケースで本クラスの新しいインスタンスを生成します。
 *  - コンストラクターで regex_utf8.h の 5 つの内部関数に対する ON_CALL を
 *    本クラスのテスト専用補助手順へ接続します。
 *  - 例外送出や失敗を注入したケースでは bind_defaults() で既定動作へ戻せます。
 */
class RegexTestUtf8Mock
{
  public:
    RegexTestUtf8Mock()
    {
        bind_defaults();
    }

    NiceMock<Mock_cplat> &mock()
    {
        return mock_cplat_;
    }

    void bind_defaults()
    {
        ON_CALL(mock_cplat_, cplat_internal_regex_utf8_decode(_, _, _, _)).WillByDefault(Invoke(decode_utf8_for_test));
        ON_CALL(mock_cplat_, cplat_internal_regex_utf8_encode(_, _)).WillByDefault(Invoke(encode_utf8_for_test));
        ON_CALL(mock_cplat_, cplat_internal_regex_offset_of_begin(_, _, _))
            .WillByDefault(Invoke(offset_of_begin_for_test));
        ON_CALL(mock_cplat_, cplat_internal_regex_offset_of_end(_, _, _))
            .WillByDefault(Invoke(offset_of_end_for_test));
        ON_CALL(mock_cplat_, cplat_internal_regex_index_of_offset(_, _, _))
            .WillByDefault(Invoke(index_of_offset_for_test));
    }

  private:
    static bool is_low_surrogate(wchar_t unit)
    {
        const unsigned int value = static_cast<unsigned int>(unit) & 0xFFFFU;
        return (value >= 0xDC00U) && (value <= 0xDFFFU);
    }

    static bool is_high_surrogate(wchar_t unit)
    {
        const unsigned int value = static_cast<unsigned int>(unit) & 0xFFFFU;
        return (value >= 0xD800U) && (value <= 0xDBFFU);
    }

    static bool is_inside_pair(const std::wstring &units, std::size_t index)
    {
        if ((index == 0U) || (index >= units.size()))
        {
            return false;
        }
        if (!is_low_surrogate(units[index]))
        {
            return false;
        }
        return is_high_surrogate(units[index - 1U]);
    }

    static bool decode_utf8_for_test(const char *text, std::size_t text_len, std::wstring &units_out,
                                     std::vector<std::size_t> &offsets_out)
    {
        units_out.clear();
        offsets_out.clear();

        if ((text == nullptr) && (text_len != 0U))
        {
            return false;
        }

        std::size_t pos = 0U;
        while (pos < text_len)
        {
            const unsigned int lead = static_cast<unsigned char>(text[pos]);
            std::size_t sequence_len = 0U;
            unsigned long code_point = 0UL;

            if (lead < 0x80U)
            {
                sequence_len = 1U;
                code_point = lead;
            }
            else if ((lead & 0xE0U) == 0xC0U)
            {
                sequence_len = 2U;
                code_point = lead & 0x1FU;
            }
            else if ((lead & 0xF0U) == 0xE0U)
            {
                sequence_len = 3U;
                code_point = lead & 0x0FU;
            }
            else if ((lead & 0xF8U) == 0xF0U)
            {
                sequence_len = 4U;
                code_point = lead & 0x07U;
            }
            else
            {
                return false;
            }

            if ((text_len - pos) < sequence_len)
            {
                return false;
            }

            for (std::size_t k = 1U; k < sequence_len; k++)
            {
                const unsigned int trail = static_cast<unsigned char>(text[pos + k]);
                if ((trail & 0xC0U) != 0x80U)
                {
                    return false;
                }
                code_point = (code_point << 6) | (trail & 0x3FU);
            }

            if ((sequence_len == 2U) && (code_point < 0x80UL))
            {
                return false;
            }
            if ((sequence_len == 3U) && (code_point < 0x800UL))
            {
                return false;
            }
            if ((sequence_len == 4U) && (code_point < 0x10000UL))
            {
                return false;
            }
            if ((code_point >= 0xD800UL) && (code_point <= 0xDFFFUL))
            {
                return false;
            }
            if (code_point > 0x10FFFFUL)
            {
                return false;
            }

            if (code_point < 0x10000UL)
            {
                offsets_out.push_back(pos);
                units_out.push_back(static_cast<wchar_t>(code_point));
            }
            else
            {
                const unsigned long value = code_point - 0x10000UL;
                offsets_out.push_back(pos);
                units_out.push_back(static_cast<wchar_t>(0xD800UL + (value >> 10)));
                offsets_out.push_back(pos);
                units_out.push_back(static_cast<wchar_t>(0xDC00UL + (value & 0x3FFUL)));
            }

            pos += sequence_len;
        }

        offsets_out.push_back(text_len);
        return true;
    }

    static bool encode_utf8_for_test(const std::wstring &units, std::string &text_out)
    {
        text_out.clear();

        std::size_t index = 0U;
        while (index < units.size())
        {
            unsigned long code_point = static_cast<unsigned int>(units[index]) & 0xFFFFU;

            if (is_high_surrogate(units[index]))
            {
                if ((index + 1U) >= units.size())
                {
                    return false;
                }
                if (!is_low_surrogate(units[index + 1U]))
                {
                    return false;
                }

                const unsigned long high = code_point - 0xD800UL;
                const unsigned long low = (static_cast<unsigned int>(units[index + 1U]) & 0xFFFFU) - 0xDC00UL;
                code_point = 0x10000UL + (high << 10) + low;
                index += 2U;
            }
            else if (is_low_surrogate(units[index]))
            {
                return false;
            }
            else
            {
                index++;
            }

            if (code_point < 0x80UL)
            {
                text_out.push_back(static_cast<char>(code_point));
            }
            else if (code_point < 0x800UL)
            {
                text_out.push_back(static_cast<char>(0xC0UL | (code_point >> 6)));
                text_out.push_back(static_cast<char>(0x80UL | (code_point & 0x3FUL)));
            }
            else if (code_point < 0x10000UL)
            {
                text_out.push_back(static_cast<char>(0xE0UL | (code_point >> 12)));
                text_out.push_back(static_cast<char>(0x80UL | ((code_point >> 6) & 0x3FUL)));
                text_out.push_back(static_cast<char>(0x80UL | (code_point & 0x3FUL)));
            }
            else
            {
                text_out.push_back(static_cast<char>(0xF0UL | (code_point >> 18)));
                text_out.push_back(static_cast<char>(0x80UL | ((code_point >> 12) & 0x3FUL)));
                text_out.push_back(static_cast<char>(0x80UL | ((code_point >> 6) & 0x3FUL)));
                text_out.push_back(static_cast<char>(0x80UL | (code_point & 0x3FUL)));
            }
        }

        return true;
    }

    static std::size_t offset_of_begin_for_test(const std::wstring &units, const std::vector<std::size_t> &offsets,
                                                std::size_t index)
    {
        if (offsets.empty())
        {
            return 0U;
        }
        if (index >= offsets.size())
        {
            return offsets.back();
        }
        static_cast<void>(units);
        return offsets[index];
    }

    static std::size_t offset_of_end_for_test(const std::wstring &units, const std::vector<std::size_t> &offsets,
                                              std::size_t index)
    {
        if (offsets.empty())
        {
            return 0U;
        }
        if (index >= offsets.size())
        {
            return offsets.back();
        }
        if (is_inside_pair(units, index))
        {
            return offsets[index + 1U];
        }
        return offsets[index];
    }

    static bool index_of_offset_for_test(const std::vector<std::size_t> &offsets, std::size_t offset,
                                         std::size_t &index_out)
    {
        index_out = 0U;

        const std::vector<std::size_t>::const_iterator found =
            std::lower_bound(offsets.begin(), offsets.end(), offset);
        if (found == offsets.end())
        {
            return false;
        }
        if (*found != offset)
        {
            return false;
        }

        index_out = static_cast<std::size_t>(found - offsets.begin());
        return true;
    }

    NiceMock<Mock_cplat> mock_cplat_;
};

#endif /* REGEX_TEST_SUPPORT_H */
