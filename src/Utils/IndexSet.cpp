#include "IndexSet.h"

#include <limits>
#include <cassert>

namespace utils
{

    static constexpr std::size_t UNUSED_INDEX = std::numeric_limits<std::size_t>::max();

    IndexSet::IndexSet()
    {
        m_indices.reserve(4000);
        m_index2position.resize(4000, UNUSED_INDEX);
    }

    bool IndexSet::insert(std::size_t index)
    {
        if (contains(index))
        {
            return false;
        }
        if (index >= m_index2position.size())
        {
            m_index2position.resize(index * 2, UNUSED_INDEX);
        }
        assert(m_index2position.at(index) == UNUSED_INDEX);
        m_index2position.at(index) = m_indices.size();
        m_indices.push_back(index);
        return true;
    }

    bool IndexSet::remove(std::size_t index)
    {
        if (!contains(index))
        {
            return false;
        }
        assert(m_index2position.at(index) != UNUSED_INDEX);
        std::size_t pos = m_index2position.at(index);
        assert(pos >= 0 && pos < m_indices.size());
        std::size_t last_pos = m_indices.size() - 1;
        if (pos != last_pos)
        {
            std::size_t moved_index = m_indices.at(last_pos);
            m_index2position.at(moved_index) = pos;
            m_indices.at(pos) = moved_index;
        }
        m_index2position.at(index) = UNUSED_INDEX;
        m_indices.pop_back();

        return true;
    }
    

    const std::vector<std::size_t> &IndexSet::getIds() const
    {
        return m_indices;
    }

    bool IndexSet::contains(std::size_t index) const
    {
        return index < m_index2position.size() &&
               m_index2position.at(index) != UNUSED_INDEX;
    }

    void IndexSet::clear()
    {
        for (auto &index : m_indices)
        {
            m_index2position[index] = UNUSED_INDEX;
        }
        m_indices.clear();
    }

    bool IndexSet::empty() const
    {
        return m_indices.empty();
    }
} // namespace utils