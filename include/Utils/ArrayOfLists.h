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

        const DataType &at(IdType id) const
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
        void forEachIndexed(Callback &&action) const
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

    //! holder of components, where each entity can hold multiple components
    template <class DataType,
              class IdType,
              IdType MAX_ENTITY_COUNT,
              IdType MAX_COMPONENT_COUNT>
    class MultiComponentHolder
    {
        static constexpr IdType NULL_COMP = MAX_COMPONENT_COUNT + 1;

        struct Item
        {
            DataType datum;

            IdType entity_id;
            IdType list_id;
        };
        struct ListEntry
        {
            IdType comp_id = NULL_COMP;
            IdType next = NULL_COMP;
        };
        struct EntityList
        {
            IdType head = NULL_COMP;
            IdType tail = NULL_COMP;
            IdType count = 0;
        };

    public:
        MultiComponentHolder() = default;

        DataType *at(IdType id, uint32_t index)
        {
            IdType curr = m_entity_component_lists.at(id).head;

            if(index >= m_entity_component_lists.at(id).count)
            {
                return nullptr;
            }

            for (uint32_t i = 0; i < index; ++i)
            {
                m_component_lists[curr].comp_id;
                curr = m_component_lists[curr].next;
                if(curr == NULL_COMP)
                {
                    return nullptr;
                }
            }

            return &m_components.at(m_component_lists[curr].comp_id).datum;
        }

        bool empty() const
        {
            return m_count == 0;
        }

        bool contains(IdType query) const
        {
            return m_entity_component_lists.at(query).count != 0;
        }

        IdType insert(IdType entity_id, DataType datum)
        {
            assert(m_count < MAX_COMPONENT_COUNT);

            IdType new_id = takeIdFromFreelist();

            EntityList &entity_data = m_entity_component_lists.at(entity_id);

            if (entity_data.count == 0)
            {
                //! initialize new head
                entity_data.head = new_id;
            }
            else
            {
                m_component_lists.at(entity_data.tail).next = new_id;
            }

            entity_data.tail = new_id;

            m_component_lists.at(new_id).next = NULL_COMP;
            m_component_lists.at(new_id).comp_id = m_count;
            m_entity_component_lists.at(entity_id).count++;
            m_components.at(m_count) = {datum, new_id, entity_id};
            m_count++;

            return new_id;
        }

        bool eraseOne(IdType id, int index)
        {
            assert(false);
            return false;
        }

        bool erase(IdType removed_id)
        {
            if (!contains(removed_id))
            {
                return false;
            }

            EntityList &entity_list_data = m_entity_component_lists.at(removed_id);
            assert(m_count >= entity_list_data.count);

            IdType curr = entity_list_data.head;
            while (curr != NULL_COMP)
            {
                ListEntry &list_item = m_component_lists.at(curr);
                IdType removed_comp_id = list_item.comp_id;

                Item &last_item = m_components.at(m_count - 1);
                m_component_lists.at(last_item.list_id).comp_id = removed_comp_id;
                if (removed_comp_id != m_count - 1)
                {
                    m_components.at(removed_comp_id) = std::move(last_item);
                }
                
                list_item.comp_id = NULL_COMP;
                curr = list_item.next;
                m_count--;
            }

            entity_list_data.count = 0;

            //! return to free list
            m_component_lists.at(entity_list_data.tail).next = m_freelist_head;
            m_freelist_head = entity_list_data.head;
            
            m_entity_component_lists.at(removed_id) = {};

            return true;
        }

        //! removes all elements of the list
        void clear()
        {
            m_freelist_head = NULL_COMP;
            m_count = 0;
            m_max_count = 0;
        }

        template <class Callback>
        void forEach(IdType entity_id, Callback &&action)
        {
            IdType curr = m_entity_component_lists.at(entity_id).head;
            while (curr != NULL_COMP)
            {
                ListEntry &list_item = m_component_lists.at(curr);
                IdType comp_id = list_item.comp_id;

                action(m_components[comp_id].datum, m_components[comp_id].entity_id);

                curr = list_item.next;
            }
        }
        template <class Callback>
        void forEach(Callback &&action)
        {
            for (IdType comp_id = 0; comp_id < m_count; ++comp_id)
            {
                action(m_components[comp_id].datum, m_components[comp_id].entity_id);
            }
        }

        IdType size() const
        {
            return m_count;
        }

    private:
        IdType takeIdFromFreelist()
        {
            IdType new_id = m_freelist_head;
            if (m_freelist_head == NULL_COMP)
            {
                new_id = m_max_count;
                m_max_count++;
            }

            m_freelist_head = m_component_lists.at(m_freelist_head).next;
            // assert(m_component_lists.at(m_freelist_head).comp_id == NULL_COMP);

            return new_id;
        }

    private:
        std::array<Item, MAX_COMPONENT_COUNT> m_components;

        std::array<ListEntry, MAX_COMPONENT_COUNT + 2> m_component_lists;
        std::array<EntityList, MAX_ENTITY_COUNT> m_entity_component_lists;

        IdType m_freelist_head = NULL_COMP;
        IdType m_count = 0;
        IdType m_max_count = 0;
    };

} //! namespace utils