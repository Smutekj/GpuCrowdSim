#pragma once

#include <vector>
#include <deque>
#include <numeric>
#include <unordered_map>
#include <memory>

#include "Window.h"
#include "DrawLayer.h"

#include "Utils/Statistics.h"
#include "Utils/Time.h"
#include "Commands.h"
#include "Screen.h"
#include "SoundSystem.h"
#include "ResourceFetcher.h"
#include "PostOffice.h"
#include "PostBox.h"
#include "GameEvents.h"

void gameLoop(void *mainLoopArg);

class Application
{

    using ScreenStack = std::vector<std::unique_ptr<Screen>>;
    using StackAction = std::function<void(ScreenStack &)>;

public:
    Application(int width, int height);
    ~Application();

    void loadAssets();
    void run();
    void iterate();

    void pause();
    void resume();
    void close();
    void restartGame();

    enum class ScreenId
    {
        Menu = 0,
        Game,
        GameOver,
        Settings,
        Pause,
        Count
    };

    friend void gameLoop(void *);
    friend void loadAssetsLoop(void *);

private:
    void handleEvents();

public:
    Window m_window;
    Renderer m_window_canvas;
    Assets m_assets;

    std::unordered_map<std::string, std::shared_ptr<ResourceFetcher>> m_to_fetch;

private:
    PostOffice m_messenger;
    ScreenStack m_screen_stack;
    ScreenId m_active_screen_id = ScreenId::Menu;
    std::deque<StackAction> m_stack_actions;

    KeyBindings m_bindings;
    nlohmann::json m_text_resources;

    float m_dt = 0.f; //<! time step
    Statistics m_avg_frame_time;

    std::unique_ptr<PostBox<GameOverEvent>> m_game_listener;
    std::unique_ptr<PostBox<ChangeGameStateEvent>> m_game_listener2;

    SDL_atomic_t m_game_is_paused;

    utils::TimeType m_tic_frame;
    std::size_t m_frame_count = 0;
};
