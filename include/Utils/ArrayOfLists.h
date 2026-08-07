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

    template <class DataType, class IdType, std::size_t MAX_SIZE>
    class ArrayList
    {
        static constexpr IdType HEAD_ELEMENT = MAX_SIZE;
        static constexpr IdType NULL_ELEMENT = MAX_SIZE + 1;
        struct Item
        {
            DataType datum;

            IdType next = NULL_ELEMENT;
            IdType prev = NULL_ELEMENT;
        };

    public:
        ArrayList()
        {
            m_data.at(HEAD_ELEMENT).next = HEAD_ELEMENT;
            m_data.at(HEAD_ELEMENT).prev = HEAD_ELEMENT;
        }

        DataType &at(IdType id)
        {
            return m_data.at(id).datum;
        }
        const DataType &at(IdType id)const
        {
            return m_data.at(id).datum;
        }

        bool empty() const
        {
            return m_count == 0;
        }

        bool contains(IdType query) const
        {
            return query < m_max_count &&
                   m_data.at(query).prev != NULL_ELEMENT;
        }

        IdType insert(DataType datum)
        {
            assert(m_count < MAX_SIZE);

            IdType new_id = takeIdFromFreelist();

            //! add to back of the list
            //! tail always points to head
            IdType tail_id = m_data.at(HEAD_ELEMENT).prev;
            m_data.at(new_id) = {
                .datum = datum,
                .next = HEAD_ELEMENT,
                .prev = tail_id,
            };
            m_data.at(tail_id).next = new_id;
            m_data.at(HEAD_ELEMENT).prev = new_id;
            return new_id;
        }

        //! removes one element from the list
        bool erase(IdType id)
        {
            if (!contains(id))
            {
                return false;
            }
            assert(m_count > 0);

            IdType prev_id = m_data.at(id).prev;
            IdType next_id = m_data.at(id).next;

            m_data.at(prev_id).next = next_id;
            m_data.at(next_id).prev = prev_id;

            returnToFreelist(id);

            return true;
        }
        //! removes all elements of the list
        void clear()
        {
            m_data.at(HEAD_ELEMENT).next = HEAD_ELEMENT;
            m_data.at(HEAD_ELEMENT).prev = HEAD_ELEMENT;
            m_freelist_head = NULL_ELEMENT;
            m_count = 0;
            m_max_count = 0;
        }

        template <class Callback>
        void forEach(Callback &&action)
        {
            IdType current_id = m_data.at(HEAD_ELEMENT).next;
            while (current_id != HEAD_ELEMENT)
            {
                action(m_data.at(current_id).datum);
                current_id = m_data.at(current_id).next;
            }
        }

        template <class Callback>
        void forEachIndexed(Callback &&action)
        {
            IdType current_id = m_data.at(HEAD_ELEMENT).next;
            while (current_id != HEAD_ELEMENT)
            {
                action(m_data.at(current_id).datum, current_id);
                current_id = m_data.at(current_id).next;
            }
        }
        template <class Callback>
        void forEachIndexed(Callback &&action)const
        {
            IdType current_id = m_data.at(HEAD_ELEMENT).next;
            while (current_id != HEAD_ELEMENT)
            {
                action(m_data.at(current_id).datum, current_id);
                current_id = m_data.at(current_id).next;
            }
        }

        template <class Callback>
        int find(Callback &&action) const
        {
            IdType current_id = m_data.at(HEAD_ELEMENT).next;
            while (current_id != HEAD_ELEMENT)
            {
                if (action(m_data.at(current_id).datum))
                {
                    return current_id;
                }
                current_id = m_data.at(current_id).next;
            }
            return -1;
        }

        IdType size() const
        {
            return m_count;
        }

    private:
        IdType takeIdFromFreelist()
        {
            IdType new_id = m_freelist_head;
            if (m_freelist_head == NULL_ELEMENT)
            {
                new_id = m_max_count;
                m_max_count++;
            }

            m_freelist_head = m_data.at(m_freelist_head).next;
            m_count++;

            return new_id;
        }

        void returnToFreelist(IdType id)
        {
            m_data.at(id).next = m_freelist_head;
            m_data.at(id).prev = NULL_ELEMENT;
            m_freelist_head = id;
            m_count--;
        }

    private:
        std::array<Item, MAX_SIZE + 2> m_data;

        IdType m_freelist_head = NULL_ELEMENT;
        IdType m_count = 0;
        IdType m_max_count = 0;
    };

} //! namespace utils