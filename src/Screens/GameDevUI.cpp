#include "GameDevUI.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "Bridge.h"
#include "Game.h"

GameDevUI::GameDevUI(Game &game)
    : m_game(game)
{
}

static bool is_open_ratings = true;
void GameDevUI::draw()
{
    if (ImGui::Begin("Player", &is_open))
    {
    }
    ImGui::End();
}