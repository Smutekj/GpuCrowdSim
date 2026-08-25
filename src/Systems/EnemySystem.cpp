#include "EnemySystem.h"

#include "Renderer.h"
#include "Assets.h"

#include "PathFinder.h"
#include "Game.h"
#include "CollisionSystem.h"

EnemySystem::EnemySystem(GameWorld &world, collisions::CollisionSystem &collisions)
    : m_world(world),
      m_collisions(collisions)
{
}

void EnemySystem::initialize(PostOffice &messenger, Game &game)
{
    m_messenger = &messenger;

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

template <float GRID_CELL_DIM, float GRID_DIM>
static GridId gridIdAt(Vec2 pos, const Vec2 &grid_ll)
{
    uint32_t ix = (uint32_t)std::floor((pos.x - grid_ll.x) / GRID_CELL_DIM);
    uint32_t iy = (uint32_t)std::floor((pos.y - grid_ll.y) / GRID_CELL_DIM);
    if (pos.x - grid_ll.x < 0.f || pos.x - grid_ll.x > GRID_DIM ||
        pos.y - grid_ll.y < 0.f || pos.y - grid_ll.y > GRID_DIM)
    {
        return GRID_SIZE * GRID_SIZE;
    };

    return ix + iy * GRID_SIZE;
};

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
        comp.radius = entities.at(entity_id).scale.x;
    }

    m_grid_center = entities.at(0).pos;
    Vec2 grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};
    //
    //! distribute on a neighbour grid
    for (uint32_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        const auto &[comp, entity_id] = m_components[comp_id];

        GridId grid_id = gridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_DIM>(comp.pos, grid_ll);
        grid_id = std::min(grid_id, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE);
        m_enemy_grid_ids.push_back(grid_id);

        NeighbourGridEntry &entry = m_neighbour_grid[grid_id];

        uint8_t slot_id = entry.count;
        entry.enemy_data[slot_id] = {comp.pos, comp.vel, comp_id, comp.radius, comp.state == EnemyState::Fighting};
        entry.count++;
        entry.count = std::min(entry.count, ENEMY_GRID_MAX_ENTRY_COUNT);
    }

    //! distribute on a combat grid
    std::span combat_components = m_combat_components.getSpan();
    for (uint32_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = combat_components[comp_id];

        comp.pos = entities.at(entity_id).pos;
        GridId grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_DIM>(comp.pos, grid_ll);

        m_combat_grid_ids.push_back(grid_id);

        CombatGridEntry &entry = m_combat_grid[grid_id];

        entry.count++;
        CombatCellListId old_list_head = entry.list_heads.at(comp.team_id);
        entry.list_heads.at(comp.team_id) = comp_id;
        if (old_list_head != NULL_COMBAT_CELL_LIST_ID)
        {
            combat_components[old_list_head].comp.next = old_list_head;
        }
    }

    //! check if my target is still visible
    for (uint32_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = combat_components[comp_id];
        if (comp.target == NULL_ENTITY)
        {
            continue;
        }
        Vec2 target_pos = entities.at(entity_id).pos;
        RayCastResultDirect cast = rayCastDirect(g_map, comp.pos, target_pos);
        float target_dist = utils::dist(target_pos, comp.pos);
        if (cast.reached_target && target_dist < comp.vision_range)
        {
            comp.combat_state.setBit<CombatState::TargetVisible>(true);
        }
        else
        {
            comp.combat_state.setBit<CombatState::TargetVisible>(false);
            comp.target = NULL_ENTITY;
        }
    }

    //! find combat targets by searching the combat grid for the most threatening enemy
    //! searches all oponents within attack range to know who to attack
    //! selects the closest one?
    for (uint32_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = combat_components[comp_id];
        if (comp.target != NULL_ENTITY)
        {
            continue;
        }

        GridId center_grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_DIM>(comp.pos, grid_ll);

        float max_threat = 0.f;
        float min_dist = std::numeric_limits<float>::infinity();

        std::array neighbour_offsets = {
            center_grid_id,
            center_grid_id + 1,
            center_grid_id - 1,
            center_grid_id + COMBAT_GRID_SIZE - 1,
            center_grid_id + COMBAT_GRID_SIZE,
            center_grid_id + COMBAT_GRID_SIZE + 1,
            center_grid_id - COMBAT_GRID_SIZE - 1,
            center_grid_id - COMBAT_GRID_SIZE,
            center_grid_id - COMBAT_GRID_SIZE + 1,
        };
        for (GridId grid_id : neighbour_offsets)
        {
            CombatCellListId curr_comp_id = m_combat_grid.at(grid_id).list_heads.at(1 - comp.team_id);
            while (curr_comp_id != NULL_COMBAT_CELL_LIST_ID)
            {
                if (curr_comp_id == comp_id)
                {
                    continue;
                }
                CombatComponent &neighbour_comp = combat_components[curr_comp_id].comp;
                float dist = utils::dist(neighbour_comp.pos, comp.pos);
                if (dist < comp.vision_range)
                {
                }

                curr_comp_id = neighbour_comp.next;
            }
        }
    }

    //! update ability timers
    for (uint32_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        const auto &[comp, entity_id] = m_components[comp_id];
    }

    auto update_ability = [this, dt](AbilityInstance &ability, EntityId id)
    {
        const AbilityTemplate &ability_def = m_ability_registry.at((int)(ability.id));
        ability.cooldown_timer -= dt;
        ability.cooldown_timer = std::max(0.f, ability.cooldown_timer);
    };
    m_abilities.forEach(update_ability);

    //! find most threatening target
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[enemy_comp, entity_id] = m_components[comp_id];

        float threat = 0.f;
        float min_dist = utils::dist(enemy_comp.pos, entities.at(0).pos);
        EntityId most_threatening_building_id = 0;

        //! find closest building with free attack spots
        for (auto &[building, entity_id] : m_buildings.getSpan())
        {
            Vec2 building_pos = building.worldPosition();
            float dist = utils::dist(enemy_comp.pos, building_pos);
            if (dist < TILE_DIM * 5.f && dist < min_dist)
            {
                min_dist = dist;
                most_threatening_building_id = entity_id;
            }
        }

        if (!enemy_comp.getStateBit<CombatState::TargetingBuilding>() &&
            most_threatening_building_id != 0)
        {
            enemy_comp.target = most_threatening_building_id;
            enemy_comp.setStateBit<CombatState::TargetVisible>(false);
            enemy_comp.setStateBit<CombatState::TargetingBuilding>(true);
            enemy_comp.next_nav_pos = m_buildings.get(most_threatening_building_id).worldPosition();
        }
        else if (enemy_comp.getStateBit<CombatState::TargetingBuilding>() &&
                 most_threatening_building_id == 0)
        {
            enemy_comp.target = EntityId{0}; //! target player?
            enemy_comp.setStateBit<CombatState::TargetVisible>(false);
            enemy_comp.setStateBit<CombatState::TargetingBuilding>(false);
        }
    }
}

