#pragma once

#include "SDL2/SDL_events.h"

#include "Utils/Vector2.h"

class Window;
class Game;

namespace devui
{
    void init(Window &window);
    void deinit();
    void draw(utils::Vector2i window_size, Game &m_game);
    bool handleEvent(const SDL_Event &event);
} //! namespace devui