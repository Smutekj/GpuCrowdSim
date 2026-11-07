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

struct UnitGPU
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

enum class BuildingType
{
    Wall = TOWER_TYPE_WALL,
    GunTower = TOWER_TYPE_GUN,
    FlameTower = TOWER_TYPE_FLAME,
    LaserTower = TOWER_TYPE_LASER,
    Healer = TOWER_TYPE_HEALER,
    MainBuilding = TOWER_TYPE_MAIN_BUILDING,
    Light = TOWER_TYPE_LIGHT,
    FreezeTower = TOWER_TYPE_FREEZE,
    Spawner = TOWER_TYPE_SPAWNER,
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