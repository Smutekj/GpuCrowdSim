#pragma once

#include <utility>
#include <type_traits>

namespace utils
{

    template <class FlagsT,
              class = std::enable_if_t<std::is_enum_v<FlagsT>>>
    class EnumBitField
    {
    private:
        using UnderlyingT = std::underlying_type_t<FlagsT>;

    public:
        constexpr EnumBitField() = default;

        constexpr void set(FlagsT bit)
        {
            m_data |= mask(bit);
        }

        template <FlagsT... flags>
        constexpr void set()
        {
            (set(flags), ...);
        }

        constexpr void unset(FlagsT bit)
        {
            m_data &= ~mask(bit);
        }

        template <FlagsT... flags>
        constexpr void unset()
        {
            (unset(flags), ...);
        }

        constexpr bool isSet(FlagsT bit) const
        {
            return (m_data & mask(bit)) != static_cast<UnderlyingT>(0);
        }

        template <FlagsT bit>
        constexpr bool isSet() const
        {
            return isSet(bit);
        }

    private:
        static constexpr UnderlyingT mask(FlagsT bit)
        {
            return static_cast<UnderlyingT>(1) << static_cast<UnderlyingT>(bit);
        }

        UnderlyingT m_data = 0;
    };

} // namespace utils