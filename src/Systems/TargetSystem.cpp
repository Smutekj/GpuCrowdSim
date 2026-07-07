#include "TargetSystem.h"

TargetSystem::TargetSystem(utils::ContiguousColony<TargetComponent, int> &comps, EntityArray &entities)
    : m_components(comps), m_entities(entities)
{
}

void TargetSystem::preUpdate(float dt, EntityArray &entities)
{
    m_entities = entities;
}

void TargetSystem::postUpdate(float dt, EntityArray &entities)
{
    auto &entity_ids = m_components.data_ind2id;
    auto comp_count = m_components.data.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        TargetComponent &comp = m_components.data[comp_id];

        if (comp.p_target)
        {
            comp.target_pos = comp.p_target->getPosition();
        }
        auto dr = comp.target_pos - entities.at(entity_ids[comp_id]).pos;
        auto vel = entities.at(entity_ids[comp_id]).vel;
        float dist_to_target = utils::norm(dr);
        if (dist_to_target > comp.target_radius)
        {
            entities.at(entity_ids[comp_id]).acc += (comp.targetting_strength * dr / dist_to_target - vel);
            comp.target_reached = false;
        }
        else if (!comp.target_reached)
        {
            comp.target_reached = true;
            comp.on_reaching_target();
        }
    }
}

void TargetSystem::update(float dt)
{
    auto comp_count = m_components.data.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &comp = m_components.data[comp_id];

        if (comp.p_target)
        {
            comp.target_pos = comp.p_target->getPosition();
        }
    }
}

void TargetSystem::draw(Renderer &canvas)
{
    std::size_t comp_count = m_components.data.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &comp = m_components.data[comp_id];

        if (comp.p_target)
        {
            auto pos = m_entities.at(m_components.data_ind2id.at(comp_id)).pos;
            canvas.drawLineBatched(comp.target_pos, pos, 0.4, {1, 0, 0, 1});
        }
    }
}