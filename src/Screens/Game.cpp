#include "Game.h"

#include <algorithm>

#include <imgui_impl_sdl2.h>

#include <Window.h>
#include <Shader.h>
#include <PostEffects.h>

#include "SoundSystem.h"
#include "Settings.h"
#include "Animation.h"
#include "Utils/RandomTools.h"
#include "Utils/Time.h"
#include "Utils/IOUtils.h"
#include "Utils/Logging.h"

#include "Systems/SpriteSystem.h"
#include "Systems/TargetSystem.h"
#include "Bindings/Bridge.h"
#include "Config.h"
#include "MapGenerator.h"
#include "MapRenderer.h"
#include "Chunk.h"

using namespace utils;

struct RayCastResultTile
{
    utils::Vector2f pos;
    float distance;
    TileType tile = TileType::None;
    TileCoord coord;
};
void collideWithMap(const Map &map, utils::Vector2f &pos, utils::Vector2f &vel, utils::Vector2f size);
RayCastResultTile rayCastMap(const Map &map, utils::Vector2f start, utils::Vector2f dir, float max_distance);

void Game::initializeLayers()
{
    m_layers = {};

    auto width = m_window.getTargetSize().x;
    auto height = m_window.getTargetSize().y;

    TextureOptions bloom_options;
    bloom_options.wrap_x = TexWrapParam::ClampEdge;
    bloom_options.wrap_y = TexWrapParam::ClampEdge;
    bloom_options.internal_format = TextureFormat::R11G11B10F;
    bloom_options.format = TextureFormat::RGB;
    bloom_options.data_type = TextureDataTypes::HalfFloat;
    bloom_options.mag_param = TexMappingParam::Linear;
    bloom_options.min_param = TexMappingParam::Linear;
    bloom_options.mipmap_levels = 0;

    TextureOptions text_options;
    text_options.data_type = TextureDataTypes::UByte;
    text_options.format = TextureFormat::RGBA;
    text_options.internal_format = TextureFormat::RGBA;
    text_options.mag_param = TexMappingParam::Linear;
    text_options.min_param = TexMappingParam::Linear;

    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";

    float resolution_scale = g_game_settings.resolution_scale;
    width *= resolution_scale;
    height *= resolution_scale;

    auto &unit_layer = m_layers.addLayer("Unit", 3, text_options, width, height);
    unit_layer.m_canvas.setShadersPath(shaders_directory);
    unit_layer.m_canvas.registerDrawable<BlurredRect>();
    unit_layer.m_canvas.registerDrawable<AnimatedSpritex>();
    unit_layer.m_canvas.addShader("ElectroWall", "basicinstanced.vert", "ElectroWall.frag");
    unit_layer.m_canvas.addShader("lightningBolt", "basicinstanced.vert", "lightningBolt.frag");
    unit_layer.m_canvas.addShader("Meteor", "basictex.vert", "Meteor.frag");
    unit_layer.m_canvas.addShader("fireWall", "basicinstanced.vert", "fireWall.frag");
    unit_layer.m_canvas.addShader("borderPathInside", "basictex.vert", "borderInside.frag");
    unit_layer.m_canvas.addShader("blurredRect", "blurredRect.vert", "blurredRect2.frag");
    unit_layer.m_canvas.addShader("laserAim", "basicinstanced.vert", "laserAim.frag");
    unit_layer.m_canvas.addShader("blackHole", "basicinstanced.vert", "blackHole.frag");
    unit_layer.m_canvas.addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");
    unit_layer.m_canvas.addShader("lightCircle", "basicinstanced.vert", "circleSprite.frag");
    unit_layer.m_canvas.addShader("startPortal", "timedSprite.vert", "startPortal.frag");
    unit_layer.m_canvas.addShader("smoothLine", "basictex.vert", "smoothLine.frag");

    LOGD("width: %d : height: %d", width, height);

    auto &bloom_layer = m_layers.addLayer("Bloom", 7, bloom_options, width, height);
    bloom_layer.m_canvas.m_blend_factors = {BlendFactor::One, BlendFactor::One, BlendFactor::One,
                                            BlendFactor::OneMinusSrcAlpha};
    bloom_layer.m_canvas.setShadersPath(shaders_directory);
    bloom_layer.m_canvas.registerDrawable<BlurredRect>();
    bloom_layer.m_canvas.registerDrawable<AnimatedSpritex>();
    bloom_layer.m_canvas.addShader("ElectroWall", "basicinstanced.vert", "ElectroWall.frag");
    bloom_layer.m_canvas.addShader("gradientX", "basictex.vert", "gradientX.frag");
    bloom_layer.m_canvas.addShader("gradientY", "basictex.vert", "gradientY.frag");
    bloom_layer.m_canvas.addShader("borderPathInside", "basictex.vert", "borderInside.frag");
    bloom_layer.m_canvas.addShader("portal", "timedSprite.vert", "portal.frag");
    bloom_layer.m_canvas.addShader("electroWallAnim", "timedSprite.vert", "electroWallAnim.frag");
    bloom_layer.m_canvas.addShader("borderPathOutside", "basictex.vert", "border.frag");
    bloom_layer.m_canvas.addShader("borderPathSimple", "basictex.vert", "borderSimple.frag");
    bloom_layer.m_canvas.addShader("blurredRect", "blurredRect.vert", "blurredRect2.frag");
    bloom_layer.m_canvas.addShader("laser", "basicinstanced.vert", "laser.frag");
    bloom_layer.m_canvas.addShader("lightningStrike", "basictex.vert", "lightningStrike.frag");
    bloom_layer.m_canvas.addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");
    bloom_layer.m_canvas.addShader("lightCircle", "basicinstanced.vert", "circleSprite.frag");
    bloom_layer.m_canvas.addShader("smoothLine", "basictex.vert", "smoothLineMeteor.frag");
    if (g_game_settings.bloom_on)
    {
        bloom_layer.addEffect(std::make_unique<BloomPhysical>(width, height, 3, bloom_options));
    }

    auto &unittop_layer = m_layers.addLayer("UnitTop", 9, text_options, width, height);
    unittop_layer.m_canvas.setShadersPath(shaders_directory);
    unittop_layer.m_canvas.registerDrawable<BlurredRect>();
    unittop_layer.m_canvas.addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");
    unittop_layer.m_canvas.addShader("smoothLine", "basictex.vert", "smoothLineMeteor.frag");

    m_window.setShadersPath(shaders_directory);
    //    m_window.addShader("Shiny", "basicinstanced.vert", "shiny.frag");
    m_window.registerDrawable<BlurredRect>();
    m_window.addShader("borderPath", "basictex.vert", "border.frag");
    m_window.addShader("hexaGrid", "basictex.vert", "hexaGrid.frag");
    m_window.addShader("healthBar", "basicinstanced.vert", "healthBar.frag");
    m_window.addShader("uiBackground", "basicinstanced.vert", "uiBackground.frag");
    m_window.addShader("fuelBar", "basicinstanced.vert", "fuelBar.frag");
    m_window.addShader("topBar", "basicinstanced.vert", "topBar.frag");
    m_window.addShader("uiCooldownButton", "basicinstanced.vert", "uiCooldownButton.frag");
    m_window.addShader("smoothLine", "basictex.vert", "smoothLine.frag");
    m_window.addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");

    m_layers.getLayer("Unit")->setBackground({0.f, 0.f, 0.f, 0.f});
    m_layers.getLayer("Bloom")->setBackground({0.f, 0.f, 0.f, 0.f});
    m_layers.getLayer("UnitTop")->setBackground({0.f, 0.f, 0.f, 0.f});
}

