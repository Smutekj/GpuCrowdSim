#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <type_traits>

namespace utils
{

    template <class DataType, std::size_t MAX_INDEX_VALUE, std::size_t ALIGNEMENT = 16>
    struct StaticStack
    {
        template <
            class T,
            class = std::enable_if_t<std::is_same_v<std::decay_t<T>, DataType>>>
        bool push(T &&datum)
        {
            if (m_count >= MAX_INDEX_VALUE)
            {
                return false;
            }
            m_data[m_count] = std::forward<T>(datum);
            m_count++;
            return true;
        }

        void clear()
        {
            m_count = 0;
        }

        DataType *data()
        {
            return m_data.data();
        }

        std::size_t dataSize() const
        {
            return m_count * sizeof(DataType);
        }

        uint32_t count() const
        {
            return m_count;
        }

    private:
        alignas(ALIGNEMENT) uint32_t m_count = 0;
        std::array<DataType, MAX_INDEX_VALUE> m_data;
    };

} // namespace utils