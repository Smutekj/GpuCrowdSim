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

void NavigationSystem::update(float dt, EntityArray &entities)
{
    // initPathFindingWithSameTarget(entities.at(0).pos);
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        Entity &entity = entities.at(entity_id);

        //! check if we can see the target
        comp.target = comp.target_entity ? comp.target_entity->pos : comp.target;
        Vec2 dr_to_target = comp.target - entity.pos;
        float dist_to_target = utils::norm(dr_to_target);
        RayCastResultDirect cast = rayCastDirect(g_map, entity.pos, comp.target);
        if (!comp.target_visible && cast.reached_target && dist_to_target <= comp.vision_range)
        {
            comp.on_target_visible(comp);
            comp.needs_next = false;
        }
        else if (comp.target_visible && (!cast.reached_target || dist_to_target > comp.vision_range))
        {
            comp.on_target_disappear(comp);
            comp.needs_next = true;
        }

        comp.target_visible = cast.reached_target && dist_to_target <= comp.vision_range;
        if (cast.reached_target)
        {
            comp.needs_next = false;
            //! move to target
            utils::Vector2f dr = comp.target - entity.pos;
            float distance = utils::norm(dr) + TILE_DIM / 100.f;
            entity.acc += dr / distance * comp.strength;
            continue;
        }
        if (!comp.active)
        {
            continue;
        }

        //! shorten the path if next_next point is visible
        if (!comp.needs_next)
        {
            cast = rayCastDirect(g_map, entity.pos, comp.next_next);
            if (cast.reached_target)
            {
                comp.next = comp.next_next;
                comp.needs_next = true;
            }
            //! get new path if next point became not visible
            cast = rayCastDirect(g_map, entity.pos, comp.next);
            if (!cast.reached_target)
            {
                // comp.next = comp.next_next;
                comp.needs_next = true;
            }
        }

        if (comp.needs_next)
        {
            std::deque<utils::Vector2f> path = findPath(entity.pos, comp.target);
            if (path.size() == 1)
            {
                comp.active = false;
                continue;
            }
            else if (path.size() == 2)
            {
                comp.target_reached = true;
                comp.next = path.at(1);
                comp.next_next = comp.next;
            }
            else
            {
                comp.next = path.at(1);
                comp.next_next = path.at(2);
            }
            comp.needs_next = false;
        }
        utils::Vector2f dr = comp.next - entity.pos;
        float distance = utils::norm(dr) + TILE_DIM / 100.f;
        entity.acc += dr / distance * comp.strength;
    }
    //! move away from walls
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        Entity &entity = entities.at(entity_id);
        if (!comp.active)
        {
            continue;
        }

        Vec2 dr = comp.next - entity.pos;
        dr /= utils::norm(dr) + TILE_DIM / 10.f;
        Vec2 dr_left = utils::rotate(dr, std::numbers::pi_v<float> / 4.f);
        Vec2 dr_right = utils::rotate(dr, -std::numbers::pi_v<float> / 4.f);
        RayCastResultDirect cast_left = rayCastDirect(g_map, entity.pos, entity.pos + comp.obstacle_avoidance_distance * dr_left);
        if (!cast_left.reached_target)
        {
            entity.acc += dr_right * comp.obstacle_avoidance_strength - entity.vel;
        }
        RayCastResultDirect cast_right = rayCastDirect(g_map, entity.pos, entity.pos + comp.obstacle_avoidance_distance * dr_right);
        if (!cast_right.reached_target)
        {
            entity.acc += dr_left * comp.obstacle_avoidance_strength - entity.vel;
        }
    }
}

void NavigationSystem::draw(Renderer &canvas, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        Entity &entity = entities.at(entity_id);

        if (!comp.active)
        {
            continue;
        }
        canvas.drawLineBatched(entity.pos, comp.next, TILE_DIM / 10.f, {0, 1, 0, 0.7});
    }
}

void BoidSystem::preUpdate(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        //! fetch postition of the owning entity
        m_neighbour_searcher.insertAt(entities.at(entity_id).pos, entities.at(entity_id).pos, comp_id);

        comp.target_pos = m_world.get<NavigationComponent>(entity_id).next;
    }
}

BoidSystem::BoidSystem(GameWorld &world)
    : m_world(world), m_neighbour_searcher(2. * TILE_DIM)
{
}

void BoidSystem::postUpdate(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        entities.at(entity_id).acc += comp.acc;
        comp.acc *= 0.;
    }
    m_neighbour_searcher.clear();
}

void BoidSystem::update(float dt, EntityArray &entities)
{
    auto comps = m_components;
    std::size_t comp_count = comps.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        steer(comp, entities.at(entity_id).pos, entities.at(entity_id).vel, comp_id, dt);
        entities.at(entity_id).acc += comp.acc;
    }
}

void BoidSystem::steer(BoidComponent &comp,
                       Vec2 pos,
                       Vec2 vel,
                       int comp_id,
                       float dt)
{
    auto neighbours2 = m_neighbour_searcher.getNeighbourList(comp_id, pos, std::max(comp.align_radius, comp.avoid_radius));

    utils::Vector2f repulsion_force(0, 0);
    utils::Vector2f push_force(0, 0);
    utils::Vector2f scatter_force(0, 0);
    utils::Vector2f cohesion_force(0, 0);
    utils::Vector2f seek_force(0, 0);
    float n_neighbours = 0;
    float n_neighbours_group = 0;
    utils::Vector2f dr_nearest_neighbours(0, 0);
    utils::Vector2f average_neighbour_position(0, 0);

    utils::Vector2f align_direction = {0, 0};
    int align_neighbours_count = 0;

    const float scatter_multiplier = comp.avoid_strength;
    const float align_multiplier = comp.align_strength;

    auto range_scatter_sq = comp.avoid_radius * comp.avoid_radius;
    auto range_align_sq = comp.align_radius * comp.align_radius;

    for (auto [neighbour_pos, id] : neighbours2)
    {
        const auto dr = neighbour_pos - pos;
        const auto dist2 = utils::norm2(dr);

        if (dist2 < range_align_sq)
        {
            align_direction += vel;
            align_neighbours_count++;
        }

        if (dist2 < range_scatter_sq)
        {
            scatter_force -= scatter_multiplier * dr / (std::sqrt(dist2) + 0.1) - vel;
            dr_nearest_neighbours += dr / (dist2 + 0.1);
            n_neighbours++;
        }
        if (dist2 < range_scatter_sq)
        {
            average_neighbour_position += dr;
            n_neighbours_group++;
        }
    }

    dr_nearest_neighbours /= n_neighbours;

    if (n_neighbours > 0 && norm2(dr_nearest_neighbours) >= 0.00001f)
    {
        // scatter_force += -scatter_multiplier * dr_nearest_neighbours / norm(dr_nearest_neighbours) - vel;
    }

    average_neighbour_position /= n_neighbours_group;
    if (n_neighbours_group > 0)
    {
        // cohesion_force =   comp.coh* average_neighbour_position - comp.vel;
    }

    auto dr_to_target = comp.target_pos - pos;
    utils::Vector2f align_force = {0, 0};
    if (align_neighbours_count > 0 && norm2(align_direction) >= 0.001f)
    {
        align_force = align_multiplier * align_direction / norm(align_direction) - vel;
    }

    comp.acc = (scatter_force + align_force + seek_force + cohesion_force);
    // truncate(comp.acc, max_acc);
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