void Game::initializeGameListeners()
{
    auto on_state_change = [this](const auto &events)
    {
        if (events.empty())
        {
            return;
        }
        LOGD("Received game state change event!");
        ChangeGameStateEvent state = events.at(0);
        if (state == ChangeGameStateEvent::RestartObstacles)
        {
            restartGame();
            //! reset stats for achievements
            m_stats = {};
        }
        else if (state == ChangeGameStateEvent::RestartBasic)
        {
            restartGame();
            //! reset stats for achievements
            m_stats = {};
        }
        else if (state == ChangeGameStateEvent::Resurrect)
        {
            restartGame();
        }
    };
    m_game_state_listener =
        std::make_unique<PostBox<ChangeGameStateEvent>>(m_messenger, on_state_change);
}

Game::Game(Renderer &window,
           KeyBindings &bindings,
           Assets &assets,
           PostOffice &messenger)
    : m_messenger(messenger),
      m_window(window),
      m_key_binding(bindings),
      m_assets(assets),
      m_camera({0.f, 0.f},
               {1.f, 1.f},
               m_messenger),
      //   m_dev_ui(static_cast<Window &>(window.getTarget())),
      m_player(m_world, {}, 0),
      m_systems(
          {m_layers},
          {}),
      m_collision_system(m_messenger,
                         m_world.getComponents<CollisionComponent>(),
                         m_world.getComponents<PhysicsComponent>())
{
    SoundSystem::setMasterVolume(0.f);
    LOGD("WINDOW SIZE %d : %d", window.getTargetSize().x, window.getTargetSize().y);
    auto seed = time(NULL);
    LOGI("Seed: %ld", seed);
    srand(seed);
    utils::seed(seed);

    initializeLayers();
    registerSystems();

    //     m_dev_ui.addWindow("Player UI", std::make_shared<GameDevUI>(*this, *m_playerx));

    initializeGameListeners();
    restartGame();
}

