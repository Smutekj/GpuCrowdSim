#include "EnemySystem.h"

#include "Renderer.h"
#include "Assets.h"

#include "PathFinder.h"

EnemySystem::EnemySystem(GameWorld &world)
    : m_world(world)
{
}

void EnemySystem::initialize(PostOffice &messenger)
{
    m_entity_component_id.fill(NULL_ENTITY);

    auto on_death = [this](const EntityDiedEvent &event)
    {
        if (contains(event.id))
        {
            erase(event.id);
        }
    };
    m_entity_death_listener.subscribe(messenger, on_death);
}

void EnemySystem::preUpdate(float dt, EntityArray &entities)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};
    //! copy data from entities
    uint32_t comp_count = (uint32_t)m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        comp.pos = entities[entity_id].pos;
        comp.vel = entities[entity_id].vel;
    }

    m_grid_center = entities.at(0).pos;
    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};

    auto gridIdAt = [grid_ll](Vec2 pos) -> GridId
    {
        uint32_t ix = (uint32_t)std::floor((pos.x - grid_ll.x) / ENEMY_GRID_CELL_DIM);
        uint32_t iy = (uint32_t)std::floor((pos.y - grid_ll.y) / ENEMY_GRID_CELL_DIM);
        if (pos.x - grid_ll.x < 0.f || pos.x - grid_ll.x > ENEMY_GRID_DIM ||
            pos.y - grid_ll.y < 0.f || pos.y - grid_ll.y > ENEMY_GRID_DIM)
        {
            return ENEMY_GRID_SIZE * ENEMY_GRID_SIZE;
        };

        return ix + iy * ENEMY_GRID_SIZE;
    };

    //! distribute on a neighbour grid
    for (uint32_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        const auto &[comp, entity_id] = m_components[comp_id];

        GridId grid_id = gridIdAt(comp.pos);
        grid_id = std::min(grid_id, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE);
        grid_ids.push_back(grid_id);

        NeighbourGridEntry &entry = m_neighbour_grid[grid_id];

        uint8_t slot_id = entry.count;
        entry.enemy_data[slot_id] = {comp.pos, comp.vel, comp_id};
        entry.count++;
        entry.count = std::min(entry.count, ENEMY_GRID_MAX_ENTRY_COUNT);
    }
}

