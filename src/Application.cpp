#include "Application.h"

#include <thread>

#include <SDL2/SDL_timer.h>

#include <PostEffects.h>
#include <DrawLayer.h>

#include "Utils/Time.h"
#include "Utils/RandomTools.h"
#include "Utils/IOUtils.h"
#include "Utils/Logging.h"
#include "include/Shader.h"
#include "Screens/Game.h"
#include "Screens/PauseScreen.h"
#include "Screens/LoadingScreen.h"
#include "Screens/SettingsScreen.h"
#include "serializers.h"
#include "Network.h"
#include "Bindings/Bridge.h"

#ifndef RESOURCES_DIR
static_assert(false, "RESOURCES_DIR MACRO NEEDS TO BE DEFINED!");
#endif

Application::Application(int width, int height)
    : m_window(width, height),
      m_window_canvas(m_window)
{
    network::init();

#if defined(DEBUG)
    SDL_LogSetPriority(SDL_LogCategory::SDL_LOG_CATEGORY_APPLICATION, SDL_LogPriority::SDL_LOG_PRIORITY_DEBUG);
    LOGI("===EXTENSIONS===");

    int num_exts_i = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &num_exts_i);
    for (int i = 0; i < num_exts_i; ++i)
    {
        const char *gl_str_tmp = (const char *)glGetStringi(GL_EXTENSIONS, i);
        LOGI("%s", gl_str_tmp);
    }
#else
    SDL_LogSetPriority(SDL_LogCategory::SDL_LOG_CATEGORY_APPLICATION, SDL_LogPriority::SDL_LOG_PRIORITY_INFO);
#endif

    SDL_AtomicSet(&m_game_is_paused, 0);

#if defined(__EMSCRIPTEN__)
    std::string resource_dir = {RESOURCES_DIR};
    m_assets.textures.setBaseDirectory(resource_dir + "Textures/");
#endif

    registerSerializers(); //! it needs to be run exactly once but i don't know where to put this :(

    auto on_game_over = [this](const auto &events)
    {
        if (events.empty())
        {
            return;
        }

        bridge::notifySavePlayerState();

        auto push_game_over_screen = [this, event = events.at(0)](ScreenStack &stack)
        {
            if (m_active_screen_id != ScreenId::Game)
            {
                return;
            }
            assert(dynamic_cast<Game *>(stack.back().get()));
            m_active_screen_id = ScreenId::GameOver;
        };
        m_stack_actions.push_back(push_game_over_screen);
    };
    m_game_listener = std::make_unique<PostBox<GameOverEvent>>(m_messenger, on_game_over);

    auto on_state_change = [this](const auto &events)
    {
        if (events.empty())
        {
            return;
        }
        LOGI("Received game state event!");

        ChangeGameStateEvent state = events.at(0);
        if (state == ChangeGameStateEvent::Exit)
        {
            m_window.close();
        }
        if (state == ChangeGameStateEvent::Resume)
        {
            auto action = [this, event = events.at(0)](ScreenStack &stack)
            {
                assert(stack.size() > 0);
                assert(m_active_screen_id == ScreenId::Pause ||
                       m_active_screen_id == ScreenId::Settings);

                stack.pop_back();
                stack.back()->activate();

                //! this is retarded but it works :(
                if (dynamic_cast<Game *>(stack.back().get()))
                {
                    m_active_screen_id = ScreenId::Game;
                }
                else if (dynamic_cast<PauseScreen *>(stack.back().get()))
                {
                    m_active_screen_id = ScreenId::Pause;
                }
            };
            m_stack_actions.push_back(action);
        }
        else if (state == ChangeGameStateEvent::Settings)
        {
            auto action = [this, event = events.at(0)](ScreenStack &stack)
            {
                assert(stack.size() > 0);
                assert(m_active_screen_id == ScreenId::Pause ||
                       m_active_screen_id == ScreenId::Menu ||
                       m_active_screen_id == ScreenId::Game);
                m_screen_stack.push_back(
                    std::make_unique<SettingsScreen>(m_window_canvas,
                                                     m_assets,
                                                     m_messenger));
                m_active_screen_id = ScreenId::Settings;
            };
            m_stack_actions.push_back(action);
        }
        else if (state == ChangeGameStateEvent::Pause)
        {
            auto action = [this, event = events.at(0)](ScreenStack &stack)
            {
                assert(stack.size() > 0);
                assert(m_active_screen_id == ScreenId::Game);
                m_screen_stack.push_back(
                    std::make_unique<PauseScreen>(m_window_canvas,
                                                  m_assets,
                                                  m_messenger));
                m_active_screen_id = ScreenId::Pause;
                bridge::notifySavePlayerState();
            };
            m_stack_actions.push_back(action);
        }
        else if (state == ChangeGameStateEvent::RestartBasic)
        {
            auto action = [this, event = events.at(0)](ScreenStack &stack)
            {
                if (m_active_screen_id != ScreenId::GameOver &&
                    m_active_screen_id != ScreenId::Menu)
                {
                    return;
                }
                m_screen_stack.push_back(
                    std::make_unique<Game>(m_window_canvas,
                                           m_bindings,
                                           m_assets,
                                           m_messenger
                                          ));
                m_active_screen_id = ScreenId::Game;
            };
            m_stack_actions.push_back(action);
        }
    };
    m_game_listener2 = std::make_unique<PostBox<ChangeGameStateEvent>>(m_messenger, on_state_change);
}

