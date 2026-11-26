#pragma once

#include <string>

namespace utils
{
    template <size_t N>
    struct FixedStringLiteral
    {
        char data[N]{};
        consteval FixedStringLiteral(const char (&s)[N]) { std::copy_n(s, N, data); }
        constexpr operator std::string_view() const { return {data, N - 1}; }
    };

} // namespace utils