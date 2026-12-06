#pragma once

#include <cstdint>
#include <array>
#include <filesystem>
#include <span>

#include <boost/describe.hpp>

#include <Utils/Vector2.h>

#include "Chunk.h"
#include "Utils/EnumaredBitfield.h"
#include "Utils/EnumeratedArray.h"
#include "GPUBridge.h"
#include "StaticStack.h"

using AgentId = uint32_t;
using TeamId = uint32_t;
static inline constexpr TeamId PLAYER_TEAM_ID = 0u;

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

enum class UnitFlags : uint32_t
{
    Player = 0,         //! is controled by arrows/wasd
    Selectable = 1,   //! can select it via mouse 
    Navigable = 2,     //! can issue navigation commands to it
    Movable  = 3,       
    Simulated = 4,      //! participates in  physics simulation
    Building = 5,       //! lives on a grid
    Focusable = 6,       //! can set focus target to it 
    Deployable = 7,     //! can be deployed into a immovable tower?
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
    uint32_t next_free_id = 0;
    float radius = 0.0625;
    float speed = 0.0625 * 4.f;
    UnitMotionState motion_state = UnitMotionState::Standing;
    utils::EnumBitField<UnitFlags> flags;
    UnitType type = UnitType::Commander;

    bool needs_next_path = false;

    bool isPlayer() const
    {
        return flags.isSet<UnitFlags::Player>();
    }
    bool isNavigable() const
    {
        return flags.isSet<UnitFlags::Navigable>();
    }
    bool isBuilding() const
    {
        return flags.isSet<UnitFlags::Building>();
    }
    bool isSimulated() const
    {
        return flags.isSet<UnitFlags::Simulated>();
    }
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

    AgentType agent_type;

    utils::Vector2u grid_size = {1, 1};

    uint32_t status = 0u;
    uint32_t tower_status = 0u;

    uint32_t price = 20;
};
BOOST_DESCRIBE_STRUCT(UnitCommonData, (),
                      (angle_spread, attack_speed, movement_speed, damage, agent_type, grid_size, status, tower_status, price));

namespace agents
{
    void onUnitErasedOnGpu(uint32_t cpu_id);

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
        uint32_t gpu_solver_iterations;
    };

    struct UnitArray
    {
        uint32_t freelist_head = 0;
        uint32_t alive_count = 0;
        uint32_t player_count = 0;
        uint32_t buildings_count = 0;
        uint32_t simulated_count = 0;
        uint32_t max_count = 0;

        static inline constexpr uint32_t MAX_UNITS_COUNT_GPU = MAX_UNITS_COUNT;
        std::array<UnitCPU, MAX_UNITS_COUNT_GPU + 1> units;
        std::array<UnitSentToGpu, MAX_UNITS_COUNT_GPU + 1> gpu;
        std::array<BuildingCPU, MAX_UNITS_COUNT_GPU + 1> buildings;
        std::array<SpawnerCPU, MAX_UNITS_COUNT_GPU + 1> spawners;

        
        std::array<AgentId, MAX_UNITS_COUNT_GPU> alive_player_cpu_ids{};
        std::array<AgentId, MAX_UNITS_COUNT_GPU> alive_building_cpu_ids{};
        std::array<AgentId, MAX_UNITS_COUNT_GPU> alive_simulated_cpu_ids{};

        std::array<AgentId, MAX_UNITS_COUNT_GPU> alive_cpu_ids{};

        uint32_t findBuildingAt(TileCoord coord);
        void registerUnit(AgentId cpu_id);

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
        uint32_t armor_type = 0;
        uint32_t logic_type = 0;
        uint32_t padding1;
    };
    BOOST_DESCRIBE_STRUCT(AgentBase, (),
                          (attack_speed, damage, health, armor, range, speed, radius, inv_mass, status, armor_type, logic_type));

    bool loadAgentBases(const std::filesystem::path &path);
    void loadDefaultAgentBases();
    bool loadBuildingsCommon(const std::filesystem::path &path);
    void loadDefaultBuildingsCommon();

    extern utils::EnumeratedArray<UnitCommonData, BuildingType, (uint32_t)BuildingType::Count> g_buildings_common;
    extern utils::EnumeratedArray<AgentBase, AgentType, AGENT_TYPES_MAX_COUNT> g_agent_bases;

    extern UnitArray g_units;
    extern EnemySimulationProperties s_simulation_properties;

} // namespace agents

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
                    RocketTower,
                    LightningTower,
                    ForceTower,
                    ChainTower,
                    CollectorTower,
                    PushTower,
                    CannonTower,
                    Count)