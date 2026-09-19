#pragma once

class Renderer;

#include <Vector2.h>

#include "Settings.h"
#include "Chunk.h"


DESCRIBED_ENUM(
    EnemiesShaderId,
    uint8_t,
    InitAgentsData,
    SpawnAgents,
    KillAgents,
    UpdateStep,
    WriteCommand,
    DistributeOnGrid,
    ZeroGrid,
    VerletPosIntegration,
    DrawEnemy,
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

    void update(float dt, Vec2 grid_center);

    void draw(Renderer &canvas);

    void clearEnemies();
    void addEnemies(Vec2 pos, float size, float region_size, int count);
    void eraseEnemy(uint32_t id);

    extern EnemySimulationProperties s_simulation_properties;
} //! namespace enemies