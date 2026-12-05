#include "Game.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <unordered_map>

#include <imgui_impl_sdl2.h>

#include <Window.h>
#include <Shader.h>
#include <PostEffects.h>
#include <BlurredRect.h>
#include <Sprites.h>
#include <ViewMatrix.h>

#include "SoundSystem.h"
#include "Settings.h"
#include "Utils/RandomTools.h"
#include "Utils/Time.h"
#include "Utils/IOUtils.h"
#include "Utils/Logging.h"

#include "Editor.h"
#include "Bindings/Bridge.h"
#include "Config.h"
#include "MapGenerator.h"
#include "MapRenderer.h"
#include "Chunk.h"
#include "PathFinder.h"
#include "Menu/Layout.h"
#include "Bones.h"
#include "EnemySystemGPU.h"
#include "PathfindingGPU.h"
#include "TimingsTree.h"
#include "../Resources/Shaders/enemies/commonCombat.h"
#include "Agent.h"

#include "Buffer.h"
#include "VertexArrayObject.h"

static bool s_grabbed_ability = false;
static ItemLocationId s_grabbed_item_location = {NULL_INVENTORY, NULL_ITEM};
static bool s_key_pushed[1000];

static GlBuffer s_border_vertices_vbo;
static VertexArrayObject s_border_vertices_vao;

namespace
{
    GlBuffer s_spline_vertices_vbo;
    VertexArrayObject s_spline_vertices_vao;
}

using namespace utils;
Game::Game(Renderer &window,
           KeyBindings &bindings,
           Assets &assets,
           PostOffice &application_messenger,
           const std::filesystem::path &save_file)
    : m_application_messenger(application_messenger),
      m_window(window),
      m_key_binding(bindings),
      m_world(m_game_messenger),
      m_assets(assets),
      m_camera({0.f, 0.f},
               {1.f, 1.f},
               m_game_messenger),
      m_player({}),
      m_systems(
          SpriteSystem{m_layers},
          RectSystem{m_layers},
          MotionSystem{},
          ParentOffsetSystem{},
          LifetimeSystem{m_game_messenger},
          AnimationSystem{m_layers, m_assets},
          IntegrationSystem{},
          LightSourceSystem{m_assets},
          MagnetSystem{},
          TimedEventSystem{m_game_messenger, m_scheduler}),
      m_collision_system(m_game_messenger, m_world.getComponents<CollisionComponent>(), m_world.getComponents<PhysicsComponent>()),
      m_mining_particles(100),
      m_ui(m_window.getTarget()),
      m_particles_manager(m_assets),
      m_savefile_path(save_file)
{
    // SoundSystem::setMasterVolume(0.f);
    LOGD("WINDOW SIZE %d : %d", window.getTargetSize().x, window.getTargetSize().y);
    uint64_t seed = 0u; // time(NULL);
    LOGI("Seed: %ld", seed);
    srand(seed);
    utils::seed(seed);

    m_scheduler.clear();

    nlohmann::json game_json_data = utils::loadJson(save_file.c_str());
    m_game_data = importGameData(game_json_data);
    makeHalo(m_game_data, {16, 16});
    g_map = m_game_data.map;
    m_buildable_tiles.map_size = g_map.map_size;
    m_buildings_grid.map_size = g_map.map_size;

    initializeAgentData();
    initializeLayers();
    registerSystems();

    initializeGameListeners();
    initSplinesDraw(10000);
    restartGame();

    //! load upgrades and game
    std::filesystem::path upgrades_file_path = std::filesystem::path{RESOURCES_DIR} / "../WorldState/upgrades.json";
    g_upgrades = loadUpgrades(upgrades_file_path);
    saveUpgrades(g_upgrades, upgrades_file_path);
    loadGame(m_game_data);
    render::onMapSizeChanged(g_map.map_size);
    agents::onMapSizeChanged(g_map.map_size);
    pathfinding::onMapSizeChanged(g_map.map_size);

    // ! add solid edge around the border of the map
    Tile tile;
    tile.dir = TileDir::Center;
    tile.type = TileType::Rock;
    tile.height = 2;
    tile.navigable = (1u << TILE_BLOCKS_UNITS_BIT_OFFSET) | (1u << TILE_IS_SOLID_BIT_OFFSET);
    for (int ix = 0; ix < g_map.map_size.x; ++ix)
    {
        // g_map.setTileAt(TileCoord{ix, 0}, tile);
        // g_map.setTileAt(TileCoord{ix, g_map.map_size.y - 1}, tile);
    }
    for (int iy = 0; iy < g_map.map_size.y; ++iy)
    {
        // g_map.setTileAt(TileCoord{0, iy}, tile);
        // g_map.setTileAt(TileCoord{g_map.map_size.x - 1, iy}, tile);
    }
    for (ChunkId chunk_id = 0; chunk_id < CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT; ++chunk_id)
    {
        g_map.changed_chunk_ids.push_back(chunk_id);
    }
    createBorders();

    m_player_unit_id = createUnit(g_map.dim() / 2.f, AGENT_TYPE_GUN_UNIT, false);
}

void Game::initializeAgentData()
{
    agents::g_buildings_common[(uint32_t)BuildingType::FlameTower] = {
        .angle_spread = 1.1,
        .agent_type = AGENT_TYPE_FLAME_TOWER,
        .grid_size = {2, 2},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_TURNS_WHILE_FIGHTING>(),
        .price = 400,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::GunTower] = {
        .angle_spread = 0.1,
        .agent_type = AGENT_TYPE_GUN_TOWER,
        .grid_size = {1, 1},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_FIGHT_REQUIRES_AIM>(),
        .price = 150,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::LaserTower] = {
        .angle_spread = 0.0,
        .agent_type = AGENT_TYPE_LASER_TOWER,
        .grid_size = {2, 2},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_FIGHT_REQUIRES_AIM>(),
        .price = 500,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::ChainTower] = {
        .angle_spread = 0.0,
        .agent_type = AGENT_TYPE_CHAIN_TOWER,
        .grid_size = {2, 2},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_TURNS_WHILE_FIGHTING>(),
        .price = 200,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::Healer] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_HEALER_TOWER,
        .grid_size = {2, 2},
        .tower_status = 0u,
        .price = 300,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::FreezeTower] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_FREEZE_TOWER,
        .grid_size = {2, 2},
        .price = 500,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::ForceTower] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_FORCE_TOWER,
        .grid_size = {2, 2},
        .price = 300,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::Wall] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_WALL_TOWER,
        .grid_size = {1, 1},
        .price = 25,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::MainBuilding] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_MAIN_BUILDING,
        .grid_size = {4, 4},
        .price = 500,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::Light] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_LIGHT_TOWER,
        .grid_size = {3, 3},
        .price = 300,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::RocketTower] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_ROCKET_TOWER,
        .grid_size = {2, 2},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_FIGHT_REQUIRES_AIM>(),
        .price = 500,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::LightningTower] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_LIGHTNING_TOWER,
        .grid_size = {2, 2},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_TURNS_WHILE_FIGHTING, TOWER_STATUS_FIGHT_REQUIRES_AIM>(),
        .price = 500,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::PushTower] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_PUSH_TOWER,
        .grid_size = {2, 2},
        .tower_status = setStatusBits<TOWER_STATUS_TURNS_IDLE, TOWER_STATUS_TURNS_TO_ENEMY, TOWER_STATUS_TURNS_WHILE_FIGHTING, TOWER_STATUS_FIGHT_REQUIRES_AIM>(),
        .price = 500,
    };
    agents::g_buildings_common[(uint32_t)BuildingType::CollectorTower] = {
        .angle_spread = 2.f * std::numbers::pi_v<float>,
        .agent_type = AGENT_TYPE_COLLECTOR_TOWER,
        .grid_size = {2, 2},
        .tower_status = 0u,
        .price = 50,
    };

    agents::g_agent_bases.at(AGENT_TYPE_WALL_TOWER) = {
        .attack_speed = 0.,
        .damage = 0.,
        .health = 3000,
        .armor = 5,
        .range = 0,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_GUN_TOWER) = {
        .attack_speed = 2.5,
        .damage = 50.,
        .health = 500,
        .armor = 2,
        .range = 6 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_FLAME_TOWER) = {
        .attack_speed = 120.,
        .damage = 2.,
        .health = 1000,
        .armor = 2,
        .range = 6 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_LASER_TOWER) = {
        .attack_speed = 1.,
        .damage = 100.,
        .health = 500,
        .armor = 2,
        .range = 10 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_CHAIN_TOWER) = {
        .attack_speed = 3.,
        .damage = 100.,
        .health = 500,
        .armor = 2,
        .range = 6 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_HEALER_TOWER) = {
        .attack_speed = 1.,
        .damage = 200.,
        .health = 500,
        .armor = 2,
        .range = 6 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_MAIN_BUILDING) = {
        .attack_speed = 0.,
        .damage = 0.,
        .health = 10000,
        .armor = 2,
        .range = 0 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_COLLECTOR_TOWER) = {
        .attack_speed = 0.,
        .damage = 0.,
        .health = 1000,
        .armor = 1,
        .range = 8 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_FREEZE_TOWER) = {
        .attack_speed = 0.4,
        .damage = 0.,
        .health = 1000,
        .armor = 0,
        .range = 6 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_FORCE_TOWER) = {
        .attack_speed = 0.4,
        .damage = 10.,
        .health = 1000,
        .armor = 0,
        .range = 4 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_ROCKET_TOWER) = {
        .attack_speed = 0.5,
        .damage = 300.,
        .health = 500,
        .armor = 4,
        .range = 10. * TILE_DIM,
        .speed = 0,
        .armor_type = 0,
        .logic_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_LIGHTNING_TOWER) = {
        .attack_speed = 0.5,
        .damage = 50.,
        .health = 600,
        .armor = 4,
        .range = 8. * TILE_DIM,
        .speed = 0,
        .armor_type = 0,
        .logic_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_PUSH_TOWER) = {
        .attack_speed = 0.3,
        .damage = 10.,
        .health = 500,
        .armor = 0,
        .range = 10 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
        .logic_type = 1,
    };
    agents::g_agent_bases.at(AGENT_TYPE_GUN_UNIT) = {
        .attack_speed = 2.0,
        .damage = 15.,
        .health = 500,
        .armor = 0,
        .range = 6 * TILE_DIM,
        .speed = TILE_DIM * 3,
        .armor_type = 0,
        .logic_type = 1,
    };
    agents::g_agent_bases.at(AGENT_TYPE_LASER_UNIT) = {
        .attack_speed = 0.5,
        .damage = 100.,
        .health = 500,
        .armor = 0,
        .range = 10 * TILE_DIM,
        .speed = TILE_DIM * 3,
        .armor_type = 0,
        .logic_type = 1,
    };
    agents::g_agent_bases.at(AGENT_TYPE_SPAWNER_TOWER) = {
        .attack_speed = 0.0,
        .damage = 0.,
        .health = 5000,
        .armor = 0,
        .range = 0 * TILE_DIM,
        .speed = 0.,
        .armor_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_EXPLODER_ENEMY) = {
        .attack_speed = 0.5,
        .damage = 50.,
        .health = 200,
        .armor = 0,
        .range = 5.5 * TILE_DIM,
        .speed = TILE_DIM * 2,
        .radius = TILE_DIM * 0.1,
        .armor_type = ARMOR_TYPE_CIRCLE,
        .logic_type = 0,
    };
    agents::g_agent_bases.at(AGENT_TYPE_RUNNER_ENEMY) = {
        .attack_speed = 1.0,
        .damage = 30.,
        .health = 100,
        .armor = 0,
        .range = 6.0 * TILE_DIM,
        .speed = TILE_DIM * 3,
        .radius = TILE_DIM * 0.15,
        .inv_mass = 2.,
        .armor_type = ARMOR_TYPE_TRIANGLE,
        .logic_type = 1,
    };
    agents::g_agent_bases.at(AGENT_TYPE_BOSS_ENEMY) = {
        .attack_speed = 0.2,
        .damage = 50.,
        .health = 2000,
        .armor = 0,
        .range = 5.0 * TILE_DIM,
        .speed = TILE_DIM * 1.5,
        .radius = TILE_DIM * 0.40,
        .inv_mass = 0.,
        .armor_type = ARMOR_TYPE_SHIELD,
        .logic_type = 1,
    };
}

void Game::initializeLayers()
{
    //! init particle systems
    GPUParticleUpdateData gpu_data;
    gpu_data.sprite_id = m_assets.atlases.getSpriteAtlasIndex(spriteId("fire_01"));
    gpu_data.angle_vel = 10.f;
    gpu_data.final_size_factor = {0.5, 1.0};
    gpu_data.alpha_change_speed1 = -1.0;
    gpu_data.type = ParticleType::RoundedRect;
    uint32_t fire_owner_id = m_assets.particles.addOwner(gpu_data, "Fire");
    gpu_data.sprite_id = m_assets.atlases.getSpriteAtlasIndex(spriteId("circle_01"));
    gpu_data.angle_vel = 0.;
    gpu_data.slow_factor = 2.5;
    m_assets.particles.addOwner(gpu_data, "Blood");
    gpu_data.angle_vel = 0.;
    gpu_data.slow_factor = 0.0;
    gpu_data.final_size_factor = {0.0, 1.0};
    gpu_data.alpha_change_speed1 = -1.0;
    gpu_data.alpha_change_speed2 = -1.0;
    gpu_data.type = ParticleType::RoundedRect;
    m_assets.particles.addOwner(gpu_data, "Blob");
    particles::setOwners(m_assets.particles);

    auto width = m_window.getTargetSize().x;
    auto height = m_window.getTargetSize().y;

    utils::Vector2u map_size = g_map.map_size;

    std::get<LightSourceSystem>(m_systems).initializeBuffer(render::getLightBuffer());
    m_collision_grid.resize(WORLD_SIZE / 2 * WORLD_SIZE / 2);
    m_collision_grid_size = {WORLD_SIZE / 2, WORLD_SIZE / 2};
    m_collision_grid_dim = TILE_DIM * 2.f;

    m_layers = {};

    TextureOptions bloom_tex_options;
    bloom_tex_options.wrap_x = TexWrapParam::ClampEdge;
    bloom_tex_options.wrap_y = TexWrapParam::ClampEdge;
    // bloom_tex_options.internal_format = TextureFormat::RGBA32F;
    // bloom_tex_options.format = TextureFormat::RGBA;
    bloom_tex_options.internal_format = TextureFormat::R11G11B10F;
    bloom_tex_options.format = TextureFormat::RGB;
    bloom_tex_options.data_type = TextureDataTypes::HalfFloat;
    bloom_tex_options.mag_param = TexMappingParam::Linear;
    bloom_tex_options.min_param = TexMappingParam::Linear;
    bloom_tex_options.mipmap_levels = 0;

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
    unit_layer.m_canvas.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    unit_layer.m_canvas.registerDrawable<AnimatedSpritex>();
    unit_layer.m_canvas.addShader("smoothLine", "general/basictex.vert", "general/smoothLine.frag");
    unit_layer.m_canvas.addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");

    LOGD("width: %d : height: %d", width, height);

    auto &bloom_layer = m_layers.addLayer("Bloom", 7, bloom_tex_options, width / 4, height / 4);
    bloom_layer.m_canvas.m_blend_factors = {BlendFactor::One, BlendFactor::OneMinusSrcAlpha, BlendFactor::One, BlendFactor::OneMinusSrcAlpha};
    bloom_layer.m_canvas.setShadersPath(shaders_directory);
    bloom_layer.m_canvas.registerDrawable<AnimatedSpritex>();
    bloom_layer.m_canvas.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    bloom_layer.m_canvas.addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");
    if (g_game_settings.bloom_on)
    {
        BloomParams bloom_params;
        bloom_params.mip_count = 2;
        bloom_layer.addEffect(std::make_unique<BloomPhysical>(width / 4, height / 4, bloom_tex_options));
    }

    auto &unittop_layer = m_layers.addLayer("UnitTop", 9, text_options, width, height);
    unittop_layer.m_canvas.setShadersPath(shaders_directory);
    unittop_layer.m_canvas.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    unittop_layer.m_canvas.addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");
    unittop_layer.m_canvas.addShader("field", "general/basicinstanced.vert", "effects/field.frag");

    m_window.setShadersPath(shaders_directory);
    //    m_window.addShader("Shiny", "basicinstanced.vert", "shiny.frag");
    m_window.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    m_window.addShader("smoothLine", "general/basictex.vert", "general/smoothLine.frag");
    m_window.addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");

    m_layers.getLayer("Unit")->setBackground({0.f, 0.f, 0.f, 0.f});
    m_layers.getLayer("Bloom")->setBackground({0.f, 0.f, 0.f, 0.f});
    m_layers.getLayer("UnitTop")->setBackground({0.f, 0.f, 0.f, 0.f});
}

void Game::initializeGameListeners()
{
    auto on_message = [this](const MessageEvent &event)
    {
        auto message_visitor = [this](auto &&message)
        {
            using T = std::decay_t<decltype(message)>;
            if constexpr (std::is_same_v<T, KillEntityMessage>)
            {
                m_world.eraseEnqueue(message.id);
            }
        };

        std::visit(message_visitor, event);
    };
    m_message_listener =
        std::make_unique<PostBox<MessageEvent>>(m_game_messenger, on_message);

    auto on_timed_component_destroyed = [this](const ComponentErasedEvent<TimedEventComponent> &event)
    {
        if (m_scheduler.contains(event.data.event_id))
        {
            m_scheduler.cancelEvent(event.data.event_id);
        }
    };
    m_timer_destroyed_listener = std::make_unique<PostBox<ComponentErasedEvent<TimedEventComponent>>>(m_game_messenger, on_timed_component_destroyed);

    auto initialize_system = [this](auto &...system)
    {
        ((system.initialize(m_game_messenger)), ...);
    };
    std::apply(initialize_system, m_systems);
}

void Game::restartGame()
{
    agents::resetStats();
    m_tower_stats.fill(TowerStats{0u, 0u});
    Vec2 win_size = m_window.getTargetSize();

    bridge::notifySyncPlayer();
    bridge::notifySyncSettings();

    m_time = 0.f;
    m_camera3d.setViewport(m_window.getTargetSize().x, m_window.getTargetSize().y);
    m_camera3d.target = {g_map.center().x, g_map.center().y, 0.f};
    m_camera.setSize({4, m_window.getTarget().getAspect() * 4});
    m_camera.setPostition(g_map.center());
    m_player.updateFromLevels(g_player_state);

    m_event_listeners.clear();
    initializeUI();
}

