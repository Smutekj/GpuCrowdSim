#pragma once

#include <vector>
#include <cassert>
#include <unordered_set>

namespace utils
{

    template <class DataType, class IdType>
    struct ContiguousColony
    {
        ContiguousColony()
        {
            data.reserve(10000);
            data_ind2id.reserve(10000);
            m_id2data_ind.resize(10000, -1);
        }

        void clear()
        {
            data.clear();
            data_ind2id.clear();
            std::fill(begin(m_id2data_ind), end(m_id2data_ind), -1);
        }

        void reserve(std::size_t new_size)
        {
            data.reserve(new_size);
            data_ind2id.reserve(new_size);
            m_id2data_ind.resize(new_size, -1);
        }

        template <class T>
        void insert(IdType id, T &&datum)
        {
            if (id >= m_id2data_ind.size())
            {
                m_id2data_ind.resize(m_id2data_ind.size() * 2, -1);
            }
            if (m_id2data_ind.at(id) != -1)
            {
                data.at(m_id2data_ind.at(id)) = std::forward<decltype(datum)>(datum);
                return;
            }
            data.emplace_back(std::forward<decltype(datum)>(datum));
            data_ind2id.push_back(id);
            m_id2data_ind.at(id) = data.size() - 1;
        }

        const DataType &get(IdType id) const
        {
            return data.at(m_id2data_ind.at(id));
        }
        DataType &get(IdType id)
        {
            assert(contains(id));
            return data.at(m_id2data_ind.at(id));
        }

        void erase(IdType id)
        {
            assert(m_id2data_ind.at(id) != -1);
            std::size_t data_ind = m_id2data_ind.at(id);
            std::size_t last_ind = data.size() - 1;

            if (data_ind != last_ind)
            {
                IdType swapped_id = data_ind2id.back();
                m_id2data_ind.at(swapped_id) = data_ind;
                data.at(data_ind) = std::move(data.back());
                data_ind2id.at(data_ind) = swapped_id;
            }

            data.pop_back();
            data_ind2id.pop_back();
            m_id2data_ind.at(id) = -1;
        }

        bool isEmpty() const
        {
            return data.empty();
        }

        void checkConsistency() const
        {
            for (auto [entity_id, data_id] : m_id2data_ind)
            {
                assert(data_ind2id.at(data_id) == entity_id);
            }
            for (int data_id = 0; data_id < data_ind2id.size(); ++data_id)
            {
                assert(data_id == m_id2data_ind.at(data_ind2id.at(data_id)));
            }

            //! entity ids should be a permutation of data ids
            // std::unordered_set<int> entity_inds;
            // int max_entity_id = -1;
            // entity_inds.insert(data_ind2id.begin(), data_ind2id.end());
            // for (int data_id = 0; data_id < data_ind2id.size(); ++data_id)
            // {
            //     max_entity_id = std::max(data_ind2id.at(data_id), max_entity_id);
            //     entity_inds.erase(data_id);
            // }
        }

        std::size_t size() const
        {
            return data.size();
        }

        bool contains(IdType id) const
        {
            return id >= 0 && id < m_id2data_ind.size() && m_id2data_ind.at(id) != -1;
        }

    public:
        std::vector<DataType> data;
        std::vector<IdType> data_ind2id;

    private:
        std::vector<IdType> m_id2data_ind;
    };

    template <typename DataType>
    class DynamicObjectPool2
    {
    public:
        template <class T>
        int insert(T &&data)
        {
            int id = reserveIndexForInsertion();
            assert(!m_data.contains(id));
            m_data.insert(id, std::forward<T>(data));
            return id;
        }

        bool contains(int entity_id) const
        {
            return m_data.contains(entity_id);
        }

        int reserveIndexForInsertion()
        {
            int id = m_next_id;
            if (!m_free_list.empty())
            {
                id = m_free_list.back();
                m_free_list.pop_back();
            }
            m_next_id++;

            return id;
        }

        template <class T>
        void insertAt(int index, T &&datum)
        {
            assert(!m_data.contains(index));
            m_data.insert(index, std::forward<T>(datum));
        }

        std::vector<DataType> &data()
        {
            return m_data.data;
        }
        std::vector<int> &getIds()
        {
            return m_data.data_ind2id;
        }

        const DataType &at(int index) const
        {
            assert(m_data.contains(index));
            return m_data.get(index);
        }
        DataType &at(int index)
        {
            assert(m_data.contains(index));
            return m_data.get(index);
        }

        void remove(int id)
        {
            assert(m_data.contains(id));
            m_data.erase(id);
            m_free_list.push_back(id);
            checkFreeListUnique();
            m_next_id--;
            assert(m_next_id >= 0);
        }

        bool checkFreeListUnique()
        {
            std::unordered_set<int> ids;
            for (int id : m_free_list)
            {
                assert(!ids.contains(id));
                ids.insert(id);
            }
            return true;
        }

        void clear()
        {
            m_next_id = 0;
            m_data.clear();
            m_free_list.clear();
        }

    private:
        int m_next_id = 0;
        utils::ContiguousColony<DataType, int> m_data;
        std::vector<int> m_free_list;
    };

} //! namespace utils