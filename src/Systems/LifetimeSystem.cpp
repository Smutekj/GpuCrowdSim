#include "LifetimeSystem.h"

#include "GameEvents.h"
#include "PostOffice.h"

LifetimeSystem::LifetimeSystem(PostOffice &messenger)
    : m_messenger(messenger)
{
}

void LifetimeSystem::preUpdate(float dt, EntityArray &entities)
{
}

void LifetimeSystem::update(float dt, EntityArray &entities)
{
    std::size_t comp_count = m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        comp.life_time -= dt;
        if (comp.life_time < 0.f)
        {
            comp.on_death(entity_id);
            m_messenger.send<MessageEvent>(KillEntityMessage{entity_id});
        }
    }
}

void LifetimeSystem::postUpdate(float dt, EntityArray &entities)
{
}