void Game::handleEvent(const SDL_Event &event)
{
    if (m_ui.handleEvent(event))
    {
        return;
    }

    SDL_CaptureMouse(SDL_bool::SDL_FALSE);
    if (devui::handleEvent(event))
    {
        return;
    }

    auto mouse_position = getMousePos();
    utils::Vector2f window_size = {m_window.getTargetSize().x, m_window.getTargetSize().y};
    Vec2 mouse_pos_ui = {m_window.getMouseInScreen().x,
                         m_window.getTargetSize().y - m_window.getMouseInScreen().y};

    if (event.type == SDL_WINDOWEVENT)
    {
        onWindowEvent(event.window);
    }
    if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP)
    {
        onMouseButtonEvent(event.button);
    }
    if (event.type == SDL_MOUSEWHEEL)
    {
        onMouseWheelEvent(event.wheel);
    }
    if (event.type == SDL_MOUSEMOTION)
    {
        onMouseMotionEvent(event.motion);
    }
    if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)
    {
        onKeyboardEvent(event.key);
    }
}

void Game::onMouseButtonEvent(const SDL_MouseButtonEvent &button)
{
    Vec2 mouse_pos = getMousePos();

    if (button.type == SDL_MOUSEBUTTONDOWN && button.button == SDL_BUTTON_RIGHT)
    {
        if (m_is_building)
        {
            m_is_building = false;
        }
        if (m_control_state == ControlState::Playing)
        {
            setFocusToSelectedBuildings(mouse_pos);
            findSelectionPath(mouse_pos);
        }
    }
    if (button.type == SDL_MOUSEBUTTONDOWN && button.button == SDL_BUTTON_LEFT)
    {
        m_player_holds_left = true;

        if (m_is_building)
        {
        }

        if (!m_is_building)
        {
            m_selecting = true;
            m_selection_pivot = mouse_pos;
            m_selected_buildings.clear();
            m_selection.clear();
            selectBuildingOnClick(mouse_pos);
        }
    }
    if (button.type == SDL_MOUSEBUTTONUP && button.button == SDL_BUTTON_RIGHT)
    {
        m_wave_path = resetAndFindNewPath(mouse_pos, g_map.dim() / 2.f);
        std::deque<Vec2> smooth_path;
        if (!m_wave_path.empty())
        {
            const auto append_distinct = [&smooth_path](const Vec2 &point)
            {
                if (smooth_path.empty() || utils::norm(point - smooth_path.back()) > 1e-6f)
                {
                    smooth_path.push_back(point);
                }
            };

            append_distinct(m_wave_path.front());
            for (std::size_t i = 1; i + 1 < m_wave_path.size(); ++i)
            {
                const Vec2 previous = m_wave_path[i - 1];
                const Vec2 current = m_wave_path[i];
                const Vec2 next = m_wave_path[i + 1];
                Vec2 incoming = current - previous;
                Vec2 outgoing = next - current;
                const float incoming_length = utils::norm(incoming);
                const float outgoing_length = utils::norm(outgoing);
                if (incoming_length <= 1e-6f || outgoing_length <= 1e-6f)
                {
                    continue;
                }

                incoming /= incoming_length;
                outgoing /= outgoing_length;
                const float cross = incoming.x * outgoing.y - incoming.y * outgoing.x;
                const float dot = incoming.x * outgoing.x + incoming.y * outgoing.y;
                const float turn_angle = std::atan2(std::abs(cross), dot);
                if (turn_angle < 1e-3f)
                {
                    append_distinct(current);
                    continue;
                }

                const float max_trim = std::min(TILE_DIM * 0.45f,
                                                std::min(incoming_length, outgoing_length) * 0.25f);
                const float trim = max_trim * std::clamp(turn_angle / (std::numbers::pi_v<float> / 2.f),
                                                         0.f,
                                                         1.f);
                append_distinct(current - incoming * trim);
                append_distinct(current + outgoing * trim);
            }
            append_distinct(m_wave_path.back());
        }
        m_wave_path_spline = makeSplineDrawable(smooth_path, TILE_DIM / 8.f, Color{0, 1, 1, 1}, 8);
    }
    if (button.type == SDL_MOUSEBUTTONUP && button.button == SDL_BUTTON_LEFT)
    {
        m_player_holds_left = false;

        if (m_selecting)
        {
            finishSelection(mouse_pos);
            m_selecting = false;
        }
    }
}
void Game::onMouseWheelEvent(const SDL_MouseWheelEvent &wheel)
{
    float aspect = m_window.getTarget().getAspect();
    Vec2 max_camera_size = {g_map.map_size.x * TILE_DIM, aspect * g_map.map_size.x * TILE_DIM};
    Vec2 min_camera_size = {32 * TILE_DIM, aspect * 32 * TILE_DIM};
    if (wheel.y > 0)
    {
        m_camera.zoom(0.9f);
        m_camera3d.zoom(-1.f);
        Vec2 size = m_camera.getView().getSize();
        // m_camera.setSize({std::max(min_camera_size.x, size.x), std::max(min_camera_size.y, size.y)});
    }
    else if (wheel.y < 0)
    {
        m_camera.zoom(1. / 0.9f);
        m_camera3d.zoom(1.f);
        Vec2 size = m_camera.getView().getSize();
        // m_camera.setSize({std::min(max_camera_size.x, size.x), std::min(max_camera_size.y, size.y)});
    }
}

void Game::onMouseMotionEvent(const SDL_MouseMotionEvent &motion)
{
}

Vec2 Game::getMousePos() const
{
    if (m_is_2d)
    {
        return m_window.getMouseInWorld();
    }
    Vec2 mouse_screen_pos = m_window.getMouseInScreen();
    std::optional<glm::vec3> mouse_ground = m_camera3d.groundHit(mouse_screen_pos.x, mouse_screen_pos.y);
    if (!mouse_ground.has_value())
    {
        return {g_map.center()};
    }
    auto mouse_ground_value = mouse_ground.value();
    return {mouse_ground_value.x, mouse_ground_value.y};
}

void Game::onKeyboardEvent(const SDL_KeyboardEvent &key)
{
    s_key_pushed[key.keysym.scancode] = (key.type == SDL_KEYDOWN);

    Vec2 mouse_pos = getMousePos();
    auto key_sym = key.keysym.sym;
    bool key_down = key.type == SDL_KEYDOWN;
    bool key_up = key.type == SDL_KEYUP;

    if (key_sym == SDLK_LSHIFT)
    {
        m_player_holds_left_shift = key_down;
    }

    if (key_sym == SDLK_UP)
    {
        m_up_move = key_down ? 1 : 0;
    }
    if (key_sym == SDLK_DOWN)
    {
        m_down_move = key_down ? 1 : 0;
    }
    if (key_sym == SDLK_RIGHT)
    {
        m_right_move = key_down ? 1 : 0;
    }
    if (key_sym == SDLK_LEFT)
    {
        m_left_move = key_down ? 1 : 0;
    }
    if (key_sym == SDLK_m)
    {
        pathfinding::constructPath(mouse_pos, 0);
    }
    if (key_sym == SDLK_q)
    {
        if (!key_down)
        {
            float angle = -M_PI / 4.f;
            float push_force = 50 * TILE_DIM;
            RadialAreaEffect effect;
            effect.pos = mouse_pos;
            setRadius(effect, 4.f * TILE_DIM);
            setMaxRadius(effect, 4.f * TILE_DIM);
            setRadiusSpeed(effect, 0.f);
            setAngle(effect, angle);
            setAngleSpeed(effect, 0.f);
            setMinAngle(effect, -M_PI);
            setMaxAngle(effect, M_PI);
            setAngleSpread(effect, M_PI);
            setLifetime(effect, 0.5f);
            setStatus(effect, 0u);
            effect.owner_agent_id = NULL_AGENT_ID;
            setInstantDamage(effect.applier, 20.f);
            setDamage(effect.applier, 10.f);
            setTeamId(effect.applier, 0);
            setType(effect.applier, RADIAL_FORCE_FIELD_AREA_EFFECT_TYPE);
            setDuration(effect.applier, 3.5f);
            setStatusValue1(effect.applier, 5.);
            setStatusValue2(effect.applier, 0.);
            effect.applier.applier_agent_id = NULL_AGENT_ID;
            agents::insertRadialAreaEffect(effect);
        }
        m_player.m_strafing_left = key_down;
    }
    if (key_sym == SDLK_e)
    {
        if (key_up)
        {
            m_application_messenger.send(StateChangeEvent{EditSaveStateEvent{m_savefile_path}});
        }
    }

    if (key.type == SDL_KEYDOWN)
    {
        if (key_sym == SDLK_ESCAPE)
        {
            m_application_messenger.send(StateChangeEvent{PauseStateEvent{}});
            m_is_building = false;
            if (m_control_state == ControlState::Paused)
            {
                m_control_state = ControlState::Playing;
            }
        }
        if (key_sym == SDLK_s)
        {
            std::span units = agents::g_units.units;
            std::span units_gpu = agents::g_units.gpu;
            for (AgentId cpu_id : m_selection)
            {
                units[cpu_id].motion_state = UnitMotionState::Standing;
                unsetStatusBit(units_gpu[cpu_id].status, UNIT_MOVING_STATUS_BIT_OFFSET);
            }
            for (AgentId cpu_id : m_selected_buildings)
            {
                agents::g_units.gpu[cpu_id].status &= (~(1u << FOCUSED_UNIT_STATUS_BIT_OFFSET));
            }
        }
        if (key_sym == SDLK_SPACE)
        {
            // if (!m_shooting_hook)
            // {
            //     m_shooting_hook = true;
            //     m_hook_vel = (mouse_pos - m_player.pos);
            //     m_hook_vel *= m_hook_speed / utils::norm(m_hook_vel);
            //     m_hook_pos = m_player.pos;
            //     m_hook_target = m_hook_pos + m_hook_vel / m_hook_speed * m_hook_range;
            //     RayCastResultTile cast = rayCastMap(g_map, m_hook_pos, m_hook_vel, m_hook_range);
            //     m_hook_hit = cast.tile != TileType::None;
            //     if (cast.tile != TileType::None)
            //     {
            //         m_hook_target = cast.pos;
            //     }
            //     m_hook_max_travel_time = utils::dist(m_hook_target, m_hook_pos) / m_hook_speed;
            //     m_hook_travel_time = 0.f;
            // }
        }
        if (key_sym == SDLK_1)
        {
            m_player_shooting = true;
            m_player_mining = false;
        }
        if (key_sym == SDLK_2)
        {
            m_player_shooting = false;
            m_player_mining = true;
        }
        if (key_sym == SDLK_i)
        {
            createBorders();
        }
        if (key_sym == SDLK_b)
        {
            m_is_building = true;
        }
        if (key_sym == SDLK_c)
        {
        }
    }
    if (key.type == SDL_KEYUP)
    {
        if (key_sym == SDLK_f)
        {
            m_show_flowfield = !m_show_flowfield;
        }
        if (key_sym == SDLK_u)
        {
            createUnit(mouse_pos, m_selected_unit_type, false);
        }
        if (key_sym == SDLK_SPACE)
        {
            if (m_control_state != ControlState::Paused)
            {
                m_prev_control_state = m_control_state;
                m_control_state = ControlState::Paused;
            }
            else if (m_control_state == ControlState::Paused)
            {
                m_control_state = m_prev_control_state;
            }
        }
        if (key_sym == SDLK_c)
        {
            pathfinding::clearFlowfieldTargets(m_drawn_flowfield_id);
        }
        if (key_sym == SDLK_b)
        {
        }
        if (key_sym == SDLK_d)
        {
            agents::eraseUnits(m_selected_buildings);
            m_selected_buildings.clear();
            agents::eraseUnits(m_selection);
            m_selection.clear();
        }
        if (key_sym == SDLK_g)
        {
        }
        if (key_sym == SDLK_l)
        {
            std::filesystem::path upgrades_file_path = std::filesystem::path{RESOURCES_DIR} / "../WorldState/upgrades.json";
            g_upgrades = loadUpgrades(upgrades_file_path);
            agents::setUpgrades(g_upgrades);
        }
        if (key_sym == SDLK_p)
        {
            agents::killAllEnemies();
        }
        if (key_sym == SDLK_r && (key.keysym.mod & SDL_Keymod::KMOD_CTRL))
        {
            m_assets.shaders.refresh();
            agents::recompileShaders();
            render::recompileShaders();
            pathfinding::recompileShaders();
            particles::recompileShaders();
        }
        if (key_sym == SDLK_k)
        {
            spawnEnemies(mouse_pos);
        }
    }
}

