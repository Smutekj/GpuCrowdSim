#pragma once

#include <array>
#include <span>
#include <deque>
#include <cstdint>

#include "Entity.h"

using ComponentId = uint32_t;
template <class T, ComponentId CAPACITY>
struct Components
{
    inline static ComponentId NULL_COMPONENT = CAPACITY;

    struct Component
    {
        T comp;
        EntityId entity_id = NULL_ENTITY;
    };

    Components()
    {
        m_component_ids.fill(NULL_COMPONENT);
    }

    void insert(const T &component, EntityId entity_id)
    {
        m_components.at(m_count) = {component, entity_id};
        m_component_ids.at(entity_id) = m_count;
        m_count++;
    }

    void insertEnqueue(const T &component, EntityId entity_id)
    {
        m_to_insert.push_back({component, entity_id});
    }
    void eraseEnqueue(EntityId entity_id)
    {
        m_to_erase.push_back(entity_id);
    }

    void flushQueues()
    {
        for (EntityId erased_id : m_to_erase)
        {
            erase(erased_id);
        }
        for (const Component &comp : m_to_insert)
        {
            m_components.at(m_count) = comp;
            m_component_ids.at(comp.entity_id) = m_count;
            m_count++;
        }
    }

    bool erase(EntityId entity_id)
    {
        if (m_count == 0)
        {
            return false;
        }

        ComponentId comp_id = m_component_ids.at(entity_id);
        ComponentId last_comp_id = m_count - 1;
        EntityId moved_entity_id = m_components.at(last_comp_id).entity_id;

        if constexpr (!std::is_trivially_constructible_v<T>)
        {
            std::destroy_at(m_components.begin() + comp_id);
        }

        m_components.at(comp_id) = m_components.at(last_comp_id);
        m_component_ids.at(moved_entity_id) = entity_id;
        m_component_ids.at(entity_id) = NULL_COMPONENT;
        m_count--;
        return true;
    }

    bool contains(EntityId entity_id) const
    {
        return m_component_ids.at(entity_id) != NULL_COMPONENT;
    }

    std::span<Component> getSpan()
    {
        return {m_components.begin(), m_components.begin() + m_count};
    }

    std::array<Component, CAPACITY + 1> &getAll()
    {
        return m_components;
    }

    T &get(EntityId id)
    {
        return m_components.at(m_component_ids.at(id)).comp;
    }

    std::size_t size() const
    {
        return m_count;
    }

private:
    std::array<Component, CAPACITY + 1> m_components;
    std::array<ComponentId, MAX_ENTITY_COUNT + 1> m_component_ids;
    std::size_t m_count = 0;

    std::deque<Component> m_to_insert;
    std::deque<EntityId> m_to_erase;
};

//! alias so that i don't have to type it each time
template <class CompT>
using CompsHolder = Components<CompT, CompT::COUNT>;