void Game::restartGame()
{
    Vec2 win_size = m_window.getTargetSize();

    m_scheduler.clear();
    bridge::notifySyncPlayer();
    bridge::notifySyncSettings();

    static std::vector<std::string> backgrounds = {"Space", "Space2", "Space3"};
    m_background_tex = m_assets.textures.get(utils::randomValue(backgrounds));

    m_time = 0.f;
    m_camera.setSize({4, m_window.getTarget().getAspect() * 4});
    m_camera.setFolowee(&m_player);
    m_player.updateFromLevels(g_player_state);

    m_event_listeners.clear();
    initializeUI();
}

void Game::handleEvent(const SDL_Event &event)
{
    SDL_CaptureMouse(SDL_bool::SDL_FALSE);
    // if (m_dev_ui.handleEvent(event))
    // {
    //     return;
    // }

    auto mouse_position = m_window.getMouseInWorld();
    utils::Vector2f window_size = {m_window.getTargetSize().x, m_window.getTargetSize().y};
    Vec2 mouse_pos_ui = {m_window.getMouseInScreen().x,
                         m_window.getTargetSize().y - m_window.getMouseInScreen().y};
    Vec2 mouse_pos = m_window.getMouseInWorld();

    if (event.type == SDL_WINDOWEVENT &&
        (event.window.event == SDL_WINDOWEVENT_RESIZED ||
         event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED))
    {
        int new_width = event.window.data1;
        int new_height = event.window.data2;
        float new_aspect = (float)(new_height) / (float)new_width;
        LOGD("Changed window size in game event size: %d : %d", new_width, new_height);

        //! check orientation mode and resize camera accordingly
        m_layers.resize(g_game_settings.resolution_scale * new_width,
                        g_game_settings.resolution_scale * new_height);
        m_camera.setSize({4, new_aspect * 4});
        positionUI();
    }

    if (event.type == SDL_MOUSEWHEEL)
    {
        if (event.wheel.y > 0)
        {
            m_camera.zoom(0.9f);
        }
        else if (event.wheel.y < 0)
        {
            m_camera.zoom(1. / 0.9f);
        }
    }
    if (event.type == SDL_MOUSEBUTTONDOWN)
    {
        if (!m_mining)
        {
            m_mining = true;
        }
    }
    if (event.type == SDL_MOUSEBUTTONUP)
    {
        if (m_mining)
        {
            m_mining = false;
        }
    }
    if (event.type == SDL_MOUSEMOTION)
    {
    }
    if (event.type == SDL_KEYDOWN)
    {
        auto key_sym = event.key.keysym.sym;
        if (key_sym == SDLK_ESCAPE)
        {
            m_messenger.send(ChangeGameStateEvent::Pause);
        }
        if (key_sym == SDLK_w || key_sym == SDLK_UP)
        {
            m_player.m_accelerating = true;
        }
        if (key_sym == SDLK_s || key_sym == SDLK_DOWN)
        {
            m_player.m_breaking = true;
        }
        if (key_sym == SDLK_d || key_sym == SDLK_RIGHT)
        {
            m_player.m_is_turning_right = true;
        }
        if (key_sym == SDLK_a || key_sym == SDLK_LEFT)
        {
            m_player.m_is_turning_left = true;
        }
        if (key_sym == SDLK_q)
        {
            m_player.m_strafing_left = true;
        }
        if (key_sym == SDLK_e)
        {
            m_player.m_strafing_right = true;
        }
    }
    if (event.type == SDL_KEYUP)
    {
        auto key_sym = event.key.keysym.sym;
        if (key_sym == SDLK_w || key_sym == SDLK_UP)
        {
            m_player.m_accelerating = false;
        }
        if (key_sym == SDLK_s || key_sym == SDLK_DOWN)
        {
            m_player.m_breaking = false;
        }
        if (key_sym == SDLK_d || key_sym == SDLK_RIGHT)
        {
            m_player.m_is_turning_right = false;
        }
        if (key_sym == SDLK_a || key_sym == SDLK_LEFT)
        {
            m_player.m_is_turning_left = false;
        }
        if (key_sym == SDLK_q)
        {
            m_player.m_strafing_left = false;
        }
        if (key_sym == SDLK_e)
        {
            m_player.m_strafing_right = false;
        }
        if (key_sym == SDLK_g)
        {
            // m_time_slow_factor = 1.f - m_time_slow_factor;
            generateWorld();
        }
        if (key_sym == SDLK_l)
        {
            loadChunksAroundPlayer(m_player.getPosition(), m_camera.getView().getSize() * 2);
        }
    }
}