void EnemySystem::update(float dt, EntityArray &entities)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};

    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};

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

        bool target_was_visible = comp.getStateBit<CombatState::TargetVisible>();

        const EnemyTemplate &enemy_template = m_enemy_templates[(int)comp.type];

        if (target_is_visible && dist_to_target < TILE_DIM)
        {
            comp.state = EnemyState::Fighting;
        }
        if (comp.getStateBit<CombatState::TargetingBuilding>() && cast.tile == TileType::Building)
        {
            target_is_visible = true;
        }

        if (!target_was_visible && target_is_visible)
        {
            comp.state = EnemyState::Chasing;
            enemy_template.ai.on_target_appearance(entity_id, comp);
        }
        else if (target_was_visible && !target_is_visible)
        {
            comp.state = EnemyState::Navigating;
            comp.setStateBit<CombatState::Attacking>(false);
            comp.setStateBit<CombatState::Casting>(false);
            enemy_template.ai.on_target_disappearance(entity_id, comp);
            m_entity_nav_data.at(entity_id).needs_next = true;
        }

        if (target_is_visible)
        {
            if (dist_to_target < enemy_template.attack_range && comp.state != EnemyState::Flanking)
            {
                comp.state = EnemyState::Fighting;
            }
            enemy_template.ai.on_target_visible(entity_id, comp);
            m_entity_nav_data.at(entity_id).needs_next = false;
            m_entity_nav_data.at(entity_id).next = target;
        }
        else
        {
            comp.state = EnemyState::Navigating;
            enemy_template.ai.on_target_invisible(entity_id, comp);
            m_entity_nav_data.at(entity_id).needs_next = true;
        }
        comp.setStateBit<CombatState::TargetVisible>(target_is_visible);
    }

    initPathFindingWithSameTarget(m_grid_center);
    //! navigation (we find move point here based on EnemyState)
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        if (comp.state == EnemyState::Chasing || comp.state == EnemyState::Fighting)
        {
            comp.next_nav_pos = std::visit(target_visitor, comp.target);
        }
        else if (comp.state != EnemyState::Navigating)
        {
            continue;
        }

        GridId grid_id = gridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_DIM>(comp.pos, grid_ll);

        Vec2 target = std::visit(target_visitor, comp.target);
        //! check if we can see the target
        Vec2 dr_to_target = target - comp.pos;
        float dist_to_target = utils::norm(dr_to_target);

        NavData &nav_data = m_entity_nav_data[entity_id];

        bool target_visible = comp.getStateBit<CombatState::TargetVisible>();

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
        Entity &entity = entities.at(entity_id);

        GridId grid_id = gridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_DIM>(comp.pos, grid_ll);
        grid_id = std::min(grid_id, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE);
        if (grid_id == ENEMY_GRID_SIZE)
        {
            //! outside of a grid
            continue;
        }

        std::array neighbour_offsets = {
            grid_id,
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

        const EnemyTemplate &enemy_def = m_enemy_templates.at((int)comp.type);

        Vec2 move_dir = comp.next_nav_pos - comp.pos;
        move_dir /= utils::norm(move_dir) + TILE_DIM * 0.001f;

        float size = entity.scale.x;

        for (GridId neighbour_id : neighbour_offsets)
        {
            const NeighbourGridEntry &entry = m_neighbour_grid[neighbour_id];

            for (uint8_t entry_slot = 0; entry_slot < entry.count; ++entry_slot)
            {
                const EnemyGridData &slot = entry.enemy_data[entry_slot];
                if (slot.comp_id == comp_id) [[unlikely]]
                {
                    continue;
                }

                Vec2 dr = slot.pos - comp.pos;
                float dist = utils::dist(slot.pos, comp.pos);
                float smooth_dist = dist + 0.1 * TILE_DIM;
                //! repulsion
                if (dist < 1.1 * (size + slot.size))
                {
                    Vec2 dir = (-dr / smooth_dist);
                    acc += m_boid_repulsion_strength * dir / (smooth_dist / size);
                    avg_dr += slot.pos;
                    scatter_count++;
                }
                //! alignmenent
                if (dist < TILE_DIM * 2.f)
                {
                    avg_vel += comp.vel;
                    align_count++;
                }

                //! avoid stationary enemies
                float closest_point_to_obstacle_dist = std::abs(utils::cross(dr, move_dir));
                bool on_collision_course = closest_point_to_obstacle_dist < size + slot.size;
                if (comp.state != EnemyState::Fighting && slot.is_stationary && on_collision_course)
                {
                    bool avoiding_right = utils::cross(move_dir, dr) > TILE_DIM / 10.f;
                    Vec2 avoid_stationary_dir = dr / smooth_dist;
                    avoid_stationary_dir = {avoid_stationary_dir.y, -avoid_stationary_dir.x};
                    bool is_avoiding_stationary = comp.getStateBit<CombatState::AvoidingStationary>();
                    if (!is_avoiding_stationary)
                    {
                        //! selected direction if we just started avoiding
                        comp.setStateBit<CombatState::AvoidingStationary>(true);
                        comp.setStateBit<CombatState::AvoidingStationaryRight>(avoiding_right);
                    }

                    float overlap = (dist - (comp.radius + slot.size)) / (comp.radius + slot.size);
                    float strength = m_avoid_stationary_strength * std::clamp(std::lerp(1.f, 0.f, overlap), 0.f, 1.f);
                    float avoid_stationary_sign = 2.f * (comp.getStateBit<CombatState::AvoidingStationaryRight>()) - 1.f;
                    // float avoid_stationary_sign = 2.f * (avoiding_right) - 1.f;
                    acc += avoid_stationary_sign * avoid_stationary_dir * strength; // - comp.vel;
                }
            }
        }

        //! avoid stationary agents
        for (GridId neighbour_id : neighbour_offsets)
        {
            const NeighbourGridEntry &entry = m_neighbour_grid[neighbour_id];

            for (uint8_t entry_slot = 0; entry_slot < entry.count; ++entry_slot)
            {
                const EnemyGridData &slot = entry.enemy_data[entry_slot];
                if (slot.comp_id == comp_id)
                {
                    continue;
                }

                Vec2 dr = slot.pos - comp.pos;
                float dist = utils::dist(slot.pos, comp.pos);
                float smooth_dist = dist + 0.01 * TILE_DIM;
                //! avoid stationary enemies
                float closest_point_to_obstacle_dist = std::abs(utils::cross(dr, move_dir));
                bool on_collision_course = closest_point_to_obstacle_dist < size + slot.size;
                if (comp.state != EnemyState::Fighting && slot.is_stationary && on_collision_course)
                {
                }
            }
        }

        Vec2 move_pos = comp.next_nav_pos;
        float move_pos_dist = utils::dist(move_pos, comp.pos);

        bool follows_target = comp.state == EnemyState::Chasing || comp.state == EnemyState::Navigating;
        bool flanks = comp.state == EnemyState::Flanking;

        avg_vel /= std::max(align_count, 1);
        avg_dr /= std::max(scatter_count, 1);
        Vec2 dir = (move_pos - comp.pos) / (move_pos_dist + 0.01f * TILE_DIM);

        acc += enemy_def.boid_cohesion_strength * (avg_dr - comp.pos) * (scatter_count != 0) +
               enemy_def.boid_align_strength * (avg_vel - comp.vel) +
               (comp.max_speed * m_slow_factor) * dir * (follows_target || flanks);

        if (move_pos_dist < TILE_DIM * 0.3f)
        {
            if (comp.state == EnemyState::Flanking)
            {
                Vec2 target_pos = std::visit(target_visitor, comp.target);
                bool target_visible = comp.getStateBit<CombatState::TargetVisible>();
                bool target_in_attack_range = utils::dist(target_pos, comp.pos) < comp.attack_range;
                if (target_in_attack_range && target_visible)
                {
                    comp.state = EnemyState::Fighting;
                }
                else if (!target_in_attack_range && target_visible)
                {
                    comp.state = EnemyState::Chasing;
                }
                else
                {
                    comp.state == EnemyState::Navigating;
                }
            }
            enemy_def.ai.on_nav_target_reached(entity_id, comp);
        }
        //! avoid fighitng enemies in front of me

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

    //! turn towards objective
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        Entity &entity = entities[entity_id];

        Vec2 target_orient = comp.next_nav_pos - comp.pos;
        float dir = 2.f * (utils::cross(target_orient, entity.orient) > 0.f) - 1.f;
        float turn_speed = m_enemy_templates[(int)comp.type].turn_speed;
        entity.orient += ((turn_speed * target_orient / (utils::norm(target_orient) + 0.001f * TILE_DIM)) - entity.orient) * dt;
        entity.orient /= utils::norm(entity.orient);
        // entity.orient = utils::rotate(entity.orient, dir * 2.*3.1456 * dt);
        comp.setStateBit<CombatState::Turning>(utils::angleBetween(target_orient, entity.orient) < 0.05f);
    }

    //! perform combat action (attack or cast ability)
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        if (comp.state != EnemyState::Fighting)
        {
            continue;
        }

        const EnemyTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
        Vec2 target = std::visit(target_visitor, comp.target);
        float target_dist = utils::dist(target, comp.pos);
        float target_radius = entities.at(std::get<EntityId>(comp.target)).scale.x;
        bool target_in_range = target_dist - target_radius - comp.radius < comp.attack_range;
        bool target_visible = comp.getStateBit<CombatState::TargetVisible>();
        comp.action_timer += dt;

        if (comp.selected_ability_index != std::numeric_limits<decltype(comp.selected_ability_index)>::max())
        {
            //! will cast ability
            AbilityInstance *p_ability = m_abilities.at(entity_id, comp.selected_ability_index);
            assert(p_ability);
            const AbilityTemplate &ability_def = m_ability_registry.at((int)p_ability->id);

            if (comp.action_timer >= ability_def.cast_time &&
                p_ability->cooldown_timer <= 0.f &&
                target_dist <= ability_def.range)
            {
                ability_def.on_use(entity_id, comp);
                p_ability->cooldown_timer = ability_def.cooldown;
                comp.action_timer = 0.f;
            }
            if (!target_in_range && target_visible)
            {
                comp.state = EnemyState::Chasing;
            }
            else if (!target_visible)
            {
                comp.state = EnemyState::Navigating;
            }

            entities.at(entity_id).acc = {0.f};
            continue;
        }

        if (comp.action_timer >= enemy_def.attack_rate)
        {

            if (!target_in_range && target_visible)
            {
                comp.state = EnemyState::Chasing;
            }
            else if (!target_visible)
            {
                comp.state = EnemyState::Navigating;
            }

            comp.action_timer = 0.f;
            enemy_def.on_attack(entity_id, comp);
        }

        entities.at(entity_id).acc = {0.f};
    }

    //! select ability if available
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
    }

    //! hp
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        if (comp.hp <= 0.f)
        {
            m_messenger->send<MessageEvent>(KillEntityMessage{.id = entity_id});
        }
    }
}