void Game::onWindowEvent(const SDL_WindowEvent &window)
{

    if (window.event == SDL_WINDOWEVENT_RESIZED ||
        window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
    {
        int new_width = window.data1;
        int new_height = window.data2;
        float new_aspect = (float)(new_height) / (float)new_width;
        LOGD("Changed window size in game event size: %d : %d", new_width, new_height);

        //! check orientation mode and resize camera accordingly
        m_layers.resize(g_game_settings.resolution_scale * new_width,
                        g_game_settings.resolution_scale * new_height);
        m_camera.setSize({4, new_aspect * 4});
        positionUI();
    }
}

static TimeType s_last_tic;
static double s_frame_time = 0.;
static double s_update_time = 0.;
static double s_draw_time = 0.;
static int s_frame_id = 0;
static double s_collisions_time = 0.;
static double s_max_frame_time = 0.;

void Game::moveCamera(float dt)
{
    if (m_is_2d)
    {
        view_proj = getMatrix(m_camera.getView());
    }
    else
    {
        view_proj = m_camera3d.viewProj();
    }
    //! move camera
    utils::Vector2i mouse_screen_pos = m_window.getMouseInScreen();
    SDL_Window *window = SDL_GetMouseFocus();
    if (window)
    {
        //! if window is focused we can move the camera
        Vec2 old_cam_pos = m_camera.getPostition();
        Vec2 cam_scale = m_camera.getView().getScale();
        Vec2 camera_displacement = {m_camera.getView().getSize().x / (TILE_DIM * 10.f) * (10.f * TILE_DIM) * dt,
                                    m_camera.getView().getSize().y / (TILE_DIM * 10.f) * (10.f * TILE_DIM) * dt};
        Vec2 new_pos = old_cam_pos;
        if (mouse_screen_pos.x <= 5 || m_left_move)
        {
            new_pos = old_cam_pos + Vec2{-camera_displacement.x, 0.f};
        }
        if (mouse_screen_pos.x >= m_window.getTargetSize().x - 5 || m_right_move)
        {
            new_pos = old_cam_pos + Vec2{+camera_displacement.x, 0.f};
        }
        if (mouse_screen_pos.y <= 5 || m_up_move)
        {
            new_pos = old_cam_pos + Vec2{0.f, +camera_displacement.y};
        }
        if (mouse_screen_pos.y >= m_window.getTargetSize().y - 5 || m_down_move)
        {
            new_pos = old_cam_pos + Vec2{0.f, -camera_displacement.y};
        }
        utils::Vector2f camera_min_pos = cam_scale - 10. * Vec2{TILE_DIM};
        utils::Vector2f camera_max_pos = g_map.dim() - cam_scale + 10. * Vec2{TILE_DIM};
        m_camera.setPostition(new_pos);
    }
    m_camera3d.target = glm::vec3{m_camera.getPostition().x, m_camera.getPostition().y, 0.};

    // UnitCPU &player = agents::g_units.units.at(m_player_unit_id);
    // Vec2 vel = {0.f};
    // float speed = m_player_data.speed;
    // if (m_left_move)
    // {
    //     vel += Vec2{-speed, 0.f};
    // }
    // if (m_right_move)
    // {
    //     vel += Vec2{+speed, 0.f};
    // }
    // if (m_up_move)
    // {
    //     vel += Vec2{0.f, +speed};
    // }
    // if (m_down_move)
    // {
    //     vel += Vec2{0.f, -speed};
    // }
    // if (utils::norm(vel) > 0.)
    // {
    //     vel *= speed / utils::norm(vel);
    // }
    // collideWithMap(g_map, player.pos, vel, player.radius);
    // player.pos += vel * dt;
    // vel = {0.f};
    // m_camera.setPostition(player.pos);
}

void Game::update(float dt)
{
    dt *= (float)m_game_speed;

    Vec2 mouse_pos = getMousePos();
    moveCamera(dt);

    ShapeCompressed shape;
    setType(shape, CROSS_SHAPE_TYPE);
    setCornerRadius(shape, 0.0);
    setPos(shape, Vec2{0.0, 0.0});
    setScale(shape, Vec2{0.8, 0.4});
    setAngle(shape, 0.);
    m_test_anim.anim_t = (mouse_pos.x - (m_camera.getView().getCenter().x - m_camera.getView().getScale().x)) / m_camera.getView().getSize().x;
    m_test_anim.pos = {mouse_pos};
    m_test_anim.scale = {3 * TILE_DIM};
    m_test_anim.angle = 0.f;
    m_test_anim.color = Color{0., 0., 0., 1.};
    m_test_anim.outline_color = Color{1.};
    setOutlineWidth(m_test_anim, m_test_anim.scale.x * 0.1);
    setSmoothWidth(m_test_anim, m_test_anim.scale.x * 0.05);
    m_test_anim.shape1 = shape;
    setType(shape, BLOB_SHAPE_TYPE);
    setScale(shape, Vec2{0.8, 0.8});
    setCornerRadius(shape, 0.5);
    m_test_anim.shape2 = shape;

    dt *= m_time_slow_factor * g_game_settings.speed;
    m_dt = dt;

    if (s_key_pushed[SDL_SCANCODE_T])
    {
        bool shift_held = s_key_pushed[SDL_SCANCODE_LSHIFT];
        if (shift_held)
        {
            pathfinding::eraseFlowfieldTarget(tileCoordAt(mouse_pos), m_drawn_flowfield_id);
        }
        else
        {
            pathfinding::insertFlowfieldTarget(tileCoordAt(mouse_pos), m_drawn_flowfield_id);
        }
    }

    updateBuildingTiles(dt);

    if (m_is_building && m_player_holds_left)
    {
        BuildCommandResult build_result = buildBuilding(mouse_pos, m_selected_building_type);
        if (build_result.status == BuildStatus::Success)
        {
        }
    }
    if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_N])
    {
    }
    else if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_H])
    {
        createBuilding(mouse_pos, 1);
    }

    if (m_control_state == ControlState::Paused)
    {
        agents::preUpdate(dt, mouse_pos);
        agents::update(0.f, mouse_pos);
        agents::postUpdate(dt, mouse_pos);
        updateAgents(0.);
        // updatePickups(0.);
        return;
    }
    updateAgents(dt);
    updatePickups(dt);

    // m_shoot_timer += dt;
    // UnitCPU &player = agents::g_units.units.at(m_player_unit_id);
    // Vec2 dir = player.orient;
    // player.orient = (mouse_pos - player.pos) / (utils::dist(mouse_pos, player.pos) + 0.0000001);
    // if (m_player_holds_left && m_shoot_timer > 0.2f)
    // {
    //     m_shoot_timer = 0.f;
    //     ProjectileGPU proj;
    //     proj.pos = player.pos;
    //     proj.vel = player.orient * TILE_DIM * 20.f;
    //     proj.damage = 20.f;
    //     proj.type = BASIC_PROJECTILE_TYPE;
    //     proj.status |= (1u << COLLIDES_WITH_AGENTS_PROJECTILE_STATUS_BIT);
    //     proj.radius = TILE_DIM * 0.1;
    //     proj.team_id = 0;
    //     proj.lifetime = 2.f;
    //     setHitPoints(proj, 1);
    //     setPushForce(proj, 10.);
    //     agents::insertProjectiles({proj});
    // }

    m_window.m_view = m_camera.getView();
    glm::mat3 world = glm::mat3(1);
    world = glm::translate(world, glm::vec2{mouse_pos.x, mouse_pos.y});
    world = glm::rotate(world, 0.f);
    world = glm::scale(world, glm::vec2(TILE_DIM, TILE_DIM));

    TimeType tic = utils::timeNow();
    s_frame_time = getDt(tic, s_last_tic);
    s_last_tic = tic;

    m_camera.update(dt);
    m_world.update(dt);
    m_world.checkEntities();
    //! preupdate
    m_collision_system.preUpdate(dt, m_world.getEntities());
    m_world.checkEntities();
    auto preupdate_system = [dt, this](auto &...system)
    {
        // ((system.preUpdateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())), ...);
        auto update = [dt, this](auto &system)
        {
            system.preUpdateI(dt, m_world.getEntities(),
                              m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>());
            m_world.checkEntities();
        };
        (update(system), ...);
    };
    std::apply(preupdate_system, m_systems);

    m_particles_manager.preUpdate(dt, m_world.getEntities());

    //! update
    m_collision_system.update(dt, m_world.getEntities());
    m_world.checkEntities();
    auto update_system = [dt, this](auto &...system)
    {
        auto update = [dt, this](auto &system)
        {
            system.updateI(dt, m_world.getEntities(),
                           m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>());
            m_world.checkEntities();
        };
        (update(system), ...);
    };
    std::apply(update_system, m_systems);

    {

        // TimingsBlock block{g_timings, "Update Particles"};
        m_particles_manager.update(dt, m_world.getEntities());
    }

    agents::preUpdate(dt, mouse_pos);
    agents::update(dt, mouse_pos);
    agents::postUpdate(dt, mouse_pos);

    static bool first = true;
    if (first || m_continous_flowfield_update)
    {
        TimingsBlock block{g_timings, "Pathfinding"};
        pathfinding::update();
        first = false;
    }
    SoundSystem::setMaxDistance(m_camera.getView().getScale().y * 2.f);

    auto on_unit_erased = [&](AgentId id)
    {
        auto it = std::find(begin(m_selection), end(m_selection), id);
        if (it != end(m_selection))
        {
            m_selection.erase(it);
        }
        it = std::find(begin(m_selected_buildings), end(m_selected_buildings), id);
        if (it != end(m_selected_buildings))
        {
            m_selected_buildings.erase(it);
        }
        if (agents::g_units.buildings.at(id).type == (uint32_t)BuildingType::Spawner)
        {
            auto &building = agents::g_units.buildings.at(id);
            constexpr int SPAWNER_DEATH_BOUNTY = 1000;
            m_money += SPAWNER_DEATH_BOUNTY;
            FlyingText float_text;
            float_text.text = Text{m_assets.fonts.at("MoonhouseTiny").get(), "+" + std::to_string(SPAWNER_DEATH_BOUNTY)};
            float_text.icon = m_assets.atlases.getSpriteDrawable("CoinGold");
            float_text.icon.scale = TILE_DIM * 0.2f;
            float height = 2. * float_text.icon.scale.y;
            float height_text = float_text.text.getBoundingBox().height;
            float_text.text.setScale(Vec2{height / height_text, height / height_text});
            float_text.pos = cornerPos(building.grid_pos) + TILE_DIM * Vec2{building.grid_size / 2.f};
            m_flying_texts.insert(float_text);
        }

        agents::g_units.buildings.at(id).type = (uint32_t)BuildingType::Count;
        UnitCPU unit = agents::g_units.units.at(id);
        if (unit.nav_goal_id != NULL_NAV_GOAL)
        {
            m_nav_jobs.at(unit.nav_goal_id).eraseUnitId(id);
            unit.nav_goal_id = NULL_NAV_GOAL;
        }
    };
    auto on_swarm_enemy_death = [this](EnemyType type, Vec2 pos, AgentId killer_cpu_id)
    {
        Vec2 view_center = m_camera.getView().getCenter();

        std::string sound_id = utils::randomValue(std::vector<std::string>{"Thump2", "Thump3"});
        SoundSystem::play(sound_id, utils::dist(pos, view_center));

        switch ((uint32_t)type)
        {
        case AGENT_TYPE_EXPLODER_ENEMY:
            m_money += 1;
            if (utils::randi(0, 10) == 0)
            {
                Pickup coin;
                coin.value = 2;
                coin.type = PickupType::Coin;
                // insertPickup(pos, {0.}, TILE_DIM * 0.1f, coin);
            }
            break;
        case AGENT_TYPE_RUNNER_ENEMY:
            // m_money += 3;
            m_money += 2;
            break;
        default:
            break;
        }

        auto type_index = (BuildingType)agents::g_units.buildings.at(killer_cpu_id).type;
        if (type_index != BuildingType::Count)
        {
            m_tower_stats.at(type_index).kill_count++;
        }
    };
    agents::parseEvents(m_world, m_camera.getView().getCenter(), on_unit_erased, on_swarm_enemy_death);

    //! post update
    auto postupdate_system = [dt, this](auto &...system)
    {
        ((system.postUpdateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())), ...);
    };
    std::apply(postupdate_system, m_systems);
    m_collision_system.postUpdate(dt, m_world.getEntities());
    m_particles_manager.postUpdate(dt, m_world.getEntities());
    m_world.postUpdate(dt);
    m_world.checkEntities();

    m_scheduler.update(dt);
    m_game_messenger.distributeMessages();
    m_world.checkEntities();

    m_world.insertQueuedEntities();
    m_world.eraseQueuedEntities();
    m_world.checkEntities();

    m_time += dt;
    m_ui.applyLayout(dt);

    s_update_time = utils::getDt(utils::timeNow(), tic);
}

static Vec2 projectToView(Vec2 pos, const View &view, float padding)
{
    Vec2 projected_pos = pos;
    if (view.contains(projected_pos))
    {
        return projected_pos;
    }
    Vec2 view_center = view.getCenter();
    Vec2 view_scale = view.getScale() - Vec2{padding / 2.f};

    projected_pos.x = std::clamp(pos.x, view_center.x - view_scale.x, view_center.x + view_scale.x);
    projected_pos.y = std::clamp(pos.y, view_center.y - view_scale.y, view_center.y + view_scale.y);

    return projected_pos;
};
void Game::draw(Renderer &window)
{
    g_timings.begin("Draw");

    auto tic = utils::timeNow();
    auto old_view = m_camera.getView();
    m_window.m_view = m_camera.getView();
    m_window.m_view = m_window.getDefaultView();
    if (m_draw_background)
    {
        Sprite m_bg_sprite = m_assets.atlases.getSprite("Space");
        m_bg_sprite.m_color = {150, 150, 150, 255};
        Vec2 cam_center = m_camera.getView().getCenter();
        Vec2 cam_size = m_camera.getView().getSize();
        m_bg_sprite.setPosition(m_window.getTargetSize() / 2.f);
        m_bg_sprite.setScale(m_window.getTargetSize() / 2.f);

        Vec2 rect_size = m_background_size_factor * cam_size;
        Vec2 rect_pos = m_background_size_factor * Vec2{(cam_center.x - cam_size.x / 2.f),
                                                        -(cam_center.y + cam_size.y / 2.f)};
        m_bg_sprite.m_tex_rect = {rect_pos.x, rect_pos.y, rect_size.x, rect_size.y};
        m_background_rect_pos = rect_pos;
        m_background_rect_size = {m_bg_sprite.m_tex_size.x, m_bg_sprite.m_tex_size.y};

        // window.drawSprite(m_bg_sprite);
        // window.drawAll();
    }

    m_window.m_view = m_camera.getView();
    m_layers.clearAllLayers();
    m_layers.setView(m_camera.getView());

    Vec2 camera_size = m_camera.getView().getSize();
    float r = glm::length(glm::vec2(camera_size.x, camera_size.y)) + m_max_caster_height;
    float dist = m_light_dist_factor * r;
    glm::vec3 light_target = glm::vec3(g_map.center().x, g_map.center().y, 0.f);
    m_light_pos = light_target - glm::normalize(m_light_dir) * dist;
    glm::mat4 light_proj = glm::ortho(-r, r, -r, r, 0.f, 2.1f * dist);
    glm::mat4 light_view = glm::lookAt(m_light_pos, light_target, glm::vec3(0.f, 0.f, 1.f));
    glm::mat4 light_vp = light_proj * light_view;
    {
        TimingsBlock block{g_timings, "Draw Shadows"};
        // render::renderMapShadow(g_map, m_window, m_assets, light_vp);
    }

    {
        TimingsBlock block{g_timings, "Draw Map"};
        render::renderMap(g_map,
                          Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x, m_camera.getPostition().y - m_camera.getView().getScale().y, m_camera.getView().getSize().x, m_camera.getView().getSize().y},
                          m_window,
                          m_assets,
                          view_proj,
                          light_vp);
        render::drawTiles(g_map,
                          Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x, m_camera.getPostition().y - m_camera.getView().getScale().y, m_camera.getView().getSize().x, m_camera.getView().getSize().y},
                          m_window,
                          m_assets,
                          view_proj,
                          light_vp);
    }
    {
        TimingsBlock block{g_timings, "Submit Draw"};
        agents::drawWorld(m_dt);
    }

    auto draw_particles = [this](ParticleEffectData &data)
    {
        data.particles.draw(*data.p_canvas);
    };
    m_particles.forEach(draw_particles);

    Vec2 mouse_pos = getMousePos();
    if (m_is_building && m_selected_building_type != BuildingType::Count)
    {
        TileCoord grid_size = agents::g_buildings_common[(uint32_t)m_selected_building_type].grid_size;
        TileCoord grid_pos = tileCoordAt(mouse_pos);

        BlurredRect rect;
        rect.scale = {TILE_DIM / 2.f};
        for (uint32_t tile_id : m_buildable_tile_list)
        {
            TileCoord buildable_tile_coord = g_map.tileCoord(tile_id);
            rect.pos = Vec2{buildable_tile_coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
            rect.fill_color = Color{0, 0.4, 0, 0.2};
            m_window.drawBatched(rect);
        }

        for (uint32_t diy = 0; diy < grid_size.y; ++diy)
        {
            for (uint32_t dix = 0; dix < grid_size.x; ++dix)
            {
                TileCoord coord = grid_pos + TileCoord{dix, diy};
                rect.pos = Vec2{coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};

                rect.fill_color = tileIsBuildable(coord) ? Color{0, 0.7, 0, 0.5} : Color{0.5, 0, 0., 0.5};
                // rect.fill_color = tileIsBlocked(coord) ? Color{0.8, 0, 0., 0.5} : rect.fill_color;

                m_window.drawBatched(rect);
            }
        }
    }

    //! draw selection
    if (m_selecting)
    {
        BlurredRect rect;
        rect.pos = (m_selection_pivot + mouse_pos) / 2.f;
        rect.scale = 0.5f * utils::Vector2f{std::abs(m_selection_pivot.x - mouse_pos.x), std::abs(m_selection_pivot.y - mouse_pos.y)};
        rect.fill_color = Color{0, 0.5, 0.1, 0.4};
        rect.outline_color = Color{0, 0.8, 0.3, 0.9};
        rect.outline_width = TILE_DIM / 20.f;
        rect.depth = std::numeric_limits<float>::infinity();
        rect.corner_radius = 0.05;
        m_layers.getCanvas("UnitTop").drawBatched(rect);
    }

    m_window.m_blend_factors = {BlendFactor::One, BlendFactor::OneMinusSrcAlpha};
    agents::setView(view_proj);
    {
        TimingsBlock block{g_timings, "Draw Sim"};
        agents::draw(m_window, m_layers, m_assets, view_proj);
        agents::drawSelection(m_selection, m_window, view_proj);

        // agents::insertShapeAnimation(m_test_anim);
        agents::drawAnimatedShapes(view_proj);
    }

    drawPlayerUI();

    // if (s_code_blocks.at("Draw Lights").active)
    {
        agents::drawLights(view_proj);
    }

    {
        TimingsBlock block{g_timings, "Draw Particles"};
        m_particles_manager.draw(m_window, m_assets, view_proj);
    }

    {
        TimingsBlock block{g_timings, "Draw Bloom"};

        m_layers.getCanvas("Bloom").getTarget().bind();
        // m_window.getTarget().bind();
        BlendParams bp = {
            .src_factor = BlendFactor::One,
            .dst_factor = BlendFactor::One,
            .src_alpha = BlendFactor::One,
            .dst_alpha = BlendFactor::One,
        };
        setBlendParams(bp);
        if (s_border_vertices_vao.getHandle() != 0)
        {
            m_assets.shaders.getShader(ShaderId::Border).setUniform("u_thickness", m_border_width_shader);
            m_assets.shaders.getShader(ShaderId::Border).setUniform("u_antialias", m_border_smooth_width);
            m_assets.shaders.getShader(ShaderId::Border).setUniform("u_y_tex_max", m_border_half_width);
            m_assets.shaders.getShader(ShaderId::Border).setUniform("u_color", m_border_color1);
            m_assets.shaders.getShader(ShaderId::Border).setUniform("u_center_color", m_border_color2);
            m_assets.shaders.getShader(ShaderId::Border).setUniform("u_view_projection", view_proj);
            m_assets.shaders.getShader(ShaderId::Border).use();
            s_border_vertices_vao.bind();
            glDrawArrays(GL_TRIANGLES, 0, s_border_vertices_vbo.size() / sizeof(Vertex));
        }
        m_layers.drawInto(m_window, view_proj);
    }

    if (m_show_flowfield)
    {
        pathfinding::draw(m_window, view_proj, m_drawn_flowfield_id);
        m_window.drawAll(view_proj);
    }
    // if (m_show_paths)
    // {
    //     for (std::size_t i = 1; i < m_path.size(); ++i)
    //     {
    //         // m_window.drawLineBatched(m_path.at(i), m_path.at(i - 1), TILE_DIM / 15.f, Color{0, 1, 1, 0.6});
    //         // m_window.drawCricleBatched(m_path.at(i), TILE_DIM / 8.f, Color{0, 1, 1, 0.6});
    //     }
    // }

    // render::s_light_properties.hardness = m_day_cycle.getHardness(m_time);
    // render::s_light_properties.ambient_light = m_day_cycle.getColor(m_time);
    {
        TimingsBlock block{g_timings, "Draw Lights"};
        if (m_render_lights)
        {
            RectangleSimple r;
            r.setPosition(m_window.m_view.getCenter());
            r.setScale(2.f * m_window.m_view.getScale());
            r.m_color = m_light_mask_color;
            m_window.drawRectangle(r);
            m_window.drawAll();
            render::renderLights(g_map,
                                 m_player.pos,
                                 m_window,
                                 view_proj,
                                 m_assets);
        }
    }
    g_map.changed_chunk_ids.clear();

    // //! draw events
    for (GameplayEvent &event : m_game_data.events)
    {
        if (event.show_icon)
        {
            BlurredRect icon_rect;
            icon_rect.scale = {TILE_DIM * 1.f};
            icon_rect.pos = projectToView(event.icon_position, m_camera.getView(), icon_rect.scale.x * 2.f);
            icon_rect.corner_radius = 0.5f;
            icon_rect.outline_color = Color{1, 0, 0, 1};
            icon_rect.fill_color = Color{1, 0, 1, 0.6};
            icon_rect.outline_width = icon_rect.scale.x / 4.f;

            //! react on mouse clicking -> activate event
            bool mouse_in_event = utils::dist(mouse_pos, event.icon_position) < icon_rect.scale.x;
            if (!event.is_active && mouse_in_event && m_player_holds_left)
            {
                auto run_event_visitor = [this](auto &event_data)
                {
                    using T = std::decay_t<decltype(event_data)>;
                    performEvent(event_data);
                };
                std::visit(run_event_visitor, event.data);
                event.is_active = true;
            }
            //! draw time for non-active events
            if (event.is_active)
            {
                continue;
            }
            m_window.drawBatched(icon_rect);

            uint32_t time_to_go_secs = (uint32_t)((float)event.time_stamp - m_time);
            uint32_t mins = time_to_go_secs / 60u;
            uint32_t secs_digit_1 = (time_to_go_secs % 60u) / 10u;
            uint32_t secs_digit_2 = (time_to_go_secs % 60u) % 10u;
            std::string time_string = {std::to_string(mins) + ":" + std::to_string(secs_digit_1) + std::to_string(secs_digit_2)};
            Text time_text = {m_assets.fonts.at("Moonhouse").get(), time_string};
            Rectf bb = time_text.getBoundingBox();
            time_text.setScale(Vec2{icon_rect.scale.x * 1.7 / bb.width, icon_rect.scale.x * 1.7 / bb.width});
            time_text.centerAround(icon_rect.pos);
            time_text.m_depth = 0.f;
            m_window.drawText2(time_text);
        }
    }
    m_window.drawAll();

    // auto tic_ui = utils::timeNow();
    // // drawUI();
    // m_window.m_view = old_view;

    drawGameUI();

    s_frame_id++;
    if (s_frame_id % 300 == 0)
    {
        s_frame_id = 0;
        s_max_frame_time = s_draw_time;
    }
    s_draw_time = utils::getDt(utils::timeNow(), tic);
    s_max_frame_time = std::max(s_draw_time, s_max_frame_time);

    devui::draw(m_window.getTargetSize(), *this);

    g_timings.end("Draw");
}

