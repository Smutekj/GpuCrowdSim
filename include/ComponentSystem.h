#pragma once

#include <memory>

#include "Utils/ContiguousColony.h"

#include "Systems/System.h"
#include "CollisionSystem.h"
#include "Components.h"


class GameSystems
{
public:
    GameSystems(EntityArray &entity_registry);

    void registerSystem(std::shared_ptr<SystemI> p_system);

    template <class ComponentType>
    ComponentType &get(int entity_id)
    {
        return std::get<ComponentHolder<ComponentType>>(m_components).get(entity_id);
    }

    template <class ComponentType>
    bool has(int entity_id) const
    {
        return std::get<ComponentHolder<ComponentType>>(m_components).has(entity_id);
    }

    template <class... Components>
    void addEntityDelayed(int entity_id, Components &&...comps)
    {
        (addDelayed(std::forward<Components>(comps), entity_id), ...);
    }

    template <class ComponentType>
    void addDelayed(ComponentType &&comp, int entity_id)
    {
        using Decayed = std::decay_t<ComponentType>; // strips & and const
        std::get<ComponentHolder<Decayed>>(m_components).addDelayed(std::forward<ComponentType>(comp), entity_id);
    }
    template <class ComponentType>
    void add(ComponentType &&comp, int entity_id)
    {
        using Decayed = std::decay_t<ComponentType>; // strips & and const
        std::get<ComponentHolder<Decayed>>(m_components).add(std::forward<ComponentType>(comp), entity_id);
    }

    template <class ComponentType>
    void remove(int entity_id)
    {
        std::get<ComponentHolder<ComponentType>>(m_components).erase(entity_id);
    }
    template <class ComponentType>
    void removeDelayed(int entity_id)
    {
        std::get<ComponentHolder<ComponentType>>(m_components).eraseDelayed(entity_id);
    }
    void removeEntity(int entity_id)
    {
        std::apply([entity_id](auto &&...comp_holder)
                   { (comp_holder.erase(entity_id), ...); }, m_components);
    }

    template <class ComponentType>
    utils::ContiguousColony<ComponentType, int> &getComponents()
    {
        return std::get<ComponentHolder<ComponentType>>(m_components).getComponents();
    }

    template <class... Components>
    void addEntity(int id, Components &&...comps)
    {
        (add(std::forward<Components>(comps), id), ...);
    }

    void preUpdate(float dt);
    void update(float dt);
    void postUpdate(float dt);

private:
    EntityArray &m_entity_registry;

    std::vector<std::shared_ptr<SystemI>> m_systems;
    std::tuple<ComponentHolder<TransformComponent>,
                                   ComponentHolder<HealthComponent>,
                                   ComponentHolder<AnimationComponent>,
                                   ComponentHolder<PathComponent>,
                                   ComponentHolder<CollisionComponent>,
                                   ComponentHolder<PhysicsComponent>,
                                   ComponentHolder<TimedEventComponent>,
                                   ComponentHolder<SpriteComponent>,
                                   ComponentHolder<AvoidMeteorsComponent>,
                                   ComponentHolder<BoidComponent>,
                                   ComponentHolder<TargetComponent>> m_components;
};

