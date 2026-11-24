#pragma once

#include <string>
#include <array>

namespace utils
{
    template <size_t N>
    struct FixedStringLiteral
    {
        char data[N]{};
        consteval FixedStringLiteral(const char (&s)[N]) { std::copy_n(s, N, data); }
        constexpr operator std::string_view() const { return {data, N - 1}; }
    };

    //! \brief an array that
    template <size_t SIZE>
    struct LiteralArray
    {

        //! constract from an array of literals
        consteval LiteralArray(const std::array<const char *, SIZE> &literals)
            : m_literals(literals) {}

        //! constract from a variadic list of literals
        template <typename... Ts>
            requires(sizeof...(Ts) == SIZE && (std::convertible_to<Ts, const char *> && ...))
        consteval LiteralArray(Ts... literals)
            : m_literals{literals...}
        {
        }

        constexpr const char *operator[](std::size_t index) const
        {
            assert(index < SIZE);
            return m_literals[index];
        }

        template <FixedStringLiteral Id>
        consteval uint32_t index_of() const
        {
            constexpr std::string_view sv = Id;

            std::size_t found = SIZE; // "not found" sentinel
            for (std::size_t i = 0; i < SIZE; ++i)
            {
                if (std::string_view(m_literals[i]) == sv)
                {
                    if (found != SIZE)
                    {
                        throw "shader id duplicated"; // compile error if reached
                    }
                    found = i;
                }
            }
            if (found == SIZE)
            {
                throw "shader id missing"; // compile error if reached
            }

            return static_cast<uint32_t>(found);
        }

        constexpr size_t size() const
        {
            return SIZE;
        }

    private:
        std::array<const char *, SIZE> m_literals;
    };

    //! a helpre function so that calling is prettier
    template <FixedStringLiteral Id, size_t SIZE>
    consteval uint32_t index_of(const LiteralArray<SIZE> &literals) 
    {
        return literals.template index_of<Id>();
    }

    // deduction guide to tell the compiler what is SIZE
    template <typename... Ts>
    LiteralArray(Ts...) -> LiteralArray<sizeof...(Ts)>;

}; // namespace utils