void Game::registerSystems()
{
    auto &animation_system = std::get<AnimationSystem>(m_systems);
    auto &atlases = m_assets.atlases;
    animation_system.registerAnimation(atlases.getTexture(TextureId::LongShield),
                                       atlases.getAtlas(TextureId::LongShield),
                                       "LongShield");
}

SplineDrawable Game::makeSplineDrawable(const std::deque<Vec2> &control_points,
                                        float half_width,
                                        Color color,
                                        uint32_t samples_per_segment) const
{
    if (control_points.size() < 2 || half_width <= 0.f || samples_per_segment == 0)
    {
        return {};
    }

    SplineDrawable spline;
    spline.control_points = control_points;
    spline.half_width = half_width;
    spline.color = color;
    spline.samples_per_segment = samples_per_segment;

    std::vector<Vec2> curve_points;
    curve_points.reserve((control_points.size() - 1) * samples_per_segment + 1);
    for (std::size_t segment = 0; segment + 1 < control_points.size(); ++segment)
    {
        const Vec2 p0 = control_points[segment == 0 ? segment : segment - 1];
        const Vec2 p1 = control_points[segment];
        const Vec2 p2 = control_points[segment + 1];
        const Vec2 p3 = control_points[std::min(segment + 2, control_points.size() - 1)];

        for (uint32_t sample = 0; sample < samples_per_segment; ++sample)
        {
            const float t = static_cast<float>(sample) / static_cast<float>(samples_per_segment);
            const float t2 = t * t;
            const float t3 = t2 * t;
            curve_points.push_back(0.5f * ((2.f * p1) +
                                           (-p0 + p2) * t +
                                           (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * t2 +
                                           (-p0 + 3.f * p1 - 3.f * p2 + p3) * t3));
        }
    }
    curve_points.push_back(control_points.back());

    std::vector<Vec2> normals(curve_points.size());
    for (std::size_t i = 0; i < curve_points.size(); ++i)
    {
        Vec2 tangent;
        if (i == 0)
        {
            tangent = curve_points[1] - curve_points[0];
        }
        else if (i + 1 == curve_points.size())
        {
            tangent = curve_points[i] - curve_points[i - 1];
        }
        else
        {
            tangent = curve_points[i + 1] - curve_points[i - 1];
        }

        float tangent_length = utils::norm(tangent);
        if (tangent_length <= 1e-6f)
        {
            tangent = i + 1 < curve_points.size()
                          ? curve_points[i + 1] - curve_points[i]
                          : curve_points[i] - curve_points[i - 1];
            tangent_length = utils::norm(tangent);
        }
        if (tangent_length > 1e-6f)
        {
            tangent /= tangent_length;
            normals[i] = {-tangent.y, tangent.x};
        }
    }

    spline.vertices.reserve((curve_points.size() - 1) * 6);
    float current_length = 0.f;
    for (std::size_t i = 0; i + 1 < curve_points.size(); ++i)
    {
        if (utils::norm(curve_points[i + 1] - curve_points[i]) <= 1e-6f)
        {
            continue;
        }
        float segment_length = utils::dist(curve_points[i + 1], curve_points[i]);

        const Vec2 start_left = curve_points[i] + normals[i] * half_width;
        const Vec2 start_right = curve_points[i] - normals[i] * half_width;
        const Vec2 end_left = curve_points[i + 1] + normals[i + 1] * half_width;
        const Vec2 end_right = curve_points[i + 1] - normals[i + 1] * half_width;
        const Vec2 start_left_uv = Vec2{current_length, -half_width};
        const Vec2 start_right_uv = Vec2{current_length, +half_width};
        const Vec2 end_left_uv = Vec2{current_length + segment_length, -half_width};
        const Vec2 end_right_uv = Vec2{current_length + segment_length, +half_width};

        spline.vertices.insert(spline.vertices.end(), {
                                                          {start_left, start_left_uv, color},
                                                          {start_right, start_right_uv, color},
                                                          {end_left, end_left_uv, color},
                                                          {end_left, end_left_uv, color},
                                                          {start_right, start_right_uv, color},
                                                          {end_right, end_right_uv, color},
                                                      });
        current_length += segment_length;
    }
    return spline;
}

void Game::initSplinesDraw(std::size_t max_vertex_count)
{
    if (max_vertex_count == 0)
    {
        return;
    }

    const std::size_t bytes_size = max_vertex_count * sizeof(SplineVertex);
    s_spline_vertices_vbo.initialize(GlBufferType::VBO, bytes_size);
    if (s_spline_vertices_vao.getHandle() == 0)
    {
        VAOId layout;
        layout.vertex_attirbutes = {makeAttribute<Vec2>(), makeAttribute<Vec2>(), makeAttribute<Color>()};
        layout.vertex_size = sizeof(SplineVertex);
        s_spline_vertices_vao.init(layout, 0, s_spline_vertices_vbo.getHandle());
    }
}

void Game::drawSpline(const SplineDrawable &spline, const glm::mat4 &view_projection)
{
    if (spline.vertices.empty())
    {
        return;
    }

    const std::size_t bytes_size = spline.vertices.size() * sizeof(SplineVertex);
    if (s_spline_vertices_vbo.getHandle() == 0 || bytes_size > s_spline_vertices_vbo.size())
    {
        initSplinesDraw(spline.vertices.size());
    }
    s_spline_vertices_vbo.setData(bytes_size, spline.vertices.data(), 0);

    ShaderProgram &shader = m_assets.shaders.getShader(ShaderId::Spline);
    shader.setUniform("u_view_projection", view_projection);
    shader.setUniform("u_half_width", spline.half_width);
    shader.use();
    s_spline_vertices_vao.bind();
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(spline.vertices.size()));
}

void Game::drawUI()
{
    Vec2 window_size = m_window.getTargetSize();
    float larger_window_size = std::max(window_size.x, window_size.y);
    float smaller_window_size = std::min(window_size.x, window_size.y);

    m_window.m_view = m_window.getDefaultView();

    Text fps("Frame: " + std::to_string(s_frame_time));
    fps.setScale(0.5, 0.5);
    fps.setFont(m_assets.fonts.at("Arial").get());
    fps.m_color = {255, 255, 255, 255};
    fps.m_edge_color = {0, 0, 255, 255};
    fps.setPosition(window_size.x * 1.f / 20.f, window_size.y * 4.f / 5.f);
    float line_height = fps.getFont()->getLineHeight() * 0.6;
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Entity Count: " + std::to_string(agents::g_entity_count));
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Draw Cpu: " + std::to_string(s_draw_time) + " ms");
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Update Cpu: " + std::to_string(s_update_time) + " ms");
    m_window.drawText2(fps);

    m_window.drawAll();
}

void Game::positionUI()
{
}

