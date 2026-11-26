#pragma once

#include <cstdint>
#include <array>
#include <span>

#include <Utils/Vector2.h>

#include "Chunk.h"
#include "Utils/EnumeratedArray.h"
#include "GPUBridge.h"

enum class UnitMotionState
{
    Standing = 0,
    Navigating,
};

enum class UnitType : uint32_t
{
    Commander = 0u,
    Gunner,
    Healer,
    Repairer,
    Shocker,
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
    UnitType type = UnitType::Commander;

    bool needs_next_path = false;
};
struct BuildingCPU
{
    uint32_t type = (uint32_t)BuildingType::Count;
    utils::Vector2u grid_pos;
    utils::Vector2u grid_size;
    float timer = 0.f;
};
//! here we store info
struct SpawnerCPU
{
    float spawn_time;
};
//! data that is shared by all instances of a  given unit type
struct UnitCommonData
{
    float angle_spread;
    float attack_speed;
    float movement_speed;
    float damage;

    uint32_t agent_type;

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
    uint32_t popUnitCpuId();
    void pushUnitCpuId(uint32_t cpu_id);

    struct EnemySimulationProperties
    {
        EnemySimulationProperties();

        float m_slow;
        float m_cpu_unit_slow;
        float m_max_particle_vel;
        float m_max_particle_acc;
        float m_repulsion_force;
        float m_agent_repulsion_factor;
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
        std::array<UnitCpu, MAX_UNITS_COUNT_GPU + 1> gpu;
        std::array<BuildingCPU, MAX_UNITS_COUNT_GPU + 1> buildings;
        std::array<SpawnerCPU, MAX_UNITS_COUNT_GPU + 1> spawners;

        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_cpu_ids;
        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_tower_cpu_ids;
        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_spawner_cpu_ids;

        uint32_t findBuildingAt(TileCoord coord);

        void clear();
    };

    struct AgentBase
    {
        alignas(16) float attack_speed = 1.;
        float damage = 10;
        float health = 100;
        float armor = 0;

        float range = 0.;
        float speed = 0.;
        float radius = TILE_DIM / 2.f;
        float inv_mass = 1.;

        uint32_t status = 0u;
        uint32_t damage_armor_type = 0;
        uint32_t logic_type = 0;
        uint32_t padding1;
    };

    extern utils::EnumeratedArray<UnitCommonData, BuildingType, (uint32_t)BuildingType::Count> g_buildings_common;
    extern std::array<AgentBase, AGENT_TYPES_MAX_COUNT> g_agent_bases;

    extern UnitArray g_units;
    extern EnemySimulationProperties s_simulation_properties;

} // namespace agents
