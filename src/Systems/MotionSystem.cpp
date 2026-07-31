#include "MotionSystem.h"

#include "PathFinder.h"
#include "Chunk.h"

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
            entity.orient = entity.vel / (speed + std::numeric_limits<float>::epsilon());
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
    }
}

void NavigationSystem::update(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];

        Entity &entity = entities.at(entity_id);

        //! shorten the path if next_next point is visible
        RayCastResultDirect cast = rayCastDirect(g_map, entity.pos, comp.next_next);
        if (cast.reached_target)
        {
            comp.next = comp.next_next;
            comp.needs_next = true;
        }

        comp.target = comp.target_entity ? comp.target_entity->pos : comp.target;

        cast = rayCastDirect(g_map, entity.pos, comp.target);
        if (!comp.target_visible && cast.reached_target)
        {
            comp.on_target_visible(comp);
        }
        else if (comp.target_visible && !cast.reached_target)
        {
            comp.on_target_disappear(comp);
        }
        comp.target_visible = cast.reached_target;

        if (!comp.active)
        {
            continue;
        }

        if (comp.needs_next)
        {
            std::deque<utils::Vector2f> path = findPath(entity.pos, comp.target);
            if (path.size() == 1)
            {
                comp.active = false;
            }
            if (path.size() == 2)
            {
                comp.target_reached = true;
            }
            else
            {
                comp.next = path.at(1);
                comp.next_next = path.at(2);
            }
            comp.needs_next = false;
        }
        utils::Vector2f dr = comp.next - entity.pos;
        float distance = utils::norm(dr);
        entity.acc = dr / distance * TILE_DIM * 50.f;
    }
}