void EnemySystem::update(float dt, EntityArray &entities)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};

    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};
    auto gridIdAt = [grid_ll](Vec2 pos) -> GridId
    {
        uint32_t ix = (uint32_t)std::floor((pos.x - grid_ll.x) / ENEMY_GRID_CELL_DIM);
        uint32_t iy = (uint32_t)std::floor((pos.y - grid_ll.y) / ENEMY_GRID_CELL_DIM);
        if (pos.x - grid_ll.x < 0.f || pos.x - grid_ll.x > ENEMY_GRID_DIM ||
            pos.y - grid_ll.y < 0.f || pos.y - grid_ll.y > ENEMY_GRID_DIM)
        {
            return ENEMY_GRID_SIZE * ENEMY_GRID_SIZE;
        };
        return ix + iy * ENEMY_GRID_SIZE;
    };
    auto target_visitor = [&](auto &&target) -> Vec2
    {
        using T = std::decay_t<decltype(target)>;
        if constexpr (std::is_same_v<T, EntityId>)
        {
            return entities.at(target).pos;
        }
        else
        {
            return target;
        }
    };

    //! target vision
    uint32_t comp_count = (uint32_t)m_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        Vec2 target = std::visit(target_visitor, comp.target);
        //! check if we can see the target
        Vec2 dr_to_target = target - comp.pos;
        float dist_to_target = utils::norm(dr_to_target);

        RayCastResultDirect cast = rayCastDirect(g_map, comp.pos, target);

        bool target_in_vision_range = utils::norm2(target - comp.pos) <= comp.vision_range * comp.vision_range;
        bool target_is_visible = cast.reached_target && target_in_vision_range;

        bool target_was_visible = comp.combat_state & (uint8_t)CombatState::TargetVisible;

        const EnemyTemplate &enemy_template = m_enemy_templates[(int)comp.type];

        if (target_is_visible && dist_to_target < TILE_DIM)
        {
            comp.state = EnemyState::Attacking;
        }

        if (!target_was_visible && target_is_visible)
        {
            enemy_template.ai.on_target_appearance(entity_id, comp.target);
        }
        else if (target_was_visible && !target_is_visible)
        {
            enemy_template.ai.on_target_disappearance(entity_id, comp.target);
            comp.state = EnemyState::Chasing;
            m_entity_nav_data.at(entity_id).needs_next = true;
        }

        if (target_is_visible)
        {
            enemy_template.ai.on_target_visible(entity_id, comp.target);
            comp.state = EnemyState::Attacking;
            comp.combat_state |= (uint8_t)CombatState::TargetVisible;
        }
        else
        {
            enemy_template.ai.on_target_invisible(entity_id, comp.target);
            comp.state = EnemyState::Chasing;
            comp.combat_state &= ~((uint8_t)CombatState::TargetVisible);
            m_entity_nav_data.at(entity_id).needs_next = true;
        }
    }

    initPathFindingWithSameTarget(m_grid_center);
    //! navigation
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        if (comp.state != EnemyState::Chasing)
        {
            comp.next_nav_pos = std::visit(target_visitor, comp.target);
            continue;
        }

        GridId grid_id = gridIdAt(comp.pos);

        Vec2 target = std::visit(target_visitor, comp.target);
        //! check if we can see the target
        Vec2 dr_to_target = target - comp.pos;
        float dist_to_target = utils::norm(dr_to_target);

        NavData &nav_data = m_entity_nav_data[entity_id];

        bool target_visible = comp.combat_state & (uint8_t)CombatState::TargetVisible;

        //! shorten the path if next_next point is visible
        if (!nav_data.needs_next)
        {
            RayCastResultDirect next_cast = rayCastDirect(g_map, comp.pos, comp.next_nav_pos);
            RayCastResultDirect next_next_cast = rayCastDirect(g_map, comp.pos, nav_data.next_next);
            if (next_next_cast.reached_target)
            {
                nav_data.next = nav_data.next_next;
                nav_data.needs_next = true;
            }
            if (!next_cast.reached_target)
            {
                // get new path if next point became not visible
                nav_data.needs_next = true;
            }
        }
        else //! needs next nav point
        {
            std::deque<utils::Vector2f> path = findPath(comp.pos, target);
            if (path.size() == 1)
            {
                //! was unable to find path
                nav_data.needs_next = false;
                comp.state = EnemyState::Idle;
                continue;
            }
            else if (path.size() == 2)
            {
                nav_data.next = path.at(1);
                nav_data.next_next = nav_data.next;
            }
            else
            {
                nav_data.next = path.at(1);
                nav_data.next_next = path.at(2);
            }
            nav_data.needs_next = false;
        }
        comp.next_nav_pos = nav_data.next;
    }

    //! flock simulation
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        GridId grid_id = gridIdAt(comp.pos);
        grid_id = std::min(grid_id, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE);
        if (grid_id == ENEMY_GRID_SIZE)
        {
            //! outside of a grid
            continue;
        }

        std::array<GridId, 8> neighbour_offsets = {
            grid_id + 1,
            grid_id - 1,
            grid_id + ENEMY_GRID_SIZE - 1,
            grid_id + ENEMY_GRID_SIZE,
            grid_id + ENEMY_GRID_SIZE + 1,
            grid_id - ENEMY_GRID_SIZE - 1,
            grid_id - ENEMY_GRID_SIZE,
            grid_id - ENEMY_GRID_SIZE + 1,
        };

        Vec2 acc = {0.f};
        Vec2 avg_dr = {0.f};
        Vec2 avg_vel = {0.f};
        int scatter_count = 0;
        int align_count = 0;

        for (GridId neighbour_id : neighbour_offsets)
        {
            const NeighbourGridEntry &entry = m_neighbour_grid[neighbour_id];

            for (uint8_t entry_slot = 0; entry_slot < entry.count; ++entry_slot)
            {
                const EnemyGridData &slot = entry.enemy_data[entry_slot];

                Vec2 dr = slot.pos - comp.pos;
                float dist = utils::dist(slot.pos, comp.pos);
                //! repulsion
                if (dist < m_boid_repulsion_radius)
                {
                    acc += m_boid_repulsion_strength * (-dr / (dist + 0.01f * TILE_DIM) * (dist + 0.01f * TILE_DIM));
                    avg_dr += slot.pos;
                    scatter_count++;
                }
                //! alignmenent
                if (dist < TILE_DIM * 2.f)
                {
                    avg_vel += comp.vel;
                    align_count++;
                }
            }
        }

        //! my own grid cell needs extra check to avoid self-collision
        NeighbourGridEntry &entry = m_neighbour_grid[grid_id];
        // assert(entry.count > 0);
        entry.count = std::max(entry.count, (uint8_t)1u);
        for (uint8_t i = 0; i < entry.count - 1; ++i)
        {
            const EnemyGridData &slot = entry.enemy_data[(i + comp_id + 1) % entry.count];

            Vec2 dr = slot.pos - comp.pos;
            float dist = utils::dist(slot.pos, comp.pos);
            //! repulsion
            if (dist < m_boid_repulsion_radius)
            {
                acc += m_boid_repulsion_strength * (-dr / (dist + 0.01f * TILE_DIM) * (dist + 0.01f * TILE_DIM));
                avg_dr += slot.pos;
                scatter_count++;
            }
            //! alignmenent
            if (dist < TILE_DIM * 2.f)
            {
                avg_vel += comp.vel;
                align_count++;
            }
        }

        Vec2 target = comp.next_nav_pos;
        float target_dist = utils::dist(target, comp.pos);

        bool follows_target = comp.state == EnemyState::Chasing; //(comp.combat_state & (1 << (uint8_t)CombatState::Chasing));

        avg_vel /= std::max(align_count, 1);
        avg_dr /= std::max(scatter_count, 1);

        acc += m_boid_cohesion_strength * (avg_dr - comp.pos) * (scatter_count != 0) +
               m_boid_align_strength * (avg_vel - comp.vel) +
               m_boid_target_strength * (target - comp.pos) / (target_dist + 0.01f * TILE_DIM) * follows_target;

        entities.at(entity_id).acc += acc;
    }

    //! move away from walls
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        Entity &entity = entities[entity_id];

        Vec2 dr = comp.next_nav_pos - comp.pos;
        dr /= utils::norm(dr) + TILE_DIM / 10.f;
        Vec2 dr_left = utils::rotate(dr, std::numbers::pi_v<float> / 4.f);
        Vec2 dr_right = utils::rotate(dr, -std::numbers::pi_v<float> / 4.f);
        RayCastResultDirect cast_left = rayCastDirect(g_map, comp.pos, comp.pos + m_boid_avoid_obstacle_dist * dr_left);
        if (!cast_left.reached_target)
        {
            entity.acc += dr_right * m_boid_avoid_obstacle_strength - comp.vel;
        }
        RayCastResultDirect cast_right = rayCastDirect(g_map, comp.pos, comp.pos + m_boid_avoid_obstacle_dist * dr_right);
        if (!cast_right.reached_target)
        {
            entity.acc += dr_left * m_boid_avoid_obstacle_strength - comp.vel;
        }
    }
}

