#pragma once

#include <cstdint>
#include <array>
#include <span>

#include <Utils/Vector2.h>

#include "Chunk.h"
#include "../Resources/Shaders/enemies/commonBindings.h"
#include "../Resources/Shaders/enemies/commonCombat.h"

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

    uint32_t target_mode = 0;
    uint32_t status = 0;
};

enum class UnitMotionState
{
    Standing = 0,
    Navigating,
};
constexpr uint32_t NULL_NAV_GOAL = -1u;
struct UnitCPU
{
    Vec2 pos = {0.f, 0.f};
    Vec2 vel = {0.f, 0.f};
    Vec2 orient = {1.f, 0.f};
    Vec2 nav_goal;
    Vec2 path_pos;
    Vec2 next_path_pos;
    uint32_t nav_goal_id = NULL_NAV_GOAL;
    float radius = 0.0625;
    float speed = 0.0625 * 4.f;
    UnitMotionState motion_state = UnitMotionState::Standing;
    uint32_t status;
    uint32_t type;
    bool needs_next_path = false;
};
struct BuildingCPU
{
    uint32_t type;
    utils::Vector2u grid_pos;
    utils::Vector2u grid_size;
};
//! data that is shared by all instances of a  given unit type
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
    Count = TOWER_TYPES_COUNT
};
struct UnitCommonData
{
    float range;
    float angle_spread;
    float attack_speed;
    float movement_speed;
    float damage;

    float health;

    utils::Vector2u grid_size = {1, 1};

    uint32_t status = 0u;
    uint32_t tower_status = 0u;
    
    uint32_t price = 20;
};

namespace agents
{
    void onUnitErasedOnGpu(uint32_t cpu_id);
    void onTowerErasedOnGpu(uint32_t cpu_id);

    uint32_t insertTowerCPU(Vec2 pos, uint32_t type, float radius);
    uint32_t insertUnitCPU(Vec2 pos, uint32_t type, float radius);

    struct EnemySimulationProperties
    {
        EnemySimulationProperties();

        float m_slow;
        float m_cpu_unit_slow;
        float m_max_particle_vel;
        float m_max_particle_acc;
        float m_repulsion_force;
        float boid_push_strength;
        float boid_align_strength;
        int solver_iterations;
        int push_iterations;
    };

    struct UnitArray
    {
        uint32_t freelist_head;
        uint32_t agents_count;
        uint32_t towers_count;
        uint32_t max_count;
        static inline constexpr uint32_t MAX_UNITS_COUNT_GPU = MAX_UNITS_COUNT;
        std::array<UnitCPU, MAX_UNITS_COUNT_GPU + 1> units;
        std::array<UnitGPU, MAX_UNITS_COUNT_GPU + 1> gpu;
        std::array<BuildingCPU, MAX_UNITS_COUNT_GPU + 1> buildings;

        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_cpu_ids;
        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_tower_cpu_ids;
        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_spawner_cpu_ids;

        uint32_t findBuildingAt(TileCoord coord);
        
    };
    extern std::array<UnitCommonData, (uint32_t)BuildingType::Count> g_buildings_common;
    extern UnitArray g_units;
    extern EnemySimulationProperties s_simulation_properties;

} // namespace agents