Application::~Application()
{
    network::deinit();
}

void Application::run()
{
    m_screen_stack.push_back(std::make_unique<LoadingScreen>(m_window_canvas,
                                                             m_assets,
                                                             m_messenger));
    loadAssets();
    m_screen_stack.pop_back();
    m_screen_stack.push_back(
        std::make_unique<Game>(m_window_canvas,
                               m_bindings,
                               m_assets,
                               m_messenger));
#if defined(EMSCRIPTEN)
    int fps = 0; // Use browser's requestAnimationFrame
    emscripten_set_main_loop_arg(gameLoop, (void *)this, fps, true);
#else
    while (!m_window.shouldClose())
    {
        iterate();
    }
#endif
    LOGI("WINDOW EXITED!");
}

void Application::close()
{
    m_window.close();
}

void Application::restartGame()
{
    m_messenger.send(ChangeGameStateEvent::RestartBasic);
}

void Application::iterate()
{
    auto now = utils::timeNow();
    auto dt_frame = utils::getDt(now, m_tic_frame);
    m_tic_frame = now;

    handleEvents();

    if (m_screen_stack.empty())
    {
        LOGI("Stack empty");
        m_messenger.distributeMessages();
        return;
    }

    //! We must not call SDL_GL_Swap... when the game is paused!!!
    //! update frame
    if (SDL_AtomicGet(&m_game_is_paused))
    {
        SDL_Delay(16);
        return;
    }
    m_screen_stack.back()->update(m_dt);
    m_messenger.distributeMessages();

    m_window.clear({0, 0, 0, 1});
    if (!m_screen_stack.empty())
    {
        m_screen_stack.back()->draw(m_window_canvas);
    }

    SDL_GL_SwapWindow(m_window.getHandle());

    //! perform polled stack actions
    while (!m_stack_actions.empty())
    {
        m_stack_actions.front()(m_screen_stack);
        m_stack_actions.pop_front();
    }


    //! measure time
    m_dt = std::min((float)dt_frame / 1000.f, 0.06f);
    Shader::m_time += m_dt;

    m_avg_frame_time.addNumber(dt_frame);
    m_frame_count++;
    if (m_frame_count > 100)
    {
        m_avg_frame_time.averaging_interval = 100;
        LOGI("frame time. avg: %.2f ms, max: %.2f ms",
             m_avg_frame_time.getAverage(),
             m_avg_frame_time.getMax());
        m_avg_frame_time.reset();
        m_frame_count = 0;
    }
}

