#pragma once

#include <array>

namespace utils
{

    template <class DataType, class IdType, std::size_t MAX_SIZE>
    class ArrayOfLists
    {
        static constexpr auto NULL_ELEMENT = std::numeric_limits<IdType>::max();

    public:
        DataType &at(IdType id)
        {
            return data.at(id);
        }

        bool contains(IdType list_head, IdType query) const
        {
            IdType current = list_head;
            while (current != NULL_ELEMENT)
            {
                if (current == query)
                {
                    return true;
                }
                current = data.at(current).next;
            }
            return false;
        }

        IdType add(DataType datum, IdType list_head)
        {
            assert(m_count < data.max_size());

            //! take id from free_list
            if (m_count == m_max_count)
            {
                m_freelist_head = m_max_count;
                m_max_count++;
            }
            m_count++;
            IdType new_id = m_freelist_head;
            m_freelist_head = data.at(m_freelist_head).next;

            //! add animation data;
            data.at(new_id) = datum;

            //! add to front of the list
            if (list_head != NULL_ELEMENT)
            {
                assert(data.at(list_head).prev == NULL_ELEMENT);
                data.at(list_head).prev = new_id;
            }
            data.at(new_id).next = list_head;
            data.at(new_id).prev = NULL_ELEMENT;

            return new_id;
        }

        //! removes one element from the list
        void remove(IdType id, IdType &list_head)
        {
            assert(m_count > 0);

            IdType prev_id = data.at(id).prev;
            IdType next_id = data.at(id).next;

            if (prev_id != NULL_ELEMENT)
            {
                data.at(prev_id).next = next_id;
            }
            if (next_id != NULL_ELEMENT)
            {
                data.at(next_id).prev = prev_id;
            }

            if (id == list_head)
            {
                //! we removed head element, so we must update the head
                list_head = data.at(id).next;
            }

            //! return to free list
            data.at(id).next = m_freelist_head;
            m_freelist_head = id;
            m_count--;
        }
        //! removes all elements of the list
        void clear(IdType &list_head)
        {
            //! return all to free list
            IdType current_id = list_head;
            while (current_id != NULL_ELEMENT)
            {
                IdType next_id = data.at(current_id).next;

                data.at(current_id).next = m_freelist_head;
                m_freelist_head = current_id;
                m_count--;
                assert(m_count >= 0);

                current_id = next_id;
            }

            list_head = NULL_ELEMENT;
        }

    public:
        std::array<DataType, MAX_SIZE> data;

    private:
        IdType m_freelist_head = 0;
        IdType m_count = 0;
        IdType m_max_count = 0;
    };

} //! namespace utils