static TimeType s_last_tic;
static double s_frame_time = 0.;
static double s_update_time = 0.;
static double s_draw_time = 0.;
static int s_frame_id = 0;
static double s_collisions_time = 0.;
static double s_max_frame_time = 0.;

void Game::update(float dt)
{
    dt *= m_time_slow_factor * g_game_settings.speed;
    m_dt = dt;

    TimeType tic = utils::timeNow();
    s_frame_time = getDt(tic, s_last_tic);
    s_last_tic = tic;

    m_camera.update(dt);
    m_player.update(dt);
    collideWithMap(g_map, m_player.m_pos, m_player.m_vel, m_player.m_size);
    m_player.integrate(dt);

    //! preupdate
    m_collision_system.preUpdate(dt, m_world.getEntities());
    auto preupdate_system = [dt, this](auto &...system)
    {
        ((system.preUpdateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())),...);
    };
    std::apply(preupdate_system, m_systems);

    //! update 
    m_collision_system.update(dt, m_world.getEntities());
    auto update_system = [dt, this](auto &...system)
    {
        ((system.updateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())),...);
    };
    std::apply(update_system, m_systems);

    //! postupdate 
    auto postupdate_system = [dt, this](auto &...system)
    {
        ((system.postUpdateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())),...);
    };
    std::apply(preupdate_system, m_systems);
    m_collision_system.postUpdate(dt, m_world.getEntities());

    m_scheduler.update(dt);
    m_messenger.distributeMessages();

    m_world.eraseQueuedEntities();

    if (m_mining)
    {
        RayCastResultTile cast = rayCastMap(g_map, m_player.m_pos, m_window.getMouseInWorld() - m_player.m_pos, 1);
        if (cast.coord != m_mined_tile_coord)
        {
            m_mined_tile_coord = cast.coord;
            m_mined_tile = cast.tile;
            m_mine_start_time = m_time;
        }
        if (m_time - m_mine_start_time > 1.f &&
            m_mined_tile != TileType::None)
        {
            g_map.tileAt(m_mined_tile_coord).type = TileType::None;
        }
    }

    s_update_time = utils::getDt(utils::timeNow(), tic);

    m_time += dt;
}