void EnemySystem::postUpdate(float dt, EntityArray &entities)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};

    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};

    //! integrate acc and decay velocity
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        Entity &entity = entities.at(entity_id);

        bool attacking = comp.getStateBit<CombatState::Attacking>();
        bool casting = comp.getStateBit<CombatState::Casting>();
        bool turning = comp.getStateBit<CombatState::Turning>();

        // entity.acc *= (1.f - turning);
        entity.vel += (entity.acc - entity.vel * m_slow_factor) * dt;

        utils::truncate(entity.vel, (!casting) * comp.max_speed);
    }

    //! prevent overlap
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        Entity &entity = entities.at(entity_id);
        if (comp.getStateBit<CombatState::PhasedMove>())
        {
            continue;
        }

        GridId grid_id = gridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_DIM>(comp.pos, grid_ll);

        std::array<GridId, 9> neighbour_offsets = {
            grid_id,
            grid_id + 1,
            grid_id - 1,
            grid_id + ENEMY_GRID_SIZE - 1,
            grid_id + ENEMY_GRID_SIZE,
            grid_id + ENEMY_GRID_SIZE + 1,
            grid_id - ENEMY_GRID_SIZE - 1,
            grid_id - ENEMY_GRID_SIZE,
            grid_id - ENEMY_GRID_SIZE + 1,
        };

        float size = entity.scale.x;
        for (GridId neighbour_id : neighbour_offsets)
        {
            const NeighbourGridEntry &entry = m_neighbour_grid[neighbour_id];

            for (uint8_t entry_slot = 0; entry_slot < entry.count; ++entry_slot)
            {
                const EnemyGridData &slot = entry.enemy_data[entry_slot];
                if (slot.comp_id == comp_id) [[unlikely]]
                {
                    continue;
                }

                Vec2 dr = slot.pos - comp.pos;
                Vec2 dv = slot.vel - entity.vel;
                float dist = utils::dist(slot.pos, comp.pos);
                float dist_sq = utils::dot(dr, dr);

                float overlap = (slot.size + size) - dist;
                Vec2 norm = dr / dist;
                float normal_vel = utils::dot(dv, norm);
                bool approaching = normal_vel < 0.f;
                if (overlap > 0.f && approaching && slot.is_stationary)
                {
                    //! constraint is modulated by overlap
                    entity.vel -= norm * utils::dot(comp.vel, norm) * std::clamp(overlap / (0.3f * (size + slot.size)), 0.0f, 1.f);
                    entity.pos += norm * overlap * dt * m_overlap_constraint_factor;
                }
            }
        }

        //! collide with player
        for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
        {
            auto &[comp, entity_id] = m_components[comp_id];
            Entity &entity = entities.at(entity_id);
            Entity &player = entities.at(0);

            if (comp.getStateBit<CombatState::PhasedMove>())
            {
                continue;
            }

            Vec2 dr = player.pos - comp.pos;
            Vec2 dv_rel = player.vel - entity.vel;
            float dist = utils::norm(dr);
            Vec2 norm = dr / (dist + 0.001f * TILE_DIM);
            float collision_radius = comp.radius + player.scale.x;
            float overlap = (collision_radius)-dist;
            float normal_vel = utils::dot(dv_rel, norm);
            bool approaching = normal_vel < 0.f;
            if (overlap > 0.f && approaching)
            {
                entity.vel -= (norm * utils::dot(entity.vel - player.vel, norm) + player.vel) * std::clamp(overlap / (0.3f * (collision_radius)), 0.0f, 1.f);
                entity.pos += norm * overlap * dt * m_overlap_constraint_factor;
            }
        }

        collideWithMap(g_map, entity.pos, entity.vel, entity.scale * 2.f);
    }

    //! integrate
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        entities.at(entity_id).pos += entities.at(entity_id).vel * dt;
        entities.at(entity_id).acc = {0.f};
    }

    auto comps = m_components;
    std::size_t comp_count = comps.size();
    //! zero neighbour grid
    for (uint32_t grid_id : m_enemy_grid_ids)
    {
        m_neighbour_grid[grid_id].count = 0;
    }
    m_enemy_grid_ids.clear();
    //! zero combat grid
    for (uint32_t grid_id : m_combat_grid_ids)
    {
        m_combat_grid[grid_id].count = 0;
        m_combat_grid[grid_id].list_heads.fill(NULL_COMBAT_CELL_LIST_ID);
    }
    m_combat_grid_ids.clear();
}

