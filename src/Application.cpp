#include "Application.h"

#include <thread>
#include <type_traits>

#include <SDL2/SDL_timer.h>

#include <PostEffects.h>
#include <DrawLayer.h>

#include "Utils/Time.h"
#include "Utils/RandomTools.h"
#include "Utils/IOUtils.h"
#include "Utils/Logging.h"
#include "include/Shader.h"
#include "serializers.h"
#include "Network.h"
#include "Bindings/Bridge.h"
#include "MapRenderer.h"
#include "PathfindingGPU.h"
#include "EnemySystemGPU.h"
#include "ParticleSystemGPU.h"
#include "TimingsTree.h"
#include "GLRecorder.h"

#ifndef RESOURCES_DIR
static_assert(false, "RESOURCES_DIR MACRO NEEDS TO BE DEFINED!");
#endif

static void initTimings();

Application::Application(int width, int height)
    : m_window(width, height),
      m_window_canvas(m_window),
      m_frame_time_stats(120)
{

#if defined(DEBUG)
    SDL_LogSetPriority(SDL_LogCategory::SDL_LOG_CATEGORY_APPLICATION, SDL_LogPriority::SDL_LOG_PRIORITY_DEBUG);
#else
    SDL_LogSetPriority(SDL_LogCategory::SDL_LOG_CATEGORY_APPLICATION, SDL_LogPriority::SDL_LOG_PRIORITY_INFO);
#endif

    SDL_AtomicSet(&m_game_is_paused, 0);

#if defined(__EMSCRIPTEN__)
    std::string resource_dir = {RESOURCES_DIR};
    m_assets.textures.setBaseDirectory(resource_dir + "Textures/");
#endif

    registerSerializers(); //! it needs to be run exactly once but i don't know where to put this :(

    m_screens[(int)ScreenId::Loading] = std::make_unique<LoadingScreen>(m_window_canvas,
                                                                        m_assets,
                                                                        m_messenger);

    auto on_state_change = [this](const StateChangeEvent &event)
    {
        std::visit(
            [this](const auto &state_event)
            {
                using T = std::decay_t<decltype(state_event)>;
                if constexpr (std::is_same_v<T, ResumeStateEvent>)
                {
                    popScreen();
                }
                else if constexpr (std::is_same_v<T, StartGameStateEvent>)
                {
                    startGame(state_event.savefile_path, ScreenId::Game);
                }
                else if constexpr (std::is_same_v<T, SelectGameStateEvent>)
                {
                    activateScreen(ScreenId::SaveSelection);
                }
                else if constexpr (std::is_same_v<T, EditSaveStateEvent>)
                {
                    startGame(state_event.savefile_path, ScreenId::Editor);
                }
                else if constexpr (std::is_same_v<T, EditorStateEvent>)
                {
                    pushScreen(ScreenId::Editor);
                }
                else if constexpr (std::is_same_v<T, PlayStateEvent>)
                {
                    activateScreen(ScreenId::Game);
                }
            },
            event);
    };
    m_state_change_listener.subscribe(
        m_messenger,
        on_state_change);
}

static GLRecorder s_recorder;
Application::~Application()
{
    particles::deinit();
    pathfinding::deinit();
    agents::deinit();
    render::deinit();
    network::deinit();
    devui::deinit();
    s_recorder.stop();
}