void Game::draw(Renderer &window)
{
    auto tic = utils::timeNow();
    auto old_view = m_camera.getView();
    m_window.m_view = m_camera.getView();
    m_window.m_view = m_window.getDefaultView();
    if (m_background_tex)
    {
        Sprite m_bg_sprite(*m_background_tex);
        m_bg_sprite.m_color = {150, 150, 150, 255};
        Vec2 cam_center = m_camera.getView().getCenter();
        Vec2 cam_size = m_camera.getView().getSize();
        m_bg_sprite.setPosition(m_window.getTargetSize() / 2.f);
        m_bg_sprite.setScale(m_window.getTargetSize() / 2.f);

        float size_mult = 100.f;
        Vec2 rect_size = size_mult * cam_size;
        Vec2 rect_pos = size_mult * Vec2{(cam_center.x - cam_size.x / 2.f),
                                         -(cam_center.y + cam_size.y / 2.f)};
        m_bg_sprite.m_tex_rect = {rect_pos.x, rect_pos.y, rect_size.x, rect_size.y};
        m_background_rect_pos = rect_pos;
        m_background_rect_size = {m_bg_sprite.m_tex_size.x, m_bg_sprite.m_tex_size.y};

        window.drawSprite(m_bg_sprite);
        window.drawAll();
    }
    m_window.m_view = m_camera.getView();

    m_layers.clearAllLayers();
    m_window.m_blend_factors = {BlendFactor::One, BlendFactor::OneMinusSrcAlpha};

    m_layers.setView(m_camera.getView());
    m_player.draw(m_layers, m_assets);
    // drawTiles(m_tiles, m_layers.getCanvas("Unit"));
    renderMap(g_map,
              Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x,
                    m_camera.getPostition().y - m_camera.getView().getScale().y,
                    m_camera.getView().getSize().x,
                    m_camera.getView().getSize().y},
              m_layers.getCanvas("Unit"),
              m_assets);
    Vec2 mouse_pos = m_window.getMouseInWorld();

    RayCastResultTile cast = rayCastMap(g_map, m_player.m_pos, mouse_pos - m_player.m_pos, 1.f);
    if (cast.tile != TileType::None)
    {
        m_layers.getCanvas("UnitTop").drawLineBatched(m_player.m_pos, cast.pos, 0.02, Color{0, 1, 0, 1});
    }

    if (tileAt(mouse_pos).type != TileType::None)
    {
        Vec2 tile_center = {
            (std::floor(mouse_pos.x / TILE_DIM) + 0.5f) * TILE_DIM,
            (std::floor(mouse_pos.y / TILE_DIM) + 0.5f) * TILE_DIM};

        RectangleSimple r;
        r.setPosition(tile_center);
        r.setScale(TILE_DIM, TILE_DIM);
        r.m_color = {0, 0.5, 0, 0.4};
        m_layers.getCanvas("UnitTop").drawRectangle(r);
    }
    m_layers.drawInto(m_window);
    m_window.drawAll();

    //     m_dev_ui.draw();

    auto tic_ui = utils::timeNow();
    drawUI();
    window.drawAll();
    m_window.m_view = old_view;

    s_frame_id++;
    if (s_frame_id % 300 == 0)
    {
        s_frame_id = 0;
        s_max_frame_time = s_draw_time;
    }
    s_draw_time = utils::getDt(utils::timeNow(), tic);
    s_max_frame_time = std::max(s_draw_time, s_max_frame_time);
}

void Game::registerSystems()
{
    // auto &collider = m_world.getCollisionSystem();
    // auto die_first = [](GameObject &obj1, GameObject &obj2, CollisionData c_data)
    // {
    //     obj1.kill();
    // };
    // auto die_second = [](GameObject &obj1, GameObject &obj2, CollisionData c_data)
    // {
    //     obj2.kill();
    // };
    // collider.registerResolver(ResolverType::Player, ResolverType::Obstacle, collisions::bounceFromSecond);
    // collider.registerResolver(ResolverType::Player, ResolverType::StaticObstacle, collisions::bounceFromSecond);
    // collider.registerResolver(ResolverType::Player, ResolverType::Pickup, die_second);
    // collider.registerResolver(ResolverType::Obstacle, ResolverType::Obstacle);
    // collider.registerResolver(ResolverType::Obstacle, ResolverType::StaticObstacle, collisions::bounceFromSecond);

    // systems.registerSystem(
    //     std::make_shared<SpriteSystem>(systems.getComponents<SpriteComponent>(), m_layers));
    // systems.registerSystem(
    //     std::make_shared<TargetSystem>(systems.getComponents<TargetComponent>(),
    //                                    m_world.getEntities()));

    std::filesystem::path animation_directory = {
        std::string{RESOURCES_DIR} + "Textures/Animations/"};
    //    animation_directory /= ;
    // auto animation_system = std::make_shared<AnimationSystem>(
    //     systems.getComponents<AnimationComponent>(),
    //     animation_directory, animation_directory);

    // auto &atlases = m_assets.atlases;
    // animation_system->registerAnimation(atlases.getAtlas("PurpleExplosion"), "PurpleExplosion");
    // animation_system->registerAnimation(atlases.getAtlas("BlueExplosion"), "BlueExplosion");
    // animation_system->registerAnimation(atlases.getAtlas("Explosion1"), "Explosion1");
    // animation_system->registerAnimation(atlases.getAtlas("Explosion2"), "Explosion2");
    // animation_system->registerAnimation(atlases.getAtlas("Explosion3"), "Explosion3");
    // animation_system->registerAnimation(atlases.getAtlas("LongShield"), "LongShield");
    // // animation_system->registerAnimation(atlases.get("GreenShield"), "GreenShield");
    // animation_system->registerAnimation(atlases.getAtlas("FrontShield1"), "FrontShield1");

    // systems.registerSystem(animation_system);
}

