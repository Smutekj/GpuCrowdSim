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
        ImGui::InputFloat("Water Update dt", &m_game.water_dt);
        if (ImGui::Button("Update Water"))
        {
            m_game.updateWater(m_game.water_dt);
        }
    }
    ImGui::End();
}