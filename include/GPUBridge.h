#pragma once

#include <Utils/Vector2.h>

//! this file defines all structs that exist on GPU

#ifndef CPP
#define CPP 1
#include "../Resources/Shaders/enemies/commonBindings.h"
#include "../Resources/Shaders/pathfinding/commonBindings.h"
#include "../Resources/Shaders/enemies/commonCombat.h"
#include "../Resources/Shaders/enemies/upgrades.h"
#endif // CPP

struct UnitCpu
{
    alignas(8) Vec2 focus_center;
    alignas(8) Vec2 focus_dir;
    float focus_radius = 0.f;
    float focus_angle_spread = 0.f;

    Vec2 pos;
    Vec2 vel;
    Vec2 orient;
    float radius;

    float damage;
    float attack_speed;
    float movement_speed;
    float max_health;

    uint32_t target_mode = CLOSEST_TARGET_SEARCH_MODE;
    uint32_t status = 0;
};

struct UnitGpu
{
    alignas(16) uint32_t agent_id;
    uint32_t cpu_id = 0u;

    uint32_t anim_state = 0;
    float anim_blend_time = 0.;
    float anim_state_time = 0.;
    float anim_offset = 0.;
    float anim_scale = 0.;
    float anim_offset_at_change;
    float anim_scale_at_change;

    float attack_anim_time = 0.f;
    float angle = 0.f;
    float turn_speed = 3.14;
    
    uint32_t status = 0;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;
};

enum class BuildingType
{
    Wall = TOWER_TYPE_WALL,
    GunTower = TOWER_TYPE_GUN,
    FlameTower = TOWER_TYPE_FLAME,
    LaserTower = TOWER_TYPE_LASER,
    Healer = TOWER_TYPE_HEALER,
    MainBuilding = TOWER_TYPE_MAIN_BUILDING,
    Light = TOWER_TYPE_LIGHT,
    LightningTower = TOWER_TYPE_LIGHTNING,
    FreezeTower = TOWER_TYPE_FREEZE,
    Spawner = TOWER_TYPE_SPAWNER,
    RocketTower = TOWER_TYPE_ROCKET,
    Count = TOWER_TYPES_COUNT
};
BOOST_DESCRIBE_ENUM(BuildingType,
                    Wall,
                    GunTower,
                    FlameTower,
                    LaserTower,
                    Healer,
                    MainBuilding,
                    Light,
                    FreezeTower,
                    Spawner,
                    Count)

struct SpawnerGPU
{
    alignas(8) uint32_t agent_id;

    uint32_t alive_count = 0u;
    uint32_t max_alive_count = 200u;

    float timer = 0.f;
    float lifetime = -1.f;

    float spawn_rate = 10.f;
    float day_spawn_rate_factor = 0.1f;
    float night_spawn_rate_factor = 1.f;

    uint32_t flowfield_id = 0u;

    float damage;
    float armor;
    float health;
    float range;
    float attack_speed;
    float speed;
    float inv_mass;
    float radius;
    uint32_t enemy_type;

    uint32_t generation;
    uint32_t type = 0u;
};