void Game::drawUI()
{
    Vec2 window_size = m_window.getTargetSize();
    float larger_window_size = std::max(window_size.x, window_size.y);
    float smaller_window_size = std::min(window_size.x, window_size.y);

    m_window.m_view = m_window.getDefaultView();

#if defined(DEBUG)
    Text fps("Frame: " + std::to_string(s_frame_time));
    fps.setScale(0.5, 0.5);
    fps.setFont(m_assets.fonts.at("Arial").get());
    fps.m_color = {0, 255, 0, 255};
    fps.m_edge_color = {0, 0, 0, 255};
    fps.setPosition(window_size.x * 4.f / 5.f, window_size.y * 4.f / 5.f);
    float line_height = fps.getFont()->getLineHeight() * 0.6;
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Collisions: " + std::to_string(s_collisions_time) + " ms");
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Draw: " + std::to_string(s_draw_time) + " ms");
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Update: " + std::to_string(s_update_time) + " ms");
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Entity count: " + std::to_string(m_world.getEntities().data().size()));
    m_window.drawText2(fps);
#endif
}

void Game::positionUI()
{
}

void Game::initializeUI()
{
}

void Game::activate()
{
    float resolution_scale = g_game_settings.resolution_scale;
    int width = m_window.getTargetSize().x * resolution_scale;
    int height = m_window.getTargetSize().y * resolution_scale;
    DrawLayer &bloom_layer = *m_layers.getLayer("Bloom");
    if (g_game_settings.bloom_on && bloom_layer.effectsCount() == 0)
    {
        TextureOptions bloom_options;
        bloom_options.wrap_x = TexWrapParam::ClampEdge;
        bloom_options.wrap_y = TexWrapParam::ClampEdge;
        bloom_options.internal_format = TextureFormat::R11G11B10F;
        bloom_options.format = TextureFormat::RGB;
        bloom_options.data_type = TextureDataTypes::HalfFloat;
        bloom_options.mag_param = TexMappingParam::Linear;
        bloom_options.min_param = TexMappingParam::Linear;
        bloom_options.mipmap_levels = 0;
        bloom_layer.addEffect(std::make_unique<BloomPhysical>(width, height, 3, bloom_options));
    }
    else if (!g_game_settings.bloom_on)
    {
        bloom_layer.removeEffect(0);
    }
    m_layers.resize(width, height);
    positionUI();
}