void Game::initializeUI()
{
    auto [resources_bar, resources_bar_id] = m_ui.addElementToBack2(0);
    resources_bar.layout.direction = ui::LayoutDirection::Row;
    resources_bar.layout.arrangement = ui::Arrangement::Back;
    resources_bar.layout.alignment = ui::Alignment::Center;
    resources_bar.size_strategy_x = ui::ParentWidthRatio{0.4f};
    resources_bar.size_strategy_y = 50.f;
    resources_bar.position = ui::ParentAnchor{ui::AnchorPosition::TopRight};
    resources_bar.padding = {40, 40};

    struct ResourceUIData
    {
        TileType type;
        SpriteDrawable sprite;
    };
    auto draw_resource_amount = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        uint32_t amount = m_money;

        SpriteDrawable icon = m_assets.atlases.getSpriteDrawable("CoinGold");
        float icon_size = el.getContentHeight() * 0.6;
        icon.trans = el.getCenter() - Vec2{el.getContentWidth() / 2.f + icon_size / 2., 0.f};
        icon.scale = Vec2{icon_size / 2.};
        icon.depth = params.depth;
        params.canvas.drawBatched(icon, m_assets.atlases.getTextures("CoinGold"));

        std::string amount_string = std::to_string(amount);
        Text amount_text{m_assets.fonts.begin()->second.get(), amount_string};
        amount_text.setPosition(icon.trans + icon.scale + 10.f);
        amount_text.centerAroundY(el.getCenter().y);
        params.canvas.drawText2(amount_text);
    };

    auto [gold, gold_id] = m_ui.addElementToBack2(resources_bar_id);
    // auto [gold_text, gold_text_id] = m_ui.addElementToBack2(gold_id);
    // auto [gold_icon, gold_icon_id] = m_ui.addElementToBack2(gold_id);
    // gold.size_strategy_x = ui::WrapContent{};
    gold.size_strategy_x = 200.f;
    gold.size_strategy_y = 35.f;
    gold.layout.arrangement = ui::Arrangement::Front;
    gold.layout.margin = {5.f};
    gold.draw = draw_resource_amount;
    // gold_icon.strategy_y = ui::ParentHeightRatio{1.f};
    // gold_icon.strategy_x = ui::ParentHeightRatio{1.f};
    // gold_text.strategy_y = ui::ParentHeightRatio{1.f};
    // gold_text.strategy_x = 400.f;
    // gold_icon.draw = draw_resource_icon;
    // gold_text.draw = draw_resource_amount;

    struct BuildingsUIData
    {
        uint32_t price;
        BuildingType index;
        Text name;
        SpriteDrawable sprite;
        TowerUIElement ui_element;
    };
    auto draw_price = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto data = *(BuildingsUIData *)el.content;
        std::string amount_string = std::to_string(data.price);
        Text amount_text{m_assets.fonts.begin()->second.get(), amount_string};
        amount_text.centerAround(el.getCenter() + Vec2{0.f, -el.getContentHeight() / 3.f});
        params.canvas.drawText2(amount_text);
    };
    auto draw_text = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto text = *(Text *)el.content;
        text.centerAround(el.getCenter());
        params.canvas.drawText2(text);
    };
    auto draw_icon = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto icon = *(SpriteDrawable *)el.content;
        icon.trans = el.getCenter();
        icon.scale = el.getContentSize() / 2.f;
        icon.depth = params.depth;
        TextureArray textures = {m_assets.atlases.getTexture(TextureId::GameThings).getHandle(), 0};
        params.canvas.drawBatched(icon, textures);
    };
    auto draw_tower = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto &anim_data = *(TowerUIElement *)el.content;
        anim_data.p_transform->pos = el.getCenter();
        anim_data.p_transform->health = el.getContentSize().x / 2.f;
        anim_data.p_transform->status = el.mouse_hovered ? 1u : 0u;
    };
    auto draw_icon_border = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto data = *(BuildingsUIData *)el.content;
        BlurredRect rect;
        rect.pos = el.getCenter();
        rect.scale = el.size / 2.f;
        rect.depth = params.depth + 2.f;
        rect.fill_color = Color{0.f};
        rect.outline_color = Color{1., 0., 1., 1.f};
        rect.outline_width = data.index == m_selected_building_type ? el.getContentHeight() / 8.f : 0.f;
        params.canvas.drawBatched(rect);
    };

    Font *ui_font = m_assets.fonts.at("MoonhouseTiny").get();
    static std::array s_buildings_ui_data = {
        BuildingsUIData{200, BuildingType::GunTower, Text{ui_font, "Gun"}, m_assets.atlases.getSpriteDrawable("CoinGold")},
        BuildingsUIData{800, BuildingType::FlameTower, Text{ui_font, "Flame"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{800, BuildingType::LaserTower, Text{ui_font, "Laser"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{1000, BuildingType::FreezeTower, Text{ui_font, "Freeze"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{1000, BuildingType::ForceTower, Text{ui_font, "Force"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{1000, BuildingType::PushTower, Text{ui_font, "Push"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{1000, BuildingType::RocketTower, Text{ui_font, "Rocket"}, m_assets.atlases.getSpriteDrawable("Station")},
        BuildingsUIData{500, BuildingType::LightningTower, Text{ui_font, "Lightning"}, m_assets.atlases.getSpriteDrawable("Station")},
        BuildingsUIData{500, BuildingType::ChainTower, Text{ui_font, "Chain"}, m_assets.atlases.getSpriteDrawable("Station")},
        BuildingsUIData{500, BuildingType::CollectorTower, Text{ui_font, "Collector"}, m_assets.atlases.getSpriteDrawable("Station")},
    };

    auto [buildings_bar, buildings_bar_id] = m_ui.addElementToBack2(0);
    buildings_bar.layout.direction = ui::LayoutDirection::Column;
    buildings_bar.layout.arrangement = ui::Arrangement::Back;
    buildings_bar.layout.alignment = ui::Alignment::Center;
    buildings_bar.size_strategy_x = 200.f;
    buildings_bar.size_strategy_y = ui::ParentHeightRatio{0.8f};
    buildings_bar.position = ui::ParentAnchor{ui::AnchorPosition::CenterRight};
    buildings_bar.padding = {20, 20};

    m_ui_towers.clear();
    m_ui_transforms_for_gpu.clear();
    m_ui_transforms_for_gpu.reserve(4 * s_buildings_ui_data.size());

    constexpr int COLS_COUNT = 2;
    int ui_id = 0;
    ui::UIElementId row_id;
    for (BuildingsUIData &data : s_buildings_ui_data)
    {
        uint col = ui_id % COLS_COUNT;
        uint row = ui_id / COLS_COUNT;
        ui_id++;
        if (col == 0)
        {
            row_id = m_ui.addElementToBack(buildings_bar_id);
            ui::UIElement &row = m_ui.get(row_id);
            row.layout.direction = ui::LayoutDirection::Row;
            row.layout.arrangement = ui::Arrangement::Center;
            row.size_strategy_x = ui::ParentWidthRatio{1.0f};
            row.size_strategy_y = ui::ParentHeightRatio{1.0f / s_buildings_ui_data.size()};
            row.layout.margin = {0.f};
        }

        auto [holder, holder_id] = m_ui.addElementToBack2(row_id);
        holder.layout.direction = ui::LayoutDirection::Column;
        holder.layout.arrangement = ui::Arrangement::Front;
        holder.layout.margin = 10.f;
        holder.size_strategy_x = ui::ForceAspect{1.f};
        holder.size_strategy_y = ui::ParentHeightRatio{0.98f};
        holder.content = &data;
        holder.draw = draw_icon_border;
        holder.padding = {10.f};
        auto on_tower_ui_clicked = [this, &data](Vec2 click_pos)
        {
            m_selected_building_type = data.index;
            m_is_building = true;
        };
        m_ui.addClickCallback(holder_id, on_tower_ui_clicked);

        //! connect tower_animation with agent and ui element
        TowerGPU tower_ui;
        tower_ui.agent_id = m_ui_transforms_for_gpu.size();
        tower_ui.type = (uint32_t)data.index;
        m_ui_transforms_for_gpu.push_back({});
        data.ui_element.p_transform = &m_ui_transforms_for_gpu.back();
        data.ui_element.tower_type = (uint32_t)data.index;
        m_ui_towers.push_back(tower_ui);

        // auto [price, price_id] = m_ui.addElementToBack2(holder_id);
        auto [icon, icon_id] = m_ui.addElementToBack2(holder_id);
        auto [label, label_id] = m_ui.addElementToBack2(holder_id);
        icon.size_strategy_x = ui::ParentWidthRatio{1.f};
        icon.size_strategy_y = ui::ParentHeightRatio{0.8f};
        icon.draw = draw_tower;
        icon.content = &data.ui_element;

        label.size_strategy_x = ui::ParentWidthRatio{1.f};
        label.size_strategy_y = ui::ParentHeightRatio{0.2f};
        label.content = &data.name;
        label.draw = draw_text;
    }

    struct UnitUIData
    {
        uint32_t price;
        uint32_t type_id;
        Text name;
        SpriteDrawable sprite;
    };

    auto draw_unit_icon_border = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto index = *(uint32_t *)el.content;
        BlurredRect rect;
        rect.pos = el.getCenter();
        rect.scale = el.size / 2.f;
        rect.depth = params.depth + 2.f;
        rect.fill_color = Color{0.f};
        rect.outline_color = Color{1., 0., 1., 1.f};
        rect.outline_width = index == m_selected_unit_type ? el.getContentHeight() / 8.f : 0.f;
        params.canvas.drawBatched(rect);
    };

    static std::array s_units_ui_data = {
        UnitUIData{100, AGENT_TYPE_GUN_UNIT, Text{ui_font, "Gun"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        UnitUIData{300, AGENT_TYPE_LASER_UNIT, Text{ui_font, "Laser"}, m_assets.atlases.getSpriteDrawable("Station")},
    };

    auto [units_bar, units_bar_id] = m_ui.addElementToBack2(0);
    units_bar.layout.direction = ui::LayoutDirection::Column;
    units_bar.layout.arrangement = ui::Arrangement::Back;
    units_bar.layout.alignment = ui::Alignment::Center;
    units_bar.size_strategy_x = 150.f;
    units_bar.size_strategy_y = ui::ParentHeightRatio{0.2f};
    units_bar.position = ui::ParentAnchor{ui::AnchorPosition::CenterLeft};
    units_bar.padding = {20, 20};

    for (std::size_t ui_id = 0; ui_id < 0 * s_units_ui_data.size(); ++ui_id)
    {
        UnitUIData &data = s_units_ui_data[ui_id];

        uint col = ui_id % COLS_COUNT;
        uint row = ui_id / COLS_COUNT;
        if (col == 0)
        {
            row_id = m_ui.addElementToBack(units_bar_id);
            ui::UIElement &row = m_ui.get(row_id);
            row.layout.direction = ui::LayoutDirection::Row;
            row.layout.arrangement = ui::Arrangement::Center;
            row.size_strategy_x = ui::ParentWidthRatio{1.0f};
            row.size_strategy_y = ui::ParentWidthRatio{0.45f};
            row.layout.margin = {0.f};
        }

        auto [holder, holder_id] = m_ui.addElementToBack2(row_id);
        holder.layout.direction = ui::LayoutDirection::Column;
        holder.layout.arrangement = ui::Arrangement::Front;
        holder.layout.margin = 10.f;
        holder.size_strategy_x = ui::ForceAspect{1.f};
        holder.size_strategy_y = ui::ParentHeightRatio{0.98f};
        holder.content = &data.type_id;
        holder.draw = draw_unit_icon_border;
        holder.padding = {10.f};
        auto on_tower_ui_clicked = [this, &data](Vec2 click_pos)
        {
            m_selected_unit_type = data.type_id;
        };
        m_ui.addClickCallback(holder_id, on_tower_ui_clicked);

        // auto [price, price_id] = m_ui.addElementToBack2(holder_id);
        auto [icon, icon_id] = m_ui.addElementToBack2(holder_id);
        auto [label, label_id] = m_ui.addElementToBack2(holder_id);
        icon.size_strategy_x = ui::ParentWidthRatio{1.f};
        icon.size_strategy_y = ui::ParentHeightRatio{0.8f};
        icon.draw = draw_icon;
        icon.content = &data.sprite;

        label.size_strategy_x = ui::ParentWidthRatio{1.f};
        label.size_strategy_y = ui::ParentHeightRatio{0.2f};
        label.content = &data.name;
        label.draw = draw_text;
    }

    auto draw_minimap = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        SpriteDrawable sprite;
        sprite.trans = el.getCenter();
        sprite.scale = el.getContentSize() / 2.f;
        sprite.tex_coords = {0, 1};
        sprite.tex_size = {1, 1};
        sprite.depth = params.depth;
        TextureArray textures = {agents::getMinimapTextureId(), 0u};
        params.canvas.drawBatched(sprite, textures);
    };

    float minimap_width = 300;
    Vec2 minimap_ui_size = {minimap_width, minimap_width * m_window.getTarget().getAspect()};
    auto on_minimap_click = [=, this](Vec2 click_pos, ui::UIElement &el)
    {
        Vec2 rel_minimap_pos = click_pos - el.pos;
        rel_minimap_pos = {rel_minimap_pos.x / minimap_ui_size.x, rel_minimap_pos.y / minimap_ui_size.y};
        Vec2 world_pos = Vec2{g_map.map_size.x * rel_minimap_pos.x, g_map.map_size.y * rel_minimap_pos.y} * TILE_DIM;
        m_camera.setPostition(world_pos);
    };
    auto on_mouse_motion = [=, this](const SDL_MouseMotionEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
    {
        if (el.mouse_held)
        {
            Vec2 rel_minimap_pos = mouse_pos - el.pos;
            rel_minimap_pos = {rel_minimap_pos.x / minimap_ui_size.x, rel_minimap_pos.y / minimap_ui_size.y};
            Vec2 world_pos = Vec2{g_map.map_size.x * rel_minimap_pos.x, g_map.map_size.y * rel_minimap_pos.y} * TILE_DIM;
            m_camera.setPostition(world_pos);
            return ui::EventListenerResult::ConsumeEvent;
        }
        return ui::EventListenerResult::Pass;
    };
    ui::EventListener on_mouse_motion_event;
    on_mouse_motion_event.callback = ui::MouseMotionCallback{on_mouse_motion};

    //! minimap
    auto [minimap, minimap_id] = m_ui.addElementToBack2(0u);
    minimap.position = ui::ParentAnchor{.type = ui::AnchorPosition::BottomLeft};
    minimap.size_strategy_x = 300.f;
    minimap.size_strategy_y = 200.f;
    minimap.draw = draw_minimap;
    m_ui.addClickCallback(minimap_id, on_minimap_click);
    m_ui.addListener(minimap_id, on_mouse_motion_event);

    static Text stat_number = Text{m_assets.fonts.at("MoonhouseTiny").get()};
    struct UnitStatsUI
    {
        BuildingType type;
        uint64_t damage = 0u;
        uint32_t kill_count = 0;
        TowerUIElement ui_element;
    };
    auto draw_kill_count = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        BuildingType type = ((UnitStatsUI *)(el.content))->type;
        uint32_t agent_type_index = agents::g_buildings_common.at(type).agent_type;
        float damage = decodeDamage(agents::g_agent_stats.at(agent_type_index).damage_dealt);
        uint32_t damage_thousands = (uint32_t)std::round(damage / 1000.f);

        stat_number.setText(std::to_string(damage_thousands) + "k");
        stat_number.centerAround(el.getCenter());
        m_window.drawText2(stat_number);
    };
    //! draw tower statistics (dmg)
    static std::array s_tower_stats_data = {
        UnitStatsUI{BuildingType::GunTower},
        UnitStatsUI{BuildingType::FlameTower},
        UnitStatsUI{BuildingType::LaserTower},
        UnitStatsUI{BuildingType::ChainTower},
        UnitStatsUI{BuildingType::FreezeTower},
        UnitStatsUI{BuildingType::ForceTower},
        UnitStatsUI{BuildingType::RocketTower},
        UnitStatsUI{BuildingType::LightningTower}};

    auto [stats_table, stats_table_id] = m_ui.addElementToBack2(0u);
    stats_table.layout.direction = ui::LayoutDirection::Column;
    stats_table.layout.arrangement = ui::Arrangement::Front;
    stats_table.size_strategy_x = 200.f;
    stats_table.size_strategy_y = ui::WrapContent{};
    stats_table.position = ui::ParentAnchor{.type = ui::AnchorPosition::TopLeft};

    float row_height = 30.f;
    for (auto &stat_row_ui_data : s_tower_stats_data)
    {

        auto [row, row_id] = m_ui.addElementToBack2(stats_table_id);
        row.layout.direction = ui::LayoutDirection::Row;
        row.layout.arrangement = ui::Arrangement::Front;
        row.size_strategy_y = 30.f;

        auto [icon, icon_id] = m_ui.addElementToBack2(row_id);
        icon.size_strategy_x = 30.f;
        icon.size_strategy_y = 30.f;
        icon.layout.margin.x = 10.f;
        icon.content = &stat_row_ui_data.ui_element;
        icon.draw = draw_tower;

        TowerGPU tower_ui;
        tower_ui.agent_id = m_ui_transforms_for_gpu.size();
        tower_ui.type = (uint32_t)stat_row_ui_data.type;
        m_ui_transforms_for_gpu.push_back({});
        stat_row_ui_data.ui_element.p_transform = &m_ui_transforms_for_gpu.back();
        stat_row_ui_data.ui_element.tower_type = (uint32_t)stat_row_ui_data.type;
        m_ui_towers.push_back(tower_ui);

        auto [text, text_id] = m_ui.addElementToBack2(row_id);
        text.size_strategy_x = 160.f;
        text.content = &stat_row_ui_data.type;
        text.draw = draw_kill_count;
    }

    agents::initializeUITowers(m_ui_towers);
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
        // bloom_layer.addEffect(std::make_unique<BloomPhysical>(width, height, bloom_options));
    }
    else if (!g_game_settings.bloom_on)
    {
        bloom_layer.removeEffect(0);
    }
    m_layers.resize(width, height);
    positionUI();
}

EntityId Game::createMagnetTower(GameObjectSpec spec)
{
    EntityId new_id = m_world.insertEntity();
    Entity &enemy = m_world.get(new_id);

    enemy.pos = spec.pos;
    enemy.scale = spec.size / 2.f;

    SpriteComponent s_comp;
    s_comp.p_canvas = m_layers.getCanvasP("Unit");
    s_comp.sprite = m_assets.atlases.getSpriteDrawable("MagnetTower");
    s_comp.textures = m_assets.atlases.getTextures("MagnetTower");

    //! create field effect
    EntityId effect_id = m_world.insertEntity(new_id);
    Entity &effect = m_world.get(effect_id);

    float dy = (1. - 17. / 105.) * spec.size.y / 2.f;
    effect.pos = {spec.pos.x, spec.pos.y + dy};
    effect.scale = {spec.size.x / 2.f, spec.size.x / 2.f};

    SpriteComponent s_comp2;
    s_comp2.p_canvas = m_layers.getCanvasP("UnitTop");
    s_comp2.sprite = m_assets.atlases.getSpriteDrawable("MagnetTower");
    s_comp2.p_shader = &m_assets.shaders.getShader(ShaderId::Field);

    LightSourceComponent light_comp;
    light_comp.color = Color{50.f, 50.f, 50.f, 1.f};
    light_comp.radius = spec.size.x * 4.f;

    m_world.insertComponent(effect_id, s_comp2, light_comp);

    return new_id;
}

void Game::drawGameUI()
{
    auto old_view = m_window.m_view;
    m_window.m_view = m_window.getDefaultView();
    m_layers.getCanvas("Unit").m_view = m_window.getDefaultView();

    ui::DrawParams params = {.canvas = m_window, .assets = m_assets, .win_size = m_window.getTargetSize()};
    m_ui.drawRecursion(m_window, params);
    m_window.drawAll();
    m_window.getTarget().bind();
    agents::drawUI(getMatrix(m_window.m_view), m_ui_transforms_for_gpu, m_assets, m_dt);

    // m_ui.drawBoundingBoxes(m_window);
    m_window.m_view = old_view;
    m_layers.getCanvas("Unit").m_view = old_view;
}

EntityId Game::createExplosionEffect(Vec2 pos,
                                     float radius,
                                     float part_size,
                                     float duration,
                                     std::size_t max_count)
{
    EntityId new_id = m_world.insertEntity();
    Entity &effect = m_world.get(new_id);

    effect.pos = pos;
    effect.scale = {radius};

    ParticleEffectData data{
        .id = new_id,
        .particles = Particles{max_count},
        .p_canvas = m_layers.getCanvasP("Bloom"),
    };
    int particles_id = m_particles.insert(data);
    Particles &particles = m_particles.at(particles_id).particles;

    float particle_slow_factor = 0.8f;
    auto basic_updater = [=, this](Particle &part, float dt)
    {
        part.vel += (part.acc - part.vel * particle_slow_factor) * dt;
        part.pos = part.pos + part.vel * dt;
        part.angle += 3. * dt;

        float fall_off_time_threshold = part.life_time * 0.3f;
        float alpha = (part.life_time - part.time) / (part.life_time - fall_off_time_threshold);
        part.color.a = std::clamp(alpha, 0.5f, 1.f);
    };
    auto basic_emitter = [=, this](utils::Vector2f pos) -> Particle
    {
        Particle p;
        p.life_time = duration;
        Vec2 dir = utils::angle2dir(utils::randf(0, 2.f * std::numbers::pi_v<float>));
        p.pos = pos + dir * utils::randf(0.f, radius / 3.f);
        float max_vel = radius * particle_slow_factor;
        p.vel = dir * utils::randf(max_vel / 2.f, max_vel);
        float x = utils::randf(0.5f, 1.f);
        p.scale = x * part_size;
        p.acc = Vec2{0.f};
        p.corner_radius = 0.5f;
        float red = utils::randf(1.f, 5.f);
        float yellow = 1.f - 1.f * x;
        p.color = 3.f * Color(red, yellow, 0.1f, 1.f);
        return p;
    };
    particles.setRepeat(false);
    particles.setPeriod(0.004);
    particles.setUpdater(basic_updater);
    particles.setEmitter(basic_emitter);

    LifetimeComponent l_comp = {.life_time = duration,
                                .on_death = [this, particles_id](EntityId id)
                                {
                                    m_particles.erase(particles_id);
                                }};
    m_world.insertComponent(new_id, l_comp);
    return new_id;
}

EntityId Game::createPlayer()
{
    auto basic_updater = [this](Particle &part, float dt)
    {
        float particle_slow_factor = 2.f;
        part.vel += (part.acc - part.vel * particle_slow_factor) * dt;
        part.pos = part.pos + part.vel * dt;
        part.angle += 3.1 * dt;

        float fall_off_time_threshold = part.life_time * 0.3f;
        float alpha = (part.life_time - part.time) / (part.life_time - fall_off_time_threshold);
        part.color.a = std::clamp(alpha, 0.5f, 1.f);
    };
    auto basic_emitter = [this](utils::Vector2f pos) -> Particle
    {
        Particle p;
        p.life_time = 1.f;
        p.pos = pos + utils::randf(-TILE_DIM / 8.f, TILE_DIM / 8.f);
        Vec2 dir = utils::angle2dir(utils::randf(0, 2.f * std::numbers::pi_v<float>));
        Vec2 perp_dir = {dir.y, -dir.x};
        p.vel = dir * TILE_DIM * 2.;
        p.scale = Vec2{TILE_DIM / 10.f};
        p.acc = Vec2{0.f};
        float grey = utils::randf(0.3, 0.6);
        p.color = Color(grey, grey, grey, 1.f);
        return p;
    };
    m_mining_particles.setPeriod(0.02);
    m_mining_particles.setUpdater(basic_updater);
    m_mining_particles.setEmitter(basic_emitter);

    //! initialize player
    CollisionComponent c_comp(ResolverType::Player, {{-1, -1}, {-0.2, -1}, {1, -0.3}, {1, +0.3}, {-0.2, 1}, {-1, 1}});
    c_comp.collides_with_walls = false;

    LightSourceComponent light_comp;
    light_comp.radius = TILE_DIM * 0.6f;
    light_comp.color = Color{10000, 10000, 10000, 1};

    m_player_id = m_world.insertEntity();
    m_world.get(m_player_id).scale *= 0.5;
    m_player.scale *= 0.5;
    m_player.pos = g_map.center();
    m_world.insertComponent(m_player_id, c_comp, light_comp);

    return m_player_id;
}

uint32_t Game::createUnit(Vec2 pos, uint32_t type, bool is_player)
{
    uint32_t price = type == AGENT_TYPE_LASER_UNIT ? 200 : 100;
    if (m_money < price)
    {
        return NULL_AGENT_ID;
    }
    m_money -= price;

    AgentGPU agent;
    agent.pos = pos;
    setRadius(agent, TILE_DIM * 0.4f);
    setTeamId(agent, 0u);
    setType(agent, type);
    agent.health = agents::g_agent_bases.at(type).health;
    agent.max_health = agent.health;

    uint32_t cpu_id = agents::popUnitCpuId();
    if (cpu_id == NULL_UNIT_ID)
    {
        return NULL_AGENT_ID;
    }
    cpu_id = is_player
                 ? agents::insertPlayer(cpu_id, agent, UnitGpu{})
                 : agents::insertUnit(cpu_id, agent, UnitGpu{});

    agents::g_units.units.at(cpu_id).radius = getRadius(agent);
    return cpu_id;
}

EntityId Game::createTower(TileCoord grid_pos, BuildingType type, TeamId team_id)
{
    TileCoord grid_size = agents::g_buildings_common[(uint32_t)type].grid_size;
    //! set map tiles to Building
    bool is_on_ground = true;
    for (uint32_t diy = 0; diy < grid_size.y; ++diy)
    {
        for (uint32_t dix = 0; dix < grid_size.x; ++dix)
        {
            TileCoord coord = grid_pos + TileCoord{dix, diy};
            if (g_map.tileAt(coord).type == TileType::None)
            {
                Tile tile;
                tile.dir = TileDir::Center;
                tile.type = TileType::Building;
                tile.height = g_map.tileAt(coord).height;
                tile.navigable = (1u << TILE_BLOCKS_UNITS_BIT_OFFSET) | (1u << TILE_IS_SOLID_BIT_OFFSET);
                g_map.setTileAt(coord, tile);
            }
            else
            {
                is_on_ground = false;
            }
        }
    }
    if (is_on_ground)
    {
        TileCoord ur = {grid_pos.x + grid_size.x - 1u, grid_pos.y + grid_size.y - 1u};
        TileCoord dr = {grid_pos.x + grid_size.x - 1u, grid_pos.y};
        TileCoord ul = {grid_pos.x, grid_pos.y + grid_size.y - 1u};
        TileCoord dl = {grid_pos.x, grid_pos.y};
        g_map[ur].dir = TileDir::UpRight;
        g_map[dr].dir = TileDir::DownRight;
        g_map[ul].dir = TileDir::UpLeft;
        g_map[dl].dir = TileDir::DownLeft;
    }

    BuildingCell cell;
    cell.team_id = team_id;
    cell.type = type;
    cell.height = (int)(is_on_ground);
    cell.status = 0u;
    forEachInRect(m_buildings_grid, grid_pos, grid_size, [cell](auto &map, TileCoord coord)
                  { map.setTileAt(coord, cell); });

    SoundSystem::play("Build");

    TowerGPU tower;
    tower.status = agents::g_buildings_common[(uint32_t)type].tower_status;
    if (!is_on_ground)
    {
        //! high ground towers do not care about walls
        tower.status |= (1u << TOWER_STATUS_SEES_THROUGH_WALLS);
    }

    AgentGPU agent;
    uint32_t agent_type = agents::g_buildings_common[(uint32_t)type].agent_type;
    setType(agent, agent_type);
    agent.health = agents::g_agent_bases[agent_type].health;
    agent.max_health = agent.health;

    tower.type = (uint32_t)type;
    tower.grid_pos = grid_pos;
    tower.grid_size = grid_size;
    float radius = grid_size.x * TILE_DIM / 2.f;
    setRadius(agent, radius);
    setTeamId(agent, team_id);
    agent.pos = Vec2{grid_pos} * TILE_DIM + Vec2{grid_size} * TILE_DIM / 2.f;

    uint32_t cpu_id = agents::popUnitCpuId();
    uint32_t new_cpu_id = agents::insertTower(cpu_id, tower, agent);

    if (type == BuildingType::Light || type == BuildingType::MainBuilding)
    {
        pathfinding::insertFlowfieldTarget(tower.grid_pos, 0u);
    }

    auto &units = agents::g_units.units;
    auto &units_gpu = agents::g_units.gpu;
    auto &buildings = agents::g_units.buildings;
    units[new_cpu_id].pos = agent.pos;
    units[new_cpu_id].vel = {0.f};
    units[new_cpu_id].radius = radius;

    units_gpu[new_cpu_id].target_mode = (tower.type == TOWER_TYPE_HEALER) ? LEAST_HP_TARGET_SEARCH_MODE : CLOSEST_TARGET_SEARCH_MODE;

    buildings[new_cpu_id].type = tower.type;
    buildings[new_cpu_id].grid_pos = grid_pos;
    buildings[new_cpu_id].grid_size = grid_size;

    return new_cpu_id;
}

EntityId Game::createBuilding(Vec2 pos, uint8_t team_id)
{
    TileCoord coords = tileCoordAt(pos);
    if (g_map.tileAt(coords).type != TileType::None)
    {
        return NULL_ENTITY;
    }
    g_map.setTileAt(coords, {TileType::Building, TileDir::Center});
    SoundSystem::play("Build");

    std::vector<SpawnerGPU> spawners;
    SpawnerGPU spawner;
    spawner.spawn_rate = 15;
    spawner.lifetime = 100.f;
    spawner.timer = 0.f;
    spawner.max_alive_count = 100;
    spawner.damage = 50.f;
    spawner.attack_speed = 1.f;
    spawner.enemy_type = AGENT_TYPE_EXPLODER_ENEMY;
    spawner.health = 500.f;
    spawner.range = TILE_DIM / 4.f;
    spawner.speed = TILE_DIM * 8.f;
    spawner.inv_mass = 1.f;
    spawner.flowfield_id = 0u;
    spawner.radius = TILE_DIM / 6.f;
    // setStatusBit(spawner.type, ACTIVATE_ON_APPROACH_SPAWNER_BIT_OFFSET);
    setStatusBit(spawner.type, ACTIVATE_ON_DAMAGE_SPAWNER_BIT_OFFSET);
    setStatusBit(spawner.type, DIE_AFTER_SPAWNING_AGENTS_BIT_OFFSET);
    spawners.push_back(spawner);

    spawner.enemy_type = AGENT_TYPE_RUNNER_ENEMY;
    spawner.range = TILE_DIM * 3.f;
    spawner.max_alive_count = 10;
    spawner.spawn_rate = 0;
    spawners.push_back(spawner);

    AgentGPU agent;
    agent.pos = Vec2{coords} * TILE_DIM + Vec2{TILE_DIM / 2.f};
    setRadius(agent, TILE_DIM / 2.f);
    setTeamId(agent, team_id);
    setType(agent, AGENT_TYPE_SPAWNER_TOWER);
    TowerGPU tower;
    tower.grid_pos = coords;
    tower.grid_size = {3u, 3u};
    tower.type = TOWER_TYPE_MAIN_BUILDING;
    agent.health = 2000;
    agent.max_health = 2000;

    uint32_t new_cpu_id = agents::insertTowerCPU(pos, TOWER_TYPE_SPAWNER, 3. * TILE_DIM / 2.f);
    agents::g_units.buildings.at(new_cpu_id).grid_pos = tower.grid_pos;
    agents::g_units.buildings.at(new_cpu_id).grid_size = tower.grid_size;
    agents::g_units.buildings.at(new_cpu_id).type = TOWER_TYPE_SPAWNER;
    agents::insertSpawner(spawners, agent, tower, new_cpu_id);

    return new_cpu_id;
}
template <class Callable, class CumulationData>
void Game::forEachNeighbour(std::size_t agent_col_id,
                            const std::vector<CollisionAgentData> &collision_data_in,
                            std::vector<CollisionAgentData> &collision_data_out,
                            CumulationData &sum,
                            Callable action)
{
    constexpr std::array<utils::Vector2i, 9> collision_grid_offsets = {
        utils::Vector2i{-1, -1},
        {+0, -1},
        {+1, -1},
        {-1, +0},
        {+0, +0},
        {+1, +1},
        {-1, +1},
        {+0, +1},
        {+1, +1}};

    const CollisionAgentData &agent_in = collision_data_in[agent_col_id];
    CollisionAgentData &agent_out = collision_data_out[agent_col_id];

    CollisionGridCoord grid_coord = collisionGridCoordAt(agent_in.pos);
    for (utils::Vector2i offset : collision_grid_offsets)
    {
        utils::Vector2i neighbour_coord = offset + grid_coord;
        if (!isInCollisionGrid(neighbour_coord))
        {
            continue;
        }

        uint32_t curr = m_collision_grid[collisionGridCoordToId(neighbour_coord)].list_head;
        while (curr != NULL_ENTITY)
        {
            const CollisionAgentData &neighbour_in = collision_data_in[curr];
            CollisionAgentData &neighbour_out = collision_data_out[curr];
            if (curr != agent_col_id)
            {
                //! no self interactions
                action(agent_in, agent_out, neighbour_in, neighbour_out, sum);
            }
            curr = collision_data_in[curr].next;
        }
    }
}

template <class Callable>
void Game::forEachClosePair(const std::vector<CollisionAgentData> &collision_data_in,
                            std::vector<CollisionAgentData> &collision_data_out,
                            Callable action)
{
    constexpr std::array<utils::Vector2i, 9> collision_grid_offsets = {
        utils::Vector2i{-1, -1},
        {+0, -1},
        {+1, -1},
        {-1, +0},
        {+0, +0},
        {+1, +1},
        {-1, +1},
        {+0, +1},
        {+1, +1}};

    for (std::size_t i = 0; i < collision_data_in.size(); ++i)
    {
        const CollisionAgentData &agent_in = collision_data_in[i];
        CollisionAgentData &agent_out = collision_data_out[i];

        CollisionGridCoord grid_coord = collisionGridCoordAt(agent_in.pos);
        for (utils::Vector2i offset : collision_grid_offsets)
        {
            utils::Vector2i neighbour_coord = offset + grid_coord;
            if (!isInCollisionGrid(neighbour_coord))
            {
                continue;
            }

            uint32_t curr = m_collision_grid[collisionGridCoordToId(neighbour_coord)].list_head;
            while (curr != NULL_ENTITY)
            {
                const CollisionAgentData &neighbour_in = collision_data_in[curr];
                CollisionAgentData &neighbour_out = collision_data_out[curr];

                if (curr != i)
                {
                    //! no self interactions
                    action(agent_in, agent_out, neighbour_in, neighbour_out);
                }
                curr = collision_data_in[curr].next;
            }
        }
    }
}

void Game::updateAgents(float dt)
{
    auto tic = utils::timeNow();

    //! Navigation
    std::vector<uint32_t> nav_jobs_to_delete;
    auto update_nav_job = [&, this](NavJob &job, uint32_t nav_job_id)
    {
        auto &units = agents::g_units.units;
        auto &units_gpu = agents::g_units.gpu;
        std::vector<AgentId> to_erase;
        for (AgentId cpu_id : job.group_unit_ids)
        {
            uint32_t nav_goal_id = units[cpu_id].nav_goal_id;
            if (nav_goal_id == -1u)
            {
                to_erase.push_back(cpu_id);
                continue;
            }
            assert(nav_goal_id == nav_job_id);
            NavJob &job = m_nav_jobs.at(nav_job_id);

            Vec2 agent_pos = units[cpu_id].pos;
            Vec2 goal_pos = job.target_center;
            if (utils::dist(goal_pos, agent_pos) < job.target_radius)
            {
                float agent_radius = units[cpu_id].radius;
                float alpha = agent_radius / job.target_radius;
                job.target_radius += job.target_radius * (std::sqrt(1 + alpha * alpha) - 1.f);
                job.eraseUnitId(cpu_id);
                units[cpu_id].nav_goal_id = -1u;

                //! we should check if there are queued commands
                if (job.next_job_id != -1u)
                {
                    m_nav_jobs.at(job.next_job_id).group_unit_ids.push_back(cpu_id);
                    agents::g_units.units[cpu_id].nav_goal_id = job.next_job_id;
                }
                else
                {
                    units[cpu_id].motion_state = UnitMotionState::Standing;
                    unsetStatusBit(units_gpu[cpu_id].status, UNIT_MOVING_STATUS_BIT_OFFSET);
                    units[cpu_id].needs_next_path = false;
                }
            }
        }
        for (AgentId cpu_id : to_erase)
        {
            job.eraseUnitId(cpu_id);
        }
        if (job.group_unit_ids.empty())
        {
            nav_jobs_to_delete.push_back(nav_job_id);
        }
    };
    m_nav_jobs.forEachIndexed(update_nav_job);

    //! delete dead nav_jobs
    for (uint32_t nav_goal_id : nav_jobs_to_delete)
    {
        m_nav_jobs.erase(nav_goal_id);
    }

    //! collect pickups
    for (uint32_t i = 0; i < agents::g_units.player_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_player_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];

        float magnet_radius = TILE_DIM * 2.f;
        TileCoord rect_size = tileCoordAt(magnet_radius * 2.);
        TileCoord ll = tileCoordAt(unit.pos - Vec2{magnet_radius});
        auto make_tile_magneted = [=, this](auto &magnet_map, TileCoord coord)
        {
            if (utils::dist(centerPos(coord), unit.pos) > magnet_radius)
            {
                return;
            }
            magnet_map[coord] = cpu_id;
        };
        forEachInRect(m_pickup_grid_heads, ll, rect_size, make_tile_magneted);
    }

    //! create force by navigating
    float slow_factor = agents::s_simulation_properties.m_cpu_unit_slow;

    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        if (unit.motion_state == UnitMotionState::Navigating)
        {
            Vec2 dr = unit.path_pos - unit.pos;
            float dist_to_path_point = utils::norm(dr);
            Vec2 target_vel = dr / dist_to_path_point * unit.speed;
            unit.vel += slow_factor * (target_vel - unit.vel) * dt;
            RayCastResultDirect cast = lineOfSight(unit.pos, unit.path_pos);
            RayCastResultDirect cast_next = lineOfSight(unit.pos, unit.next_path_pos);
            if (cast.tile != TileType::None)
            {
                //! path point stopped being visible
                unit.needs_next_path = true;
            }
            if (cast_next.tile == TileType::None)
            {
                //! next path poitn became visible so we navigate towards him
                unit.needs_next_path = true;
                unit.path_pos = unit.next_path_pos;
            }
            if (dist_to_path_point < TILE_DIM * 0.3f)
            {
                unit.path_pos = unit.next_path_pos;
                unit.needs_next_path = true;
            }

            if (utils::dist(unit.pos, unit.nav_goal) < unit.nav_goal_id)
            {
            }
        }
    }

    // update orientation/find
    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        Vec2 target = unit.next_path_pos;
        //! I remember tile coord in buildings, if it changes -> I tell the flowfield to recalculate
        TileCoord &old_tile_coord = agents::g_units.buildings.at(cpu_id).grid_pos;
        TileCoord new_tile_coord = tileCoordAt(unit.pos);
        if (old_tile_coord != new_tile_coord)
        {
            // pathfinding::eraseFlowfieldTarget(old_tile_coord, 0u);
            // pathfinding::insertFlowfieldTarget(new_tile_coord, 0u);
            old_tile_coord = new_tile_coord;
        }
        if (unit.motion_state == UnitMotionState::Navigating)
        {
            float cross_directions = utils::cross(target - unit.pos, unit.orient);
            float dot_directions = utils::dot(target - unit.pos, unit.orient);
            float delta_angle = -std::atan2(cross_directions, dot_directions);
            float sign = std::signbit(delta_angle);
            float omega = (2.f * sign - 1.f) * std::min(std::abs(delta_angle), m_unit_turn_speed * dt);
            float sin_omega = std::sin(omega);
            float cos_omega = std::cos(omega);
            unit.orient = {cos_omega * unit.orient.x + sin_omega * unit.orient.y, -sin_omega * unit.orient.x + cos_omega * unit.orient.y};
        }
    }

    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        if (!unit.needs_next_path)
        {
            continue;
        }

        m_path = resetAndFindNewPath(unit.pos, unit.nav_goal);
        unit.needs_next_path = false;
        unit.path_pos = m_path[1];
        unit.next_path_pos = m_path.size() > 2 ? m_path[2] : m_path[1];
    }

    //! scatter on collision grid
    m_collision_data.clear();
    m_collision_data_prev.clear();
    std::fill(begin(m_collision_grid), end(m_collision_grid), CollisionGridCell{.count = 0u, .list_head = NULL_ENTITY});
    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];

        uint32_t collision_index = m_collision_data.size();

        m_collision_data.push_back({.pos = unit.pos, .vel = unit.vel, .radius = unit.radius, .agent_index = cpu_id, .next = NULL_ENTITY});
        m_collision_data.back().motion_state = unit.motion_state;

        CollisionGridCoord coord = collisionGridCoordAt(unit.pos);
        CollisionGridId grid_id = collisionGridCoordToId(coord);
        uint32_t old_head = m_collision_grid.at(grid_id).list_head;
        if (old_head != NULL_ENTITY)
        {
            m_collision_data.at(collision_index).next = old_head;
        }
        m_collision_grid.at(grid_id).list_head = collision_index;
        m_collision_grid.at(grid_id).count++;
    }
    //! m_collision_data_prev should contain unchanged data from previous frame
    m_collision_data_prev = m_collision_data;

    //! boids
    struct BoidSums
    {
        Vec2 avg_vel = {0.f};
        uint32_t avg_vel_count = 0;
        Vec2 avg_pos = {0.f};
        uint32_t avg_pos_count = 0;
    };
    auto resolve_boid_pair = [this](
                                 const CollisionAgentData &agent_in,
                                 CollisionAgentData &agent_out,
                                 const CollisionAgentData &neighbour_in,
                                 CollisionAgentData &neighbour_out,
                                 BoidSums &sums)
    {
        Vec2 dr = agent_in.pos - neighbour_in.pos;
        Vec2 dv = agent_in.vel - neighbour_in.vel;
        float dist2 = utils::dot(dr, dr);
        float diameter = 2.f * (agent_in.radius + neighbour_in.radius);
        float diam2 = diameter * diameter;
        float overlap = diam2 - dist2;
        float intersecting = overlap > 0.f;

        sums.avg_vel += neighbour_in.vel * intersecting;
        sums.avg_vel_count += (overlap > 0.f);
        diameter = 1.2f * (agent_in.radius + neighbour_in.radius);
        diam2 = diameter * diameter;
        overlap = diam2 - dist2;
        intersecting = overlap > 0.f;
        sums.avg_pos += neighbour_in.pos * intersecting;
        sums.avg_pos_count += (overlap > 0.f);
    };
    for (std::size_t i = 0; i < m_collision_data.size(); ++i)
    {
        const CollisionAgentData &agent_in = m_collision_data_prev[i];
        CollisionAgentData &agent_out = m_collision_data[i];
        BoidSums sums;
        sums.avg_vel = agent_in.vel;
        sums.avg_vel_count = 1;
        sums.avg_pos = agent_in.pos;
        sums.avg_pos_count = 1;
        forEachNeighbour(i, m_collision_data_prev, m_collision_data, sums, resolve_boid_pair);

        Vec2 avg_vel = sums.avg_vel / (float)sums.avg_vel_count;
        agent_out.vel = agent_in.vel + agents::s_simulation_properties.boid_align_strength * (avg_vel - agent_in.vel) * dt;
        Vec2 avg_pos = sums.avg_pos / (float)sums.avg_pos_count;
        if (sums.avg_pos_count > 1)
        {
            Vec2 dir = (agent_in.pos - avg_pos);
            dir /= utils::norm(dir);
            agent_out.vel += agents::s_simulation_properties.m_repulsion_force * (dir)*dt;
        }
    }
    std::swap(m_collision_data, m_collision_data_prev);
    // m_collision_data_prev = m_collision_data;

    //! push agents from away from moving agents
    auto push_agents_from_moving = [this, dt](
                                       const CollisionAgentData &agent_in,
                                       CollisionAgentData &agent_out,
                                       const CollisionAgentData &neighbour_in,
                                       CollisionAgentData &neighbour_out)
    {
        Vec2 dr = agent_in.pos - neighbour_in.pos;
        Vec2 dv = agent_in.vel - neighbour_in.vel;

        float dist2 = utils::dot(dr, dr);
        float diameter = 1. * agent_in.radius + 1. * neighbour_in.radius;
        float diam2 = diameter * diameter;
        float overlap = diam2 - dist2;
        float intersecting = overlap > 0.f;
        float a = utils::dot(agent_in.vel, dr);
        float b = utils::dot(dv, dr);
        float vel_in_neighbour = b;
        float approaching = (float)(a < 0.f);
        // dist2 /= (diam2);

        if (agent_in.motion_state == UnitMotionState::Navigating &&
            neighbour_in.motion_state == UnitMotionState::Standing)
        {
            float f = agents::s_simulation_properties.boid_push_strength;
            Vec2 push_dir = -dr;
            neighbour_out.vel += f * push_dir / (dist2) * (intersecting * approaching) * dt;
        }
    };
    for (int i = 0; i < agents::s_simulation_properties.push_iterations; ++i)
    {
        forEachClosePair(m_collision_data_prev, m_collision_data, push_agents_from_moving);
        std::swap(m_collision_data, m_collision_data_prev);
        m_collision_data_prev = m_collision_data;
    }

    auto resolve_contraints = [this](
                                  const CollisionAgentData &agent_in,
                                  CollisionAgentData &agent_out,
                                  const CollisionAgentData &neighbour_in,
                                  CollisionAgentData &neighbour_out)
    {
        Vec2 dr = agent_in.pos - neighbour_in.pos;
        Vec2 dv = agent_in.vel - neighbour_in.vel;

        float dist2 = utils::dot(dr, dr);
        float diameter = 1. * agent_in.radius + 1. * neighbour_in.radius;
        float diam2 = diameter * diameter;
        float overlap = diam2 - dist2;
        float intersecting = overlap > 0.f;

        float rel_approach_speed = utils::dot(agent_in.vel, dr);
        float approaching = (rel_approach_speed < 0.f);
        agent_out.vel -= -dr * rel_approach_speed / (dist2) * (approaching * intersecting);
    };

    auto &units = agents::g_units.units;
    std::vector<Vec2> predicted_pos(agents::g_units.alive_simulated_cpu_ids.size());
    std::span alive_ids = {agents::g_units.alive_simulated_cpu_ids.begin(),
                           agents::g_units.alive_simulated_cpu_ids.begin() + agents::g_units.simulated_count};
    for (AgentId i : alive_ids)
    {
        predicted_pos[i] = units[i].pos + units[i].vel * dt;
    }

    // float stiffness = 0;
    //  auto resolve_col = [&](uint32_t a, uint32_t b, CollisionAgentData &agent, CollisionAgentData &neighbour)
    // {
    //     Vec2 d = predicted_pos[a] - predicted_pos[b];
    //     float dist2 = dot(d, d);
    //     float D = agent.radius + neighbour.radius;
    //     if (dist2 >= D * D)
    //     {
    //         return;
    //     }

    //     Vec2 n;
    //     float dist;
    //     if (dist2 < 1e-12f)
    //     {
    //         n = Vec2{2.f * (a > b) - 1.f, 0.f};
    //         dist = 0.f;
    //     } // deterministic from ids
    //     else
    //     {
    //         dist = std::sqrt(dist2);
    //         n = d / dist;
    //     }

    //     float pen = std::min(D - dist, maxPush); // cap, see section 2
    //     float wa = invMass[a] / (invMass[a] + invMass[b]);
    //     float wb = 1.f - wa;

    //     dx[a] += n * (pen * wa * stiffness);
    //     ++cnt[a];
    //     dx[b] -= n * (pen * wb * stiffness);
    //     ++cnt[b];
    // };

    // for (agent_id)
    // {
    //     if (cnt[i])
    //     {
    //         pred[i] += dx[i] * (omega / cnt[i]); // omega ~1.2-1.5
    //     }
    // }

    // for (int it = 0; it < kIters; ++it)
    // {
    //     std::fill(dx.begin(), dx.end(), Vec2{0, 0});
    //     std::fill(cnt.begin(), cnt.end(), 0);

    //     forEachClosePair(pred,

    // for (i)
    // {
    //         vel[i] = (pred[i] - pos[i]) / h;
    //         pos[i] = pred[i];
    // }
    // }

    for (int i = 0; i < agents::s_simulation_properties.solver_iterations; ++i)
    {
        forEachClosePair(m_collision_data_prev, m_collision_data, resolve_contraints);
        std::swap(m_collision_data, m_collision_data_prev);
        m_collision_data_prev = m_collision_data;
    }

    //! write to unit array
    for (std::size_t i = 0; i < m_collision_data.size(); ++i)
    {
        const CollisionAgentData &agent_in = m_collision_data_prev[i];
        agents::g_units.units[agent_in.agent_index].vel = agent_in.vel;
        agents::g_units.units[agent_in.agent_index].pos = agent_in.pos;
    }

    //! constraint walls
    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        collideWithMap(g_map, unit.pos, unit.vel, Vec2{unit.radius});
    }

    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        //! integrate
        if (unit.motion_state != UnitMotionState::Navigating)
        {
            unit.vel -= slow_factor * unit.vel * dt;
        }
        float speed = utils::norm(unit.vel);
        if (speed > unit.speed)
        {
            unit.vel *= unit.speed / speed;
        }
        unit.pos += unit.vel * dt;

        if (unit.motion_state == UnitMotionState::Navigating)
        {
            setStatusBit(agents::g_units.gpu[cpu_id].status, UNIT_MOVING_STATUS_BIT_OFFSET);
        }
        else
        {
            unsetStatusBit(agents::g_units.gpu[cpu_id].status, UNIT_MOVING_STATUS_BIT_OFFSET);
        }
    }
    //! update data to be streamed to GPU
    for (uint32_t i = 0; i < agents::g_units.alive_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];

        agents::g_units.gpu[cpu_id].pos = unit.pos;
        agents::g_units.gpu[cpu_id].vel = unit.vel;
        agents::g_units.gpu[cpu_id].orient = unit.orient;
    }
}

