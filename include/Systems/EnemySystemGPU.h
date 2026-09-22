#pragma once

class Renderer;

#include <Vector2.h>

#include "Settings.h"
#include "Chunk.h"

DESCRIBED_ENUM(
    EnemiesShaderId,
    uint8_t,
    InitAgentsData,
    InitProjectilesData,
    TestRay,
    SpawnAgents,
    SpawnProjectiles,
    KillAgents,
    UpdateAgents,
    UpdateProjectiles,
    WriteCommand,
    WriteCommandProjectiles,
    DistributeOnGrid,
    ZeroGrid,
    ZeroCombatGrid,
    ZeroNewProjectiles,
    VerletPosIntegration,
    FindTarget,
    DrawEnemy,
    DrawProjectile,
    Count)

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

    void init();

    void update(float dt, Vec2 grid_center, Vec2 mouse_pos);

    void draw(Renderer &canvas);

    void clearEnemies();
    

    void insertProjectiles(const std::vector<ProjectileGPU> &projectiles);
    
    void setAgentPos(uint32_t entity_id, Vec2 pos);
    void setAgentTarget(uint32_t entity_id, uint32_t target_id); 
    void addEnemies(Vec2 pos, float size, float region_size, int count, uint32_t team_id);
    void eraseEnemy(uint32_t id);

    extern EnemySimulationProperties s_simulation_properties;
} //! namespace enemies