void Application::handleEvents()
{
    //! poll and events let state stack handle them
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_QUIT)
        {
            m_window.close();
        }
        if (event.type == SDL_WINDOWEVENT)
        {
            if (event.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED)
            {
                LOGI("DISPLAY_CHANGED EVENT");
            }
            if (event.window.event == SDL_WINDOWEVENT_RESIZED)
            {
                LOGI("WINDOW SIZE RESIZED EVENT: \n w: %d h: %d", event.window.data1,
                     event.window.data2);
                auto width = event.window.data1;
                auto height = event.window.data2;
                if (width != m_window.getSize().x || height != m_window.getSize().y)
                {
                    m_window.setSize(width, height);
                }
            }
            else if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
            {
                LOGI("WINDOW SIZE CHANGED EVENT:\n w: %d h: %d", event.window.data1,
                     event.window.data2);

                auto width = event.window.data1;
                auto height = event.window.data2;
                m_window_canvas.m_view.setCenter(m_window_canvas.getTargetSize() / 2.f);
                m_window_canvas.m_view.setSize(m_window_canvas.getTargetSize());
            }
            else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST ||
                     event.window.event == SDL_WINDOWEVENT_MINIMIZED)
            {
                LOGI("WINDOW LOST FOCUS EVENT");
                SDL_AtomicSet(&m_game_is_paused, 1);
            }
            else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                     event.window.event == SDL_WINDOWEVENT_RESTORED)
            {
                LOGI("WINDOW GAINED FOCUS EVENT");
                SDL_AtomicSet(&m_game_is_paused, 0);
            }
        }
        if (event.type == SDL_APP_WILLENTERBACKGROUND)
        {
            SDL_AtomicSet(&m_game_is_paused, 1);
            LOGI("App will background EVENT!");
        }
        if (event.type == SDL_APP_TERMINATING)
        {
            LOGI("App Terminating EVENT");
            m_window.close();
            LOGI("App Terminating EVENT END");
            return;
        }
        if (event.type == SDL_APP_DIDENTERBACKGROUND)
        {
            LOGI("App did enter background EVENT!");
        }
        if (event.type == SDL_APP_DIDENTERFOREGROUND)
        {
            SDL_AtomicSet(&m_game_is_paused, 0);
            LOGI("App entered foreground EVENT!");
        }
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
        {
            pause();
        }

        if (!SDL_AtomicGet(&m_game_is_paused) && !m_screen_stack.empty())
        {
            m_screen_stack.back()->handleEvent(event);
        }
    }
}

void Application::pause()
{
    if (m_active_screen_id == ScreenId::Game)
    {
        m_messenger.send(ChangeGameStateEvent::Pause);
    }
}

void Application::resume()
{
    if (m_active_screen_id == ScreenId::Pause ||
        m_active_screen_id == ScreenId::Settings)
    {
        m_messenger.send(ChangeGameStateEvent::Resume);
    }
}

void inline gameLoop(void *mainLoopArg)
{
    Application *p_app = (Application *)mainLoopArg;
    p_app->iterate();
}

#if defined(EMSCRIPTEN)
constexpr bool FETCH_LOCALLY = false;
#else
constexpr bool FETCH_LOCALLY = true;
#endif

void Application::loadAssets()
{
    std::string resource_dir = {RESOURCES_DIR};

    m_window_canvas.m_view.setSize(m_window_canvas.getTargetSize());
    m_window_canvas.m_view.setCenter(m_window_canvas.getTargetSize() / 2);
    m_window_canvas.setShadersPath(std::string(RESOURCES_DIR) + "Shaders/");

    // m_text_resources = utils::loadJson((resource_dir + "TextResources.json").c_str());

    nlohmann::json resources_data = {};
    try
    {
        resources_data = utils::loadJson((resource_dir + "Resources.json").c_str());
    }
    catch (std::exception &e)
    {
        throw std::runtime_error("Failed to load Resource Registry json!\n %s");
    }

    int resource_count = 0;
    for (const auto &[resource_type, resources] : resources_data.items())
    {
        resource_count += resources.size();
    }
    int resources_left = resource_count;

    std::vector<std::shared_ptr<ResourceFetcher>> fetchers;
    for (auto &[resource_type, resources] : resources_data.items())
    {
        current_asset_type = resource_type;

        LOGI("Started Loading: %s", resource_type.c_str());
        auto tic = utils::timeNow();
        for (auto &[id, resource_data] : resources.items())
        {
            resource_data["id"] = id;
            fetchers.push_back(makeFetcher(resource_type, resource_data, m_assets, FETCH_LOCALLY));
            fetchers.back()->doFetch();
            resources_left--;

            //! update the loading screen
            percentage_loaded = (float)(resource_count - resources_left) / (float)resource_count;
            iterate();
        }
        LOGI("Loading: %s took: %f ms", resource_type.c_str(), utils::getDt(utils::timeNow(), tic));
    }

    while (true)
    {
        if (std::all_of(begin(fetchers), end(fetchers), [](auto &f)
                        { return f->isLoaded(); }))
        {
            break;
        }
#if defined(EMSCRIPTEN)
        emscripten_sleep(1);
#endif
    }

    m_assets.textures.setBaseDirectory(resource_dir + "Textures/");
}