void Application::run()
{
    pushScreen(ScreenId::Loading);

    loadAssets();

    //! init subsystems
    initTimings();
    network::init();
    devui::init(m_window);
    render::init(m_assets, m_window.getSize());
    agents::init(m_assets);
    particles::init(m_assets);
    pathfinding::init();

    const std::filesystem::path save_directory =
        std::filesystem::path{RESOURCES_DIR} / "../WorldState/";
    m_screens[(int)ScreenId::SaveSelection] = std::make_unique<SaveSelectionScreen>(
        save_directory,
        [this](const std::filesystem::path &save_file)
        { m_messenger.send(StateChangeEvent{StartGameStateEvent{save_file}}); },
        [this](const std::filesystem::path &save_file)
        { m_messenger.send(StateChangeEvent{EditSaveStateEvent{save_file}}); });
    activateScreen(ScreenId::SaveSelection);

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

void Application::startGame(const std::filesystem::path &save_file, ScreenId active_id)
{
    m_screens[(int)ScreenId::Editor] = std::make_unique<EditorScreen>(
        m_window_canvas,
        m_assets,
        m_messenger,
        save_file);
    if (std::filesystem::exists(save_file))
    {
        m_screens[(int)ScreenId::Game] = std::make_unique<Game>(
            m_window_canvas,
            m_bindings,
            m_assets,
            m_messenger,
            save_file);
    }
    activateScreen(active_id);
}

void Application::close()
{
    m_window.close();
}

void Application::restartGame()
{
}

Statistics g_frametime_stats;

void Application::iterate()
{
    auto now = utils::timeNow();
    auto dt_frame = utils::getDt(now, m_tic_frame);
    m_tic_frame = now;

    handleEvents();

    if (m_screen_history.empty())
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
    Screen &active_screen = *m_screens.at((int)m_active_screen);
    active_screen.update(m_dt);

    m_window_canvas.clear({0, 0, 0, 1});
    active_screen.draw(m_window_canvas);

    m_messenger.distributeMessages();

    g_timings.updateTimings();
    s_recorder.capture();
    SDL_GL_SwapWindow(m_window.getHandle());

    //! measure time
    m_dt = std::min((float)dt_frame / 1000.f, 0.03f);
    Shader::m_time += m_dt;

    m_frame_time_stats.addNumber(dt_frame);
    g_frametime_stats.addNumber(dt_frame);
    m_frame_count++;
    if (m_frame_count > 120)
    {
        LOGI("frame time. avg: %.2f ms, max: %.2f ms",
             m_frame_time_stats.getAverage(),
             m_frame_time_stats.getMax());
        m_frame_time_stats.reset();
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
        if (event.type == SDL_KEYUP && event.key.keysym.sym == SDLK_F9)
        {
            if (s_recorder.isRecording())
            {
                s_recorder.stop();
                std::puts("Recording stopped");
            }
            else
            {
                SDL_DisplayMode dm;
                int fps = (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.refresh_rate > 0)
                              ? dm.refresh_rate
                              : 60;
                // Drawable size = real framebuffer size (differs from
                // window size on HiDPI displays).
                int w, h;
                SDL_GL_GetDrawableSize(m_window.getHandle(), &w, &h);
                std::string name = "capture_" + std::to_string(std::time(nullptr)) + ".mp4";
                if (s_recorder.start(w, h, fps, name))
                    std::printf("Recording %dx%d @ %d fps -> %s\n", w, h, fps, name.c_str());
            }
        }

        if (!SDL_AtomicGet(&m_game_is_paused))
        {
            m_screens.at((int)m_active_screen)->handleEvent(event);
        }
    }
}

void Application::pause()
{
    // if (m_active_screen_id == ScreenId::Game)
    // {
    //     m_messenger.send(ChangeGameStateEvent::Pause);
    // }
}

void Application::resume()
{
    // if (m_active_screen_id == ScreenId::Pause ||
    //     m_active_screen_id == ScreenId::Settings)
    // {
    //     m_messenger.send(ChangeGameStateEvent::Resume);
    // }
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
    std::string resources_dir = {RESOURCES_DIR};

    m_window_canvas.m_view.setSize(m_window_canvas.getTargetSize());
    m_window_canvas.m_view.setCenter(m_window_canvas.getTargetSize() / 2);
    m_window_canvas.setShadersPath(std::string(RESOURCES_DIR) + "Shaders/");

    // m_text_resources = utils::loadJson((resource_dir + "TextResources.json").c_str());

    nlohmann::json resources_data = {};
    try
    {
        resources_data = utils::loadJson((resources_dir + "Resources.json").c_str());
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

    //! this is bullshit only because BOOST_DESCRIBE has a limit of 64 for enums
    enum class SpriteId
    {
        Count = SPRITE_IDS_ARRAY.size()
    };
    m_assets.atlases.registerSpriteId<SpriteId>();
    m_assets.atlases.registerTextureId<TextureId>();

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

    m_assets.textures.setBaseDirectory(resources_dir + "Textures/");

    //! load shaders
    nlohmann::json shader_registry = utils::loadJson(
        (resources_dir + "Shaders.json").c_str());

    std::unordered_map<std::string, ShaderType> suffix_shader_types = {
        {".vert", ShaderType::Vertex},
        {".frag", ShaderType::Fragment},
        {".comp", ShaderType::Compute},
    };

    std::array<std::vector<ShaderRepresentation>, (int)ShaderId::Count> pipelines;

    pipelines[(int)ShaderId::SmoothLine] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basictex.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/smoothLine.frag"}},
    };
    pipelines[(int)ShaderId::Portal] = {
        {ShaderType::Vertex, std::filesystem::path{"general/timedSprite.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"entities/portal.frag"}},
    };
    pipelines[(int)ShaderId::Border] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basictex.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"map/border.frag"}},
    };
    pipelines[(int)ShaderId::Spline] = {
        {ShaderType::Vertex, std::filesystem::path{"general/spline.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/spline.frag"}},
    };
    pipelines[(int)ShaderId::RoundedRect] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/roundedRect.frag"}},
    };
    pipelines[(int)ShaderId::Field] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"effects/field.frag"}},
    };
    pipelines[(int)ShaderId::HealthBar] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"ui/healthBar.frag"}},
    };
    pipelines[(int)ShaderId::UiBackground] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"ui/uiBackground.frag"}},
    };
    pipelines[(int)ShaderId::FuelBar] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"ui/fuelBar.frag"}},
    };
    pipelines[(int)ShaderId::UiCooldownButton] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"ui/uiCooldownButton.frag"}},
    };
    pipelines[(int)ShaderId::ElectroWall] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"entities/ElectroWall.frag"}},
    };
    pipelines[(int)ShaderId::Blob] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"entities/blob.frag"}},
    };
    pipelines[(int)ShaderId::BlackHole] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"entities/blackHole.frag"}},
    };
    pipelines[(int)ShaderId::FieryBlob] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"entities/fieryBlob.frag"}},
    };
    pipelines[(int)ShaderId::LightningBolt] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"projectiles/lightningBolt.frag"}},
    };
    pipelines[(int)ShaderId::LightCircle] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/lightCircle.frag"}},
    };
    pipelines[(int)ShaderId::RangeCircle] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/rangeCircle.frag"}},
    };
    pipelines[(int)ShaderId::MiningLaser] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/miningLaser.frag"}},
    };
    pipelines[(int)ShaderId::LaserAim] = {
        {ShaderType::Vertex, std::filesystem::path{"general/basicinstanced.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/laserAim.frag"}},
    };
    pipelines[(int)ShaderId::BlurredRect] = {
        {ShaderType::Vertex, std::filesystem::path{"general/blurredRect.vert"}},
        {ShaderType::Fragment, std::filesystem::path{"general/blurredRect.frag"}},
    };

    std::filesystem::path absolute_path = {resources_dir + "Shaders/"};
    m_assets.shaders.addIncludeDir(absolute_path / "lygia/");
    m_assets.shaders.addIncludeDir(absolute_path / "general/");

    int i = 0;
    for (auto &pipeline : pipelines)
    {

        for (ShaderRepresentation &item : pipeline)
        {
            //! prepend absolute path
            if (std::holds_alternative<std::filesystem::path>(item.code))
            {
                auto rel_path = std::get<std::filesystem::path>(item.code);
                if (!std::filesystem::exists(absolute_path / rel_path))
                {
                    throw std::runtime_error{"Path: " + (absolute_path / rel_path).string() + " does not exist!"};
                }
                item.code = absolute_path / rel_path;
            }
        }

        m_assets.shaders.insertShader(enumToString((ShaderId)(i)), pipeline);
        i++;
    }

    // for (const nlohmann::json &shader_item : shader_registry)
    // {
    //     std::vector<ShaderRepresentation> pipeline;
    //     std::string id_string = shader_item.at("id");

    //     for (const nlohmann::json pipeline_item : shader_item.at("pipeline"))
    //     {
    //         assert(pipeline_item.is_string());
    //         std::filesystem::path shader_path = std::string{pipeline_item};
    //         std::string extension = shader_path.extension().string();
    //         if (!suffix_shader_types.contains(extension))
    //         {
    //             LOGE("Unkown extension in pipeline: %s", shader_path.c_str());
    //             continue;
    //         }
    //         std::filesystem::path absolute_path = {resources_dir + "Shaders/" + shader_path.string()};
    //         pipeline.emplace_back(suffix_shader_types.at(extension), absolute_path);
    //     }

    //     auto id = stringToEnum<ShaderId>(id_string, ShaderId::Count);
    //     m_assets.shaders.insertShader(id_string, pipeline);

    //     //! check that the order was maintained (otherwise it won't work)
    //     assert(i == (int)id);
    //     i++;
    // }
    //

    //! UBO containing sprite atlases
    // struct TexRect
    // {
    //     Vec2 tex_coord;
    //     Vec2 tex_size;
    // };
    // auto &tex_rects = m_assets.atlases.getAtlas().getIds();
    // std::vector<Rectf> rects;
    // for (auto [sprite_id, tex_rect] : tex_rects)
    // {
    //     rects.push_back(tex_rect);
    // }
}
void Application::activateScreen(ScreenId target_screen)
{
    m_screen_history = {ScreenId::SaveSelection};
    pushScreen(target_screen);
}

