#include "GameDevUI.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "Bridge.h"
#include "Game.h"

Color s_light_clear_color;
static bool is_open_ratings = true;

GameDevUI::GameDevUI(Game &game)
    : m_game(game)
{
}
void GameDevUI::draw()
{
    if (ImGui::Begin("Graphics", &is_open))
    {
        ImGui::Text("Light Properties");
        ImGui::Checkbox("Lights", &m_game.m_render_lights);
        Color color;
        ImGui::InputFloat4("Player Light Color", (float *)&m_game.m_lights.at(0).color);
        ImGui::InputFloat4("Mouse Light Color", (float *)&m_game.m_lights.at(1).color);
        ImGui::InputFloat("Absorptivity", (float *)&m_game.absorptivity);
        ImGui::InputFloat("Light Hardness", (float *)&m_game.light_hardness);
        ImGui::InputFloat3("Ambient Light", (float *)&m_game.ambient_light);
        ImGui::InputFloat("Cutoff", (float *)&m_game.light_cutoff);
        ImGui::InputFloat("Player Light Radius", (float *)&m_game.player_light_radius);

        if (ImGui::Button("Clear Light"))
        {
            render::clearLight(s_light_clear_color);
        }
        ImGui::SameLine();
        ImGui::InputFloat4("Light Clear Color", (float *)&s_light_clear_color);

        ImGui::Text("Playr Motion");
        ImGui::InputFloat("Turn Speed", (float *)&m_game.turn_speed_factor);
        ImGui::InputFloat("Turn Reactivity", (float *)&m_game.turn_responsivity_factor);
        ImGui::InputFloat("Mining Time", (float *)&m_game.mining_time);
        static float mining_anim_amplitude = 0.05;
        static float mining_anim_speed = 10.f;
        if (ImGui::InputFloat("Mining Anim Amplitude", &mining_anim_amplitude))
        {
            render::s_chunk_shader->setUniform("u_mining_displacement_amplitude", mining_anim_amplitude);
        }
        if (ImGui::InputFloat("Mining Anim Speed", &mining_anim_speed))
        {
            render::s_chunk_shader->setUniform("u_mining_displacement_speed", mining_anim_speed);
        }
    }
    ImGui::End();
    if (ImGui::Begin("Water", &is_open))
    {
        ImGui::InputFloat("Water Update dt", &m_game.m_water_dt);
        ImGui::InputFloat("Evaporation Threshold", &m_game.m_min_water_value);
        ImGui::InputFloat("Overflow Threshold", &m_game.m_overflow_threshold);
        ImGui::InputFloat("Surface Tension", &m_game.m_surface_tension);
        ImGui::InputFloat("Gravity", &m_game.m_mass_gravity);

        ImGui::Text("Energy Gravity, %.2f", m_game.totalGravityEnergy());
        ImGui::Text("Energy Surface , %.2f", m_game.totalSurfaceEnergyValue());
        ImGui::Text("Total Mass, %f", m_game.totalWaterValue());
        ImGui::Checkbox(("Simulate water"), &m_game.m_simulate_water);
        if (ImGui::Button("Update Water"))
        {
            m_game.updateWater(m_game.m_water_dt);
        }
        ImGui::InputFloat("Attraction", &m_game.m_water_attraction);
        ImGui::InputFloat("Repulsion", &m_game.m_water_repulsion);
        ImGui::InputFloat("Insert Size", &m_game.m_particles_insert_size);
        ImGui::InputFloat("Slow", &m_game.m_water_slow);
        ImGui::InputFloat("Max Vel", &m_game.m_max_particle_vel);
        ImGui::InputFloat("Max Acc", &m_game.m_max_particle_acc);
        ImGui::InputFloat("Particle Size", &m_game.m_render_particle_size_factor);
        ImGui::InputInt("Particles Count", &m_game.m_particles_insert_count);
        if (ImGui::Button("Clear Particles"))
        {
            m_game.clearWaterParticles();
        }
        ImGui::InputFloat("m_radius_perturbation ", &m_game.m_radius_perturbation);
        ImGui::InputFloat("m_radius_size_factor ", &m_game.m_radius_size_factor);
        ImGui::InputFloat("m_radius_time_factor ", &m_game.m_radius_time_factor);
        ImGui::InputFloat("m_threshold_value ", &m_game.m_threshold_value);
        ImGui::InputFloat("Drinking Speed", &m_game.m_drinking_speed);
        ImGui::InputFloat("Drinking Attraction", &m_game.m_drinking_player_attraction);
        ImGui::InputFloat("m_threshold_perturbation ", &m_game.m_threshold_perturbation);
        ImGui::InputFloat("m_threshold_size_factor ", &m_game.m_threshold_size_factor);
        ImGui::InputFloat("m_threshold_time_factor ", &m_game.m_threshold_time_factor);
        ImGui::InputFloat("Force Smooth Distance ", &m_game.m_force_smooth_distance);
        ImGui::InputFloat("Repulsion Force", &m_game.m_repulsion_force);
        ImGui::InputFloat("u_water_range ", &m_game.m_water_range);
        ImGui::Checkbox("Use CPU", &m_game.m_cpu_particle_update);
    }
    ImGui::End();
}