void EnemySystem::postUpdate(float dt, EntityArray &entities)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};

    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};
    auto gridIdAt = [grid_ll](Vec2 pos) -> GridId
    {
        uint32_t ix = (uint32_t)std::floor((pos.x - grid_ll.x) / ENEMY_GRID_CELL_DIM);
        uint32_t iy = (uint32_t)std::floor((pos.y - grid_ll.y) / ENEMY_GRID_CELL_DIM);
        if (pos.x - grid_ll.x < 0.f || pos.x - grid_ll.x > ENEMY_GRID_DIM ||
            pos.y - grid_ll.y < 0.f || pos.y - grid_ll.y > ENEMY_GRID_DIM)
        {
            return ENEMY_GRID_SIZE * ENEMY_GRID_SIZE;
        };
        return ix + iy * ENEMY_GRID_SIZE;
    };

    auto comps = m_components;
    std::size_t comp_count = comps.size();
    //! zero neighbour grid
    for (uint32_t grid_id : grid_ids)
    {
        m_neighbour_grid[grid_id].count = 0;
    }

    grid_ids.clear();
}

bool EnemySystem::contains(EntityId id) const
{
    return m_entity_component_id.at(id) != NULL_ENTITY;
}

void EnemySystem::insert(EntityId id, EnemyComponent comp)
{
    assert(!contains(id));

    m_entity_component_id.at(id) = m_component_count;
    m_components_array.at(m_component_count) = {comp, id};
    m_component_count++;

    for (auto &ability_id : m_enemy_templates.at((size_t)comp.type).abilities)
    {
        AbilityInstance ability;
        ability.id = ability_id;
        ability.owner = id;
        m_abilities.insert(id, ability);
    }

    m_entity_nav_data.at(id) = {.next = comp.next_nav_pos,
                                .next_next = comp.next_nav_pos,
                                .needs_next = true};
}

void EnemySystem::erase(EntityId id)
{
    assert(contains(id));

    size_t comp_id = m_entity_component_id.at(id);
    size_t last_comp_id = m_component_count - 1;

    if (last_comp_id != comp_id)
    {
        m_components_array.at(comp_id) = std::move(m_components_array.at(last_comp_id));
        m_entity_component_id.at(m_components_array.at(last_comp_id).id) = comp_id;
    }

    m_entity_component_id.at(id) = NULL_ENTITY;
    m_component_count--;
}

void EnemySystem::draw(Renderer &canvas, Assets &assets)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        canvas.drawLineBatched(comp.pos, comp.next_nav_pos, TILE_DIM / 10.f, {0, 1, 0, 0.7});
        if (comp.combat_state & (uint8_t)(CombatState::TargetVisible))
        {
            canvas.drawCricleBatched(comp.pos, TILE_DIM / 4.f, Color{0.5, 0.5, 0., 0.5});
        }
    }
}