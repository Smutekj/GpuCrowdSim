#include "EnemySystem.h"

#include "Renderer.h"
#include "DrawLayer.h"
#include "Assets.h"

#include "PathFinder.h"
#include "Game.h"
#include "RandomTools.h"
#include "CollisionSystem.h"

static Vec2 min(const Vec2 &v1, const Vec2 &v2)
{
    return {std::min(v1.x, v2.x), std::min(v1.y, v2.y)};
}
static Vec2 max(const Vec2 &v1, const Vec2 &v2)
{
    return {std::max(v1.x, v2.x), std::max(v1.y, v2.y)};
}
static Vec2 abs(const Vec2 &v1)
{
    return {std::abs(v1.x), std::abs(v1.y)};
}

Vec2 skew(const Vec2 &v)
{
    return Vec2(-v.y, v.x);
}

//! distance of queyr from 0,0 centered AABB of given size
static float distanceAabb(const Vec2 &query, Vec2 &size)
{
    Vec2 d = abs(query) - size;
    return utils::norm(max(d, Vec2{0.0f})) + std::min(std::max(d.x, d.y), 0.0f);
}

static float distanceBox(Vec2 query, Vec2 center, Vec2 size, Vec2 orient)
{
    query = query - center;
    query = utils::rotate(query, {orient.x, -orient.y});
    return distanceAabb(query, size);
}

static float calcDistance(Vec2 p, Vec2 size, float corner_radius)
{
    //! distances are calculated via rounded box functions
    Vec2 q = abs(p) - size + Vec2{corner_radius};
    return std::min(std::max(q.x, q.y), 0.0f) + utils::norm(max(q, Vec2{0.0f})) - corner_radius;
};

EnemySystem::EnemySystem(GameWorld &world, collisions::CollisionSystem &collisions)
    : m_world(world),
      m_collisions(collisions)
{
    for (auto &cell : m_combat_grid)
    {
        cell.count = 0;
        cell.list_heads.fill(NULL_COMBAT_CELL_LIST_ID);
    }
    m_entity_component_id.fill(NULL_ENTITY);
}

void EnemySystem::initialize(PostOffice &messenger, Game &game)
{
    m_messenger = &messenger;

    m_entity_component_id.fill(NULL_ENTITY);

    auto on_death = [this](const EntityDiedEvent &event)
    {
        erase(event.id);
        if (m_projectiles.contains(event.id))
        {
            eraseProjecitle(event.id);
        }
    };
    m_entity_death_listener.subscribe(messenger, on_death);

    m_combat_event_listener.subscribe(*m_messenger,
                                      [this](const CombatEvent &event)
                                      {
                                          m_combat_events.push_back(event);
                                      });
}

template <float GRID_CELL_DIM, GridId GRID_SIZE>
static std::pair<GridId, GridId> gridCoordsAt(Vec2 pos, const Vec2 &grid_ll)
{
    return {(GridId)std::floor((pos.x - grid_ll.x) / GRID_CELL_DIM),
            (GridId)std::floor((pos.y - grid_ll.y) / GRID_CELL_DIM)};
}

template <float GRID_CELL_DIM, GridId GRID_SIZE>
static GridId gridIdAt(Vec2 pos, const Vec2 &grid_ll)
{
    constexpr float GRID_DIM = GRID_CELL_DIM * GRID_SIZE;

    uint32_t ix = (uint32_t)std::floor((pos.x - grid_ll.x) / GRID_CELL_DIM);
    uint32_t iy = (uint32_t)std::floor((pos.y - grid_ll.y) / GRID_CELL_DIM);
    if (pos.x - grid_ll.x < GRID_CELL_DIM || pos.x - grid_ll.x >= GRID_DIM - GRID_CELL_DIM ||
        pos.y - grid_ll.y < GRID_CELL_DIM || pos.y - grid_ll.y >= GRID_DIM - GRID_CELL_DIM)
    {
        return GRID_SIZE * GRID_SIZE;
    };

    return ix + iy * GRID_SIZE;
};

//! same as above, but we exclude the outer shell so that we don't have to check it later
template <float GRID_CELL_DIM, GridId GRID_SIZE>
static GridId neighbourGridIdAt(Vec2 pos, const Vec2 &grid_ll)
{
    constexpr float GRID_DIM = GRID_CELL_DIM * GRID_SIZE;

    uint32_t ix = (uint32_t)std::floor((pos.x - grid_ll.x) / GRID_CELL_DIM);
    uint32_t iy = (uint32_t)std::floor((pos.y - grid_ll.y) / GRID_CELL_DIM);
    if (pos.x - grid_ll.x < 2 * GRID_CELL_DIM || pos.x - grid_ll.x >= GRID_DIM - 2 * GRID_CELL_DIM ||
        pos.y - grid_ll.y < 2 * GRID_CELL_DIM || pos.y - grid_ll.y >= GRID_DIM - 2 * GRID_CELL_DIM)
    {
        return GRID_SIZE * GRID_SIZE;
    };

    return ix + iy * GRID_SIZE;
};

