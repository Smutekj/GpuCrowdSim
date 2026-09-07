#pragma once

class Renderer;

#include <Vector2.h>

#include "Settings.h"
#include "Chunk.h"

struct WaterParticle
{
    alignas(8) utils::Vector2f pos;
    alignas(8) utils::Vector2f vel = {0.f};
    alignas(8) utils::Vector2f acc = {0.f};
    float size;
    float pressure = 0.f;
};

DESCRIBED_ENUM(
    FluidShaderId,
    uint8_t,
    UpdateStep,
    WriteCommand,
    DistributeOnGrid,
    ZeroGrid,
    VerletPosIntegration,
    DrawWater,
    WaterEffect,
    Count)

struct WaterProperties
{
    //! water simulation properties
    float m_water_dt = 0.016f;

    float m_water_slow = 1.5;
    float m_mass_gravity = 0.09f;
    float m_max_particle_vel = 100 * TILE_DIM;
    float m_max_particle_acc = 1000;
    float m_render_particle_size_factor = 2.0f;
    float m_force_smooth_distance = TILE_DIM * 0.1;
    float m_repulsion_force = 0.00005;
    float m_water_attraction = 0.09;
    float m_water_repulsion = 0.05;

    float m_viscosity = 1.f;
    float m_reference_pressure_weight = 2.f;
    float m_pressure_coeff = 10.f;

    //! graphics properties
    float m_radius_perturbation = 0.09;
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
};

namespace fluids
{
    void init(int width, int height);

    void update(float dt, Vec2 grid_center);

    void draw(Renderer &canvas);

    bool playerInWater(Vec2 queyr_pos);

    void clearWaterParticles();
    void addWaterParticles(Vec2 pos, float size, float region_size, int count);

    extern WaterProperties s_water_properties;
};