void Application::pushScreen(ScreenId target_screen)
{
    auto screen_id = (std::size_t)target_screen;
    m_screens.at(screen_id)->activate();
    m_active_screen = target_screen;
    m_screen_history.push_back(target_screen);
}

void Application::popScreen()
{
    assert(m_screen_history.size() > 1);

    m_screen_history.pop_back();
    m_active_screen = m_screen_history.back();

    m_screens.at((int)m_active_screen)->activate();
}

static void initTimings()
{
    g_timings.init();
    // TimingsNodeId update_id = g_timings.insert(0, "Update");
    // TimingsNodeId readback_id = g_timings.insert(0, "Readback");
    // TimingsNodeId post_update_id = g_timings.insert(0, "PostUpdate");
    // TimingsNodeId pre_update_id = g_timings.insert(0, "PreUpdate");
    // TimingsNodeId draw_id = g_timings.insert(0, "Draw");
    // TimingsNodeId pathfinding_id = g_timings.insert(0, "Pathfinding");
    // TimingsNodeId draw_sim_id = g_timings.insert(draw_id, "Draw Sim");
    // TimingsNodeId sort_id = g_timings.insert(post_update_id, "Counting Sort");
    // g_timings.insert(sort_id, "Sort");
    // g_timings.insert(sort_id, "Count");
    // g_timings.insert(sort_id, "Scan");

    // g_timings.insert(draw_id, "Draw Map");
    // g_timings.insert(draw_id, "Draw Shadows");
    // g_timings.insert(draw_id, "Draw Bloom");
    // g_timings.insert(draw_id, "Draw Particles");
    // g_timings.insert(draw_id, "Draw Swarmers");
    // // g_timings.insert(draw_id, "Submit Draw");
    // TimingsNodeId lights_draw_id = g_timings.insert(draw_id, "Draw Lights");
    // g_timings.insert(lights_draw_id, "Simulate Lights");

    // g_timings.insert(draw_sim_id, "Draw Shapes");
    // g_timings.insert(draw_sim_id, "Sort Shapes");
    // g_timings.insert(draw_sim_id, "Draw Projectiles");
    // g_timings.insert(draw_sim_id, "Draw Beams");
    // g_timings.insert(draw_sim_id, "Minimap");

    // TimingsNodeId agents_id = g_timings.insert(update_id, "Update Agents");
    // g_timings.insert(agents_id, "Find Target");
    // g_timings.insert(agents_id, "Sort Agents");
    // g_timings.insert(agents_id, "Simulate Agents");
    // g_timings.insert(agents_id, "Update Enemies");

    // g_timings.insert(update_id, "Update Spawners");
    // g_timings.insert(update_id, "Update Area Effects");
    // g_timings.insert(update_id, "Update Projectiles");
    // g_timings.insert(update_id, "Update Towers");
    // g_timings.insert(update_id, "Update Statuses");
    // g_timings.initQueries();
}