void EnemySystem::preUpdate(float dt, EntityArray &entities)
{
    //! grids are repopulated each frame so we don't have to maintain them
    resetGrids();

    std::span enemy_components = {begin(m_components_array), begin(m_components_array) + m_component_count};
    std::span combat_components = m_combat_components.getSpan();
    //! copy data from entities
    uint32_t comp_count = (uint32_t)enemy_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = enemy_components[comp_id];
        comp.pos = entities[entity_id].pos;
        comp.vel = entities[entity_id].vel;
        comp.radius = entities.at(entity_id).scale.x;
    }

    for (auto &[comp, entity_id] : combat_components)
    {
        comp.pos = entities[entity_id].pos;
    }

    m_grid_center = entities.at(0).pos;
    Vec2 grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};
    Vec2 combat_grid_ll = m_grid_center - Vec2{COMBAT_GRID_DIM / 2.f};

    //! distribute on a neighbour grid
    for (uint32_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        const auto &[comp, entity_id] = enemy_components[comp_id];

        GridId grid_id = gridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_SIZE>(comp.pos, grid_ll);
        grid_id = std::min(grid_id, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE);
        m_enemy_grid_ids.push_back(grid_id);

        NeighbourGridEntry &entry = m_neighbour_grid[grid_id];

        uint8_t slot_id = entry.count;
        entry.enemy_data[slot_id] = {comp.pos, comp.vel, comp_id, comp.radius, comp.blocks};
        entry.count++;
        entry.count = std::min(entry.count, ENEMY_GRID_MAX_ENTRY_COUNT);
    }

    //! distribute on a combat grid
    for (uint32_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
    {
        auto &[combat_comp, entity_id] = combat_components[comp_id];

        combat_comp.pos = entities.at(entity_id).pos;
        GridId grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(combat_comp.pos, combat_grid_ll);

        m_combat_grid_ids.push_back(grid_id);

        CombatGridEntry &entry = m_combat_grid[grid_id];

        entry.count++;
        CombatCellListId old_list_head = entry.list_heads.at(combat_comp.team_id);
        entry.list_heads.at(combat_comp.team_id) = comp_id;
        combat_components[comp_id].comp.next = old_list_head;
        assert(combat_components[comp_id].comp.next == NULL_COMBAT_CELL_LIST_ID ||
               combat_components[comp_id].comp.next < combat_components.size());
    }

    //! find combat targets of enemies by searching the combat grid for the most threatening opponent
    //! searches all oponents within attack range to know who to attack
    for (uint32_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
    {
        auto &[combat_comp, entity_id] = combat_components[comp_id];
        if (combat_comp.attack_target != NULL_ENTITY)
        {
            //! target already exist -> no need to look for another one
            // action_comp.goal_pos = entities.at(combat_comp.attack_target).pos;
            continue;
        }

        GridId center_grid_id = neighbourGridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(combat_comp.pos, combat_grid_ll);
        if (center_grid_id == COMBAT_GRID_SIZE * COMBAT_GRID_SIZE)
        {
            continue;
        }

        float max_threat = 0.f;
        float min_dist = std::numeric_limits<float>::infinity();
        EntityId new_target_id = NULL_ENTITY;

        auto findClosestVisibleEnemy = [&, this](EntityId neighbour_id, CombatComponent &neighbour_comp)
        {
            if (entity_id == neighbour_id)
            {
                return;
            }
            float dist = utils::dist(neighbour_comp.pos, combat_comp.pos);
            if (dist < combat_comp.vision_range && dist < min_dist)
            {
                RayCastResultDirect cast = rayCastDirect(g_map, combat_comp.pos, neighbour_comp.pos);
                if (cast.reached_target)
                {
                    min_dist = dist;
                    new_target_id = neighbour_id;
                }
            }
        };
        forEachCombatNeighbour(combat_comp.pos, combat_comp.team_id, findClosestVisibleEnemy, 12.f * TILE_DIM);

        setTarget(entity_id, new_target_id);
    }

    //! update ability timers
    auto update_ability = [this, dt](AbilityInstance &ability, EntityId id)
    {
        const AbilityTemplate &ability_def = m_ability_registry.at((int)(ability.id));
        ability.cooldown_timer -= dt;
        ability.cooldown_timer = std::max(0.f, ability.cooldown_timer);
    };
    m_abilities.forEach(update_ability);
}

void EnemySystem::update(float dt, EntityArray &entities)
{
    std::span<Item> agent_components = {begin(m_components_array), begin(m_components_array) + m_component_count};
    std::span combat_comps = m_combat_components.getSpan();

    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};

    //! calculate target distances based on whether they are a building or an agent
    //! do action if in combat and in range
    for (std::size_t comp_id = 0; comp_id < combat_comps.size(); ++comp_id)
    {
        auto &[combat_comp, entity_id] = combat_comps[comp_id];
        if (combat_comp.attack_target == NULL_ENTITY)
        {
            continue;
        }

        Vec2 target = entities.at(combat_comp.attack_target).pos;
        Vec2 target_scale = entities.at(combat_comp.attack_target).scale;
        bool is_building = m_buildings.contains(combat_comp.attack_target);
        float target_dist = calcDistance(combat_comp.pos - target, target_scale, is_building ? 0.f : target_scale.x);
        bool target_in_range = target_dist - combat_comp.radius < combat_comp.attack_range;

        bool in_combat = combat_comp.combat_state.isSet<CombatState::InCombat>();

        if (target_in_range &&
            in_combat &&
            m_action_components.contains(entity_id) &&
            !m_action_components.get(entity_id).performing_action)
        {
            //! start performing action if in range
            if (contains(entity_id))
            {
                //! if we have agent component, we set to it blocking
                AgentComponent &agent_comp = get(entity_id);
                agent_comp.setStateBit<AgentAiState::AvoidingStationary>(false);
                agent_comp.blocks = true;
            }
            if (m_action_components.contains(entity_id))
            {
                ActionComponent &action_comp = m_action_components.get(entity_id);
                const CombatTemplate &combat_def = m_combat_templates.at((int)combat_comp.type);
                AbilityInstance *p_ability = m_abilities.at(entity_id, action_comp.selected_ability_index);
                action_comp.action_timer = 0.f;
                if (combat_def.abilities.empty() && combat_def.on_attack)
                {
                    m_action_components.get(entity_id).attacking = true;
                    m_action_components.get(entity_id).performing_action = true;
                }
                else if (!combat_def.abilities.empty() &&
                         p_ability->cooldown_timer <= 0.f)
                {
                    //! selected ability is off cooldown so we can cast it
                    m_action_components.get(entity_id).performing_action = true;
                    m_ability_registry.at((int)p_ability->id).on_start(entity_id, combat_comp);
                }
            }
        }
    }

    //! target vision
    for (std::size_t comp_id = 0; comp_id < combat_comps.size(); ++comp_id)
    {
        auto &[combat_comp, entity_id] = combat_comps[comp_id];

        Vec2 goal_pos = combat_comp.pos;
        if (combat_comp.attack_target != NULL_ENTITY)
        {
            goal_pos = entities.at(combat_comp.attack_target).pos;
        }
        else
        {
            continue;
        }
        //! check if we can see the target
        Vec2 dr_to_target = goal_pos - combat_comp.pos;
        float dist_to_target = utils::norm(dr_to_target);

        RayCastResultDirect cast = rayCastDirect(g_map, combat_comp.pos, goal_pos);

        bool target_in_vision_range = utils::norm2(goal_pos - combat_comp.pos) <= combat_comp.vision_range * combat_comp.vision_range;
        bool target_is_visible = cast.reached_target && target_in_vision_range;

        bool target_was_visible = combat_comp.combat_state.isSet<CombatState::TargetVisible>();

        const AgentTemplate &enemy_template = m_enemy_templates[(int)combat_comp.type];

        if (!target_was_visible && target_is_visible)
        {
            if (contains(entity_id))
            {
                AgentComponent &agent_comp = get(entity_id);
                agent_comp.combat_state.setBit<AgentAiState::TargetVisible>(true);
                agent_comp.motion_state = MotionState::Chasing;
                enemy_template.ai.on_target_appearance(entity_id, agent_comp, combat_comp);
            }
            m_combat_templates.at(combat_comp.type).on_target_appearance(entity_id, combat_comp);
        }
        else if (target_was_visible && !target_is_visible)
        {
            if (contains(entity_id))
            {
                AgentComponent &agent_comp = get(entity_id);
                agent_comp.combat_state.setBit<AgentAiState::TargetVisible>(false);
                agent_comp.motion_state = MotionState::Navigating;
                enemy_template.ai.on_target_disappearance(entity_id, agent_comp, combat_comp);
            }
            m_combat_templates.at(combat_comp.type).on_target_disappearance(entity_id, combat_comp);

            combat_comp.combat_state.unsetBit<CombatState::InCombat>();

            m_entity_nav_data.at(entity_id).needs_next = true;
        }
        combat_comp.combat_state.setBit<CombatState::TargetVisible>(target_is_visible);

        if (target_is_visible)
        {
            m_entity_nav_data.at(entity_id).needs_next = false;
            m_entity_nav_data.at(entity_id).next = goal_pos;
        }
    }

    updateAgents(dt, entities);

    //! perform combat action (attack or cast ability) if in combat
    std::span action_comps = m_action_components.getSpan();
    for (std::size_t comp_id = 0; comp_id < action_comps.size(); ++comp_id)
    {
        auto &[action_comp, entity_id] = action_comps[comp_id];

        bool performing_action = action_comp.performing_action;
        if (action_comp.attacking)
        {
            continue;
        }
        //! entity can't move during action
        entities.at(entity_id).acc *= (1.f - performing_action);
        //! when in combat, will work towards performing a selected ability (attack/cast spell etc.)
        action_comp.action_timer += dt * performing_action;

        if (action_comp.selected_ability_index != NULL_ABILITY_INDEX)
        {
            AbilityInstance *p_ability = m_abilities.at(entity_id, action_comp.selected_ability_index);
            uint8_t ability_id = (uint8_t)p_ability->id;
            const AbilityTemplate &ability_def = m_ability_registry.at(ability_id);
            //! potentially apply cast time reduction
            float cast_time = m_ability_registry.at(ability_id).cast_time;

            ability_def.while_casting(entity_id, m_combat_components.get(entity_id), action_comp.action_timer);

            if (action_comp.action_timer >= cast_time)
            {
                //! will cast ability
                assert(p_ability);

                ability_def.on_use(entity_id, m_combat_components.get(entity_id));
                p_ability->cooldown_timer = ability_def.cooldown;

                action_comp.action_timer = 0.f;
                action_comp.performing_action = false;
                if (contains(entity_id))
                {
                    get(entity_id).blocks = false;
                }
                action_comp.on_action_finish(entity_id, action_comp, m_combat_components.get(entity_id));
            }
        }
    }

    //! perform basic attacks
    for (std::size_t comp_id = 0; comp_id < action_comps.size(); ++comp_id)
    {
        auto &[action_comp, entity_id] = action_comps[comp_id];
        CombatComponent &comb_comp = m_combat_components.get(entity_id);

        //! entity can't move during action
        entities.at(entity_id).acc *= (1.f - action_comp.attacking);
        //! when in combat, will work towards performing a selected ability (attack/cast spell etc.)
        action_comp.action_timer += dt * action_comp.attacking;

        float attack_speed = m_combat_templates.at((int)comb_comp.type).attack_speed;
        float attack_rate = 1.f / (attack_speed + 0.001f);
        if (action_comp.attacking && action_comp.action_timer >= attack_rate)
        {
            const CombatTemplate &combat_def = m_combat_templates.at(action_comp.type);
            combat_def.on_attack(entity_id, m_combat_components.get(entity_id));

            action_comp.action_timer = 0.f;
            action_comp.attacking = false;
            action_comp.performing_action = false;
            if (contains(entity_id))
            {
                get(entity_id).blocks = false;
            }
        }
    }

    updateProjectiles(dt, entities);

    //! kill dead entities
    for (auto &[combat_comp, entity_id] : combat_comps)
    {
        if (combat_comp.health <= 0.f)
        {
            m_messenger->send<MessageEvent>(KillEntityMessage{.id = entity_id});
        }
    }
}

