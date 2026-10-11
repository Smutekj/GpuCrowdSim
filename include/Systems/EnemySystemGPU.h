#pragma once

#include <array>
#include <string_view>

#include <better-enums/enum.h>

#include <Vector2.h>
#include <Color.h>
#include <Buffer.h>

#include "../Resources/Shaders/enemies/commonBindings.h"
#include "Settings.h"
#include "Chunk.h"
#include "Render3D.h"
#include "Camera3D.h"

class GameWorld;
class Renderer;
class Assets;
class LayersHolder;

using AgentId = uint32_t;

namespace agents
{
    constexpr std::array SHADER_IDS = {
        (const char *)"ScatterCellIds",
        "WriteCommandRadix",
        "RadixSortCount",
        "RadixSortScan",
        "RadixSortScatter",
        "InvertSortedAgents",
        "CountingSortSortGrid",
        "CountingSortWriteCommandGrid",
        "ExtractSimulationData",
        "FillAgentCollisionGrid",
        "SimulateAgents",
        "SimulateAgentsSolver",
        "SimulateAgentsIntegrate",
        "ReturnSimulationData",
        "UpdateAgentsSimple",
        
        "CountingSortCount",
        "CountingSortWriteCommand",
        "Prescan",
        "PrescanCollect",
        "CountingSortSort",

        "RadixSortCountInds",
        "RadixSortScanInds",
        "RadixSortScatterInds",

        // ScatterAgents,
        // DistributeOnGridDense,
        // CollectAgents,
        // UpdateAgentsDense,

        "ZeroGrid",
        "ZeroCombatGrid",

        "WriteCommand",
        "DistributeOnGrid",
        "FindTarget",
        "NavigateAgents",
        "CollideAgents",
        "UpdateAgents",
        "SynchronizeAgents",
        "ConstraintAgentsMap",
        "VerletPosIntegration",
        "KillAgents",
        "KillSimulatedAgents",
        "KillAllEnemies",
        "SpawnAgents",

        "WriteCommandLights",
        "UpdateLights",
        "SpawnLights",

        "WriteCommandProjectiles",
        "UpdateProjectiles",
        "SpawnProjectiles",

        "WriteCommandTowers",
        "DistributeOnGridTowers",
        "UpdateTowers",
        "KillTowers",
        "SpawnTowers",
        "SpawnWalls",

        "WriteCommandWeapons",
        "UpdateWeapons",
        "UpdateHealers",

        "WriteCommandAreaEffects",
        "SpawnAreaEffect",
        "UpdateAreaEffect",

        "WriteCommandSpawners",
        "DistributeOnGridSpawners",
        "UpdateSpawnerAgentLinks",
        "UpdateSpawners",
        "SpawnSpawners",

        "WriteCommandSprites",
        "UpdateSprite",

        "WriteCommandStatusEffects",
        "FilterNewStatusEffects",
        "SpawnStatusEffects",
        "ResetStatusEffectList",
        "UpdateStatusEffect",

        "DistributeOnGridUnits",
        "WriteCommandUnits",
        "UpdateUnits",
        "KillUnits",
        "SpawnUnits",
        "DrawSelectedUnit",

        "DrawModel",
        "DrawTowerModel",
        "DrawEnemy",
        "DrawTargetLine",
        "DrawProjectile",
        "DrawAreaEffect",
        "DrawTower",
        "DrawHealingRay",
        "DrawLight",
        "DrawHealthBar",
        "DrawSprite"
    };
    template <size_t N>
    struct FixedString
    {
        char data[N]{};
        consteval FixedString(const char (&s)[N]) { std::copy_n(s, N, data); }
        constexpr operator std::string_view() const { return {data, N - 1}; }
    };

}

struct EntityGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;
    alignas(8) Vec2 scale;
    alignas(8) Vec2 orient;

    uint32_t generation;
    uint32_t next_list_id;
};

