#include "regexUtf8Fake.h"

#include <new>
#include <regex>
#include <stdexcept>

namespace
{
int s_decode_mode = REGEX_UTF8_FAKE_REAL;
int s_encode_mode = REGEX_UTF8_FAKE_REAL;
} // namespace

#define cplat_internal_regex_utf8_decode cplat_internal_regex_utf8_decode_real
#define cplat_internal_regex_utf8_encode cplat_internal_regex_utf8_encode_real
#include "../../../../../prod/libsrc/cplat/regex/regex_utf8.cc"
#undef cplat_internal_regex_utf8_decode
#undef cplat_internal_regex_utf8_encode

void test_regex_utf8_set_decode_mode(const int mode)
{
    s_decode_mode = mode;
}

void test_regex_utf8_set_encode_mode(const int mode)
{
    s_encode_mode = mode;
}

namespace
{

void apply_fake_mode(const int mode)
{
    if (mode == REGEX_UTF8_FAKE_THROW_BAD_ALLOC)
    {
        throw std::bad_alloc();
    }
    if (mode == REGEX_UTF8_FAKE_THROW_REGEX_ERROR)
    {
        throw std::regex_error(std::regex_constants::error_stack);
    }
    if (mode == REGEX_UTF8_FAKE_THROW_INT)
    {
        throw 1;
    }
}

} // namespace

namespace cplat
{
namespace regex_detail
{

/* Doxygen コメントは、宣言に記載 */

bool cplat_internal_regex_utf8_decode(const char *text, std::size_t text_len, std::wstring &units_out,
                                      std::vector<std::size_t> &offsets_out)
{
    apply_fake_mode(s_decode_mode);
    if (s_decode_mode == REGEX_UTF8_FAKE_RETURN_FALSE)
    {
        return false;
    }
    return cplat_internal_regex_utf8_decode_real(text, text_len, units_out, offsets_out);
}

/* Doxygen コメントは、宣言に記載 */

bool cplat_internal_regex_utf8_encode(const std::wstring &units, std::string &text_out)
{
    apply_fake_mode(s_encode_mode);
    if (s_encode_mode == REGEX_UTF8_FAKE_RETURN_FALSE)
    {
        return false;
    }
    return cplat_internal_regex_utf8_encode_real(units, text_out);
}

} /* namespace regex_detail */
} /* namespace cplat */