void EnemySystem::postUpdate(float dt, EntityArray &entities)
{
    //! deal with combat events
    for (CombatEvent &event : m_combat_events)
    {
        if (event.type == CombatEventType::ProjectileHit)
        {
            m_combat_components.get(event.projectile.hit).health -= m_projectile_templates.at(event.projectile.type).damage;
        }
        else if (event.type == CombatEventType::DamageDealt)
        {
            m_combat_components.get(event.damage.target).health -= event.damage.damage;
        }
    }
    m_combat_events.clear();

    //! kill dead entities
    auto combat_comps = m_combat_components.getSpan();
    std::size_t comp_count = m_combat_components.size();
    for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
    {
        auto &[comp, entity_id] = combat_comps[comp_id];

        if (comp.health <= 0)
        {
            m_messenger->send<MessageEvent>(KillEntityMessage{entity_id});
        }
    }

    std::span<Item> enemy_components = {begin(m_components_array), begin(m_components_array) + m_component_count};
    auto grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};
    //! integrate acc and decay velocity
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = enemy_components[comp_id];
        Entity &entity = entities.at(entity_id);
        bool turning = comp.getStateBit<AgentAiState::Turning>();

        entity.vel += (entity.acc - entity.vel * m_slow_factor) * dt;
        utils::truncate(entity.vel, comp.max_speed);
    }

    preventAgentsOverlap(dt, entities);

    //! integrate
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = enemy_components[comp_id];
        entities.at(entity_id).pos += entities.at(entity_id).vel * dt;
        entities.at(entity_id).acc = {0.f};
    }
}

bool EnemySystem::contains(EntityId id) const
{
    return m_entity_component_id.at(id) != NULL_ENTITY;
}

AgentComponent &EnemySystem::get(EntityId id)
{
    return m_components_array.at(m_entity_component_id.at(id)).datum;
}

void EnemySystem::insert(EntityId id, AgentComponent comp, CombatComponent comb_comp)
{
    assert(!contains(id));
    const AgentTemplate &enemy_def = m_enemy_templates.at((size_t)comp.type);
    const CombatTemplate &combat_def = m_combat_templates.at((size_t)comp.type);
    comp.vision_range = enemy_def.vision_range;
    comp.attack_range = enemy_def.attack_range;
    comp.max_speed = enemy_def.max_speed;
    comp.pos = m_world.get(id).pos;
    m_entity_component_id.at(id) = m_component_count;
    m_components_array.at(m_component_count) = {comp, id};
    m_component_count++;

    for (auto &ability_id : combat_def.abilities)
    {
        AbilityInstance ability;
        ability.id = ability_id;
        ability.owner = id;
        ability.cooldown_timer = 0.f;
        m_abilities.insert(id, ability);
    }

    ActionComponent action_comp;
    if (m_abilities.contains(id))
    {
        action_comp.selected_ability_index = 0;
    }
    action_comp.type = comb_comp.type;
    m_action_components.insert(action_comp, id);

    m_entity_nav_data.at(id) = {.next = comp.next_nav_pos,
                                .next_next = comp.next_nav_pos,
                                .needs_next = true};

    EntityId initial_target = comb_comp.attack_target;
    comb_comp.team_id = 1;
    comb_comp.vision_range = comp.vision_range;
    comb_comp.attack_range = comp.attack_range;
    comb_comp.health = enemy_def.health;
    comb_comp.max_health = enemy_def.health;
    comb_comp.attack_target = NULL_ENTITY;
    comb_comp.pos = m_world.get(id).pos;
    m_combat_components.insert(comb_comp, id);
    if (initial_target != NULL_ENTITY)
    {
        setTarget(id, initial_target);
    }
}

