#pragma once

class Renderer;

#include <Vector2.h>

#include "Settings.h"
#include "Chunk.h"

struct WaterParticle
{
    alignas(8) utils::Vector2f pos;
    utils::Vector2f vel = {0.f};
    utils::Vector2f acc = {0.f};
    utils::Vector2f acc_new = {0.f};
    float size;
};

DESCRIBED_ENUM(
    FluidShaderId,
    uint8_t,
    UpdateStep,
    WriteCommand,
    DistributeOnGrid,
    DrawWater,
    WaterEffect,
    Count)

struct WaterProperties
{
    //! water simulation properties
    float m_water_dt = 0.016f;
    
    float m_water_slow = 0.5;
    float m_mass_gravity = 1.f;
    float m_max_particle_vel = TILE_DIM;
    float m_max_particle_acc = TILE_DIM / 10.f;
    float m_render_particle_size_factor = 1.2f;

    float m_radius_perturbation = 0.01;
    float m_radius_size_factor = 2.f;
    float m_radius_time_factor = 1.f;
    float m_threshold_value = 0.5;
    float m_threshold_perturbation = 0.1;
    float m_threshold_size_factor = 1.f;
    float m_threshold_time_factor = 1.f;
    float m_water_range = 2.f;

    //! player-water interaction params
    float m_drinking_speed = TILE_DIM * TILE_DIM / 2.f;
    float m_drinking_player_attraction = TILE_DIM;
    float m_water_attraction = 0.0000000001;
    float m_water_repulsion = 0.0000000005;
    float m_force_smooth_distance = TILE_DIM * 0.1;
    float m_repulsion_force = 0.00005;
};

namespace fluids
{
    void init(int width, int height);

    void update(float dt, Vec2 grid_center);

    void draw(Renderer &canvas);

    bool playerInWater(Vec2 queyr_pos);

    void clearWaterParticles();
    void addWaterParticles(Vec2 pos, float size, int count);

    extern WaterProperties s_water_properties;
};