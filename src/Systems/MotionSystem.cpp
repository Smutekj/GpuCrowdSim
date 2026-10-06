#include "MotionSystem.h"

#include "PathFinder.h"
#include "Chunk.h"
#include "GameWorld.h"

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
        entity.vel += (entity.acc - entity.vel * comp.break_factor) * dt;
        assert(!std::isnan(entity.vel.x));
        float speed = utils::norm(entity.vel);
        if (speed > comp.max_vel)
        {
            entity.vel *= comp.max_vel / speed;
            speed = comp.max_vel;
        }
        if (speed > 0.f)
        {
            // entity.orient = entity.vel / (speed + std::numeric_limits<float>::epsilon());
        }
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

        assert(!std::isnan(parent.vel.x));
        entity.pos = parent.pos + utils::rotate(comp.offset, parent.orient);
        entity.orient = entity.orient * (!comp.turns_with_parent) + parent.orient * comp.turns_with_parent;
    }
}


void IntegrationSystem::postUpdate(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        entities.at(entity_id).pos += entities.at(entity_id).vel * dt;
        entities.at(entity_id).acc = {0.f};
    }
}

void MagnetSystem::update(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];

        Vec2 target_dr = entities.at(comp.target_id).pos - entities.at(entity_id).pos;
        float dist = utils::norm(target_dr);
        target_dr /= (dist + TILE_DIM * 0.001f) / comp.radius;
        target_dr *= (dist < comp.radius);
        entities.at(entity_id).vel += comp.strength * target_dr * dt;
    }
}