void Game::updateSpawners(float dt)
{

    for (uint32_t i = 0; i < agents::g_units.simulated_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        // SpawnerGPU &spawner = agents::g_units.spawners_gpu[cpu_id];
    }
}

void Game::findSelectionPath(Vec2 navigation_target)
{
    if (m_selection.empty())
    {
        return;
    }

    std::vector<AgentId> group_unit_ids;
    uint32_t navigating_count = 0;
    utils::Vector2f target_center;
    float target_radius;
    for (AgentId cpu_id : m_selection)
    {
        uint32_t nav_goal_id = agents::g_units.units[cpu_id].nav_goal_id;
        if (nav_goal_id == -1u)
        {
            continue;
        }

        NavJob &job = m_nav_jobs.at(nav_goal_id);
        job.eraseUnitId(cpu_id);
        agents::g_units.units[cpu_id].nav_goal_id = -1u;
        float agent_radius = agents::g_units.units[cpu_id].radius;
        float alpha = agent_radius / job.target_radius;
        job.target_radius -= job.target_radius * (std::sqrt(1 + alpha * alpha) - 1.f);
    }

    auto tic = utils::timeNow();
    bool all_selected_see_nav_goal = true;
    for (AgentId id : m_selection)
    {
        RayCastResultDirect los_result = lineOfSight(agents::g_units.units[id].pos, navigation_target);
        if (!los_result.reached_target)
        {
            all_selected_see_nav_goal = false;
            break;
        }
    }

    if (all_selected_see_nav_goal)
    {
        //! set nav_goal of each agent such that relative vectors from mouse_pos are the same
        Vec2 avg_pos = {0.f};
        float avg_count = 0.f;
        for (AgentId id : m_selection)
        {
            avg_pos += agents::g_units.units[id].pos;
            avg_count += 1.f;
        }
        avg_pos /= avg_count;

        if (lineOfSight(avg_pos, navigation_target).reached_target)
        {
            for (AgentId id : m_selection)
            {
                agents::g_units.units[id].nav_goal = navigation_target + agents::g_units.units[id].pos - avg_pos;
                agents::g_units.units[id].needs_next_path = false;
                agents::g_units.units[id].path_pos = agents::g_units.units[id].nav_goal;
                agents::g_units.units[id].next_path_pos = agents::g_units.units[id].nav_goal;
                agents::g_units.units[id].motion_state = UnitMotionState::Navigating;
                NavJob new_job;
                new_job.group_unit_ids = {id};
                new_job.next_job_id = -1u;
                new_job.target_center = navigation_target + agents::g_units.units[id].pos - avg_pos;
                new_job.target_radius = 0.3 * TILE_DIM;
                uint32_t new_job_id = m_nav_jobs.insert(new_job);
                agents::g_units.units[id].nav_goal_id = new_job_id;
            }
            LOGI("Finding path took: %f ms", utils::getDt(utils::timeNow(), tic));
            return;
        }
    }

    NavJob new_job;
    new_job.group_unit_ids = m_selection;
    new_job.target_center = navigation_target;
    new_job.target_radius = 0.3 * TILE_DIM;
    uint32_t nav_job_id = m_nav_jobs.insert(new_job);
    resetPathfinding();
    for (AgentId id : m_selection)
    {
        agents::g_units.units[id].nav_goal = navigation_target;
        m_path = findNewPath(agents::g_units.units[id].pos, agents::g_units.units[id].nav_goal);
        agents::g_units.units[id].needs_next_path = false;
        agents::g_units.units[id].path_pos = m_path[1];
        agents::g_units.units[id].next_path_pos = m_path.size() > 2 ? m_path[2] : m_path[1];
        agents::g_units.units[id].motion_state = UnitMotionState::Navigating;
        agents::g_units.units[id].nav_goal_id = nav_job_id;
    }
    LOGI("Finding path took: %f ms", utils::getDt(utils::timeNow(), tic));
}

