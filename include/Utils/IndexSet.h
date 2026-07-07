#pragma once

#include <vector>

namespace utils
{
    class IndexSet
    {
    public:
        IndexSet();

        bool insert(std::size_t index);
        bool remove(std::size_t index);

        const std::vector<std::size_t> &getIds() const;
        bool contains(std::size_t index) const;
        bool empty() const;
        void clear();

    private:
        std::vector<std::size_t> m_indices;
        std::vector<std::size_t> m_index2position;
    };

} // namespace utils