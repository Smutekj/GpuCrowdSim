#include "ComponentSystem.h"

GameSystems::GameSystems(EntityArray &entity_registry)
    : m_entity_registry(entity_registry)
{
}

void GameSystems::registerSystem(std::shared_ptr<SystemI> p_system)
{
    m_systems.push_back(p_system);
}

void GameSystems::preUpdate(float dt)
{
    for (auto &system : m_systems)
    {
        system->preUpdate(dt, m_entity_registry);
    }
}
void GameSystems::update(float dt)
{
    for (auto &system : m_systems)
    {
        system->update(dt);
    }
}

void GameSystems::postUpdate(float dt)
{
    for (auto &system : m_systems)
    {
        system->postUpdate(dt, m_entity_registry);
    }

    //! add components to their holders at the end of update steps
    std::apply(([](auto &&...comps)
                { (comps.addWaiting(), ...); }),
               m_components);
    std::apply(([](auto &&...comps)
                { (comps.removeWaiting(), ...); }),
               m_components);
}