void collideWithChunk(const MapChunk &chunk,
                      utils::Vector2f &pos,
                      utils::Vector2f &vel,
                      utils::Vector2f size)
{
    Rectf collider = {pos.x - size.x / 2.f, pos.y - size.y / 2.f, size.x, size.y};
    for (int yi = 0; yi < CHUNK_SIZE; ++yi)
    {
        for (int xi = 0; xi < CHUNK_SIZE; ++xi)
        {
            if (chunk.tiles.at(yi * CHUNK_SIZE + xi).type == TileType::None)
            {
                continue;
            }

            Vec2 tile_center = chunk.lowerLeft() + Vec2{(xi + 0.5f) * TILE_DIM,
                                                        (yi + 0.5f) * TILE_DIM};

            Rectf tile_bounds = {tile_center.x - TILE_DIM / 2.f,
                                 tile_center.y - TILE_DIM / 2.f,
                                 TILE_DIM,
                                 TILE_DIM};
            if (!tile_bounds.intersects(collider))
            {
                continue;
            }
            // Vec2 overlap = {0.f};
            // if (pos.x - size.x / 2.f > tile_center.x)
            // {
            //     overlap.x = pos.x - size.x / 2.f - (tile_center.x + TILE_SIZE / 2.f);
            // }
            // else if (pos.x + size.x / 2.f < tile_center.x)
            // {
            //     overlap.x = pos.x + size.x / 2.f - (tile_center.x - TILE_SIZE / 2.f);
            // }
            // if (pos.y - size.y / 2.f > tile_center.y)
            // {
            //     overlap.y = pos.y - size.y / 2.f - (tile_center.y + TILE_SIZE / 2.f);
            // }
            // else if (pos.y + size.y / 2.f < tile_center.y)
            // {
            //     overlap.y = pos.y + size.y / 2.f - (tile_center.y - TILE_SIZE / 2.f);
            // }

            // if (std::abs(overlap.x) < std::abs(overlap.y))
            // {
            //     pos.x -= overlap.x * 1.1f;
            //     vel.x = 0.f;
            // }
            // else
            // {
            //     pos.y -= overlap.y * 1.1f;
            //     vel.y = 0.f;
            // }
            float dx = tile_center.x - pos.x;
            float overlap_x = (TILE_DIM + size.x) * 0.5f - std::abs(dx);

            float dy = tile_center.y - pos.y;
            float overlap_y = (TILE_DIM + size.y) * 0.5f - std::abs(dy);

            if (overlap_x <= 0 || overlap_y <= 0)
            {
                continue;
            }

            if (overlap_x < overlap_y)
            {
                pos.x += (dx > 0 ? -overlap_x : overlap_x);
                if (vel.x * dx > 0.f)
                {
                    vel.x = 0;
                }
            }
            else
            {
                pos.y += (dy > 0 ? -overlap_y : overlap_y);
                if (vel.y * dy > 0.f)
                {
                    vel.y = 0;
                }
            }
        }
    }
}

void collideWithMap(const Map &map, utils::Vector2f &pos, utils::Vector2f &vel, utils::Vector2f size)
{
    Vec2 ll = pos - size / 2.f;
    Vec2 ur = pos + size / 2.f;

    ChunkCoord min_coord = chunkCoordAt(ll);
    ChunkCoord max_coord = chunkCoordAt(ur);

    for (int iy = min_coord.y; iy <= max_coord.y; ++iy)
    {
        for (int ix = min_coord.x; ix <= max_coord.x; ++ix)
        {
            MapChunk *p_chunk = getChunk(ChunkCoord{ix, iy});
            if (p_chunk)
            {
                collideWithChunk(*p_chunk, pos, vel, size);
            }
        }
    }
}

RayCastResultTile rayCastMap(const Map &map, utils::Vector2f start, utils::Vector2f dir, float max_distance)
{
    RayCastResultTile result;
    result.pos = start + dir * max_distance;
    result.distance = max_distance;

    int dx = 2 * (dir.x > 0.f) - 1;
    int dy = 2 * (dir.y > 0.f) - 1;
    int dtile_x = (dir.x > 0.f);
    int dtile_y = (dir.y > 0.f);

    if (!findChunkAt(start))
    {
        return result;
    }

    utils::Vector2f point = start;
    dir /= utils::norm(dir);

    int tile_x = tileCoordAt(start).x;
    int tile_y = tileCoordAt(start).y;
    TileType tile = g_map.tileAt({tile_x, tile_y}).type;

    Vec2 pos = start;
    float distance = 0.f;
    while (distance < max_distance &&
           tile == TileType::None)
    {
        Vec2 v_ur = TILE_DIM * Vec2{tile_x + dtile_x, tile_y + dtile_y} - pos - WORLD_CENTER;

        bool goes_up = (dx * dy) * utils::cross(v_ur, dir) > 0.f;
        if (goes_up)
        {
            pos.x += dir.x / dir.y * v_ur.y;
            pos.y += v_ur.y;
            tile_y += dy;
        }
        else
        {
            pos.x += v_ur.x;
            pos.y += dir.y / dir.x * v_ur.x;
            tile_x += dx;
        }

        tile = g_map.tileAt(TileCoord{tile_x, tile_y}).type;
        distance = utils::dist(pos, start);
    }
    result.distance = distance;
    result.tile = tile;
    result.pos = pos;
    result.coord = {tile_x, tile_y};

    return result;
}