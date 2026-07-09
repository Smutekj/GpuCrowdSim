#include "MotionSystem.h"

void MotionSystem::preUpdate(float dt, EntityArray &entities)
{
}

void MotionSystem::update(float dt, EntityArray &entities)
{
    std::size_t comp_count = m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
    }
}

void MotionSystem::postUpdate(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];

        Entity &entity = entities.at(entity_id);
        entity.vel += entity.acc * dt;
        float speed = utils::norm(entity.vel);
        if (speed > comp.max_vel)
        {
            entity.vel *= comp.max_vel / speed;
            speed = comp.max_vel;
        }
        entity.orient = entity.vel / (speed + std::numeric_limits<float>::epsilon());
    }
}

void ParentOffsetSystem::update(float dt, EntityArray &entities)
{
    std::size_t comp_count = m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        Entity &entity = entities.at(entity_id);
        Entity &parent = entities.at(entity.parent);
        
        entity.pos = parent.pos + utils::rotate(comp.offset, parent.orient);
    }
}