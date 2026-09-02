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
        to_insert.emplace_back(component, entity_id);
    }

    void eraseEnqueue(EntityId entity_id)
    {
        to_erase.push_back(entity_id);
    }

    void flushQueues()
    {
        for (EntityId erased_id : to_erase)
        {
            erase(erased_id);
        }
        for (const Component &comp : to_insert)
        {
            m_components.at(m_count) = comp;
            m_component_ids.at(comp.entity_id) = m_count;
            m_count++;
        }

        to_erase.clear();
        to_insert.clear();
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
        m_component_ids.at(entity_id) = NULL_COMPONENT;
        m_count--;

        if (comp_id != last_comp_id)
        {
            m_components.at(comp_id) = std::move(m_components.at(last_comp_id));
            m_component_ids.at(moved_entity_id) = comp_id;
        }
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
    const std::span<const Component> getSpan() const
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
    const T &get(EntityId id) const
    {
        return m_components.at(m_component_ids.at(id)).comp;
    }

    std::size_t size() const
    {
        return m_count;
    }

    std::deque<Component> to_insert;
    std::deque<EntityId> to_erase;

private:
    std::array<Component, CAPACITY + 1> m_components;
    std::array<ComponentId, MAX_ENTITY_COUNT + 1> m_component_ids;
    std::size_t m_count = 0;
};

//! alias so that i don't have to type it each time
template <class CompT>
using CompsHolder = Components<CompT, CompT::COUNT>;