bool EnemySystem::contains(EntityId id) const
{
    return m_entity_component_id.at(id) != NULL_ENTITY;
}

EnemyComponent &EnemySystem::get(EntityId id)
{
    return m_components_array.at(m_entity_component_id.at(id)).datum;
}

void EnemySystem::insert(EntityId id, EnemyComponent comp)
{
    assert(!contains(id));
    const EnemyTemplate &enemy_def = m_enemy_templates.at((size_t)comp.type);
    comp.vision_range = enemy_def.vision_range;
    comp.attack_range = enemy_def.attack_range;
    comp.max_speed = enemy_def.max_speed;
    m_entity_component_id.at(id) = m_component_count;
    m_components_array.at(m_component_count) = {comp, id};
    m_component_count++;

    for (auto &ability_id : enemy_def.abilities)
    {
        AbilityInstance ability;
        ability.id = ability_id;
        ability.owner = id;
        ability.cooldown_timer = 0.f;
        m_abilities.insert(id, ability);
    }

    if (m_abilities.contains(id))
    {
        get(id).selected_ability_index = 0;
    }

    m_entity_nav_data.at(id) = {.next = comp.next_nav_pos,
                                .next_next = comp.next_nav_pos,
                                .needs_next = true};

    CombatComponent c_comp;
    c_comp.team_id = 1;
    m_combat_components.insert(c_comp, id);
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

    m_abilities.erase(id);
    m_component_count--;

    m_combat_components.erase(id);
}