struct UnitGPU
{
    alignas(8) Vec2 focus_center;
    alignas(8) Vec2 focus_dir;
    float focus_radius;
    float focus_angle_spread;

    Vec2 pos;
    Vec2 vel;
    Vec2 orient;
    float radius;

    uint32_t status;
};

enum class UnitMotionState
{
    Standing = 0,
    Navigating,
};
struct UnitCPU
{
    Vec2 pos = {0.f, 0.f};
    Vec2 vel = {0.f, 0.f};
    Vec2 orient = {1.f, 0.f};
    Vec2 nav_goal;
    Vec2 path_pos;
    Vec2 next_path_pos;
    float radius = TILE_DIM;
    float speed = TILE_DIM * 4.f;
    UnitMotionState motion_state = UnitMotionState::Standing;
    uint32_t status;
    bool needs_next_path = false;
};

struct UnitPositionGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 orient;
    uint cpu_id;
};

struct SpriteGPU
{
    alignas(16) Color color;
    alignas(8) Vec2 pos;
    alignas(8) Vec2 scale;
    alignas(8) Vec2 orient;

    uint32_t entity_id;
    uint32_t sprite_id;

    float time;
    uint32_t data2;
};

struct AgentPrototype
{
    float max_speed;
    float max_attack_speed;
    float max_damage;
    float max_health;
    float inv_mass;
    uint32_t status;
};

struct AgentGPU
{
    AgentGPU();

    alignas(8) Vec2 pos = {0.f};
    alignas(8) Vec2 vel = {0.f};
    alignas(8) Vec2 orient = {1.f, 0.f};

    uint32_t target_id;
    uint32_t type;

    float max_speed;
    float max_attack_speed;
    float max_damage;
    
    float speed;
    float inv_mass;

    uint32_t status;
    uint32_t team_id;

    float radius;
    float health;
    float max_health;
    float action_time;

    uint32_t entity_id;
    uint32_t generation;
    uint32_t next_list_item;
    uint32_t status_effects_list_head;
};

struct SimulationAgentGPU
{
    alignas(16) Vec2 pos;
    Vec2 vel;
    
    float radius;
    float speed;
    float inv_mass;
    uint32_t agent_index;
};

struct StatusEffectGPU
{
    float duration;
    float total_duration;

    uint32_t entity_id;         //! who the effect is applied to
    uint32_t applier_entity_id; //! who applied the effect

    uint32_t type; //! what the effect is

    float value1; //! contains necessary values to apply the effect
    float value2; //! contains necessary values to apply the effect

    uint32_t next_list_item;
};

struct AreaEffectGPU
{
    AreaEffectGPU();

    alignas(8) Vec2 pos;

    alignas(8) Vec2 scale;
    alignas(8) Vec2 radius_angle;

    float time;
    float lifetime;
    
    float damage;
    float instant_damage;

    uint32_t status;
    uint32_t type;

    uint32_t team_id;
    uint32_t entity_id;
};

struct ProjectileGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;

    uint32_t target_id;

    uint32_t status;
    uint32_t team_id;

    float damage;
    float radius;
    int hit_points;
    float lifetime = 3.f;

    uint32_t type;

    uint32_t next_list_item;
};

struct TowerGPU
{
    uint32_t agent_id;
    uint32_t target_id;

    float range = TILE_DIM * 10.f;
    float attack_rate = 1.f;
    float damage = 20.f;

    uint32_t status = 0;
    uint32_t type = 0;

    uint32_t sprite_id = 0;
    uint32_t entity_generation;
    uint32_t cpu_id;
};

struct WeaponGPU
{
    WeaponGPU();

    uint32_t agent_id;
    uint32_t target_id;

    float range;
    float attack_rate;
    float damage;

    float action_time;

    uint32_t type;
};

struct HealerGPU
{
    HealerGPU();

    Vec2 focus_center;

    uint32_t agent_id;
    uint32_t target_id;
    uint32_t cpu_id;
    
    float range;
    float heal_amount;

    float action_time;
    
