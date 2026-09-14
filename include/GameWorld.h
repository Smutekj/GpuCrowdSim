#pragma once

#include <queue>

#include "Entity.h"
#include "Components.h"
#include "CollisionComponent.h"
#include "ComponentHolder.h"
#include "PostOffice.h"
#include "Utils/ArrayOfLists.h"

class ToolBoxUI;
struct Assets;
class LayersHolder;
class PlayerShip;
class PostOffice;

using OnDeathCallbackFn = std::function<void(EntityId)>;

class GameWorld
{
public:
    GameWorld(PostOffice &messenger);

    void update(float dt);
    void postUpdate(float dt);

    EntityId insertEnqueue(EntityId parent_id = ROOT_ENTITY);
    EntityId insertEntity(EntityId parent_id = ROOT_ENTITY);
    void eraseEnqueue(EntityId id);
    void erase(EntityId id);

    template <class CompT>
    void insertComponent(EntityId entity_id, const CompT &comps)
    {
        std::get<CompsHolder<CompT>>(m_components).insertEnqueue(comps, entity_id);
    }

    template <class... CompT>
    void insertComponent(EntityId entity_id, const CompT &...comps)
    {
        ((std::get<CompsHolder<CompT>>(m_components).insertEnqueue(comps, entity_id)),
         ...);
    }

    template <class CompT>
    void insertComponentForced(const CompT &comp, EntityId entity_id)
    {
        std::get<CompsHolder<CompT>>(m_components).insert(comp, entity_id);
        m_messenger.send(ComponentInsertedEvent<CompT>{comp, entity_id});
    }

    template <class CompT>
    void eraseComponent(EntityId entity_id)
    {
        std::get<CompsHolder<CompT>>(m_components).eraseEnqueue(entity_id);
    }
    template <class CompT>
    CompT &get(EntityId entity_id)
    {
        return std::get<CompsHolder<CompT>>(m_components).get(entity_id);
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

    bool contains(EntityId entity_id)
    {
        return m_entities.at(entity_id).parent != NULL_ENTITY;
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

    void insertQueuedEntities();
    void eraseQueuedEntities();

    void checkEntities();

    size_t insertOnDeathCallback(EntityId id, OnDeathCallbackFn callback);
    bool removeOnDeathCallback(EntityId id, size_t index);
    bool removeOnDeathCallbacks(EntityId id);

private:
    void putOnFreeList(EntityId id);
    EntityId takeFromFreelist();

private:
    int m_current_entity_array = 0;

    EntityId m_freelist_head = NULL_ENTITY;
    EntityId m_max_entity_count = 0;
    EntityId m_entity_count = 0;

    EntityArray m_entities;

    std::tuple<
        CompsHolder<HealthComponent>,
        CompsHolder<TargetComponent>,
        CompsHolder<TimedEventComponent>,
        CompsHolder<SpriteComponent>,
        CompsHolder<RectComponent>,
        CompsHolder<ParentOffsetComponent>,
        CompsHolder<AnimationComponent>,
        CompsHolder<MotionComponent>,
        CompsHolder<CollisionComponent>,
        CompsHolder<LifetimeComponent>,
        CompsHolder<NavigationComponent>,
        CompsHolder<IntegrationComponent>,
        CompsHolder<BoidComponent>,
        CompsHolder<TentaclesComponent>,
        CompsHolder<LightSourceComponent>,
        CompsHolder<MagnetComponent>,
        CompsHolder<PhysicsComponent>>
        m_components;

    std::deque<EntityId> m_to_erase;

    std::array<OnDeathCallbackFn, MAX_ENTITY_COUNT> m_on_death_callbacks;

    PostOffice &m_messenger;

    std::unordered_set<EntityId> ids; //! for debugging?
};