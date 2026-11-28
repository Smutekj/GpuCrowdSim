#pragma once

#include <filesystem>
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

#include "Screens/Game.h"
#include "Screens/PauseScreen.h"
#include "Screens/LoadingScreen.h"
#include "Screens/AnimationEditorScreen.h"
#include "Screens/ShadersScreen.h"
#include "Screens/SettingsScreen.h"
#include "Screens/EditorScreen.h"
#include "Screens/SaveSelectionScreen.h"

void gameLoop(void *mainLoopArg);

struct ScreenStackAction
{
    ScreenId type;
    union
    {
    };
};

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

    friend void gameLoop(void *);
    friend void loadAssetsLoop(void *);

private:
    void handleEvents();
    void startGame(const std::filesystem::path &save_file, ScreenId active_id);

public:
    Window m_window;
    Renderer m_window_canvas;
    Assets m_assets;

    std::unordered_map<std::string, std::shared_ptr<ResourceFetcher>> m_to_fetch;

private:
    PostOffice m_messenger;

    KeyBindings m_bindings;
    nlohmann::json m_text_resources;

    float m_dt = 0.f; //<! time step
    Statistics m_frame_time_stats;

    PostBox<StateChangeEvent> m_state_change_listener;

    SDL_atomic_t m_game_is_paused;

    utils::TimeType m_tic_frame;
    std::size_t m_frame_count = 0;

    std::array<std::unique_ptr<Screen>, (int)ScreenId::Count> m_screens;
    ScreenId m_active_screen = ScreenId::Loading;
    std::vector<ScreenId> m_screen_history;

    std::deque<StackAction> m_stack_actions;
    

    void activateScreen(ScreenId target_screen);
    void pushScreen(ScreenId target_screen);
    void popScreen();
};

extern Statistics g_frametime_stats;