void EnemySystem::draw(Renderer &canvas, Assets &assets)
{
    std::span<Item> m_components = {begin(m_components_array), begin(m_components_array) + m_component_count};
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];
        Entity &entity = m_world.get(entity_id);

        switch (comp.type)
        {
        case EnemyType::Blob:
        {
            BlurredRect rect;
            rect.pos = comp.pos;
            rect.angle = utils::dir2angle(entity.orient);
            rect.scale = entity.scale;
            rect.fill_color = {1.05, 0.05, 0.55, 0.67};
            rect.outline_color = {1.0, 0.6, 0.0, 1.0};
            rect.outline_width = 0.05;
            rect.fill_color = comp.state == EnemyState::Fighting ? Color{1.2f, 0.1f, 0.f, 0.5f} : Color{0, 1, 0, 1};
            rect.outline_color = comp.getStateBit<CombatState::AvoidingStationary>() ? Color{0, 1, 0, 1} : Color{1, 1, 1, 1};

            const EnemyTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
            if (comp.state == EnemyState::Fighting)
            {
                float x = comp.action_timer / enemy_def.attack_rate;
                x = std::clamp(x, 0.f, 1.f);

                Vec2 attack_offset = x < 0.5 ? (x) * (entity.orient * entity.scale.x / 2.f) : (1. - x) * entity.orient * entity.scale.x / 2.f;
                rect.pos += attack_offset;
            }

            canvas.drawBatched(rect, {}, &assets.shaders.getShader(ShaderId::Blob));
            break;
        }
        case EnemyType::BigBlob:
        {
            BlurredRect rect;
            rect.pos = comp.pos;
            rect.angle = utils::dir2angle(entity.orient);
            rect.scale = entity.scale;
            rect.fill_color = {0.15, 0.95, 0.65, 0.67};
            rect.outline_color = {0.8, 0.3, 1.0, 1.0};
            rect.outline_width = 0.35;
            rect.fill_color = comp.state == EnemyState::Fighting ? Color{1.2f, 0.1f, 0.f, 0.5f} : Color{0, 1, 0, 1};
            rect.outline_color = comp.getStateBit<CombatState::AvoidingStationary>() ? Color{0, 1, 0, 1} : Color{1, 1, 1, 1};

            const EnemyTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
            if (comp.state == EnemyState::Fighting)
            {
                float x = comp.action_timer / enemy_def.attack_rate;
                x = std::clamp(x, 0.f, 1.f);

                Vec2 attack_offset = x < 0.5 ? (x) * (entity.orient * entity.scale.x / 2.f) : (1. - x) * entity.orient * entity.scale.x / 2.f;
                rect.pos += attack_offset;
            }

            canvas.drawBatched(rect, {}, &assets.shaders.getShader(ShaderId::Blob));
            break;
        }
        case EnemyType::SuicideBlob:
        {
            BlurredRect rect;
            rect.pos = comp.pos;
            rect.angle = utils::dir2angle(entity.orient);
            rect.scale = entity.scale;
            rect.fill_color = {1.25, 0.55, 0.05, 0.67};
            rect.outline_color = {0.0, 1.1, 0.7, 1.0};
            rect.outline_width = 0.05;

            canvas.drawBatched(rect, {}, &assets.shaders.getShader(ShaderId::Blob));
            break;
        }
        case EnemyType::Magi:
        {
            BlurredRect rect;
            rect.pos = comp.pos;
            rect.angle = utils::dir2angle(entity.orient);
            rect.scale = entity.scale;
            rect.fill_color = {0.25, 0.35, 0.85, 0.67};
            rect.outline_color = {3, 1, 0.1, 0.7};
            rect.outline_width = 0.10;

            const EnemyTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
            if (comp.state == EnemyState::Fighting && comp.getStateBit<CombatState::Casting>())
            {
                float x = comp.action_timer / enemy_def.attack_rate;
                x = std::clamp(x, 0.f, 1.f);

                Vec2 attack_offset = x < 0.5 ? (x) * (entity.orient * entity.scale.x / 2.f) : (1. - x) * entity.orient * entity.scale.x / 2.f;
                // rect.pos += attack_offset;
            }

            canvas.drawBatched(rect, {}, &assets.shaders.getShader(ShaderId::Blob));
            break;
        }
        case EnemyType::Shooter:
        {
            SpriteDrawable sprite = assets.atlases.getSpriteDrawable(spriteId("PlayerShip2"));
            sprite.trans = comp.pos;
            sprite.angle = utils::dir2angle(entity.orient);
            sprite.scale = entity.scale;

            canvas.drawBatched(sprite, assets.atlases.getTextures(spriteId("PlayerShip2")));
            break;
        }
        }
    }

    if (m_show_navpoints)
    {

        for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
        {
            auto &[comp, entity_id] = m_components[comp_id];

            canvas.drawLineBatched(comp.pos, comp.next_nav_pos, TILE_DIM / 10.f, {0, 1, 0, 0.5});
        }
    }

    //! draw buildings
    auto draw_building = [&, this](BuildingComponent &building) {};
    for (auto &building_data : m_buildings.getSpan())
    {
        auto &[building, entity_id] = building_data;
        BlurredRect rect;
        rect.fill_color = {1, 1, 1, 1};
        rect.outline_color = {1, 0, 1, 1};
        rect.pos = building.worldPosition();
        rect.scale = Vec2{building.size} * TILE_DIM / 2.f;
        rect.outline_width = TILE_DIM / 10.f;
        rect.corner_radius = 0.25f;
        canvas.drawBatched(rect, TextureArray{});
    }
}

void EnemySystem::insertBuilding(EntityId id, BuildingComponent comp)
{
    //! check if we can build the building;
    for (size_t iy = comp.pos.y; iy < comp.pos.y + comp.size.y; ++iy)
    {
        for (size_t ix = comp.pos.x; ix < comp.pos.x + comp.size.x; ++ix)
        {
            TileCoord map_coord = {ix, iy};
            if (g_map.tileAt(map_coord).type != TileType::None)
            {
                return;
            }
        }
    }

    for (size_t iy = comp.pos.y; iy < comp.pos.y + comp.size.y; ++iy)
    {
        for (size_t ix = comp.pos.x; ix < comp.pos.x + comp.size.x; ++ix)
        {
            TileCoord map_coord = {ix, iy};
            g_map.tileAt(map_coord).type = TileType::Building;
        }
    }

    m_buildings.insert(comp, id);
    m_world.get(id).pos = comp.worldPosition();
    CombatComponent c_comp;
    c_comp.team_id = 0;
    m_combat_components.insert(c_comp, id);
}
bool EnemySystem::eraseBuilding(EntityId id)
{
    m_combat_components.erase(id);
    return m_buildings.erase(id);
}