void EnemySystem::erase(EntityId id)
{
    if (contains(id))
    {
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

    if (m_action_components.contains(id))
    {
        m_action_components.erase(id);
    }
    if (m_buildings.contains(id))
    {
        eraseBuilding(id);
    }
    if (m_abilities.contains(id))
    {
        m_abilities.erase(id);
    }

    if (m_combat_components.contains(id))
    {
        //! remove targets of anyone who targeted the dying entity
        EntityId curr_id = m_combat_components.get(id).targeted_by_list_head;
        while (curr_id != NULL_ENTITY)
        {
            assert(m_combat_components.get(curr_id).attack_target == id);
            m_combat_components.get(curr_id).attack_target = NULL_ENTITY;
            m_combat_components.get(curr_id).combat_state.unsetBit<CombatState::InCombat>();
            m_combat_components.get(curr_id).combat_state.unsetBit<CombatState::TargetVisible>();
            curr_id = m_target_data.at(curr_id).next;
        }
        eraseFromTargetedByList(id);

        m_combat_components.erase(id);
    }

#ifdef DEBUG
    checkTargetedByListConsistency();
#endif
}

void EnemySystem::draw(LayersHolder &layers, Assets &assets)
{
    Renderer &canvas = layers.getCanvas("Unit");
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
            rect.outline_color = comp.motion_state == MotionState::Fighting ? Color{1.2f, 0.1f, 0.f, 0.5f} : Color{0, 1, 0, 1};
            rect.fill_color = comp.getStateBit<AgentAiState::AvoidingStationary>() ? Color{0, 1, 0, 1} : Color{1, 1, 1, 1};

            const AgentTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
            if (comp.motion_state == MotionState::Fighting)
            {
                // float x = comp.action_timer / enemy_def.attack_rate;
                // x = std::clamp(x, 0.f, 1.f);

                // Vec2 attack_offset = x < 0.5 ? (x) * (entity.orient * entity.scale.x / 2.f) : (1. - x) * entity.orient * entity.scale.x / 2.f;
                // rect.pos += attack_offset;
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
            rect.fill_color = comp.motion_state == MotionState::Fighting ? Color{1.2f, 0.1f, 0.f, 0.5f} : Color{0, 1, 0, 1};
            rect.outline_color = comp.getStateBit<AgentAiState::AvoidingStationary>() ? Color{0, 1, 0, 1} : Color{1, 1, 1, 1};

            const AgentTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
            if (comp.motion_state == MotionState::Fighting)
            {
                // float x = comp.action_timer / enemy_def.attack_rate;
                // x = std::clamp(x, 0.f, 1.f);

                // Vec2 attack_offset = x < 0.5 ? (x) * (entity.orient * entity.scale.x / 2.f) : (1. - x) * entity.orient * entity.scale.x / 2.f;
                // rect.pos += attack_offset;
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

            const AgentTemplate &enemy_def = m_enemy_templates.at((int)comp.type);
            if (comp.motion_state == MotionState::Fighting && comp.getStateBit<AgentAiState::PerformingAction>())
            {
                // float x = comp.action_timer / enemy_def.attack_rate;
                // x = std::clamp(x, 0.f, 1.f);

                // Vec2 attack_offset = x < 0.5 ? (x) * (entity.orient * entity.scale.x / 2.f) : (1. - x) * entity.orient * entity.scale.x / 2.f;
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
        default:
        {
            SpriteDrawable sprite = assets.atlases.getSpriteDrawable(spriteId("EnemyBomber"));
            sprite.trans = comp.pos;
            sprite.angle = utils::dir2angle(entity.orient);
            sprite.scale = entity.scale;
            canvas.drawBatched(sprite, assets.atlases.getTextures(spriteId("EnemyBomber")));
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
    if (m_show_attack_targets)
    {
        std::span combat_components = m_combat_components.getSpan();
        for (std::size_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
        {
            auto &[combat_comp, entity_id] = combat_components[comp_id];

            if (combat_comp.attack_target != NULL_ENTITY)
            {
                Vec2 attack_target_pos = m_world.get(combat_comp.attack_target).pos;
                canvas.drawLineBatched(combat_comp.pos, attack_target_pos, TILE_DIM / 20.f, {1, 0.2, 0, 0.3});
            }
        }
    }
    if (m_show_health_bars)
    {
        std::span combat_components = m_combat_components.getSpan();
        for (std::size_t comp_id = 0; comp_id < combat_components.size(); ++comp_id)
        {
            auto &[combat_comp, entity_id] = combat_components[comp_id];

            BlurredRect health_bar;
            health_bar.pos = combat_comp.pos + Vec2{0.f, combat_comp.radius};
            health_bar.scale = {combat_comp.radius * 1.5, combat_comp.radius * 1.5f / 8.f};
            health_bar.fill_color = {1, 0, 0, 0.8};
            health_bar.outline_color = {1.0, 0.5, 0.1, 1};
            health_bar.corner_radius = 0.2;
            health_bar.outline_width = health_bar.scale.x * 0.05;
            health_bar.depth = 0;
            float hp = combat_comp.health;
            float max_hp = combat_comp.max_health;
            layers.getCanvas("UnitTop").drawBatched(health_bar, {}, nullptr);
            health_bar.fill_color = {0, 1, 0, 1.0};
            health_bar.outline_color = {0.0, 0.0, 0.0, 0};
            health_bar.depth = 1;
            float scale = health_bar.scale.x * 0.95f;
            float diff = health_bar.scale.x * 0.05f;
            health_bar.scale.x = scale * (hp / max_hp);
            health_bar.scale.y = health_bar.scale.y - diff / 2.f;
            float left_pos = health_bar.pos.x - scale;
            health_bar.pos.x = left_pos + health_bar.scale.x;
            layers.getCanvas("UnitTop").drawBatched(health_bar, {}, nullptr);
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
        // canvas.drawBatched(rect, TextureArray{});
    }
}

void EnemySystem::insertBuilding(EntityId id, BuildingComponent comp, CombatComponent comb_comp)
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
    m_world.get(id).vel = {0.f};
    m_world.get(id).scale = Vec2{comp.size} * TILE_DIM / 2.f;

    const CombatTemplate &combat_def = m_combat_templates.at((int)comb_comp.type);
    for (auto &ability_id : combat_def.abilities)
    {
        AbilityInstance ability;
        ability.id = ability_id;
        ability.owner = id;
        ability.cooldown_timer = 0.f;
        m_abilities.insert(id, ability);
    }

    ActionComponent action_comp;
    action_comp.type = comb_comp.type;
    if (m_abilities.contains(id))
    {
        action_comp.selected_ability_index = 0;
    }

    comb_comp.attack_target = NULL_ENTITY;
    comb_comp.health = combat_def.max_hp;
    comb_comp.max_health = combat_def.max_hp;
    comb_comp.radius = combat_def.radius;
    comb_comp.vision_range = combat_def.vision_range;
    comb_comp.attack_range = combat_def.attack_range;
    m_combat_components.insert(comb_comp, id);
    if (comp.offensive)
    {
        m_action_components.insert(action_comp, id);
    }
}
bool EnemySystem::eraseBuilding(EntityId id)
{
    BuildingComponent comp = m_buildings.get(id);
    for (size_t iy = comp.pos.y; iy < comp.pos.y + comp.size.y; ++iy)
    {
        for (size_t ix = comp.pos.x; ix < comp.pos.x + comp.size.x; ++ix)
        {
            TileCoord map_coord = {ix, iy};
            g_map.tileAt(map_coord).type = TileType::None;
        }
    }
    return m_buildings.erase(id);
}

bool EnemySystem::hasCombat(EntityId id) const
{
    return m_combat_components.contains(id);
}

CombatComponent &EnemySystem::getCombat(EntityId id)
{
    return m_combat_components.get(id);
}

void EnemySystem::insertCombat(EntityId id, CombatComponent comp)
{
    m_combat_components.insert(comp, id);
}

EntityId EnemySystem::findMostThreateningTarget(EntityId entity_id, float radius)
{
    return findMostThreateningTarget(entity_id, m_combat_components.get(entity_id), radius);
}

EntityId EnemySystem::findMostThreateningTarget(EntityId entity_id, CombatComponent &combat_comp, float radius)
{
    std::span combat_components = m_combat_components.getSpan();

    GridId center_grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(combat_comp.pos, m_grid_center - Vec2{COMBAT_GRID_DIM / 2.f});

    EntityId new_target_id = NULL_ENTITY;
    float max_threat = 0.f;
    float min_dist = std::numeric_limits<float>::infinity();

    auto findClosestEnemy = [&, this](EntityId neighbour_id, CombatComponent &neighbour_comp)
    {
        if (entity_id == neighbour_id)
        {
            return;
        }
        float dist = utils::dist(neighbour_comp.pos, combat_comp.pos);
        if (dist < combat_comp.vision_range && dist < min_dist)
        {
            min_dist = dist;
            new_target_id = neighbour_id;
        }
    };
    forEachCombatNeighbour(combat_comp.pos, combat_comp.team_id, findClosestEnemy, radius);

    return new_target_id;
}

EntityId EnemySystem::findMostThreateningVisibleTarget(EntityId entity_id, float radius)
{
    return findMostThreateningVisibleTarget(entity_id, m_combat_components.get(entity_id), radius);
}

EntityId EnemySystem::findMostThreateningVisibleTarget(EntityId entity_id, CombatComponent &combat_comp, float radius)
{
    std::span combat_components = m_combat_components.getSpan();

    GridId center_grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(combat_comp.pos, m_grid_center - Vec2{COMBAT_GRID_DIM / 2.f});

    EntityId new_target_id = NULL_ENTITY;
    float max_threat = 0.f;
    float min_dist = std::numeric_limits<float>::infinity();

    auto findClosestEnemy = [&, this](EntityId neighbour_id, CombatComponent &neighbour_comp)
    {
        if (entity_id == neighbour_id)
        {
            return;
        }
        float dist = utils::dist(neighbour_comp.pos, combat_comp.pos);
        RayCastResultDirect cast = rayCastDirect(g_map, combat_comp.pos, neighbour_comp.pos);
        if (dist < combat_comp.vision_range && dist < min_dist && cast.reached_target)
        {
            min_dist = dist;
            new_target_id = neighbour_id;
        }
    };
    forEachCombatNeighbour(combat_comp.pos, combat_comp.team_id, findClosestEnemy, radius);

    return new_target_id;
}

void EnemySystem::updateAgents(float dt, EntityArray &entities)
{
    std::span<Item> agent_components = {begin(m_components_array), begin(m_components_array) + m_component_count};

    Vec2 grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};

    initPathFindingWithSameTarget(m_grid_center);
    //! find goal position
    for (std::size_t comp_id = 0; comp_id < agent_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = agent_components[comp_id];
        EntityId attack_target_id = m_combat_components.get(entity_id).attack_target;
        if (attack_target_id != NULL_ENTITY)
        {
            comp.goal_pos = entities.at(attack_target_id).pos;
        }
    }

    //! navigation (we find where the agent wants to move next)
    for (std::size_t comp_id = 0; comp_id < agent_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = agent_components[comp_id];
        if (comp.motion_state == MotionState::Chasing || comp.motion_state == MotionState::Fighting)
        {
            //! take move position from attack target
            EntityId attack_target_id = m_combat_components.get(entity_id).attack_target;
            if (attack_target_id != NULL_ENTITY)
            {
                comp.next_nav_pos = entities.at(attack_target_id).pos;
            }
            else
            {
                comp.motion_state = MotionState::Idle;
            }
            continue;
        }
        else if (comp.motion_state != MotionState::Navigating)
        {
            continue;
        }

        //! check if we can see the goal
        Vec2 dr_to_target = comp.goal_pos - comp.pos;
        float dist_to_target = utils::norm(dr_to_target);

        NavData &nav_data = m_entity_nav_data[entity_id];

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
            std::deque<utils::Vector2f> path = findPath(comp.pos, comp.goal_pos);
            if (path.size() == 1)
            {
                //! was unable to find path
                nav_data.needs_next = false;
                comp.motion_state = MotionState::Idle;
                comp.next_nav_pos = comp.pos;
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
    for (std::size_t comp_id = 0; comp_id < agent_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = agent_components[comp_id];
        Entity &entity = entities.at(entity_id);

        GridId grid_id = neighbourGridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_SIZE>(comp.pos, grid_ll);
        grid_id = std::min(grid_id, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE);
        if (grid_id == ENEMY_GRID_SIZE * ENEMY_GRID_SIZE)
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

        const AgentTemplate &enemy_def = m_enemy_templates.at((int)comp.type);

        Vec2 move_dir = comp.next_nav_pos - comp.pos;
        move_dir /= utils::norm(move_dir) + TILE_DIM * 0.001f;

        float size = entity.scale.x;

        for (GridId neighbour_id : neighbour_offsets)
        {
            const NeighbourGridEntry &entry = m_neighbour_grid.at(neighbour_id);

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
                    assert(!std::isnan(acc.x) && !std::isnan(acc.y));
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
                if (!comp.blocks && slot.is_stationary && on_collision_course)
                {
                    bool avoiding_right = utils::cross(move_dir, dr) > TILE_DIM / 10.f;
                    Vec2 avoid_stationary_dir = dr / smooth_dist;
                    avoid_stationary_dir = {avoid_stationary_dir.y, -avoid_stationary_dir.x};
                    bool is_avoiding_stationary = comp.getStateBit<AgentAiState::AvoidingStationary>();
                    if (!is_avoiding_stationary)
                    {
                        //! selected direction if we just started avoiding
                        comp.setStateBit<AgentAiState::AvoidingStationary>(true);
                        comp.setStateBit<AgentAiState::AvoidingStationaryRight>(avoiding_right);
                    }

                    float overlap = (dist - (comp.radius + slot.size)) / (comp.radius + slot.size);
                    float strength = m_avoid_stationary_strength * std::clamp(std::lerp(1.f, 0.f, overlap), 0.f, 1.f);
                    float avoid_stationary_sign = 2.f * (comp.getStateBit<AgentAiState::AvoidingStationaryRight>()) - 1.f;
                    // float avoid_stationary_sign = 2.f * (avoiding_right) - 1.f;
                    acc += avoid_stationary_sign * avoid_stationary_dir * strength; // - comp.vel;
                    assert(!std::isnan(acc.x) && !std::isnan(acc.y));
                }
            }
            assert(!std::isnan(acc.x) && !std::isnan(acc.y));
        }

        Vec2 move_pos = comp.next_nav_pos;
        float move_pos_dist = utils::dist(move_pos, comp.pos);

        bool follows_target = comp.motion_state == MotionState::Chasing ||
                              comp.motion_state == MotionState::Navigating ||
                              comp.motion_state == MotionState::Idle;
        bool idle = comp.motion_state == MotionState::Idle;
        float idle_slow_factor = 0.3f;
        bool flanks = comp.motion_state == MotionState::Flanking;

        avg_vel /= std::max(align_count, 1);
        avg_dr /= std::max(scatter_count, 1);
        Vec2 dir = (move_pos - comp.pos) / (move_pos_dist + 0.01f * TILE_DIM);

        acc += enemy_def.boid_cohesion_strength * (avg_dr - comp.pos) * (scatter_count != 0) +
               enemy_def.boid_align_strength * (avg_vel - comp.vel) +
               (comp.max_speed * m_slow_factor) * dir * (follows_target || flanks);
        acc *= idle * idle_slow_factor + (!idle) * 1.f;
        assert(!std::isnan(acc.x) && !std::isnan(acc.y));

        //! check if we reached target move position
        if (move_pos_dist < 2.f * comp.radius)
        {
            if (comp.motion_state == MotionState::Flanking)
            {
                bool target_visible = comp.getStateBit<AgentAiState::TargetVisible>();
                bool target_in_attack_range = utils::dist(comp.goal_pos, comp.pos) < comp.attack_range;
                if (!target_in_attack_range && target_visible)
                {
                    comp.motion_state = MotionState::Chasing;
                }
                else
                {
                    comp.motion_state == MotionState::Navigating;
                }
            }
            if (comp.motion_state == MotionState::Idle)
            {
                Vec2 next_target_pos = comp.pos + utils::randf(0.f, TILE_DIM * 4.f) * utils::angle2dir(utils::randf(0, 6.28f));
                RayCastResultDirect cast = rayCastDirect(g_map, comp.pos, next_target_pos);
                if (!cast.reached_target)
                {
                    //! reduce the distacne a bit to prevent going into walls
                    cast.hit_point = comp.pos + 0.75f * (cast.hit_point - comp.pos);
                }
                comp.next_nav_pos = cast.hit_point;
            }
            enemy_def.ai.on_nav_target_reached(entity_id, comp, m_combat_components.get(entity_id));
        }

        entities.at(entity_id).acc += acc;
    }

    //! move away from walls
    for (std::size_t comp_id = 0; comp_id < agent_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = agent_components[comp_id];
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
    for (std::size_t comp_id = 0; comp_id < agent_components.size(); ++comp_id)
    {
        auto &[agent_comp, entity_id] = agent_components[comp_id];
        Entity &entity = entities[entity_id];

        CombatComponent &combat_comp = m_combat_components.get(entity_id);
        bool in_combat = m_combat_components.get(entity_id).combat_state.isSet<CombatState::InCombat>();
        Vec2 target_orient = entity.orient;
        if (in_combat && combat_comp.attack_target != NULL_ENTITY)
        {
            target_orient = entities.at(combat_comp.attack_target).pos - combat_comp.pos;
        }
        else if (!in_combat)
        {
            target_orient = agent_comp.next_nav_pos - agent_comp.pos;
            agent_comp.setStateBit<AgentAiState::Turning>(utils::angleBetween(target_orient, entity.orient) < 0.05f);
        }
        float delta_angle = utils::angleBetween(target_orient, entity.orient);
        float dir = 2.f * (utils::cross(target_orient, entity.orient) < 0.f) - 1.f;
        float turn_speed = m_enemy_templates[(int)combat_comp.type].turn_speed;
        // entity.orient += ((turn_speed * target_orient / (utils::norm(target_orient) + 0.001f * TILE_DIM)) - entity.orient) * dt;
        // entity.orient /= utils::norm(entity.orient);
        delta_angle = std::min(turn_speed * dt, std::abs(delta_angle));
        entity.orient = utils::rotate(entity.orient, dir * delta_angle);
        assert(!std::isnan(entity.orient.x) && !std::isnan(entity.orient.y));
    }

    std::span building_comps = m_buildings.getSpan();
    for (std::size_t comp_id = 0; comp_id < building_comps.size(); ++comp_id)
    {
        auto &[building_comp, entity_id] = building_comps[comp_id];
        Entity &entity = entities[entity_id];
        if (!building_comp.rotates)
        {
            continue;
        }

        CombatComponent &combat_comp = m_combat_components.get(entity_id);
        bool in_combat = m_combat_components.get(entity_id).combat_state.isSet<CombatState::InCombat>();
        Vec2 target_orient = entity.orient;
        if (in_combat && combat_comp.attack_target != NULL_ENTITY)
        {
            target_orient = entities.at(combat_comp.attack_target).pos - combat_comp.pos;
        }
        else if (!in_combat)
        {
            entity.orient = utils::rotate(entity.orient, -2.f * dt);
            continue;
        }
        float turn_speed = m_enemy_templates[(int)combat_comp.type].turn_speed;
        // float delta_angle = utils::angleBetween(target_orient, entity.orient);
        // float dir = 2.f * (utils::cross(target_orient, entity.orient) > 0.f) - 1.f;
        // delta_angle = std::min(turn_speed * dt, delta_angle);
        // entity.orient = utils::rotate(entity.orient, dir * delta_angle);
        entity.orient += ((turn_speed * target_orient / (utils::norm(target_orient) + 0.001f * TILE_DIM)) - entity.orient) * dt;
        entity.orient /= utils::norm(entity.orient);
    }
}

void EnemySystem::preventAgentsOverlap(float dt, EntityArray &entities)
{
    std::span<Item> enemy_components = {begin(m_components_array), begin(m_components_array) + m_component_count};

    Vec2 grid_ll = m_grid_center - Vec2{ENEMY_GRID_DIM / 2.f};

    for (std::size_t comp_id = 0; comp_id < enemy_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = enemy_components[comp_id];
        Entity &entity = entities.at(entity_id);

        GridId grid_id = neighbourGridIdAt<ENEMY_GRID_CELL_DIM, ENEMY_GRID_SIZE>(comp.pos, grid_ll);
        if (grid_id == ENEMY_GRID_SIZE * ENEMY_GRID_SIZE)
        {
            continue;
        }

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

        for (GridId neighbour_id : neighbour_offsets)
        {
            const NeighbourGridEntry &entry = m_neighbour_grid.at(neighbour_id);

            for (uint8_t entry_slot = 0; entry_slot < entry.count; ++entry_slot)
            {
                const EnemyGridData &slot = entry.enemy_data[entry_slot];
                if (slot.comp_id == comp_id) [[unlikely]]
                {
                    continue;
                }

                Vec2 dr = slot.pos - comp.pos;
                Vec2 dv = slot.vel - comp.vel;
                float dist = utils::dist(slot.pos, comp.pos);
                float dist_sq = utils::dot(dr, dr);

                float overlap = (slot.size + comp.radius) - dist;
                Vec2 norm = dr / (dist + 0.001f * TILE_DIM);
                float normal_vel = utils::dot(dv, norm);
                bool approaching = normal_vel < 0.f;
                if (overlap > 0.f && approaching)
                {
                    //! constraint is modulated by overlap
                    entity.vel -= norm * utils::dot(comp.vel - slot.vel, norm) * std::clamp(overlap / (0.3f * (comp.radius + slot.size)), 0.0f, 1.f);
                    entity.pos += norm * overlap * dt * m_overlap_constraint_factor;
                    assert(!std::isnan(entity.pos.x) && !std::isnan(entity.pos.y));
                    assert(!std::isnan(entity.vel.x) && !std::isnan(entity.vel.y));
                }
            }
        }

        collideWithMap(g_map, entity.pos, entity.vel, entity.scale * 2.f);
        assert(!std::isnan(entity.pos.x) && !std::isnan(entity.pos.y));
        assert(!std::isnan(entity.vel.x) && !std::isnan(entity.vel.y));
    }

    //! collide with player
    for (std::size_t comp_id = 0; comp_id < m_component_count; ++comp_id)
    {
        auto &[comp, entity_id] = enemy_components[comp_id];
        Entity &entity = entities.at(entity_id);
        Entity &player = entities.at(0);

        // if (comp.getStateBit<AgentAiState::PhasedMove>())
        // {
        //     continue;
        // }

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
            // entity.pos += norm * overlap * dt * m_overlap_constraint_factor;
            assert(!std::isnan(entity.pos.x) && !std::isnan(entity.pos.y));
            assert(!std::isnan(entity.vel.x) && !std::isnan(entity.vel.y));
        }
    }
}

void EnemySystem::setTarget(EntityId id, EntityId target)
{
    eraseFromTargetedByList(id);

    if (target != NULL_ENTITY)
    {
        EntityId old_targeted_by_list_head = m_combat_components.get(target).targeted_by_list_head;
        m_combat_components.get(target).targeted_by_list_head = id;
        m_target_data.at(id).prev = NULL_ENTITY;
        m_target_data.at(id).next = old_targeted_by_list_head;
        if (old_targeted_by_list_head != NULL_ENTITY)
        {
            m_target_data.at(old_targeted_by_list_head).prev = id;
        }
    }
    m_combat_components.get(id).attack_target = target;

#ifdef DEBUG
    checkTargetedByListConsistency();
#endif
}

void EnemySystem::checkTargetedByListConsistency() const
{
    std::span combat_comps = m_combat_components.getSpan();
    for (std::size_t comp_id = 0; comp_id < combat_comps.size(); ++comp_id)
    {
        auto &[combat_comp, entity_id] = combat_comps[comp_id];

        if (combat_comp.attack_target == NULL_ENTITY)
        {
            continue;
        }

        //! check that I am targeted by everyne on my targeted-by list
        EntityId curr_id = combat_comp.targeted_by_list_head;
        while (curr_id != NULL_ENTITY)
        {
            assert(m_combat_components.contains(curr_id));
            assert(m_combat_components.get(curr_id).attack_target == entity_id);
            curr_id = m_target_data.at(curr_id).next;
        }

        //! check that I am in targeted-by list of my attack-target
        curr_id = m_combat_components.get(combat_comp.attack_target).targeted_by_list_head;
        bool contained_in_list = false;
        while (curr_id != NULL_ENTITY)
        {
            contained_in_list |= (curr_id == entity_id);
            curr_id = m_target_data.at(curr_id).next;
        }
        assert(contained_in_list);
    }
}
void EnemySystem::eraseFromTargetedByList(EntityId id)
{
    EntityId old_target_id = m_combat_components.get(id).attack_target;
    if (old_target_id != NULL_ENTITY)
    {
        //! id is targeting someone --> therefore id is in target list of old_target_id
        EntityId curr = m_combat_components.get(old_target_id).targeted_by_list_head;
        bool id_contained = false;
        while (curr != NULL_ENTITY)
        {
            id_contained |= (curr == id);
            assert(m_combat_components.get(curr).attack_target == old_target_id);
            curr = m_target_data.at(curr).next;
        }
        // assert(id_contained);

        EntityId prev_list_id = m_target_data.at(id).prev;
        EntityId next_list_id = m_target_data.at(id).next;
        if (prev_list_id != NULL_ENTITY)
        {
            m_target_data.at(prev_list_id).next = next_list_id;
        }
        else
        {
            assert(id == m_combat_components.get(old_target_id).targeted_by_list_head);
            m_combat_components.get(old_target_id).targeted_by_list_head = next_list_id;
        }

        if (next_list_id != NULL_ENTITY)
        {
            m_target_data.at(next_list_id).prev = prev_list_id;
        }
    }
}

void EnemySystem::insertProjecitle(EntityId id, Projectile proj)
{
    const ProjectileTemplate &proj_def = m_projectile_templates.at(proj.type);
    proj.radius = proj_def.radius;
    proj.hit_points = proj_def.start_hit_ponits;
    proj.max_speed = proj_def.max_speed;
    proj.status = proj_def.status;
    m_world.get(id).scale = {proj.radius};
    m_projectiles.insert(proj, id);
}

void EnemySystem::insertRay(EntityId id, RayAttack proj)
{
    const RayTemplate &ray_def = m_ray_templates.at(proj.type);
    proj.scale = ray_def.start_scale;
    m_rays.insert(proj, id);
}

void EnemySystem::eraseProjecitle(EntityId id)
{
    m_projectiles.erase(id);
}

void EnemySystem::updateProjectiles(float dt, EntityArray &entities)
{
    std::span projectiles = m_projectiles.getSpan();
    for (std::size_t comp_id = 0; comp_id < projectiles.size(); ++comp_id)
    {
        auto &[projectile, entity_id] = projectiles[comp_id];

        if (projectile.status.isSet<ProjectileStatus::Homing>() && projectile.target != NULL_ENTITY)
        {
            if (contains(projectile.target))
            {
                Vec2 dr = entities.at(projectile.target).pos - projectile.pos;
                projectile.vel = projectile.max_speed * dr / (utils::norm(dr) + TILE_DIM * 0.0001f);
            }
            else
            {
                projectile.target = NULL_ENTITY;
            }
        }

        utils::truncate(projectile.vel, projectile.max_speed);
        projectile.pos += projectile.vel * dt;
        entities.at(entity_id).orient = projectile.vel / (utils::norm(projectile.vel) + TILE_DIM * 0.0001f);
        entities.at(entity_id).pos = projectile.pos;
        entities.at(entity_id).vel = projectile.vel;
    }

    std::span combat_components = m_combat_components.getSpan();
    for (std::size_t comp_id = 0; comp_id < projectiles.size(); ++comp_id)
    {
        auto &[projectile, entity_id] = projectiles[comp_id];
        if (projectile.hit_points == 0)
        {
            continue;
        }

        const ProjectileTemplate &projectile_def = m_projectile_templates.at((int)projectile.type);

        auto collideWithCombatGrid = [&](EntityId neighbour_id, CombatComponent &neighbour_comp)
        {
            assert(entity_id != neighbour_id);

            bool is_building = m_buildings.contains(neighbour_id);
            float target_dist = calcDistance(projectile.pos - neighbour_comp.pos, Vec2{neighbour_comp.radius}, is_building ? 0.f : neighbour_comp.radius);
            float dist2 = target_dist * target_dist; // utils::norm2(neighbour_comp.pos - projectile.pos);
            float collision_radius = projectile.radius + neighbour_comp.radius;
            if (dist2 < collision_radius * collision_radius)
            {
                bool projectile_is_alive = projectile.hit_points > 0 || projectile.status.isSet<ProjectileStatus::Indestructible>();
                bool projectile_hit_new_target = projectile.last_hit != neighbour_id;
                if (projectile_hit_new_target && projectile_is_alive)
                {
                    projectile_def.on_hit(neighbour_id, projectile, neighbour_comp);
                    projectile.last_hit = neighbour_id;

                    m_combat_events.push_back(CombatEvent{
                        .type = CombatEventType::ProjectileHit,
                        .projectile = {
                            .shooter = projectile.shooter,
                            .hit = neighbour_id,
                            .type = projectile.type}});
                }
            }
        };
        forEachCombatNeighbour(projectile.pos, projectile.team_id, collideWithCombatGrid);

        auto on_wall_hit = [&](TileCoord coord, Tile &tile)
        {
            if (tile.type != TileType::Building)
            {
                projectile_def.on_wall_hit(entity_id, coord, tile.type, projectile);
            }
        };
        collideWithMap(g_map, projectile.pos, projectile.vel, {projectile.radius, projectile.radius}, on_wall_hit);

        if (projectile.hit_points == 0)
        {
            m_world.eraseEnqueue(entity_id);
        }
        //! collide with building
    }

    Vec2 combat_grid_ll = m_grid_center - Vec2{COMBAT_GRID_DIM / 2.f};
    std::span rays = m_rays.getSpan();
    for (std::size_t comp_id = 0; comp_id < rays.size(); ++comp_id)
    {
        auto &[ray, entity_id] = rays[comp_id];

        Vec2 ll = ray.pos;
        Vec2 ur = ray.pos + 2. * ray.orient * ray.scale.x;
        Vec2 ray_center = (ll + ur) / 2.f;
        const RayTemplate &ray_def = m_ray_templates.at(ray.type);

        ray.timer += dt;
        bool ticked = ray.timer > ray_def.tick_time;
        ray.timer -= ticked * ray_def.tick_time;

        auto [min_grid_x_tmp, min_grid_y_tmp] = gridCoordsAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(ll, combat_grid_ll);
        auto [max_grid_x_tmp, max_grid_y_tmp] = gridCoordsAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(ur, combat_grid_ll);
        GridId max_grid_y = std::max(max_grid_y_tmp, min_grid_y_tmp);
        GridId max_grid_x = std::max(max_grid_x_tmp, min_grid_x_tmp);
        GridId min_grid_y = std::min(max_grid_y_tmp, min_grid_y_tmp);
        GridId min_grid_x = std::min(max_grid_x_tmp, min_grid_x_tmp);

        RayCastResultDirect cast = rayCastDirect(g_map, ray.pos, ur);
        if (!cast.reached_target)
        {
            //! stop growing when hitting a wall
            ray.scale.x = cast.distance / 2.f;
            cast = rayCastDirect(g_map, ray.pos, ur);
        }
        ray.scale += ray_def.scale_change_speed * dt;
        ray.orient = utils::rotate(ray.orient, ray_def.angle_change_speed * dt);

        entities.at(entity_id).pos = ray.pos + utils::rotate(Vec2{ray.scale.x, 0.f}, ray.orient);
        entities.at(entity_id).scale = ray.scale;
        entities.at(entity_id).orient = ray.orient;

        for (GridId grid_iy = min_grid_y; grid_iy <= max_grid_y; grid_iy++)
        {
            for (GridId grid_ix = min_grid_x; grid_ix <= max_grid_x; grid_ix++)
            {
                GridId grid_id = grid_ix + grid_iy * COMBAT_GRID_SIZE;

                CombatCellListId curr_comp_id = m_combat_grid.at(grid_id).list_heads.at(1 - ray.team_id);

                while (curr_comp_id != NULL_COMBAT_CELL_LIST_ID)
                {
                    EntityId neighbour_id = combat_components[curr_comp_id].entity_id;
                    CombatComponent &neighbour_comp = combat_components[curr_comp_id].comp;
                    curr_comp_id = neighbour_comp.next;

                    if (distanceBox(neighbour_comp.pos, ray_center, 2.f * ray.scale, ray.orient) < neighbour_comp.radius)
                    {
                        ray_def.on_hit(neighbour_id, ray, neighbour_comp);
                        if (ticked)
                        {
                            ray_def.on_tick(neighbour_id, ray, neighbour_comp);
                        }
                    }
                }
            }
        }
    }
}

template <class Callable>
void EnemySystem::forEachCombatNeighbour(Vec2 pos, uint8_t team_id, Callable &&callable)
{
    Vec2 grid_ll = m_grid_center - Vec2{COMBAT_GRID_DIM / 2.f};
    std::span combat_components = m_combat_components.getSpan();

    GridId center_grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(pos, grid_ll);
    GridId center_grid_x = center_grid_id % COMBAT_GRID_SIZE;
    GridId center_grid_y = center_grid_id / COMBAT_GRID_SIZE;
    //! avoid boundary region because it should be far enough from the player and we don't really care about that
    if (center_grid_x == 0 || center_grid_x == COMBAT_GRID_SIZE - 1 ||
        center_grid_y == 0 || center_grid_y == COMBAT_GRID_SIZE - 1)
    {
        return;
    }

    //! check for collisions with combat components
    std::array neighbour_offsets = {
        center_grid_id + 0,
        center_grid_id + 1,
        center_grid_id - 1,
        center_grid_id + COMBAT_GRID_SIZE - 1,
        center_grid_id + COMBAT_GRID_SIZE,
        center_grid_id + COMBAT_GRID_SIZE + 1,
        center_grid_id - COMBAT_GRID_SIZE - 1,
        center_grid_id - COMBAT_GRID_SIZE,
        center_grid_id - COMBAT_GRID_SIZE + 1,
    };

    EntityId new_target_id = NULL_ENTITY;
    for (GridId grid_id : neighbour_offsets)
    {
        CombatCellListId curr_comp_id = m_combat_grid.at(grid_id).list_heads.at(1 - team_id);

        while (curr_comp_id != NULL_COMBAT_CELL_LIST_ID)
        {
            EntityId neighbour_id = combat_components[curr_comp_id].entity_id;
            CombatComponent &neighbour_comp = combat_components[curr_comp_id].comp;
            curr_comp_id = neighbour_comp.next;

            callable(neighbour_id, neighbour_comp);
        }
    }
}

template <class Callable>
void EnemySystem::forEachCombatNeighbour(Vec2 pos, uint8_t team_id, Callable &&callable, float radius)
{
    Vec2 grid_ll = m_grid_center - Vec2{COMBAT_GRID_DIM / 2.f};
    std::span combat_components = m_combat_components.getSpan();

    GridId center_grid_id = gridIdAt<COMBAT_GRID_CELL_DIM, COMBAT_GRID_SIZE>(pos, grid_ll);
    int center_grid_x = center_grid_id % COMBAT_GRID_SIZE;
    int center_grid_y = center_grid_id / COMBAT_GRID_SIZE;
    //! avoid boundary region because it should be far enough from the player and we don't really care about that
    if (center_grid_x == 0 || center_grid_x == COMBAT_GRID_SIZE - 1 ||
        center_grid_y == 0 || center_grid_y == COMBAT_GRID_SIZE - 1)
    {
        return;
    }

    int delta_cell_count = std::floor((radius + COMBAT_GRID_CELL_DIM) / COMBAT_GRID_CELL_DIM);

    //! check for collisions with inside neighbouring combat grid cells
    EntityId new_target_id = NULL_ENTITY;
    for (int diy = -delta_cell_count; diy < delta_cell_count; ++diy)
    {
        for (int dix = -delta_cell_count; dix < delta_cell_count; ++dix)
        {

            int grid_x = center_grid_x + dix;
            int grid_y = center_grid_y + diy;
            if (grid_x < 0 || grid_y < 0 || grid_x >= COMBAT_GRID_SIZE || grid_y >= COMBAT_GRID_SIZE)
            {
                continue;
            }

            GridId grid_id = grid_x + grid_y * COMBAT_GRID_SIZE;
            CombatCellListId curr_comp_id = m_combat_grid.at(grid_id).list_heads.at(1 - team_id);

            while (curr_comp_id != NULL_COMBAT_CELL_LIST_ID)
            {
                EntityId neighbour_id = combat_components[curr_comp_id].entity_id;
                CombatComponent &neighbour_comp = combat_components[curr_comp_id].comp;
                curr_comp_id = neighbour_comp.next;

                callable(neighbour_id, neighbour_comp);
            }
        }
    }
}

void EnemySystem::resetGrids()
{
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