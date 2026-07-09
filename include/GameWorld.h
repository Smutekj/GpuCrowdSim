#pragma once

#include <queue>

#include "PostOffice.h"
#include "Entity.h"
#include "Components.h"
#include "CollisionComponent.h"
#include "ComponentHolder.h"

class ToolBoxUI;
struct Assets;
class LayersHolder;
class PlayerShip;

class GameWorld
{
public:
    GameWorld();

    void update(float dt);
    void postUpdate(float dt);

    EntityId insertEnqueue(EntityId parent_id = NULL_ENTITY);
    EntityId insert(EntityId parent_id = NULL_ENTITY);
    void eraseEnqueue(EntityId id);
    void erase(EntityId id);

    template <class CompT>
    void insertComponent(const CompT &comps, EntityId entity_id)
    {
        std::get<CompsHolder<CompT>>(m_components).insertEnqueue(comps, entity_id);
    }

    template <class CompT>
    void insertComponentForced(const CompT &comps, EntityId entity_id)
    {
        std::get<CompsHolder<CompT>>(m_components).insert(comps, entity_id);
    }

    template <class CompT>
    void eraseComponent(EntityId entity_id)
    {
        std::get<CompsHolder<CompT>>(m_components).eraseEnqueue(entity_id);
    }
    template <class CompT>
    void eraseComponentForced(EntityId entity_id)
    {
        std::get<CompsHolder<CompT>>(m_components).erase(entity_id);
    }

    template <class CompT>
    CompsHolder<CompT> &getComponents()
    {
        return std::get<CompsHolder<CompT>>(m_components);
    }

    template <class CompT>
    bool contains(EntityId entity_id)
    {
        return std::get<CompsHolder<CompT>>(m_components).contains(entity_id);
    }

    EntityArray &getEntities();
    Entity &get(EntityId id);
    const Entity &get(EntityId id) const;
    EntityId getId(const Entity &entity) const;

    void addQueuedEntities();
    void eraseQueuedEntities();

private:
    void putOnFreeList(EntityId id);
    EntityId takeFromFreelist();

private:
    int m_current_entity_array = 0;

    EntityId m_freelist_head = NULL_ENTITY;
    EntityId m_max_entity_count = 0;

    EntityArray m_entities;

    std::tuple<
        CompsHolder<HealthComponent>,
        CompsHolder<TargetComponent>,
        CompsHolder<TimedEventComponent>,
        CompsHolder<SpriteComponent>,
        CompsHolder<CollisionComponent>,
        CompsHolder<PhysicsComponent>
        >
        m_components;

    std::deque<EntityId> m_to_erase;
    std::deque<EntityId> m_to_insert;
};