void Game::drawPlayerUI()
{
    Renderer &canvas = m_layers.getCanvas("Unit");
    std::span units_gpu = agents::g_units.gpu;
    std::span units_cpu = agents::g_units.units;

    for (AgentId cpu_id : m_selected_buildings)
    {
        uint32_t type_index = agents::g_units.buildings[cpu_id].type;
        BuildingType type = (BuildingType)type_index;

        float range = agents::g_agent_bases[agents::g_buildings_common[type_index].agent_type].range;
        Vec2 pos = units_cpu[cpu_id].pos;
        Vec2 focus_center = units_gpu[cpu_id].focus_center;
        float focus_radius = units_gpu[cpu_id].focus_radius;

        BlurredRect range_circle;
        range_circle.corner_radius = 0.5;
        range_circle.fill_color = Color{0., 1.0, 0.7, 0.1};
        range_circle.pos = focus_center;
        range_circle.scale = {focus_radius};
        TextureArray texs = {0, 0};
        canvas.drawBatched(range_circle, texs, &m_assets.shaders.getShader(ShaderId::RangeCircle));

        std::vector<Vertex> line_verts(6);
        Color line_color = range_circle.fill_color;
        Vec2 dir = focus_center - pos;
        float focus_distance = utils::norm(dir);
        if (focus_distance > TILE_DIM * 0.1)
        {
            Vec2 perp_dir = Vec2{dir.y, -dir.x} / focus_distance;
            line_verts[0] = Vertex{.pos = pos - perp_dir * 0.006, .color = line_color, .tex_coord = {0., -1.}};
            line_verts[1] = Vertex{.pos = pos + perp_dir * 0.006, .color = line_color, .tex_coord = {0., +1.}};
            line_verts[2] = Vertex{.pos = focus_center + perp_dir * 0.006, .color = line_color, .tex_coord = {1., +1.}};
            line_verts[3] = Vertex{.pos = pos + perp_dir * 0.006, .color = line_color, .tex_coord = {0., -1.}};
            line_verts[4] = Vertex{.pos = focus_center + perp_dir * 0.006, .color = line_color, .tex_coord = {1., +1.}};
            line_verts[5] = Vertex{.pos = focus_center - perp_dir * 0.006, .color = line_color, .tex_coord = {1., -1.}};
            canvas.drawVertices(line_verts, m_assets.shaders.getShader(ShaderId::SmoothLine));
        }

        range_circle.fill_color = Color{0.5, 0.7, 0.6, 0.3};
        range_circle.pos = pos;
        range_circle.scale = {range};
        canvas.drawBatched(range_circle, texs, &m_assets.shaders.getShader(ShaderId::RangeCircle));
    }

    std::vector<uint32_t> to_erase;
    auto update_and_draw_flying_text = [&, this](FlyingText &floater, uint32_t index)
    {
        floater.pos.y += m_dt * floater.max_height / floater.duration;
        floater.timer += m_dt;
        float margin = floater.icon.scale.x * 0.06;
        float width = floater.text.getBoundingBox().width + floater.icon.scale.x * 2.0 + margin;
        floater.icon.trans = {floater.pos.x - width / 2.f + floater.icon.scale.x,
                              floater.pos.y};
        floater.text.setPosition(Vec2{floater.pos.x + 2. * floater.icon.scale.x + margin, 0.f});
        floater.text.centerAroundY(floater.pos.y);
        float lifetime_fraction = (floater.duration - floater.timer) / floater.duration;
        floater.text.m_color.a = (uint8_t)std::clamp(std::lerp(0.f, 255.f, lifetime_fraction), 0.f, 255.f);
        floater.icon.color.a = std::clamp(std::lerp(0.f, 1.f, lifetime_fraction), 0.f, 1.f);
        canvas.drawText2(floater.text);
        canvas.drawBatched(floater.icon);

        if (floater.timer > floater.duration)
        {
            to_erase.push_back(index);
        }
    };
    m_flying_texts.forEachIndexed(update_and_draw_flying_text);

    for (uint32_t flying_text_id : to_erase)
    {
        m_flying_texts.erase(flying_text_id);
    }
}

void Game::spawnEnemies(Vec2 pos)
{
    Vec2 agent_spawn_pos = pos; // agents::g_units.units.at(m_main_building_id).pos;
    float building_size = agents::g_units.units.at(m_main_building_id).radius;

    // TileCoord target_rect_size = TileCoord{3};
    // TileCoord ll = tileCoordAt(pos - Vec2{TILE_DIM * 3.f});
    // pathfinding::clearFlowfieldTargets(1);
    // forEachInRect(g_map, ll, target_rect_size, [](auto &map, TileCoord coord)
    //               { pathfinding::insertFlowfieldTarget(coord, 1); });
    AgentGPU a;
    setTeamId(a, m_new_enemy_team_id);
    setMaxSpeed(a, m_new_enemy_speed);
    a.health = agents::g_agent_bases.at(m_new_enemy_type).health;
    a.max_health = agents::g_agent_bases.at(m_new_enemy_type).health;
    a.goal_id = m_new_enemy_goal_id;
    setMotionState(a, AGENT_STATE_CHASING);
    float spawn_rect_size = std::sqrt(m_new_enemies_count / m_new_enemies_insertion_density);
    for (int i = 0; i < m_new_enemies_count; ++i)
    {
        // a.pos = agent_spawn_pos + utils::angle2dir(utils::randf(0, 6.28)) * utils::randf(building_size * 0.8, building_size * 1.);
        a.pos = pos + utils::randomPosInBox(Vec2{-spawn_rect_size / 2.f}, Vec2{spawn_rect_size / 2.f});

        setType(a, m_new_enemy_type);
        setRadius(a, m_new_enemy_radius);
        float max_radius = TILE_DIM;
        float min_mass = 1. / 10.;
        float mass = min_mass + m_new_enemy_radius * m_new_enemy_radius / (max_radius * max_radius);
        setInvMass(a, 1. / mass); // agents::g_agent_bases.at(m_new_enemy_type).inv_mass);
        TileCoord tile_coord = tileCoordAt(a.pos);
        if (g_map.isInside(tile_coord) && !isSolid(g_map.tileAt(tile_coord)))
        {
            agents::insertEnemy(a);
        }
    }
}

BuildCommandResult Game::buildBuilding(Vec2 pos, BuildingType type)
{
    BuildCommandResult result;
    if (type == BuildingType::Count)
    {
        result.status = BuildStatus::InvalidSelection;
        return result;
    }

    //! check if we have enough money
    uint32_t building_price = agents::g_buildings_common[(uint32_t)type].price;
    if (m_money < building_price)
    {
        result.status = BuildStatus::InsufficientFunds;
        return result;
    }

    //! check if we can build there
    if (!g_map.contains(pos))
    {
        result.status = BuildStatus::Blocked;
        return result;
    }

    TileCoord grid_pos = tileCoordAt(pos);
    TileCoord grid_size = agents::g_buildings_common[(uint32_t)type].grid_size;
    //! check if spot is occupied
    for (uint32_t diy = 0; diy < grid_size.y; ++diy)
    {
        for (uint32_t dix = 0; dix < grid_size.x; ++dix)
        {
            TileCoord coord = grid_pos + TileCoord{dix, diy};
            if (!tileIsBuildable(coord))
            {
                result.status = BuildStatus::Blocked;
                return result;
            }
        }
    }

    result.building_cpu_id = createTower(grid_pos, type, PLAYER_TEAM_ID);

    //! if built reduce money and add floating text
    if (result.building_cpu_id != NULL_AGENT_ID)
    {
        m_money -= building_price;

        FlyingText float_text;
        float_text.text = Text{m_assets.fonts.at("MoonhouseTiny").get(), "-" + std::to_string(building_price)};
        float_text.icon = m_assets.atlases.getSpriteDrawable("CoinGold");
        float_text.icon.scale = TILE_DIM * 0.2f;
        float height = 2. * float_text.icon.scale.y;
        float height_text = float_text.text.getBoundingBox().height;
        float_text.text.setScale(Vec2{height / height_text, height / height_text});
        float_text.pos = cornerPos(grid_pos) + TILE_DIM * Vec2{grid_size} / 2.f;
        m_flying_texts.insert(float_text);
    }

    return result;
};

void Game::createBorders()
{
    m_borders = extractBorders(g_map, TileType::Rock);
    // m_borders = extractBorder2(tileCoordAt(mouse_pos));
    m_border_verts.clear();
    std::size_t vertex_count = 0;
    for (std::vector<Vec2> &border : m_borders)
    {
        border = connectStraightSegments(border);
        if (border.empty())
        {
            continue;
        }
        border.push_back(border.front());
        m_border_verts.push_back(
            getPathMeshCircular(border, m_border_half_width, m_border_radius, m_border_color1, m_border_color2, m_border_color1, m_border_color2));
        vertex_count += m_border_verts.back().size();
    }
    s_border_vertices_vbo.initialize(GlBufferType::VBO, vertex_count * sizeof(Vertex));
    std::size_t offset = 0;
    for (std::vector<Vertex> &verts : m_border_verts)
    {
        std::for_each(begin(verts), end(verts), [](Vertex &vert)
                      { vert.pos.y += render::g_drop_shadow_offset; });
        std::size_t bytes_size = verts.size() * sizeof(Vertex);
        s_border_vertices_vbo.setData(bytes_size, verts.data(), offset);
        offset += bytes_size;
    }
    VAOId layout;
    layout.vertex_attirbutes = {
        makeAttribute<Vec2>(),
        makeAttribute<Color>(),
        makeAttribute<Vec2>(),
        makeAttribute<float>()};
    layout.vertex_size = sizeof(Vertex);
    s_border_vertices_vao.init(layout, 0, s_border_vertices_vbo.getHandle());
}

void Game::setFocusToSelectedBuildings(Vec2 focus_pos)
{
    for (AgentId cpu_id : m_selected_buildings)
    {
        uint32_t type_index = agents::g_units.buildings[cpu_id].type;
        float range = agents::g_agent_bases[agents::g_buildings_common[type_index].agent_type].range;

        Vec2 pos = agents::g_units.gpu[cpu_id].pos;
        Vec2 new_center = focus_pos;
        Vec2 dir = new_center - pos;
        float dist2 = utils::norm2(dir);
        if (dist2 > range * range)
        {
            new_center = pos + dir / std::sqrt(dist2) * range;
        }
        agents::g_units.gpu[cpu_id].focus_center = new_center;
        agents::g_units.gpu[cpu_id].focus_radius = TILE_DIM;
        agents::g_units.gpu[cpu_id].status |= (1u << FOCUSED_UNIT_STATUS_BIT_OFFSET);
    }
}

void Game::selectBuildingOnClick(Vec2 click_pos)
{
    m_selected_buildings.clear();
    for (uint32_t i = 0; i < agents::g_units.buildings_count; i++)
    {
        AgentId cpu_id = agents::g_units.alive_building_cpu_ids[i];
        Vec2 pos = agents::g_units.units[cpu_id].pos;
        float radius = agents::g_units.units[cpu_id].radius;
        if (utils::dist(pos, click_pos) < radius)
        {
            m_selected_buildings.push_back(cpu_id);
        }
    }
}

