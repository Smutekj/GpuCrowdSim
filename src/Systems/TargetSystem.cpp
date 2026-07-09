#include "TargetSystem.h"

#include "Renderer.h"

void TargetSystem::preUpdate(float dt, EntityArray &entities)
{
}

void TargetSystem::postUpdate(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto& [comp, entity_id]  = comps[comp_id];

        if (comp.p_target)
        {
            comp.target_pos = comp.p_target->pos;
        }
        auto dr = comp.target_pos - entities.at(entity_id).pos;
        auto vel = entities.at(entity_id).vel;
        float dist_to_target = utils::norm(dr);
        if (dist_to_target > comp.target_radius)
        {
            entities.at(entity_id).acc += (comp.targetting_strength * dr / dist_to_target - vel);
            comp.target_reached = false;
        }
        else if (!comp.target_reached)
        {
            comp.target_reached = true;
            comp.on_reaching_target();
        }
    }
}

void TargetSystem::update(float dt, EntityArray& entities)
{
    std::size_t comp_count = m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        if (comp.p_target)
        {
            comp.target_pos = comp.p_target->pos;
        }
    }
}

void TargetSystem::draw(Renderer &canvas)
{
    std::size_t comp_count = m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
    }
}