    uint32_t type;
};

struct NewUnitGPU
{
    AgentGPU agent;
    WeaponGPU weapon;
    uint32_t cpu_id;
};

struct SpawnerGPU
{
    uint32_t agent_id = 0;
    uint32_t target_id = 0;
    uint32_t cpu_id;
    
    float spawn_rate = 10;
    uint32_t alive_count = 0u;
    uint32_t max_alive_count = 10u;
    float timer = 0.f;
    float lifetime = -1.f;

    uint32_t spawn_type = 0;
    uint32_t type = 0;
};

struct LightGPU
{
    alignas(16) Color color = Color{10, 10, 10, 1};
    alignas(8) Vec2 pos;

    float radius;
    uint32_t entity_id;
};

namespace agents
{
    struct EnemySimulationProperties
    {
        EnemySimulationProperties();

        float m_slow;
        float m_max_particle_vel;
        float m_max_particle_acc;
        float m_repulsion_force;
    };

    void init(Assets &assets);

    void update(float dt, Vec2 grid_center, Vec2 mouse_pos);

    void draw(Renderer &canvas, LayersHolder &layers, Assets &assets, const glm::mat4 &view_mat);
    void draw3d(Renderer &canvas, const glm::mat4 &view_mat);
    void drawSelection(const std::vector<AgentId>& selection, Renderer& canvas, const glm::mat4& view_mat);
    void drawLights(const glm::mat4 &view_mat);
    
    void killAllEnemies();

    void clearEnemies();

    void insertProjectiles(const std::vector<ProjectileGPU> &projectiles);

    void setAgentPos(uint32_t entity_id, Vec2 pos, Vec2 vel, Vec2 orient);
    void setAgentTarget(uint32_t entity_id, uint32_t target_id);
    void addEnemies(Vec2 pos, float region_size, AgentGPU prototype, int count);
    void insertAreaEffect(AreaEffectGPU effect);
    void eraseEnemy(uint32_t id);
    
    void countingSort(GlBuffer& vals_in, GlBuffer& vals_out);

    void parseEvents(GameWorld& world);

    void insertTower(TowerGPU tower, WeaponGPU weapon, AgentGPU agent);
    void insertWall(TowerGPU tower,  AgentGPU agent);
    void insertSpawner(SpawnerGPU spawner, AgentGPU agent);

    uint32_t getCPUId();
    uint32_t insertUnit(AgentGPU agent, WeaponGPU weapon);
    void onUnitErasedOnGpu(uint32_t cpu_id);

    void setUnitPos(uint32_t cpu_id, Vec2 pos, Vec2 orient);

    void recompileShaders();
    void simulateAgents( float dt);

    extern EnemySimulationProperties s_simulation_properties;
    extern bool s_show_targets;
    extern bool g_draw_collision_grid;
    extern std::size_t g_entity_count;
    extern GlBuffer s_alive_in_ssbo;
    extern GlBuffer s_entity_array_ssbo;
    extern GlBuffer s_agents_array_ssbo;
    extern GlBuffer s_towers_alive_in_ssbo;
    extern GlBuffer s_indirect_dispatch_update_command_buffer;

    struct UnitArray
    {
        uint32_t freelist_head;
        uint32_t agents_count;
        uint32_t towers_count;
        uint32_t max_count;
        static inline constexpr uint32_t MAX_UNITS_COUNT_GPU = MAX_UNITS_COUNT;
        std::array<UnitCPU, MAX_UNITS_COUNT_GPU + 1> units;
        std::array<UnitGPU, MAX_UNITS_COUNT_GPU + 1> gpu;
        std::array<SpawnerGPU, MAX_UNITS_COUNT_GPU + 1> spawners_gpu;

        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_cpu_ids;
        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_tower_cpu_ids;
        std::array<uint32_t, MAX_UNITS_COUNT_GPU> alive_spawner_cpu_ids;
    };
    extern UnitArray g_units;
} //! namespace enemies