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

struct EnemySimulationProperties
{
    float m_slow = 1.5;
    float m_max_particle_vel = 100 * TILE_DIM;
    float m_max_particle_acc = 1000;
    float m_repulsion_force = 0.05;

};

namespace agents 
{
    void init();

    void update(float dt, Vec2 grid_center, Vec2 mouse_pos);

    void draw(Renderer &canvas);

    void clearEnemies();
    void setAgentPos(uint32_t entity_id, Vec2 pos);
    void setAgentTarget(uint32_t entity_id, uint32_t target_id);
    void addEnemies(Vec2 pos, float size, float region_size, int count, uint32_t team_id);
    void eraseEnemy(uint32_t id);

    extern EnemySimulationProperties s_simulation_properties;
} //! namespace enemies