#pragma once

class Renderer;
class Assets;
class LayersHolder;

#include <Vector2.h>
#include <Color.h>
#include <Buffer.h>

#include "Settings.h"
#include "Chunk.h"
#include "Render3D.h"
#include "Camera3D.h"

DESCRIBED_ENUM(
    EnemiesShaderId,
    uint8_t,

    ScatterCellIds,
    WriteCommandRadix,
    RadixSortCount,
    RadixSortScan,
    RadixSortScatter,
    InvertSortedAgents,
    ExtractSimulationData,
    FillAgentCollisionGrid,
    SimulateAgents,
    ReturnSimulationData,
    UpdateAgentsSimple,

    RadixSortCountInds,
    RadixSortScanInds,
    RadixSortScatterInds,

    // ScatterAgents,
    // DistributeOnGridDense,
    // CollectAgents,
    // UpdateAgentsDense,

    ZeroGrid,
    ZeroCombatGrid,

    WriteCommand,
    DistributeOnGrid,
    FindTarget,
    NavigateAgents,
    CollideAgents,
    UpdateAgents,
    SynchronizeAgents,
    ConstraintAgentsMap,
    VerletPosIntegration,
    KillAgents,
    SpawnAgents,

    WriteCommandLights,
    UpdateLights,
    SpawnLights,

    WriteCommandProjectiles,
    UpdateProjectiles,
    SpawnProjectiles,

    WriteCommandTowers,
    DistributeOnGridTowers,
    UpdateTowers,
    SpawnTowers,

    WriteCommandAreaEffects,
    SpawnAreaEffect,
    UpdateAreaEffect,

    WriteCommandSpawners,
    DistributeOnGridSpawners,
    UpdateSpawners,
    SpawnSpawners,

    WriteCommandSprites,
    UpdateSprite,

    WriteCommandStatusEffects,
    FilterNewStatusEffects,
    SpawnStatusEffects,
    ResetStatusEffectList,
    UpdateStatusEffect,

    DrawModel,
    DrawEnemy,
    DrawTargetLine,
    DrawProjectile,
    DrawAreaEffect,
    DrawCollisionGrid,
    DrawTower,
    DrawSprite,
    DrawLight,
    Count)

struct EntityGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;
    alignas(8) Vec2 scale;
    alignas(8) Vec2 orient;

    uint32_t generation;
    uint32_t next_list_id;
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

struct AgentGPU
{
    AgentGPU();

    alignas(8) Vec2 pos = {0.f};
    alignas(8) Vec2 vel = {0.f};
    alignas(8) Vec2 orient = {1.f, 0.f};

    alignas(8) Vec2 nav_pos;

    uint32_t target_id;
    uint32_t type;

    float max_speed;
    float max_attack_speed;
    float max_damage;

    uint32_t status;
    uint32_t motion_state;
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

    uint32_t projectile_type = 0;

    uint32_t sprite_id = 0;
    uint32_t entity_generation;
};

struct SpawnerGPU
{
    uint32_t agent_id = 0;
    uint32_t target_id = 0;

    uint32_t spawn_type = 0;
    float spawn_rate = 10;

    float timer = 0.f;
    float lifetime = -1.f;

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

    void draw(Renderer &canvas, LayersHolder &layers, Assets &assets, const glm::mat4& view_mat);
    void draw3d(Renderer &canvas, const glm::mat4& view_mat, Model model);
    void drawLights(const glm::mat4& view_mat);

    void clearEnemies();

    void insertProjectiles(const std::vector<ProjectileGPU> &projectiles);

    void setAgentPos(uint32_t entity_id, Vec2 pos, Vec2 vel, Vec2 orient);
    void setAgentTarget(uint32_t entity_id, uint32_t target_id);
    void addEnemies(Vec2 pos, float region_size, AgentGPU prototype, int count);
    void insertAreaEffect(AreaEffectGPU effect);
    void eraseEnemy(uint32_t id);

    void parseEvents();

    void insertTower(TowerGPU tower, AgentGPU agent);
    void insertSpawner(SpawnerGPU spawner, AgentGPU agent);

    void recompileShaders();
    void radixSort(uint32_t keyBits, float dt);

    extern EnemySimulationProperties s_simulation_properties;
    extern bool s_show_targets;
    extern bool g_draw_collision_grid;
    extern std::size_t g_entity_count;
    extern GlBuffer s_alive_in_ssbo;
    extern GlBuffer s_entity_array_ssbo;
    extern GlBuffer s_agents_array_ssbo;
    extern GlBuffer s_alive_towers_in_ssbo;
    extern GlBuffer s_indirect_dispatch_update_command_buffer;
} //! namespace enemies