void Game::finishSelection(Vec2 selection_end_pos)
{
    Rectf selection_rect = {
        std::min(m_selection_pivot.x, selection_end_pos.x),
        std::min(m_selection_pivot.y, selection_end_pos.y),
        std::abs(m_selection_pivot.x - selection_end_pos.x),
        std::abs(m_selection_pivot.y - selection_end_pos.y)};
    m_selection.clear();
    for (uint32_t i = 0; i < agents::g_units.simulated_count; i++)
    {
        AgentId cpu_id = agents::g_units.alive_simulated_cpu_ids[i];
        UnitCPU unit = agents::g_units.units[cpu_id];
        Rectf unit_rect = {unit.pos.x - unit.radius, unit.pos.y - unit.radius,
                           unit.radius, unit.radius};
        if (selection_rect.intersects(unit_rect))
        {
            m_selection.push_back(cpu_id);
        }
    }

    //! select buildings only when no units are in the selection
    if (!m_selection.empty())
    {
        return;
    }

    m_selected_buildings.clear();
    for (uint32_t i = 0; i < agents::g_units.buildings_count; i++)
    {
        AgentId cpu_id = agents::g_units.alive_building_cpu_ids[i];
        UnitCPU unit = agents::g_units.units[cpu_id];
        Rectf unit_rect = {unit.pos.x - unit.radius, unit.pos.y - unit.radius,
                           2.f * unit.radius, 2.f * unit.radius};
        if (selection_rect.intersects(unit_rect))
        {
            m_selected_buildings.push_back(cpu_id);
        }
    }
}

void Game::loadGame(GameData &data)
{
    for (MapSlot slot : data.map_slots)
    {
        if (slot.building_type == BuildingType::Spawner)
        {
            std::vector<SpawnerGPU> spawners;
            std::for_each(begin(slot.spawner_data.spawners), end(slot.spawner_data.spawners), [&](const SpawnerTemplate &temp)
                          { spawners.push_back(makeSpawner(temp)); });
            // auto spawn_spawner = [=, this]()
            // {
            AgentGPU agent = makeAgent(slot.agent_data);
            agent.pos = Vec2{slot.grid_pos} * TILE_DIM + Vec2{TILE_DIM / 2.f};
            agent.health = 1000.f;
            agent.max_health = 1000.f;
            setRadius(agent, 3. * TILE_DIM / 2.f);
            setTeamId(agent, slot.agent_data.team_id);
            TowerGPU tower;
            tower.grid_pos = slot.grid_pos;
            tower.grid_size = {3u, 3u};
            tower.type = TOWER_TYPE_SPAWNER;

            uint32_t new_cpu_id = agents::insertTowerCPU(agent.pos, TOWER_TYPE_SPAWNER, 3. * TILE_DIM / 2.f);
            agents::g_units.buildings.at(new_cpu_id).grid_pos = tower.grid_pos;
            agents::g_units.buildings.at(new_cpu_id).grid_size = tower.grid_size;
            agents::g_units.buildings.at(new_cpu_id).type = (uint32_t)BuildingType::Spawner;
            SpawnerGPU spawner;
            spawner.spawn_rate = 25;
            spawner.lifetime = 100.f;
            spawner.timer = 0.f;
            spawner.alive_count = 0;
            spawner.max_alive_count = 2000;
            spawner.damage = 50.f;
            spawner.attack_speed = 1.f;
            spawner.enemy_type = AGENT_TYPE_EXPLODER_ENEMY;
            spawner.health = 500.f;
            spawner.range = TILE_DIM / 4.f;
            spawner.speed = TILE_DIM * 5.f;
            spawner.inv_mass = 1.f;
            spawner.flowfield_id = 0u;
            spawner.radius = TILE_DIM / 6.f;
            setStatusBit(spawner.type, ACTIVATE_ON_APPROACH_SPAWNER_BIT_OFFSET);
            // setStatusBit(spawner.type, ACTIVATE_ON_DAMAGE_SPAWNER_BIT_OFFSET);
            spawners.push_back(spawner);

            spawner.enemy_type = AGENT_TYPE_EXPLODER_ENEMY;
            spawner.range = TILE_DIM * 1.f;
            spawner.max_alive_count = 200;
            spawner.radius = TILE_DIM / 2.f;
            spawner.spawn_rate = 5;
            spawners.push_back(spawner);
            agents::insertSpawner(spawners, agent, tower, new_cpu_id);
            // };

            // m_scheduler.runDelayed(spawn_spawner, slot.spawner_data.spawn_time);
        }
        else
        {
            AgentId building_cpu_id = createTower(slot.grid_pos, slot.building_type, slot.agent_data.team_id);
            if (slot.building_type == BuildingType::MainBuilding)
            {
                m_main_building_id = building_cpu_id;
            }
        }
    }

    for (GameplayEvent &event : data.events)
    {
        auto run_event = [&, this]()
        {
            auto run_event_visitor = [this](auto &event_data)
            {
                using T = std::decay_t<decltype(event_data)>;
                performEvent(event_data);
            };
            std::visit(run_event_visitor, event.data);
            event.is_active = true;
        };
        m_scheduler.runDelayed(run_event, (float)event.time_stamp);

        auto finish_event = [&, this]()
        {
            event.is_active = false;
            event.show_icon = false;
        };
        event.finish_scheduler_id = m_scheduler.runDelayed(finish_event, (float)event.time_stamp + event.event_duration).getId();
    }
}

void Game::saveGame()
{
    GameData data;
    data.map = g_map;
}

void Game::updateBuildingTiles(float dt)
{
    m_buildable_tile_list.clear();
    //! reset each frame and repopulate based on existing units/buildings
    // forEachTile(m_buildable_tiles, [this](auto &map, TileCoord coord)
    //             {
    //                 if(!isNavigable(g_map.tileAt(coord)))
    //                 {
    //                      map.setTileAt(coord, BuildTile::Buildable);
    //                     m_buildable_tile_list.insert(g_map.tileId(coord));
    //                 }else{
    //                     map.setTileAt(coord, BuildTile::Empty);
    //                 } });
    // forEachTile(m_buildings_grid, [](auto &map, TileCoord coord)
    //             { map.setTileAt(coord, BuildingCell{}); });

    //! make tiles around commander buildable
    for (uint32_t i = 0; i < agents::g_units.player_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_player_cpu_ids[i];
        UnitCPU &unit = agents::g_units.units[cpu_id];

        // if (unit.type == UnitType::Commander)
        {
            float build_radius = TILE_DIM * 12.f;
            TileCoord rect_size = tileCoordAt(build_radius * 2.);
            TileCoord ll = tileCoordAt(unit.pos - Vec2{build_radius});
            auto make_tile_buildable = [=, this](auto &build_map, TileCoord coord)
            {
                if (utils::dist(centerPos(coord), unit.pos) > build_radius)
                {
                    return;
                }
                // build_map.tileAt(coord) = BuildTile::Buildable;
                // m_buildable_tile_list.insert(g_map.tileId(coord));
            };
            forEachInRect(m_buildable_tiles, ll, rect_size, make_tile_buildable);
        }
    }

    for (uint32_t i = 0; i < agents::g_units.buildings_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_building_cpu_ids[i];
        BuildingCPU &building = agents::g_units.buildings[cpu_id];
        if (building.type == (uint32_t)BuildingType::Light)
        {
            building.timer += dt;
            constexpr float MONEY_TICK_PERIOD = 5.f;
            constexpr int MONEY_TICK_VALUE = 10;
            if (std::floor(building.timer / MONEY_TICK_PERIOD) - std::floor((building.timer - dt) / MONEY_TICK_PERIOD) > 0)
            {
                m_money += MONEY_TICK_VALUE;
                FlyingText float_text;
                float_text.text = Text{m_assets.fonts.at("MoonhouseTiny").get(), "+" + std::to_string(MONEY_TICK_VALUE)};
                float_text.icon = m_assets.atlases.getSpriteDrawable("CoinGold");
                float_text.icon.scale = TILE_DIM * 0.2f;
                float height = 2. * float_text.icon.scale.y;
                float height_text = float_text.text.getBoundingBox().height;
                float_text.text.setScale(Vec2{height / height_text, height / height_text});
                float_text.pos = cornerPos(building.grid_pos) + TILE_DIM * Vec2{building.grid_size / 2.f};
                m_flying_texts.insert(float_text);
            }
        }
    }
    for (uint32_t i = 0; i < agents::g_units.buildings_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_building_cpu_ids[i];
        BuildingCPU &building = agents::g_units.buildings[cpu_id];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        auto building_type = (BuildingType)building.type;

        BuildingCell cell{};
        cell.type = building_type;
        forEachInRect(m_buildings_grid, building.grid_pos, building.grid_size,
                      [cell](auto &map, TileCoord coord)
                      { map.setTileAt(coord, cell); });

        if (building_type == BuildingType::MainBuilding || building_type == BuildingType::Light)
        {
            float build_radius = TILE_DIM * 15.f;
            TileCoord rect_size = tileCoordAt(build_radius * 2.);
            TileCoord ll = tileCoordAt(unit.pos - Vec2{build_radius});
            auto make_tile_buildable = [=, this](auto &build_map, TileCoord coord)
            {
                if (utils::dist(centerPos(coord), unit.pos) > build_radius)
                {
                    return;
                }
                // build_map.tileAt(coord) = BuildTile::Buildable;
                // m_buildable_tile_list.insert(g_map.tileId(coord));
            };
            forEachInRect(m_buildable_tiles, ll, rect_size, make_tile_buildable);
        }
    }

    // sortPickupsByGridCell();
    //! collect coins with collectors?
    for (uint32_t i = 0; i < agents::g_units.buildings_count; ++i)
    {
        uint32_t cpu_id = agents::g_units.alive_building_cpu_ids[i];
        BuildingCPU &building = agents::g_units.buildings[cpu_id];
        UnitCPU &unit = agents::g_units.units[cpu_id];
        auto building_type = (BuildingType)building.type;

        if (building_type != BuildingType::CollectorTower)
        {
            continue;
        }

        building.timer += dt;
        if (building.timer < 1.f)
        {
            continue;
        }
        building.timer = 0.f;

        float range = agents::g_agent_bases[agents::g_buildings_common[building.type].agent_type].range;
        auto collect_pickup = [&](auto &grid, TileCoord coord)
        {
            auto [begin, end] = grid[coord];
            for (uint32_t sorted_pickup_id = begin; sorted_pickup_id < end; ++sorted_pickup_id)
            {
                const std::size_t pickup_id = m_pickup_ids[sorted_pickup_id];
                Pickup &pickup = m_pickups[pickup_id];
                bool pickup_in_range = utils::dist(pickup.pos, unit.pos) <= range;
                if (pickup.magnet_agent_id == NULL_AGENT_ID && pickup_in_range)
                {
                    pickup.magnet_agent_id = cpu_id;
                }
            }
        };
        TileCoord rect_size = tileCoordAt(range * 2.);
        TileCoord ll = tileCoordAt(unit.pos - Vec2{range});
        forEachInRect(m_pickup_grid_cells, ll, rect_size, collect_pickup);
    }
}

bool Game::tileIsBuildable(TileCoord coord) const
{
    return g_map.isInside(coord) &&
           m_buildable_tiles[coord] == BuildTile::Buildable &&
           m_buildings_grid.tileAt(coord).type == BuildingType::Count &&
           g_map.tileAt(coord).dir == TileDir::Center && g_map.tileAt(coord).type != TileType::Building;
}
bool Game::tileIsBlocked(TileCoord coord) const
{
    return g_map.isInside(coord) &&
           m_buildable_tiles[coord] == BuildTile::Buildable &&
           (m_buildings_grid.tileAt(coord).type != BuildingType::Count ||
            g_map.tileAt(coord).dir != TileDir::Center);
}

void Game::performEvent(SpawnEnemiesEvent &enemies_event)
{
    auto spawn = [&, this](float t, int c) -> bool
    {
        uint32_t spawn_count = std::floor((t + m_dt) * enemies_event.spawn_rate) - std::floor(t * enemies_event.spawn_rate);
        for (int i = 0;
             i < spawn_count && enemies_event.spawned_count < enemies_event.count;
             ++i)
        {
            if (enemies_event.tile_coords.empty())
            {
                continue;
            }
            enemies_event.spawned_count++;

            TileCoord spawn_coord = utils::randomValue(enemies_event.tile_coords);
            AgentGPU agent;
            agent.pos = cornerPos(spawn_coord) + utils::randomPosInBox({0, 0}, {TILE_DIM, TILE_DIM});
            agent.vel = enemies_event.init_vel;
            agent.goal_id = enemies_event.goal_id;
            agent.health = agents::g_agent_bases[enemies_event.type].health;
            agent.max_health = agent.health;
            setTeamId(agent, enemies_event.team_id);
            setRadius(agent, enemies_event.enemy_radius);
            setMaxSpeed(agent, 8. * TILE_DIM);
            setType(agent, enemies_event.type);
            setInvMass(agent, 1.f);
            setMotionState(agent, AGENT_STATE_CHASING);
            agents::insertEnemy(agent);
        }

        if (enemies_event.spawned_count >= enemies_event.count)
        {
            return false;
        }

        return true;
    };
    m_scheduler.addInfiniteEvent(spawn, 0., 0.);
}

void Game::performEvent(ChangeFlowfieldTargetsEvent &flowfield_change)
{
    pathfinding::clearFlowfieldTargets(flowfield_change.flowfield_id);
    for (TileCoord flowfield_target : flowfield_change.flowfield_target_coords)
    {
        pathfinding::insertFlowfieldTarget(flowfield_target, flowfield_change.flowfield_id);
    }
}

auto makeTimerBlock(const char *message)
{
    auto reporter = [=](double dt) -> void
    {
        LOGI("%s, took: %f", message, dt);
    };
    return utils::TimeBlockCpu{reporter};
}

void Game::updatePickups(float dt)
{
    {
        // auto block = makeTimerBlock("Updating Pickups");
        for (Pickup &pickup : m_pickups)
        {
            bool is_being_pulled = pickup.magnet_agent_id != NULL_AGENT_ID;

            TileCoord pickup_tile_coord = tileCoordAt(pickup.pos);
            if (!g_map.isInside(pickup_tile_coord))
            {
                continue;
            }
            AgentId magnetting_unit_id = m_pickup_grid_heads.tileAt(pickup_tile_coord);
            if (!is_being_pulled && magnetting_unit_id != NULL_AGENT_ID)
            {
                pickup.magnet_agent_id = magnetting_unit_id;
                is_being_pulled = true;
            }

            Vec2 old_vel = pickup.vel;
            if (is_being_pulled)
            {
                //! pickup is being pulled towards some unit
                float unit_radius = agents::g_units.units.at(pickup.magnet_agent_id).radius;
                Vec2 dr = agents::g_units.units.at(pickup.magnet_agent_id).pos - pickup.pos;
                float dist = utils::norm(dr) + 0.00001f;
                old_vel += dr / dist * TILE_DIM * 20.f * std::min(dt, 0.032f);

                if (dist < unit_radius + pickup.radius)
                {
                    m_money += pickup.value;
                    pickup.generation = 1;
                    std::vector<std::string> pickup_sound_ids = {
                        "PA5",
                        "PG5",
                        "PE5",
                        "PC5",
                        "PD5",
                    };

                    SoundSystem::play(utils::randomValue(pickup_sound_ids));
                }
            }

            //! make it bounce
            constexpr float MAX_JUMP_OFFSET = TILE_DIM * 0.2f;
            constexpr float JUMP_TIME = 0.5f;
            constexpr float GRAVITY = 2. * MAX_JUMP_OFFSET / (JUMP_TIME * JUMP_TIME);
            pickup.age += dt;
            pickup.jump_vel -= GRAVITY * dt;
            pickup.jump_vel = is_being_pulled ? 0. : pickup.jump_vel;
            pickup.jump_offset += pickup.jump_vel * dt;
            if (pickup.jump_offset < 0.)
            {
                pickup.jump_vel = std::abs(pickup.jump_vel);
            }

            pickup.vel = old_vel - old_vel * pickup.slow_factor * dt;
            pickup.pos += pickup.vel * dt;

            SpriteDrawable coin_sprite = m_assets.atlases.getSpriteDrawable("CoinGold");
            coin_sprite.trans = pickup.pos + Vec2{0., pickup.jump_offset};
            coin_sprite.scale = {pickup.radius};

            m_layers.getCanvas("Unit").drawBatched(coin_sprite, m_assets.atlases.getTextures("CoinGold"));
        }
    }

    {
        // auto block = makeTimerBlock("Resetting Magnet Grid");
        //! reset magnetting grid
        forEachChunk(m_pickup_grid_heads, [](auto &chunk)
                     { chunk.fill(NULL_AGENT_ID); });
    }

    std::erase_if(m_pickups, [this](const Pickup &pickup)
                  { return pickup.generation == 1; });
}

void Game::sortPickupsByGridCell()
{
    const utils::Vector2u map_size = g_map.map_size;
    for (uint32_t y = 0; y < map_size.y; ++y)
    {
        for (uint32_t x = 0; x < map_size.x; ++x)
        {
            GridCountingSortCell &cell = m_pickup_grid_count_ranks[TileCoord{x, y}];
            cell.count.store(0, std::memory_order_relaxed);
            cell.rank = 0;
        }
    }

    for (const Pickup &pickup : m_pickups)
    {
        if (!g_map.contains(pickup.pos))
        {
            continue;
        }
        const TileCoord coord = tileCoordAt(pickup.pos);
        m_pickup_grid_count_ranks[coord].count.fetch_add(1, std::memory_order_relaxed);
    }

    uint32_t rank = 0;
    for (uint32_t y = 0; y < map_size.y; ++y)
    {
        for (uint32_t x = 0; x < map_size.x; ++x)
        {
            const TileCoord coord{x, y};
            GridCountingSortCell &count_rank = m_pickup_grid_count_ranks[coord];
            const uint32_t count = static_cast<uint32_t>(count_rank.count.load(std::memory_order_relaxed));

            count_rank.rank = rank;
            m_pickup_grid_cells[coord] = {static_cast<AgentId>(rank),
                                          static_cast<AgentId>(rank + count)};
            rank += count;
            count_rank.count.store(0, std::memory_order_relaxed);
        }
    }

    m_pickup_ids.resize(rank);
    for (std::size_t pickup_id = 0; pickup_id < m_pickups.size(); ++pickup_id)
    {
        const Pickup &pickup = m_pickups[pickup_id];
        if (!g_map.contains(pickup.pos))
        {
            continue;
        }

        GridCountingSortCell &count_rank = m_pickup_grid_count_ranks[tileCoordAt(pickup.pos)];
        const uint32_t offset = static_cast<uint32_t>(count_rank.count.fetch_add(1, std::memory_order_relaxed));
        m_pickup_ids[count_rank.rank + offset] = pickup_id;
    }
}

EntityId Game::insertPickup(Vec2 pos, Vec2 init_vel, float radius, Pickup pickup)
{
    pickup.jump_vel = JUMP_TIME * GRAVITY;
    pickup.pos = pos;
    pickup.vel = init_vel;
    m_pickups.push_back(pickup);

    return 0;
}