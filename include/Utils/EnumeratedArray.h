#pragma once

#include <array>

namespace utils
{

    template <class T,
              class IndexT,
              std::size_t MAX_COUNT,
              std::enable_if_t<std::is_enum_v<IndexT>, bool> = true>
    class EnumeratedArray
    {
    public:
        const T &operator[](const IndexT &index) const
        {
            return m_data[(std::size_t)index];
        }

        T &operator[](const IndexT &index)
        {
            return m_data[(std::size_t)index];
        }

        T &operator[](std::size_t index)
        {
            return m_data[index];
        }

        T &at(const IndexT &index)
        {
            return m_data.at((std::size_t)index);
        }

        const T &at(const IndexT &index) const
        {
            return m_data.at((std::size_t)index);
        }
        template <class EnumType, class = std::enable_if_t<std::is_convertible_v<EnumType, T>>>
        const T &at(const EnumType& index) const
        {
            return m_data.at((std::size_t)index);
        }

        std::size_t size() const
        {
            return MAX_COUNT;
        }

        void fill(const T &value)
        {
            m_data.fill(value);
        }
        
        T* data(){
            return m_data.data();
        }

    private:
        std::array<T, MAX_COUNT> m_data;
    };
} // namespace utils