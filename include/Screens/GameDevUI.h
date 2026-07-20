#pragma once

#include "SDL2/SDL_events.h"
#include "UIDevWindow.h"

class Game;

class GameDevUI : public UIWindow
{
public:
    GameDevUI(Game& game);

    void draw() override;
private:
    Game &m_game;
    std::string m_selected_level_id = "";
    int m_selected_difficulty = 0;

};