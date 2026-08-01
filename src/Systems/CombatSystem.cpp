#include "CombatSystem.h"

#include "GameEvents.h"
#include "PostOffice.h"
#include "GameWorld.h"

CombatSystem::CombatSystem(PostOffice &messenger, GameWorld &world)
    : m_messenger(messenger),
      m_world(world)
{
}

CombatSystem::CombatSystem(CombatSystem &&other)
    : m_messenger(other.m_messenger),
      m_world(other.m_world)
{
    m_combat_event_listener.subscribe(m_messenger,
                                      [this](const CombatEvent &event)
                                      {
                                          m_events.push_back(event);
                                      });
}

void CombatSystem::preUpdate(float dt, EntityArray &entities)
{
}

void CombatSystem::update(float dt, EntityArray &entities)
{
}

void CombatSystem::postUpdate(float dt, EntityArray &entities)
{
    for (CombatEvent &event : m_events)
    {
        m_world.get<CombatComponent>(event.target).health -= event.damage;
    }
    m_events.clear();

    std::size_t comp_count = m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        if (comp.health <= 0)
        {
            m_messenger.send<MessageEvent>(KillEntityMessage{entity_id});
        }
    }
}