#include "Game.h"

#include <algorithm>
#include <numbers>
#include <unordered_map>

#include <imgui_impl_sdl2.h>

#include <Window.h>
#include <Shader.h>
#include <PostEffects.h>
#include <BlurredRect.h>
#include <Sprites.h>

#include "SoundSystem.h"
#include "Settings.h"
#include "Utils/RandomTools.h"
#include "Utils/Time.h"
#include "Utils/IOUtils.h"
#include "Utils/Logging.h"

#include "Render3D.h"
#include "Bindings/Bridge.h"
#include "Config.h"
#include "MapGenerator.h"
#include "MapRenderer.h"
#include "Chunk.h"
#include "PathFinder.h"
#include "Menu/Layout.h"
#include "Bones.h"
#include "FluidSystem.h"
#include "EnemySystemGPU.h"
#include "PathfindingGPU.h"
#include "Wires.h"

static bool s_grabbed_ability = false;
static ItemLocationId s_grabbed_item_location = {NULL_INVENTORY, NULL_ITEM};
static bool s_key_pushed[1000];

void drawAnimatedBones(Renderer &canvas, Assets &assets);

void initBones(int count = 6);
using TailNodeId = int;
static inline constexpr TailNodeId NULL_BONE_NODE = -1;
struct BoneNode
{
    TailNodeId parent = NULL_BONE_NODE;
    TailNodeId child = NULL_BONE_NODE;

    Vec2 pos = {0.f};
    Vec2 vel = {0.f};
};

Game::EnemyWave Game::createWave(float t, int c)
{
    struct WaveGeneration
    {
        EnemyType type;
        uint32_t min_count;
        uint32_t max_count;
    };
    std::vector<WaveGeneration> generation_data = {
        {EnemyType::Blob, 3, 8},
        {EnemyType::Blob, 3, 8},
        {EnemyType::SuicideBlob, 1, 2},
        {EnemyType::Shooter, 1, 3},
        {EnemyType::Shooter, 1, 3},
        {EnemyType::Shooter, 1, 3},
        {EnemyType::Shooter, 1, 3},
        {EnemyType::Magi, 1, 2},
        {EnemyType::SalvoShooter, 1, 4},
    };
    Game::EnemyWave wave;
    int wave_count = (c / 4) + 2;
    for (int i = 0; i < wave_count; ++i)
    {
        auto [type, min_c, max_c] = utils::randomValue(generation_data);
        wave.type_counts.push_back({type, utils::randi(min_c, max_c)});
    }

    wave.target = m_player_id;
    wave.center_pos = m_player.pos;
    return wave;
}

static std::unordered_set<EntityId> s_current_wave_ids;

using namespace utils;
Game::Game(Renderer &window,
           KeyBindings &bindings,
           Assets &assets,
           PostOffice &messenger)
    : m_messenger(messenger),
      m_window(window),
      m_key_binding(bindings),
      m_world(messenger),
      m_assets(assets),
      m_camera({0.f, 0.f},
               {1.f, 1.f},
               m_messenger),
      m_player({}),
      m_systems(
          SpriteSystem{m_layers},
          RectSystem{m_layers},
          TargetSystem{},
          MotionSystem{},
          ParentOffsetSystem{},
          LifetimeSystem{messenger},
          AnimationSystem{m_layers, m_assets},
          NavigationSystem{},
          BoidSystem{m_world},
          IntegrationSystem{},
          TentaclesSystem{m_layers, m_assets},
          LightSourceSystem{m_assets},
          MagnetSystem{},
          TimedEventSystem{messenger, m_scheduler}),
      m_collision_system(m_messenger,
                         m_world.getComponents<CollisionComponent>(),
                         m_world.getComponents<PhysicsComponent>()),
      m_enemy_system(m_world, m_collision_system),
      m_mining_particles(100),
      m_ui(m_window.getTarget()),
      m_particles_manager(m_assets),
      m_shiny_particles_manager(m_assets)
{
    // SoundSystem::setMasterVolume(0.f);
    LOGD("WINDOW SIZE %d : %d", window.getTargetSize().x, window.getTargetSize().y);
    uint64_t seed = 0u; // time(NULL);
    LOGI("Seed: %ld", seed);
    srand(seed);
    utils::seed(seed);
    
    loadChunksAroundPlayer(m_player.pos, utils::Vector2f{50, 50});
    smoothWorld();
    for (ChunkId chunk_id = 0; chunk_id < CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT; ++chunk_id)
    {
        g_map.changed_chunk_ids.push_back(chunk_id);
    }

    initializeLayers();
    registerSystems();

    initializeGameListeners();
    restartGame();

    wires::init(m_assets);

    initializeInventory();
    initializeAbilityBar();
    m_enemy_system.initialize(m_messenger, *this);

    initializeEnemyTemplates();
    initializeAbilities();

    createPlayer();

    auto spawn_enemy_when_mining = [this](float t, int c)
    {
        GameObjectSpec spec;
        for (int wave = 0; wave < 5; ++wave)
        {
            Vec2 pos = m_player.pos + utils::randf(TILE_DIM * 15.f, TILE_DIM * 25.f) * utils::angle2dir(utils::randf(0, 6.28f));
            if (utils::randi(0, 2) <= 1)
            {

                for (int i = 0; i < 3; ++i)
                {
                    spec.pos = pos + 3.f * utils::randomPosInBox(-Vec2{TILE_DIM}, Vec2{TILE_DIM});
                    if (tileAt(spec.pos).type == TileType::None)
                    {
                        int dice = utils::randi(0, 10);
                        createEnemy(spec, EnemyType::Blob, 0);
                    }
                }
            }
            else
            {
                for (int i = 0; i < 4; ++i)
                {
                    spec.pos = pos + 3.f * utils::randomPosInBox(-Vec2{TILE_DIM}, Vec2{TILE_DIM});
                    if (tileAt(spec.pos).type == TileType::None)
                    {
                        int dice = utils::randi(0, 10);
                        EnemyType type;
                        if (dice <= 4)
                        {
                            type = EnemyType::Shooter;
                        }
                        else if (dice <= 7)
                        {
                            type = EnemyType::SalvoShooter;
                        }
                        else
                        {
                            type = EnemyType::Magi;
                        }
                        createEnemy(spec, type, 0);
                    }
                }
            }
        }
        return true;
    };
    m_spawner_id = m_scheduler.addInfiniteEvent(spawn_enemy_when_mining, 1.f, 0.f);
    m_scheduler.pauseEvent(m_spawner_id);

    auto spawn_enemy_wave = [=, this](float t, int c)
    {
        spawnWave(createWave(t, c), getTilesConnectedToPos(m_player.pos, TILE_DIM * 15.f, TILE_DIM * 25.f), s_current_wave_ids);
        return true;
    };
    // m_scheduler.addInfiniteEvent(spawn_enemy_wave, 3.f, 0.f);

    auto on_enemy_died = [](const EntityDiedEvent &event)
    {
        s_current_wave_ids.erase(event.id);
    };
    m_event_listeners.emplace_back(
        std::make_unique<PostBox<EntityDiedEvent>>(m_messenger, on_enemy_died));
    auto check_wave_died = [=, this](float t, int c)
    {
        if (s_current_wave_ids.empty())
        {
            spawnWave(createWave(t, c), getTilesConnectedToPos(m_player.pos, TILE_DIM * 15.f, TILE_DIM * 25.f), s_current_wave_ids);
        }
        else
        {
            if (c > 4)
            {
                for (EntityId id : s_current_wave_ids)
                {
                    // m_world.eraseEnqueue(id);
                }
                spawnWave(createWave(t, c), getTilesConnectedToPos(m_player.pos, TILE_DIM * 15.f, TILE_DIM * 25.f), s_current_wave_ids);
            }
        }

        return true;
    };
    // m_scheduler.addInfiniteEvent(spawn_enemy_wave, 10.f, 10.f);
}

void Game::initializeLayers()
{
    auto width = m_window.getTargetSize().x;
    auto height = m_window.getTargetSize().y;

    render::init(m_assets, width, height);
    fluids::init(width, height);
    agents::init(m_assets);
    particles::init(m_assets);
    pathfinding::init(512, 512);
    std::get<LightSourceSystem>(m_systems).initializeBuffer(render::getLightBuffer());

    m_layers = {};

    TextureOptions bloom_tex_options;
    bloom_tex_options.wrap_x = TexWrapParam::ClampEdge;
    bloom_tex_options.wrap_y = TexWrapParam::ClampEdge;
    bloom_tex_options.internal_format = TextureFormat::RGBA16F;
    bloom_tex_options.format = TextureFormat::RGBA;
    // bloom_options.internal_format = TextureFormat::R11G11B10F;
    // bloom_options.format = TextureFormat::RGB;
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

    auto &bloom_layer = m_layers.addLayer("Bloom", 7, bloom_tex_options, width, height);
    bloom_layer.m_canvas.m_blend_factors = {BlendFactor::One, BlendFactor::One, BlendFactor::One,
                                            BlendFactor::OneMinusSrcAlpha};
    bloom_layer.m_canvas.setShadersPath(shaders_directory);
    bloom_layer.m_canvas.registerDrawable<AnimatedSpritex>();
    bloom_layer.m_canvas.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    bloom_layer.m_canvas.addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");
    if (g_game_settings.bloom_on)
    {
        bloom_layer.addEffect(std::make_unique<BloomPhysical>(width, height, bloom_tex_options));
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
        std::make_unique<PostBox<MessageEvent>>(m_messenger, on_message);

    auto on_timed_component_destroyed = [this](const ComponentErasedEvent<TimedEventComponent> &event)
    {
        if (m_scheduler.contains(event.data.event_id))
        {
            m_scheduler.cancelEvent(event.data.event_id);
        }
    };
    m_timer_destroyed_listener = std::make_unique<PostBox<ComponentErasedEvent<TimedEventComponent>>>(m_messenger, on_timed_component_destroyed);

    auto initialize_system = [this](auto &...system)
    {
        ((system.initialize(m_messenger)), ...);
    };
    std::apply(initialize_system, m_systems);
}

void Game::restartGame()
{
    Vec2 win_size = m_window.getTargetSize();

    m_scheduler.clear();
    bridge::notifySyncPlayer();
    bridge::notifySyncSettings();

    m_time = 0.f;
    m_camera3d.setViewport(m_window.getTargetSize().x, m_window.getTargetSize().y);
    m_camera.setSize({4, m_window.getTarget().getAspect() * 4});
    m_camera.setFolowee(&m_player);
    m_player.updateFromLevels(g_player_state);

    m_event_listeners.clear();
    initializeUI();
}

void Game::handleEvent(const SDL_Event &event)
{
    m_ui.handleEvent(event);

    SDL_CaptureMouse(SDL_bool::SDL_FALSE);
    if (devui::handleEvent(event))
    {
        return;
    }

    auto mouse_position = m_window.getMouseInWorld();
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
    Vec2 mouse_pos = m_window.getMouseInWorld();
    auto mouse_in_building = [=, this](const StorageBuilding &building)
    {
        Vec2 tile_pos = Vec2{building.tile_coord} * TILE_DIM - WORLD_CENTER;
        Vec2 size = Vec2{building.size} * TILE_DIM;
        Rectf bb{tile_pos.x, tile_pos.y, size.x, size.y};
        return bb.contains(mouse_pos);
    };
    int building_id = m_storages.find(mouse_in_building);

    if (button.type == SDL_MOUSEBUTTONDOWN)
    {
        if (button.button == SDL_BUTTON_RIGHT)
        {
            if (building_id != -1)
            {
                InventoryId inventory = m_storages.at(building_id).inventory;
                ui::UIElementId ui_id = g_inventories.at(inventory).window_id;
                m_ui.get(ui_id).visible = !m_ui.get(ui_id).visible;
                g_inventories.at(inventory).visible = !g_inventories.at(inventory).visible;
            }
            else
            {
                m_player_turns_with_mouse = true;
            }
        }
        else if (button.button == SDL_BUTTON_LEFT)
        {
            m_player_holds_left = true;
        }
    }
    if (button.type == SDL_MOUSEBUTTONUP)
    {
        if (button.button == SDL_BUTTON_RIGHT)
        {
            m_player_turns_with_mouse = false;
            auto tic = utils::timeNow();
            m_path = findNewPath(m_player.pos, mouse_pos);
            LOGI("Finding path took: %f ms", utils::getDt(utils::timeNow(), tic));
        }
        else if (button.button == SDL_BUTTON_LEFT)
        {
            m_player_holds_left = false;
            if (building_id != -1 && s_grabbed_item_location.id_in_inventory != NULL_INVENTORY)
            {
                Inventory &source_inv = g_inventories.at(s_grabbed_item_location.inventory);
                Inventory &target_inv = g_inventories.at(m_storages.at(building_id).inventory);
                auto &source_inv_items = source_inv.items;
                InventoryItem item = source_inv_items.at(s_grabbed_item_location.id_in_inventory);
                eraseFromInventory(source_inv, s_grabbed_item_location.id_in_inventory);
                insertToInventory(target_inv, item);
            }
        }
    }
}
void Game::onMouseWheelEvent(const SDL_MouseWheelEvent &wheel)
{
    if (wheel.y > 0)
    {
        // m_camera.zoom(0.9f);
        m_camera3d.zoom(-1.f);
    }
    else if (wheel.y < 0)
    {
        // m_camera.zoom(1. / 0.9f);
        m_camera3d.zoom(1.f);
    }
}

void Game::onMouseMotionEvent(const SDL_MouseMotionEvent &motion)
{
}

void Game::onKeyboardEvent(const SDL_KeyboardEvent &key)
{
    s_key_pushed[key.keysym.scancode] = (key.type == SDL_KEYDOWN);

    Vec2 mouse_pos = m_window.getMouseInWorld();
    auto key_sym = key.keysym.sym;
    bool key_down = key.type == SDL_KEYDOWN;

    if (key_sym == SDLK_LSHIFT)
    {
        m_player_holds_left_shift = key_down;
    }

    if (key_sym == SDLK_w || key_sym == SDLK_UP)
    {
        m_up_move = key_down ? 1 : 0;
    }
    if (key_sym == SDLK_s || key_sym == SDLK_DOWN)
    {
        m_down_move = key_down ? 1 : 0;
        ;
    }
    if (key_sym == SDLK_d || key_sym == SDLK_RIGHT)
    {
        m_right_move = key_down ? 1 : 0;
        ;
    }
    if (key_sym == SDLK_a || key_sym == SDLK_LEFT)
    {
        m_left_move = key_down ? 1 : 0;
        ;
    }
    if (key_sym == SDLK_q)
    {
        if (!key_down)
        {
            AreaEffectGPU effect;
            effect.pos = mouse_pos;
            effect.scale = {2. * TILE_DIM, 2. * TILE_DIM};
            effect.radius_angle = {2.f * TILE_DIM, 0.f};
            effect.lifetime = 10.f;
            effect.time = 0.f;
            agents::insertAreaEffect(effect);
        }
        m_player.m_strafing_left = key_down;
    }
    if (key_sym == SDLK_e)
    {
        m_player.m_strafing_right = key_down;
    }

    if (key.type == SDL_KEYDOWN)
    {
        static std::unordered_set<EntityId> inserted;
        if (key_sym == SDLK_ESCAPE)
        {
            m_messenger.send(StateChangeEvent{.type = StateChangeEventType::Pause});
        }
        if (key_sym == SDLK_SPACE)
        {
            if (!m_shooting_hook)
            {
                m_shooting_hook = true;
                m_hook_vel = (mouse_pos - m_player.pos);
                m_hook_vel *= m_hook_speed / utils::norm(m_hook_vel);
                m_hook_pos = m_player.pos;
                m_hook_target = m_hook_pos + m_hook_vel / m_hook_speed * m_hook_range;
                RayCastResultTile cast = rayCastMap(g_map, m_hook_pos, m_hook_vel, m_hook_range);
                m_hook_hit = cast.tile != TileType::None;
                if (cast.tile != TileType::None)
                {
                    m_hook_target = cast.pos;
                }
                m_hook_max_travel_time = utils::dist(m_hook_target, m_hook_pos) / m_hook_speed;
                m_hook_travel_time = 0.f;
            }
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
        if (key_sym == SDLK_F1)
        {
            m_selected_player_ability = AbilityId::BluePlasmaBall;
        }
        if (key_sym == SDLK_F2)
        {
            m_selected_player_ability = AbilityId::RedPlasmaBall;
        }
        if (key_sym == SDLK_F3)
        {
            m_selected_player_ability = AbilityId::FrostPath;
        }
        if (key_sym == SDLK_i)
        {
            inserted.insert(m_world.insertEntity());
        }
        if (key_sym == SDLK_b)
        {
            if (m_materials.at(TileType::Uranium) >= 1 && m_materials.at(TileType::Gold) >= 3)
            {
                m_materials.at(TileType::Uranium) -= 1;
                m_materials.at(TileType::Gold) -= 3;
            }
        }
        if (key_sym == SDLK_c)
        {
            Inventory &player_inventory = g_inventories.at(m_player_inventory_id);
            Inventory &player_reaction_inventory = g_inventories.at(m_player_reaction_inventory_id);
            m_ui.get(player_inventory.window_id).visible = !m_ui.get(player_inventory.window_id).visible;
            m_ui.get(player_reaction_inventory.window_id).visible = !m_ui.get(player_reaction_inventory.window_id).visible;
        }
        if (key_sym == SDLK_z)
        {
            createStorage(tileCoordAt(mouse_pos), 4, 4);
        }
        if (key_sym == SDLK_h)
        {
            createBuilding(mouse_pos, 1, BuildingType::MiningHub);
        }
    }
    if (key.type == SDL_KEYUP)
    {
        if (key_sym == SDLK_t)
        {
            GameObjectSpec spec;
            spec.pos = snapToGrid(mouse_pos, SnapMode::Center, SnapMode::Corner);
            spec.size = Vec2{TILE_DIM, TILE_DIM * 2};
            spec.vel = 0.f;
            createMagnetTower(spec);
        }
        if (key_sym == SDLK_g)
        {
            // m_time_slow_factor = 1.f - m_time_slow_factor;
            generateWorld();
            loadChunksAroundPlayer(m_player.pos, m_camera.getView().getSize() * 50);
            smoothWorld();
            for (ChunkId chunk_id = 0; chunk_id < CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT; ++chunk_id)
            {
                g_map.changed_chunk_ids.push_back(chunk_id);
            }
        }
        if (key_sym == SDLK_l)
        {
            m_render_lights = !m_render_lights;
        }
        if (key_sym == SDLK_o)
        {
            m_model = render::loadGLB((std::string{RESOURCES_DIR} + "Cube.glb").c_str());
        }
        if (key_sym == SDLK_k)
        {
            AgentGPU a;
            a.team_id = 1;
            a.max_speed = m_new_enemy_speed;
            a.max_attack_speed = 1.f;
            a.max_damage = 10.f;
            a.radius = m_new_enemy_radius;
            a.health = 100;
            a.max_health = 100;
            a.status |= (1u << 24u);
            a.target_id = 1;
            agents::addEnemies(mouse_pos,
                               std::sqrt(m_new_enemies_count / m_new_enemies_insertion_density),
                               a,
                               m_new_enemies_count);
        }
        if (key_sym == SDLK_u)
        {
            for (int i = 0; i < 1; ++i)
            {
                GameObjectSpec spec;
                spec.pos = mouse_pos;
                createEnemy(spec, EnemyType::SalvoShooter);
            }
        }
        if (key_sym == SDLK_p)
        {
            for (int i = 0; i < 1; ++i)
            {
                GameObjectSpec spec;
                spec.pos = mouse_pos + 3.f * utils::randomPosInBox(-Vec2{TILE_DIM}, Vec2{TILE_DIM});
                createEnemy(spec, EnemyType::SuicideBlob);
            }
        }
        if (key_sym == SDLK_0)
        {
            float radius = TILE_DIM * 50.f;
            float agent_size = TILE_DIM / 4.f;
            int agent_count = radius / agent_size;
            for (int i = 0; i < agent_count; ++i)
            {
                GameObjectSpec spec;
                spec.pos = mouse_pos + utils::randf(radius / 2.f, radius) * utils::angle2dir((i * 6.28f) / agent_count);
                if (tileAt(spec.pos).type == TileType::None)
                {
                    int dice = utils::randi(0, 8);
                    EnemyType type = EnemyType::Blob;
                    if (dice <= 4)
                    {
                        type = EnemyType::Shooter;
                    }
                    if (dice <= 6)
                    {
                        type = EnemyType::SalvoShooter;
                    }
                    else
                    {
                        type = EnemyType::Magi;
                    }
                    createEnemy(spec, type);
                }
            }
        }
        if (key_sym == SDLK_9)
        {
            float radius = TILE_DIM * 20.f;
            float agent_size = TILE_DIM / 4.f;
            int agent_count = radius / agent_size;
            for (int i = 0; i < agent_count; ++i)
            {
                GameObjectSpec spec;
                spec.pos = mouse_pos + utils::randf(radius / 4.f, radius) * utils::angle2dir((i * 6.28f) / agent_count);
                if (tileAt(spec.pos).type == TileType::None)
                {
                    int dice = utils::randi(0, 10);
                    EnemyType type = EnemyType::Blob;
                    if (dice <= 9)
                    {
                        type = EnemyType::Blob;
                    }
                    else
                    {
                        type = EnemyType::Shooter;
                    }
                    createEnemy(spec, type);
                }
            }
        }
        if (key_sym == SDLK_c)
        {
            // fluids::addWaterParticles(mouse_pos, m_particles_size, m_particles_insert_size, m_particles_insert_count);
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
static double s_raycast_time = 0.;
static int s_frame_id = 0;
static double s_collisions_time = 0.;
static double s_max_frame_time = 0.;

std::array<BoneNode, 1000> m_bone_nodes;
TailNodeId g_tail_nodes_count = 0;
TailNodeId g_tail_bone_head = NULL_BONE_NODE;
EntityId g_bone_head_id = 0;
float g_bone_dist = TILE_DIM / 8.f;
void updateBones(float dt)
{
    TailNodeId parent = g_tail_bone_head;
    if (g_tail_bone_head == NULL_BONE_NODE)
    {
        return;
    }
    TailNodeId curr = m_bone_nodes.at(parent).child;
    while (curr != NULL_BONE_NODE)
    {
        BoneNode &node = m_bone_nodes.at(curr);
        const BoneNode &parent_node = m_bone_nodes.at(node.parent);
        curr = node.child;

        Vec2 dr_to_parent = parent_node.pos - node.pos;
        float dist = utils::norm(dr_to_parent);
        Vec2 rel_vel = parent_node.vel - node.vel;
        if (dist > g_bone_dist && utils::dot(rel_vel, dr_to_parent) > 0.f)
        {
            dr_to_parent /= dist;
            node.vel += (dr_to_parent * (dist - g_bone_dist) * dt * 10.f + 0.8 * parent_node.vel * dt);
        }
    }
    curr = m_bone_nodes.at(parent).child;
    while (curr != NULL_BONE_NODE)
    {
        BoneNode &node = m_bone_nodes.at(curr);
        const BoneNode &parent_node = m_bone_nodes.at(node.parent);
        curr = node.child;

        Vec2 dr_to_parent = parent_node.pos - node.pos;
        float dist = utils::norm(dr_to_parent);
        if (dist > g_bone_dist)
        {
            dr_to_parent /= dist;
            node.pos += dr_to_parent * (dist - g_bone_dist) * dt * 10.5f;
        }
    }
    curr = m_bone_nodes.at(g_tail_bone_head).child;
    while (curr != NULL_BONE_NODE)
    {
        BoneNode &node = m_bone_nodes.at(curr);
        curr = node.child;

        node.vel -= 5.2 * node.vel * dt;
        node.pos += node.vel * dt;
    }
}

void drawBones(LayersHolder &layers, Assets &assets)
{
    if (g_tail_bone_head == NULL_BONE_NODE)
    {
        return;
    }
    TailNodeId curr = m_bone_nodes.at(g_tail_bone_head).child;
    int i = 0;
    while (curr != NULL_BONE_NODE)
    {
        BoneNode &node = m_bone_nodes.at(curr);
        curr = node.child;

        BlurredRect r;
        r.pos = node.pos;
        r.scale = {TILE_DIM / 8.f};
        r.corner_radius = 0.5;
        r.fill_color = {0.4, 0.0, 0.4, 0.5};
        r.outline_color = {1., 0., 0.7, 1.};
        r.outline_width = TILE_DIM / 10.f;
        r.depth = -i;
        layers.getCanvas("Unit").drawBatched(r, {}, &assets.shaders.getShader(ShaderId::RoundedRect));
        i++;
    }
}
void initBones(int count)
{
    Vec2 start = {0.f};
    g_tail_bone_head = 0;
    m_bone_nodes.at(g_tail_bone_head).pos = start;
    m_bone_nodes.at(g_tail_bone_head).child = 1;
    for (int i = 1; i <= count; ++i)
    {
        m_bone_nodes.at(i).parent = i - 1;
        m_bone_nodes.at(i).child = i + 1;
        m_bone_nodes.at(i).pos = start - i * Vec2{TILE_DIM / 4.f, 0.f};
    }
    m_bone_nodes.at(count).child = NULL_BONE_NODE;
}

void Game::update(float dt)
{

    m_enemy_system.m_boid_repulsion_strength = m_boid_repulsion_strength;
    m_enemy_system.m_boid_repulsion_radius = m_boid_repulsion_radius;
    m_enemy_system.m_boid_align_strength = m_boid_align_strength;
    m_enemy_system.m_boid_target_strength = m_boid_target_strength;
    m_enemy_system.m_boid_avoid_obstacle_strength = m_boid_avoid_obstacle_strength;
    m_enemy_system.m_boid_avoid_obstacle_dist = m_boid_avoid_obstacle_distance;

    dt *= m_time_slow_factor * g_game_settings.speed;
    m_dt = dt;

    if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_B])
    {
        createTower(m_window.getMouseInWorld(), BuildingType::GunTower);
    }

    // m_bone_nodes.at(g_tail_bone_head).pos = m_world.get(g_bone_head_id).pos;
    // m_bone_nodes.at(g_tail_bone_head).vel = m_world.get(g_bone_head_id).vel;
    // updateBones(dt);

    m_window.m_view = m_camera.getView();
    Vec2 mouse_pos = m_window.getMouseInWorld();
    glm::mat3 world = glm::mat3(1);
    world = glm::translate(world, glm::vec2{mouse_pos.x, mouse_pos.y});
    world = glm::rotate(world, 0.f);
    world = glm::scale(world, glm::vec2(TILE_DIM, TILE_DIM));

    bones::g_skeletons.at(0).world = world;
    bones::animateBones(dt);

    if (m_simulate_water)
    {
        fluids::update(m_dt, m_player.pos);
        m_player_in_water = fluids::playerInWater(m_player.pos);
    }

    if (m_building && m_player_holds_left)
    {
        wires::m_changing_wire_time += dt;
        //! debounce
        if (wires::m_changing_wire_time > 0.f)
        {
            wires::m_changing_wire_time = 0.f;

            TileCoord tile_coord = tileCoordAt(m_window.getMouseInWorld());
            wires::NodeId node_id = wires::findNodeAt(tile_coord);
            if (node_id != wires::NULL_NODE && m_player_holds_left_shift)
            {
                wires::eraseWireNode(node_id);
            }
            if (node_id == wires::NULL_NODE && !m_player_holds_left_shift)
            {
                wires::insertWireNode(tile_coord);
            }
        }
    }
    if (m_shooting_hook && !m_pulling_hook)
    {
        m_hook_pos += m_hook_vel * dt;
        m_hook_travel_time += dt;
        bool at_target = utils::dist(m_hook_target, m_hook_pos) < TILE_DIM / 2.f;
        if (at_target || m_hook_travel_time > m_hook_max_travel_time)
        {
            if (m_hook_hit)
            {
                m_pulling_hook = true;
            }
            else
            {
                m_pulling_hook = false;
            }
            m_shooting_hook = false;
        }
    }
    if (m_pulling_hook)
    {
        m_player.pos += m_hook_vel * dt;
        if (utils::dist(m_player.pos, m_hook_pos) < TILE_DIM / 2.f)
        {
            m_pulling_hook = false;
            m_shooting_hook = false;
        }
    }

    TimeType tic = utils::timeNow();
    s_frame_time = getDt(tic, s_last_tic);
    s_last_tic = tic;

    m_mining_particles.update(dt);
    auto update_particles = [this, dt](ParticleEffectData &data)
    {
        data.particles.setSpawnPos(m_world.get(data.id).pos);
        data.particles.update(dt);
    };
    m_particles.forEach(update_particles);

    // if (m_player_turns_with_mouse)
    {
        Vec2 mouse_pos = m_window.getMouseInWorld();
        Vec2 mouse2player = mouse_pos - m_player.pos;
        mouse2player /= utils::norm(mouse2player);
        float direction = 2.f * (utils::cross(mouse2player, m_player.orient) > 0.f) - 1.f;
        float angle = utils::angleBetween(mouse2player, m_player.orient);
        m_player.orient -= (m_player.orient - turn_responsivity_factor * mouse2player) * turn_speed_factor * dt;
        m_player.orient /= utils::norm(m_player.orient);
    }

    m_camera.update(dt);

    // m_player.update(dt);
    m_player.acc = m_player.m_slow_factor * m_player.m_max_thrust_speed * Vec2{m_right_move - m_left_move, m_up_move - m_down_move};
    if (m_pulling_hook)
    {
        m_player.vel = {0.f};
    }
    // m_player.vel = m_player.m_max_thrust_speed * (m_up_move - m_down_move) * (m_player.orient);
    // utils::truncate(m_player.vel, m_player.m_max_thrust_speed * 0.8);
    m_player.vel += (m_player.acc - m_player.vel * m_player.m_slow_factor) * dt;
    Vec2 vel = m_player.vel; //(1.f - 0.5f * m_player_shooting) * m_player.vel;
    collideWithMap(g_map, m_player.pos, vel, m_player.scale * 2.f,
                   [this](TileCoord coord, Tile &tile)
                   { m_pulling_hook = false; });
    m_player.pos += vel * dt;
    collideWithMap(g_map, m_player.pos, vel, m_player.scale * 2.f);
    m_world.get(m_player_id).pos = m_player.pos;
    m_world.get(m_player_id).vel = vel;
    m_world.get(m_player_id).acc = m_player.orient;
    m_world.get(m_player_id).orient = m_player.orient;
    m_world.get(m_player_id).scale = m_player.scale;
    m_world.checkEntities();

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
    m_enemy_system.preUpdate(dt, m_world.getEntities());

    usePlayerAbilities(dt);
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
        // ((system.updateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())), ...);
    };
    std::apply(update_system, m_systems);
    // m_enemy_system.update(dt, m_world.getEntities());
    // m_world.checkEntities();

    m_particles_manager.update(dt, m_world.getEntities());
    agents::setAgentPos(1, m_player.pos, m_player.vel, m_player.orient);
    agents::update(dt, m_player.pos, mouse_pos);
    static bool first = true;
    if (first || m_continous_flowfield_update)
    {
        pathfinding::update(m_player.pos);
        first = false;
    }
    agents::parseEvents();

    //! post update
    auto postupdate_system = [dt, this](auto &...system)
    {
        ((system.postUpdateI(dt, m_world.getEntities(), m_world.getComponents<typename std::decay_t<decltype(system)>::CompT>())), ...);
    };
    std::apply(postupdate_system, m_systems);
    m_world.checkEntities();
    m_enemy_system.postUpdate(dt, m_world.getEntities());
    m_world.checkEntities();
    m_collision_system.postUpdate(dt, m_world.getEntities());
    m_world.checkEntities();
    m_particles_manager.postUpdate(dt, m_world.getEntities());
    m_world.postUpdate(dt);
    m_world.checkEntities();

    m_scheduler.update(dt);
    m_messenger.distributeMessages();
    m_world.checkEntities();

    m_world.insertQueuedEntities();
    m_world.eraseQueuedEntities();
    m_world.checkEntities();

    //! mining (or some other action)
    if (m_player_mining && m_player_holds_left)
    {
        // m_scheduler.resumeEvent(m_spawner_id);
        RayCastResultTile cast = rayCastMap(g_map, m_player.pos, m_window.getMouseInWorld() - m_player.pos, 1);
        m_mining_particles.setSpawnPos(cast.pos);
        if (cast.coord != m_mined_tile_coord)
        {
            m_mined_tile_coord = cast.coord;
            m_mined_tile = cast.tile;
            m_mine_start_time = m_time;
            m_mining_particles.m_active = true;
            // m_mining_particles.setSpawnPos(Vec2{cast.coord}*TILE_DIM - WORLD_CENTER);
        }
        if (m_time - m_mine_start_time > m_mining_time &&
            m_mined_tile != TileType::None)
        {
            g_map.setTileAt(m_mined_tile_coord, TileType::None);
            m_mining_particles.m_active = false;
            if (m_mined_tile != TileType::Rock)
            {
                Vec2 center_pos = centerPos(m_mined_tile_coord);
                Vec2 throw_dir = utils::randomPosInBox(Vec2{-1, -1}, Vec2{1, 1});
                throw_dir /= utils::norm(throw_dir);
                GameObjectSpec spec{
                    .pos = center_pos,
                    .size = {TILE_DIM / 4.f},
                    .vel = throw_dir * TILE_DIM,
                };
                createPickableItem2(spec, m_mined_tile);
            }
            SoundSystem::play("MineRock");
        }

        // Spawn enemy wave when mining long enough
        m_cumulative_mining_time += dt;
        if (m_cumulative_mining_time > m_enemy_spawn_mining_timer)
        {
            m_cumulative_mining_time = 0.f;

            float radius = TILE_DIM * 30.f;
            float agent_size = TILE_DIM / 4.f;
            int agent_count = 20;
            Vec2 pos = m_player.pos + utils::randf(radius, 2.f * radius) * utils::angle2dir(utils::randf(0.f, 6.28f));
            AgentGPU a;
            a.team_id = 1;
            a.max_speed = 0.02f;
            a.radius = TILE_DIM * 0.15f;
            a.health = 40;
            a.target_id = 1;
            agents::addEnemies(pos, TILE_DIM * 10.25f, a, 200);
            a.max_speed = 0.10f;
            a.radius = TILE_DIM * 0.3f;
            a.health = 100.f;
            agents::addEnemies(pos, TILE_DIM * 40.25f, a, 500);
            // for (int i = 0; i < agent_count; ++i)
            // h{
            //     GameObjectSpec spec;
            //     spec.pos = mouse_pos + utils::randf(radius, 2.f * radius) * utils::angle2dir((i * 6.28f) / agent_count);
            //     if (tileAt(spec.pos).type == TileType::None)
            //     {
            //         int dice = utils::randi(0, 10);
            //         EnemyType type = EnemyType::Blob;
            //         if (dice <= 7)
            //         {
            //             type = EnemyType::Shooter;
            //         }
            //         else if (dice <= 8)
            //         {
            //             type = EnemyType::SuicideBlob;
            //         }
            //         else
            //         {
            //             type = EnemyType::Magi;
            //         }
            //         createEnemy(spec, type, 0);
            //     }
            // }
        }
    }
    else
    {
        m_mined_tile_coord = {0, 0};
        m_mining_particles.m_active = false;
        m_scheduler.pauseEvent(m_spawner_id);
    }

    m_time += dt;
    m_ui.applyLayout(dt);

    s_update_time = utils::getDt(utils::timeNow(), tic);
}

void Game::usePlayerAbilities(float dt)
{
    if (m_player_shooting && m_player_holds_left)
    {
        m_shoot_timer -= dt;
        if (m_shoot_timer < 0.f)
        {
            std::vector<ProjectileGPU> projectiles;
            for (int i = 0; i <= 0; ++i)
            {
                float angle_spread = utils::randf(-0.1f, 0.1f);
                Vec2 dir = utils::rotate(m_world.get(m_player_id).orient, angle_spread);
                ProjectileGPU new_proj;
                new_proj.pos = m_world.get(m_player_id).pos;
                new_proj.vel = dir * m_player_projectile_speed;
                new_proj.damage = m_player_damage;
                new_proj.radius = TILE_DIM / 16.f;
                new_proj.hit_points = 1;
                new_proj.team_id = 0;
                projectiles.push_back(new_proj);
            }
            agents::insertProjectiles(projectiles);
            m_shoot_timer = 1.f / m_player_attack_speed;
            // EntityId proj_id = shootProjectileAtDirection(m_player_id, m_world.get(m_player_id).orient, ProjectileType::BluePlasmaBall, 0);
            // EntityId closest_target_id = m_enemy_system.findMostThreateningVisibleTarget(m_player_id, TILE_DIM * 15.f);
            // if (closest_target_id != NULL_ENTITY)
            // {
            //     // shootProjectileAtTarget(m_player_id, closest_target_id, ProjectileType::BluePlasmaBall, 0);
            //     auto &ability_def = m_enemy_system.m_ability_registry.at((std::size_t)m_selected_player_ability);
            //     // ability_def.on_use(m_player_id, m_enemy_system.m_combat_components.get(m_player_id));
            // }
            // m_shoot_timer = 1.f / m_player_attack_speed;
            // m_enemy_system.m_projectiles.get(proj_id).max_speed = m_player_projectile_speed;
            // Vec2 &vel = m_enemy_system.m_projectiles.get(proj_id).vel;
            // vel = vel / utils::norm(vel) * m_player_projectile_speed;
            // m_enemy_system.m_projectiles.get(proj_id).= m_player_projectile_speed;
        }
    }
    else
    {
        m_shoot_timer = 0.f;
    }
}

void Game::draw(Renderer &window)
{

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

        window.drawSprite(m_bg_sprite);
        window.drawAll();
    }
    m_window.m_view = m_camera.getView();

    render::getShader(render::MapShaderId::Tiles).setUniform("u_mined_tile_coord", utils::Vector2i{m_mined_tile_coord});
    render::getShader(render::MapShaderId::Tiles).setUniform("u_mining_time", (float)(m_time - m_mine_start_time));
    render::renderMap(Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x,
                            m_camera.getPostition().y - m_camera.getView().getScale().y,
                            m_camera.getView().getSize().x,
                            m_camera.getView().getSize().y},
                      m_window,
                      m_layers.getCanvas("Bloom"), 
                      m_assets,
                      m_camera3d
                    );

    m_layers.clearAllLayers();
    auto draw_storage = [this](StorageBuilding &building)
    {
        Vec2 tile_pos = Vec2{building.tile_coord} * TILE_DIM - WORLD_CENTER;
        Vec2 size = Vec2{building.size} * TILE_DIM;

        Rectf bb{tile_pos.x, tile_pos.y, size.x, size.y};
        bool mouse_hovered = bb.contains(m_window.getMouseInWorld());

        BlurredRect rect;
        rect.pos = tile_pos + size / 2.f;
        rect.scale = size / 2.f;
        rect.corner_radius = 0.2;
        rect.fill_color = {1, 1, 1, 1};
        rect.outline_color = mouse_hovered ? Color{0, 0, 1, 1} : Color{0, 0, 0, 1};
        rect.outline_width = size.x / 10.f;
        m_layers.getCanvas("Unit").drawBatched(rect, {}, &m_assets.shaders.getShader(ShaderId::RoundedRect));
    };
    m_storages.forEach(draw_storage);

    auto draw_particles = [this](ParticleEffectData &data)
    {
        data.particles.draw(*data.p_canvas);
    };
    m_particles.forEach(draw_particles);

    m_mining_particles.draw(m_layers.getCanvas("UnitTop"));
    if (m_player_mining && m_player_holds_left)
    {
        Vec2 mining_dir = m_window.getMouseInWorld() - m_player.pos;
        RayCastResultTile cast = rayCastMap(g_map, m_player.pos, mining_dir, 1.f);
        BlurredRect laser;
        if (cast.tile != TileType::None)
        {
            laser.pos = (cast.pos + m_player.pos) / 2.f;
            laser.scale = {cast.distance / 2.f, TILE_DIM * 0.38f};
            laser.angle = utils::dir2angle(mining_dir);
            laser.fill_color = {4, 6, 0.5, 0.5};
            laser.outline_color = {10, 5, 0, 1.};
            laser.outline_width = TILE_DIM * 0.4f;
            laser.corner_radius = 0.2f;
            m_layers.getCanvas("UnitTop").drawBatched(laser, {}, &m_assets.shaders.getShader(ShaderId::MiningLaser));
        }
    }

    m_layers.setView(m_camera.getView());
    m_player.draw(m_layers, m_assets);

    Vec2 mouse_pos = m_window.getMouseInWorld();
    if (m_player_mining)
    {
        RayCastResultTile cast = rayCastMap(g_map, m_player.pos, mouse_pos - m_player.pos, 1.f);
        // m_layers.getCanvas("UnitTop").drawLineBatched(m_player.pos, cast.pos, TILE_DIM / 40.f, Color{0, 1, 0, 1});
    }

    if (m_shooting_hook || m_pulling_hook)
    {
        m_layers.getCanvas("UnitTop").drawLineBatched(m_player.pos, m_hook_pos, TILE_DIM / 10.f, Color{0.3, 0.3, 0.3, 1});
        m_layers.getCanvas("UnitTop").drawCricleBatched(m_hook_pos, TILE_DIM / 4.f, Color{1., 1.0, 1.0, 1});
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

    for (wires::WireNode &node : wires::getNodes())
    {
        if (node.active)
        {
            Sprite node_sprite = wires::getNodeSprite(node);
            m_layers.getCanvas("UnitTop").drawSprite(node_sprite);
        }
    }

    //! draw player health bar
    BlurredRect health_bar;
    health_bar.pos = m_player.pos + Vec2{0.f, m_player.scale.y};
    health_bar.scale = {m_player.scale.x * 1.5, m_player.scale.x * 1.5f / 8.f};
    health_bar.fill_color = {1, 0, 0, 0.8};
    health_bar.outline_color = {1.0, 0.5, 0.1, 1};
    health_bar.corner_radius = 0.2;
    health_bar.outline_width = health_bar.scale.x * 0.05;
    health_bar.depth = 0;
    float hp = m_enemy_system.getCombat(m_player_id).health;
    float max_hp = m_enemy_system.getCombat(m_player_id).max_health;
    //! background
    m_layers.getCanvas("UnitTop").drawBatched(health_bar, {}, nullptr);
    health_bar.fill_color = {0, 1, 0, 1.0};
    health_bar.outline_color = {0.0, 0.0, 0.0, 0};
    health_bar.depth = 1;
    float scale = health_bar.scale.x * 0.95;
    float diff = health_bar.scale.x * 0.05;
    health_bar.scale.x = scale * (hp / max_hp);
    health_bar.scale.y = health_bar.scale.y - diff / 2.f;
    float left_pos = health_bar.pos.x - scale;
    health_bar.pos.x = left_pos + health_bar.scale.x;
    m_layers.getCanvas("UnitTop").drawBatched(health_bar, {}, nullptr);

    // std::get<NavigationSystem>(m_systems).draw(m_layers.getCanvas("UnitTop"), m_world.getEntities());
    // m_particles_manager.draw(m_layers.getCanvas("Bloom"), m_camera.getView(), m_assets);
    // m_enemy_system.draw(m_layers, m_assets);
    // drawPathfinder(m_player.pos, m_layers.getCanvas("UnitTop"), m_assets);

    // m_shiny_particles_manager.draw(m_layers.getCanvas("Bloom"), m_camera.getView(), m_assets);
    m_window.m_blend_factors = {BlendFactor::One, BlendFactor::OneMinusSrcAlpha};
    m_camera3d.target = glm::vec3(m_player.pos.x, m_player.pos.y,0.);
    agents::draw(m_window, m_layers, m_assets, m_camera3d.viewProj());
    agents::drawLights();
    // m_layers.drawInto(m_window);
    m_particles_manager.draw(m_window,  m_assets, m_camera3d.viewProj());

    if (m_show_flowfield)
    {
        pathfinding::draw(m_window);
    }
    if (m_show_paths)
    {
        for (std::size_t i = 1; i < m_path.size(); ++i)
        {
            m_window.drawLineBatched(m_path.at(i), m_path.at(i - 1), TILE_DIM / 15.f, Color{0, 1, 1, 0.6});
            m_window.drawCricleBatched(m_path.at(i), TILE_DIM / 8.f, Color{0, 1, 1, 0.6});
        }
        m_window.drawAll();
    }

    if (m_render_lights)
    {
        RectangleSimple r;
        r.setPosition(m_window.m_view.getCenter());
        r.setScale(2.f * m_window.m_view.getScale());
        r.m_color = m_light_mask_color;
        m_window.drawRectangle(r);
        m_window.drawAll();
        render::renderLights(m_player.pos,
                             m_window,
                             m_assets);
    }
    g_map.changed_chunk_ids.clear();
    
    agents::draw3d(m_window, m_camera3d, m_model);

    devui::draw(m_window.getTargetSize(), *this);

    auto tic_ui = utils::timeNow();
    drawUI();
    m_window.m_view = old_view;

    drawGameUI();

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
    auto die_first = [this](EntityId id1, EntityId id2, CollisionData c_data)
    {
        m_world.eraseEnqueue(id1);
    };
    auto die_second = [this](EntityId id1, EntityId id2, CollisionData c_data)
    {
        m_world.eraseEnqueue(id2);
    };
    m_collision_system.registerResolver(ResolverType::Player, ResolverType::Pickup, die_second);
    m_collision_system.registerResolver(ResolverType::Player, ResolverType::EnemyProjectile, die_second);
    m_collision_system.registerResolver(ResolverType::Player, ResolverType::Projectile, die_second);
    m_collision_system.registerResolver(ResolverType::Projectile, ResolverType::StaticObstacle, die_first);

    auto &animation_system = std::get<AnimationSystem>(m_systems);
    auto &atlases = m_assets.atlases;
    animation_system.registerAnimation(atlases.getTexture(TextureId::LongShield),
                                       atlases.getAtlas(TextureId::LongShield),
                                       "LongShield");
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
    fps.m_color = {255, 0, 0, 255};
    fps.m_edge_color = {0, 0, 0, 255};
    fps.setPosition(window_size.x * 4.f / 5.f, window_size.y * 4.f / 5.f);
    float line_height = fps.getFont()->getLineHeight() * 0.6;
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Entiyt Count: " + std::to_string(agents::g_entity_count));
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Draw: " + std::to_string(s_draw_time) + " ms");
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Update: " + std::to_string(s_update_time) + " ms");
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("Entity Count: " + std::to_string(m_enemy_system.m_component_count));
    m_window.drawText2(fps);
    fps.setPosition(fps.getPosition().x, fps.getPosition().y - line_height);
    fps.setText("In water: " + std::to_string(m_player_in_water));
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
        TileType type = *(TileType *)el.content;

        uint32_t amount = m_materials.at(type);

        std::string amount_string = std::to_string(amount);
        Text amount_text{m_assets.fonts.begin()->second.get(), amount_string};
        amount_text.setPosition(el.getCenter());
        params.canvas.drawText2(amount_text);
    };

    static std::array resources_types = {
        TileType::Gold,
        TileType::Uranium};

    auto [gold, gold_id] = m_ui.addElementToBack2(resources_bar_id);
    gold.size_strategy_x = 200.f;
    gold.size_strategy_y = 50.f;
    gold.content = &resources_types[0];
    gold.draw = draw_resource_amount;

    auto [gold_text, gold_text_id] = m_ui.addElementToBack2(resources_bar_id);
    gold_text.size_strategy_x = 200.f;
    gold_text.size_strategy_y = 50.f;
    gold_text.content = &resources_types[1];
    gold_text.draw = draw_resource_amount;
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
        bloom_layer.addEffect(std::make_unique<BloomPhysical>(width, height, bloom_options));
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

    m_world.insertComponent(new_id, s_comp);
    BuildingComponent b_comp;
    b_comp.offensive = false;
    b_comp.rotates = false;
    b_comp.pos = tileCoordAt(spec.pos);
    b_comp.size = {1, 2};
    b_comp.type = BuildingType::LightTower;
    CombatComponent c_comp;
    c_comp.team_id = 0;
    c_comp.health = 100.f;
    m_enemy_system.insertBuilding(new_id, b_comp, c_comp);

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

EntityId Game::createEnemy(GameObjectSpec spec, EnemyType type, EntityId attack_target, uint8_t team_id)
{
    EntityId new_id = m_world.insertEntity();
    Entity &enemy = m_world.get(new_id);

    enemy.pos = spec.pos;
    enemy.vel = spec.vel;
    enemy.scale = {m_enemy_system.m_enemy_templates.at((int)type).radius};

    CombatComponent comb_comp;
    comb_comp.type = std::underlying_type_t<EnemyType>(type);
    comb_comp.attack_target = attack_target;
    comb_comp.team_id = team_id;

    AgentComponent e_comp;
    e_comp.type = type;
    e_comp.goal_pos = m_player.pos;
    e_comp.next_nav_pos = m_player.pos;

    auto on_death = [this](EntityId id)
    {
        SoundSystem::play(utils::randomValue(std::vector<std::string>{"Pop0", "Pop1", "Pop2"}));
    };
    m_world.insertOnDeathCallback(new_id, on_death);

    m_world.insertComponent(new_id);
    m_enemy_system.insert(new_id, e_comp, comb_comp);

    if (type == EnemyType::Magi)
    {
        GPUParticleEmitter emitter;
        emitter.emitter = [this](Vec2 pos, EntityId owner_id, float time)
        {
            GPUParticle particle;
            const Entity &entity = m_world.get(owner_id);

            particle.pos = pos + utils::randf(0, TILE_DIM / 16.f) * utils::angle2dir(utils::randf(0, 6.28f));
            particle.color1 = ColorByte{255, 110, 10, 60};
            particle.color2 = ColorByte{255, 79, 20, 0};
            particle.size = {TILE_DIM * 0.10f};
            particle.angle = utils::randf(0, 6.f);
            particle.vel = utils::randf(0.3f * TILE_DIM, TILE_DIM * 0.5f) * utils::rotate(entity.orient, utils::randf(-3.14f / 4.f, 3.14f / 4.f));
            particle.v1 = 0.5;
            particle.v2 = particle.size.x * 0.1f;
            particle.life_time = 0.6f;
            return particle;
        };
        emitter.active = false;
        GPUParticleUpdateData gpu_data;
        gpu_data.sprite_id = m_assets.atlases.getSpriteAtlasIndex(spriteId("circle_03"));
        gpu_data.angle_vel = 10.f;
        gpu_data.alpha_change_speed1 = -0.15f / 0.6f;
        gpu_data.size_change_speed = -Vec2{TILE_DIM * 0.1f / 0.6f};
        emitter.spawn_period = 0.002;

        ParentOffsetComponent offset_comp;
        offset_comp.turns_with_parent = true;
        EntityId particles_left_id = m_world.insertEntity(new_id);
        offset_comp.offset = {enemy.scale.x * 0.7, enemy.scale.y * 0.7};
        m_world.insertComponent(particles_left_id, offset_comp);
        m_particles_manager.insert(particles_left_id, emitter, gpu_data);

        EntityId particles_right_id = m_world.insertEntity(new_id);
        offset_comp.offset = {enemy.scale.x * 0.7, -enemy.scale.y * 0.7};
        m_world.insertComponent(particles_right_id, offset_comp);
        m_particles_manager.insert(particles_right_id, emitter, gpu_data);

        auto destroy_particles = [this](EntityId id)
        {
            m_particles_manager.erase(id);
        };
        m_world.insertOnDeathCallback(particles_left_id, destroy_particles);
        m_world.insertOnDeathCallback(particles_right_id, destroy_particles);

        EntityId tentacles_id = m_world.insertEntity(new_id);
        m_world.get(tentacles_id).pos = spec.pos;
        ParentOffsetComponent o_comp;
        o_comp.offset = {-enemy.scale.y * 0.8f, 0.f};
        o_comp.turns_with_parent = true;
        TentaclesComponent tentacles_comp;
        for (int i = 0; i < 15; ++i)
        {
            tentacles_comp.tentacles.push_back(TentacleLink{
                .distance = TILE_DIM / 8.f,
                .collision_radius = TILE_DIM / 20.f,
                .pos = spec.pos + Vec2{TILE_DIM / 20.f * i, 0.f},
                .vel = {0.f},
            });
        }
        m_world.insertComponent(tentacles_id, o_comp);
    }

    return new_id;
}

EntityId Game::createBullet(GameObjectSpec spec, ResolverType type, EntityId parent)
{
    EntityId new_id = m_world.insertEntity(parent);
    Entity &bullet = m_world.get(new_id);

    bullet.pos = spec.pos;
    bullet.acc = spec.vel;
    bullet.vel = spec.vel;
    bullet.orient = spec.orient;
    bullet.scale = spec.size / 2.f;

    RectComponent s_comp;
    s_comp.p_canvas = m_layers.getCanvasP("Bloom");
    s_comp.rect = BlurredRect{
        .fill_color = {0.7, 0.7, 0., 1.},
        .outline_color = {2.0, 0.7, 0.1, 1.},
        .corner_radius = 0.2,
        .outline_width = spec.size.y,
    };
    CollisionComponent c_comp;
    c_comp.resolver = type;
    c_comp.on_wall_collision = [this, new_id, type](TileCoord, Tile &tile)
    {
        if (tile.type == TileType::Building && type == ResolverType::Projectile)
        {
            return;
        }
        m_world.eraseEnqueue(new_id);
    };
    c_comp.on_collision = [this, new_id](EntityId id)
    {
        Entity &collided = m_world.get(id);
        Entity bullet = m_world.get(new_id);
        Vec2 dr = collided.pos - bullet.pos;
        dr /= utils::norm(dr);
        collided.vel += dr * TILE_DIM * 8.f;
    };

    // MotionComponent m_comp;
    // m_comp.max_vel = TILE_DIM * 20.f;
    // m_comp.break_factor = 0.f;
    LifetimeComponent l_comp = {.life_time = 10.f};

    m_world.insertComponent(new_id, s_comp, c_comp, l_comp, IntegrationComponent{});

    return new_id;
}

EntityId Game::shootRedPlasmaBall(GameObjectSpec spec, uint8_t team_id, EntityId parent)
{
    EntityId new_id = m_world.insertEntity(parent);
    Entity &bullet = m_world.get(new_id);

    bullet.pos = spec.pos;
    bullet.acc = spec.vel;
    bullet.vel = spec.vel;
    bullet.orient = spec.orient;
    bullet.scale = spec.size / 2.f;

    Projectile proj;
    proj.type = (uint8_t)ProjectileType::RedPlasmaBall;
    proj.pos = spec.pos;
    proj.vel = spec.vel;
    proj.team_id = team_id;
    proj.shooter = parent;
    proj.status.setBit<ProjectileStatus::Indestructible>();
    m_enemy_system.insertProjecitle(new_id, proj);

    return new_id;
}

EntityId Game::shootProjectileAtDirection(EntityId shooter_id, Vec2 dir, ProjectileType type, uint8_t team_id)
{
    const Entity &shooter = m_world.get(shooter_id);

    EntityId new_id = m_world.insertEntity(shooter_id);
    Entity &bullet = m_world.get(new_id);

    const ProjectileTemplate &bullet_def = m_enemy_system.m_projectile_templates.at((int)type);

    bullet.pos = shooter.pos;
    bullet.acc = dir;
    bullet.vel = dir * bullet_def.max_speed;
    bullet.orient = dir;
    bullet.scale = {bullet_def.radius};

    Projectile proj;
    proj.type = (uint8_t)type;
    proj.pos = bullet.pos;
    proj.vel = bullet.orient * bullet_def.max_speed;
    proj.team_id = team_id;
    proj.shooter = shooter_id;
    m_enemy_system.insertProjecitle(new_id, proj);

    bullet_def.factory(new_id, team_id, m_world, m_layers, m_assets);

    return new_id;
}

EntityId Game::shootProjectileAtTarget(EntityId shooter_id, EntityId target_id, ProjectileType type, uint8_t team_id)
{
    if (target_id == NULL_ENTITY)
    {
        return NULL_ENTITY;
    }
    const Entity &shooter = m_world.get(shooter_id);
    const Entity &target = m_world.get(target_id);
    Vec2 dr = target.pos - shooter.pos;
    dr /= utils::norm(dr) + TILE_DIM * 0.001f;

    EntityId new_id = m_world.insertEntity(shooter_id);
    Entity &bullet = m_world.get(new_id);

    const ProjectileTemplate &bullet_def = m_enemy_system.m_projectile_templates.at((int)type);

    bullet.pos = shooter.pos;
    bullet.acc = dr;
    bullet.vel = dr * bullet_def.max_speed;
    bullet.orient = dr;
    bullet.scale = {bullet_def.radius};

    Projectile proj;
    proj.type = (uint8_t)type;
    proj.pos = bullet.pos;
    proj.vel = bullet.orient * bullet_def.max_speed;
    proj.team_id = team_id;
    proj.shooter = shooter_id;
    m_enemy_system.insertProjecitle(new_id, proj);

    bullet_def.factory(new_id, team_id, m_world, m_layers, m_assets);

    return new_id;
}

EntityId Game::shootLaserRay(GameObjectSpec spec, uint8_t team_id, EntityId parent)
{
    EntityId new_id = m_world.insertEntity(parent);
    Entity &bullet = m_world.get(new_id);

    bullet.pos = spec.pos;
    bullet.acc = spec.vel;
    bullet.vel = spec.vel;
    bullet.orient = spec.orient;
    bullet.scale = spec.size / 2.f;

    RectComponent s_comp;
    s_comp.p_canvas = m_layers.getCanvasP("Unit");
    s_comp.rect = BlurredRect{
        .fill_color = {0, 0, 0.6, 0.3},
        .outline_color = {0.0, 1.0, 0.7, 1.},
        .corner_radius = 0.10,
        .outline_width = spec.size.y / 2.f,
    };

    ParentOffsetComponent offset_comp;
    offset_comp.turns_with_parent = false;

    LifetimeComponent l_comp = {.life_time = 2.f};
    RayAttack ray;
    ray.type = (uint8_t)RayType::FirePath;
    ray.pos = spec.pos;
    ray.team_id = team_id;
    ray.orient = spec.orient;
    ray.shooter = parent;
    m_world.insertOnDeathCallback(new_id, [&, this](EntityId id)
                                  { m_enemy_system.m_rays.erase(id); });
    m_enemy_system.insertRay(new_id, ray);

    m_world.insertComponent(new_id, s_comp, l_comp);

    // GPUParticleEmitter emitter;
    // emitter.emitter = [this](Vec2 pos, EntityId owner_id, float time)
    // {
    //     GPUParticle particle;
    //     const Entity &entity = m_world.get(owner_id);

    //     particle.pos = pos - entity.orient * 1.3f * entity.scale.x;
    //     particle.acc = {0.f};
    //     particle.color1 = Color{1.0f, 0.4f, 0.1l, 0.1f};
    //     particle.color2 = Color{1.0f, 0.3f, 0.1f, 0.0f};
    //     particle.size = {TILE_DIM * 0.20f};
    //     particle.angle = utils::randf(0, 6.f);
    //     particle.vel = 0.8f * entity.vel + utils::randf(1 * TILE_DIM, TILE_DIM * 2.f) * utils::rotate(-entity.orient, utils::randf(-3.14f / 4.f, 3.14f / 4.f));
    //     particle.v1 = 0.5;
    //     particle.v2 = particle.size.x * 0.1f;
    //     particle.life_time = 0.4f;
    //     return particle;
    // };
    // emitter.spawn_period = 0.01f;
    // GPUParticleUpdateData gpu_data;
    // gpu_data.sprite_id = m_assets.atlases.getSpriteAtlasIndex(spriteId("fire_01"));
    // gpu_data.angle_vel = 10.f;
    // emitter.spawn_period = 0.002;
    // // m_particles_manager.insert(m_player_id, emitter, gpu_data);

    return new_id;
}

EntityId Game::shootFireBall(GameObjectSpec spec, uint8_t team_id, EntityId parent)
{
    EntityId new_id = m_world.insertEntity(parent);
    Entity &bullet = m_world.get(new_id);

    bullet.pos = spec.pos;
    bullet.acc = spec.vel;
    bullet.vel = spec.vel;
    bullet.orient = spec.orient;
    bullet.scale = spec.size / 2.f;

    Projectile proj;
    proj.type = (uint8_t)ProjectileType::FireBall;
    proj.pos = spec.pos;
    proj.vel = spec.vel;
    proj.team_id = team_id;
    proj.shooter = parent;
    m_world.insertOnDeathCallback(new_id, [&, this](EntityId id) {});
    m_enemy_system.insertProjecitle(new_id, proj);

    return new_id;
}

EntityId Game::createRocket(GameObjectSpec spec, ResolverType type, EntityId parent)
{
    EntityId new_id = m_world.insertEntity(parent);
    Entity &bullet = m_world.get(new_id);

    bullet.pos = spec.pos;
    bullet.acc = spec.vel;
    bullet.orient = spec.orient;
    bullet.scale = spec.size / 2.f;

    SpriteComponent s_comp;
    s_comp.p_canvas = m_layers.getCanvasP("Unit");
    s_comp.sprite = m_assets.atlases.getSpriteDrawable("Rocket");
    s_comp.textures = m_assets.atlases.getTextures("Rocket");
    CollisionComponent c_comp;
    c_comp.resolver = type;
    c_comp.on_wall_collision = [this, new_id](TileCoord, Tile &tile)
    {
        m_world.eraseEnqueue(new_id);
    };

    TargetComponent t_comp;
    t_comp.targetting_strength = 300.f;
    t_comp.p_target = &m_player;
    t_comp.on_reaching_target = [this](EntityId id)
    {
        m_world.eraseEnqueue(id);
    };

    MotionComponent m_comp;
    m_comp.max_vel = TILE_DIM * 10.f;
    LifetimeComponent l_comp = {.life_time = 10.f};

    m_world.insertComponent(new_id, t_comp, s_comp, c_comp, m_comp, l_comp, IntegrationComponent{});

    return new_id;
}

EntityId Game::createShield(EntityId parent_id, float duration)
{
    EntityId new_id = m_world.insertEntity(parent_id);
    Entity &parent = m_world.get(parent_id);
    Entity &shield = m_world.get(new_id);

    shield.pos = parent.pos;
    shield.vel = parent.vel;
    shield.scale = parent.scale * 1.4f;

    ParentOffsetComponent offset_comp;
    AnimationComponent a_comp;
    a_comp.id = "LongShield";
    a_comp.cycle_duration = 0.4f;
    CollisionComponent c_comp;
    c_comp.resolver = ResolverType::Enemy;
    LifetimeComponent l_comp = {.life_time = 3.f};
    m_world.insertComponent(new_id, a_comp, offset_comp, l_comp);

    return new_id;
}

enum class SubstanceId
{
    //! gases
    O2 = 0,
    N2,
    H2,
    CH4,
    CO2,

    //! liquids
    H2O,
    NH3,
    HNO3,

    //! non-metals/half-metals
    C,
    Si,
    P,

    //! building metals
    Al,
    Fe,
    Ti,

    //! special metals
    Mn,
    Co,
    Ni,
    Pt,
    Cu,
    Ag,
    Au,
    Count,
    //! Weapons
};

std::array<const char *, (int)SubstanceId::Count> g_substance_names = {
    "Oxygen",
    "Nitrogen",
    "Hydrogen",
    "Methane",
    "Carbon Dioxide",
    "Water",
    "Ammonia",
    "Nitric Acid",
    "Carbon",
    "Silicone",
    "Phosphorus",
    "Alluminium",
    "Iron",
    "Titanium",
    "Manganese",
    "Cobalt",
    "Nickel",
    "Platinum",
    "Copper",
    "Silver",
    "Gold",
};

struct Substance
{
    SubstanceId id;
    int amount = 0;
};

enum class EquipmentId
{
    Drill,
    Bomb,
    Count,
};

enum class WeaponId
{
    Rocket,
    Laser,
    //...
};

struct WeaponData
{
};

struct ReactionSpecies
{
    SubstanceId substance;
    float stoichiometry;
};
struct Reactor
{
    std::vector<ReactionSpecies> reactants;
    std::vector<ReactionSpecies> products;

    float reaction_time = 1.f; // reaction exchanges per second
    float time = 0.f;

    void update(float dt)
    {
        time += dt;
        if (time >= reaction_time)
        {
            time = 0.f;
        }
    }
};
struct ProductionNode
{
    enum Type
    {
        Source,
        Reactor,
        Storage
    };

    std::vector<ProductionNode> connections;
};

static void drawItem(const ui::UIElement &element, ui::DrawParams &params)
{
    BlurredRect rect;
    rect.pos = element.getCenter();
    rect.scale = element.size / 2.f;
    rect.fill_color = element.mouse_hovered ? Color{0, 0.5, 0, 0.7} : Color{0.5, 0.5, 0.5, 0.3};
    rect.corner_radius = 0.2;
    rect.depth = params.depth;
    params.canvas.drawBatched(rect, {}, &params.assets.shaders.getShader(ShaderId::RoundedRect));

    if (!element.content)
    {
        return;
    }

    auto &content = *(ItemLocationId *)element.content;

    if (content.inventory == NULL_INVENTORY ||
        content.id_in_inventory == NULL_ITEM)
    {
        return;
    }

    Inventory &inv = g_inventories.at(content.inventory);
    InventoryItem &item = inv.items.at(content.id_in_inventory);
    Sprite &icon = g_inventory_entries.at(item.id).icon;
    icon.setPosition(rect.pos);
    icon.setScale(rect.scale);
    params.layers.getCanvas("Unit").drawSprite(icon);
}

static void drawBackground(const ui::UIElement &element, ui::DrawParams &params)
{
    BlurredRect rect;
    rect.pos = element.getCenter();
    rect.scale = element.getContentSize() / 2.f;
    rect.fill_color = Color{0.3, 0.3, 0.3, 1.};
    rect.corner_radius = 0.1;
    rect.depth = params.depth;
    params.canvas.drawBatched(rect, {}, &params.assets.shaders.getShader(ShaderId::RoundedRect));
}

static void drawArrow(const ui::UIElement &element, ui::DrawParams &params)
{
    // auto& content = *(InventoryItem*)element.content;

    BlurredRect rect;
    rect.pos = element.getCenter();
    rect.scale = {element.size.x / 2.f, element.size.y / 10.f};
    rect.fill_color = element.mouse_hovered ? Color{0, 0.5, 0, 0.7} : Color{0.5, 0.5, 0.5, 0.3};
    rect.corner_radius = 0.0;
    rect.depth = params.depth;
    params.canvas.drawBatched(rect, {}, &params.assets.shaders.getShader(ShaderId::RoundedRect));

    rect.pos.x += element.size.x / 2.f;
    rect.scale.x = element.size.x / 6.f;
    // rect.angle = -3.141592/4.f;
    // params.layers.getCanvas("Unit").drawBatched(rect, "roundedRect");
    // params.layers.getCanvas("Unit").drawBatched(rect, "roundedRect");
}
static void drawPlus(const ui::UIElement &element, ui::DrawParams &params)
{
    // auto& content = *(InventoryItem*)element.content;

    BlurredRect rect;
    rect.pos = element.getCenter();
    rect.scale = {element.size.x / 2.f, element.size.y / 10.f};
    rect.fill_color = element.mouse_hovered ? Color{0, 0.5, 0, 0.7} : Color{0.5, 0.5, 0.5, 0.3};
    rect.corner_radius = 0.0;
    rect.depth = params.depth;
    auto &target = params.layers.getCanvas("Unit");
    params.canvas.drawBatched(rect, {}, &params.assets.shaders.getShader(ShaderId::RoundedRect));
    rect.angle = 3.141592 / 2.f;
    params.canvas.drawBatched(rect, {}, &params.assets.shaders.getShader(ShaderId::RoundedRect));
}

ui::UIElementId Game::makeInventoryUIRect(ui::UI &ui, ui::UIElementId parent_id, InventoryId inventory_id)
{
    auto [item, item_ui_id] = ui.addElementToBack2(parent_id);

    item.layout.margin = {ITEM_MARGIN};
    item.size_strategy_x = ITEM_SIZE;
    item.size_strategy_y = ITEM_SIZE;

    item.content = nullptr;
    item.draw = drawItem;

    ui::MouseButtonDownCallback on_mouse_down = {
        [=](const SDL_MouseButtonEvent &, ui::UIElement &, utils::Vector2f, void *)
        {
            auto &target_inv_items = g_inventories.at(inventory_id).items;
            auto overlaps = [item_ui_id](const InventoryItem &item)
            {
                return item.ui_id == item_ui_id;
            };
            InventoryItemId item_inv_id = target_inv_items.find(overlaps);
            if (item_inv_id == NULL_ITEM)
            {
                return ui::EventListenerResult::ConsumeEvent;
            }

            s_grabbed_item_location = {inventory_id, item_inv_id};
            target_inv_items.at(item_inv_id).is_grabbed = true;
            return ui::EventListenerResult::ConsumeEvent;
        }};
    ui::MouseButtonUpCallback on_mouse_up = {
        [=, this](const SDL_MouseButtonEvent &, ui::UIElement &, utils::Vector2f, void *)
        {
            Inventory &target_inv = g_inventories.at(inventory_id);
            auto &target_inv_items = target_inv.items;

            auto overlaps = [item_ui_id](const InventoryItem &item)
            {
                return item.contains(item_ui_id);
            };
            InventoryItemId target_item_id = target_inv.items.find(overlaps);

            bool no_overlap = target_item_id == NULL_ITEM;
            bool item_grabbed = s_grabbed_item_location.inventory != NULL_INVENTORY &&
                                s_grabbed_item_location.id_in_inventory != NULL_ITEM;
            if (item_grabbed)
            {
                Inventory &source_inv = g_inventories.at(s_grabbed_item_location.inventory);
                auto &source_inv_items = source_inv.items;
                InventoryItem item = source_inv_items.at(s_grabbed_item_location.id_in_inventory);
                ui::UIElementId source_ui_id = item.ui_id;
                item.is_grabbed = false;
                if (no_overlap)
                {
                    //! move from old inventory/spot to the new one
                    eraseFromInventory(source_inv, s_grabbed_item_location.id_in_inventory);
                    insertToInventory(target_inv, item, item_ui_id);
                }
                else if (item_ui_id != source_ui_id)
                {
                    InventoryItem target_item = target_inv_items.at(target_item_id);
                    //! swap with overlapped item
                    eraseFromInventory(source_inv, s_grabbed_item_location.id_in_inventory);
                    eraseFromInventory(target_inv, target_item_id);
                    insertToInventory(target_inv, item, item_ui_id);
                    insertToInventory(source_inv, target_item, source_ui_id);
                }
                source_inv_items.at(s_grabbed_item_location.id_in_inventory).is_grabbed = false;
            }
            s_grabbed_item_location = {NULL_INVENTORY, NULL_ITEM};
            return ui::EventListenerResult::ConsumeEvent;
        }};
    ui.addListener(item_ui_id, ui::EventListener{.callback = on_mouse_down});
    ui.addListener(item_ui_id, ui::EventListener{.callback = on_mouse_up});

    //! add to available ui_ids
    g_inventories.at(inventory_id).ui_ids.insert(item_ui_id);

    return item_ui_id;
}

void Game::eraseFromInventory(Inventory &inventory, InventoryItemId item_id)
{
    ui::UIElement &items_grid = m_ui.get(inventory.grid_id);

    if (inventory.items.erase(item_id))
    {
        inventory.ui_ids.insert(inventory.items.at(item_id).ui_id);
    }
}

InventoryItemId Game::insertToInventory(Inventory &inventory, InventoryItem item, ui::UIElementId position_id)
{
    ui::UIElement &items_grid = m_ui.get(inventory.grid_id);
    if (inventory.ui_ids.empty())
    {
        //! inventory is full
        return NULL_ITEM;
    }
    item.ui_id = position_id;
    inventory.ui_ids.erase(position_id);
    item.is_grabbed = false;
    return inventory.items.insert(item);
}

InventoryItemId Game::insertToInventory(Inventory &inventory, InventoryItem item)
{
    ui::UIElement &items_grid = m_ui.get(inventory.grid_id);
    if (inventory.ui_ids.empty())
    {
        //! inventory is full
        return NULL_ITEM;
    }
    ui::UIElementId empty_ui_id = *inventory.ui_ids.begin();

    return insertToInventory(inventory, item, empty_ui_id);
}

void Game::initializeEnemySuicide()
{
    AgentTemplate enemy_def;
    enemy_def.ai.on_target_appearance = [this](EntityId id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        Entity &enemy = m_world.get(id);
        enemy.acc *= 3.f;
        enemy.vel *= 5.f;

        comp.max_speed = TILE_DIM * 10.f;
        TargetComponent t_comp;
        t_comp.target_pos = m_enemy_system.get(id).next_nav_pos;
        t_comp.targetting_strength = 20.f;
        t_comp.on_reaching_target = [&, this](EntityId id)
        {
            //! activate BOOM!
            m_enemy_system.m_action_components.get(id).performing_action = true;
            m_enemy_system.m_action_components.get(id).selected_ability_index = 0;
        };
        m_world.insertComponent(id, t_comp);
        comp.setStateBit<AgentAiState::PhasedMove>(true);
        combat_comp.combat_state.setBit<CombatState::InCombat>();
    };
    enemy_def.vision_range = TILE_DIM * 10.f;
    enemy_def.attack_range = TILE_DIM / 2.f;
    enemy_def.max_speed = TILE_DIM * 7.f;
    m_enemy_system.m_combat_templates.at((int)EnemyType::Suicide).abilities.push_back(AbilityId::SuicideBoom);
    m_enemy_system.m_enemy_templates.at((int)EnemyType::Suicide) = enemy_def;

    enemy_def.vision_range = TILE_DIM * 5.f;
    enemy_def.attack_range = TILE_DIM * 0.1f;
    enemy_def.max_speed = TILE_DIM * 4.f;
    enemy_def.ai.on_target_appearance = [this](EntityId id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        combat_comp.combat_state.setBit<CombatState::InCombat>();
        m_enemy_system.m_action_components.get(id).action_animation_duration = 0.f;
        comp.max_speed = TILE_DIM * 8.f;
    };
    enemy_def.ai.on_target_disappearance = [=, this](EntityId id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        comp.max_speed = enemy_def.max_speed;
    };
    m_enemy_system.m_enemy_templates.at((int)EnemyType::SuicideBlob) = enemy_def;
    m_enemy_system.m_combat_templates.at((int)EnemyType::SuicideBlob).abilities = {AbilityId::SuicideBoom};
}

void Game::initializeEnemyTemplates()
{
    initializeEnemySuicide();

    //! initialize blobs
    AgentTemplate shooter;
    shooter.attack_range = 8.f * TILE_DIM;
    shooter.vision_range = 8.f * TILE_DIM;
    shooter.max_speed = TILE_DIM * 4.f;
    shooter.ai.on_target_appearance = [&, this](EntityId attacker_id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        Entity &attacker = m_world.get(attacker_id);
        if (combat_comp.attack_target == NULL_ENTITY)
        {
            m_enemy_system.setTarget(attacker_id, 0);
        }
        Entity &target_entity = m_world.get(combat_comp.attack_target);
        //! generate flanking position
        Vec2 attack_dir = attacker.pos - target_entity.pos; //! points towards attacker
        attack_dir /= utils::norm(attack_dir);
        float angle = utils::randf(-3.14 / 4.f, 3.14 / 4.f);
        float target_dist = utils::dist(attacker.pos, target_entity.pos);
        float dist = utils::randf(target_dist, target_dist * 0.76f);
        Vec2 flanking_pos = target_entity.pos + dist * utils::rotate(attack_dir, angle);

        RayCastResultDirect cast = rayCastDirect(g_map, comp.pos, flanking_pos);
        if (cast.reached_target)
        {
            comp.next_nav_pos = flanking_pos;
            comp.motion_state = MotionState::Flanking;
        }
        else
        {
            comp.motion_state = MotionState::Chasing;
            combat_comp.combat_state.setBit<CombatState::InCombat>();
        }
    };
    shooter.ai.on_target_disappearance = [this](EntityId id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        //! find new target if in combat
        if (combat_comp.combat_state.isSet<CombatState::InCombat>())
        {
            combat_comp.combat_state.unsetBit<CombatState::PerformingAction>();
            EntityId new_target_id = m_enemy_system.findMostThreateningTarget(id, combat_comp, 13.f * TILE_DIM);
            if (new_target_id == NULL_ENTITY)
            {
                combat_comp.combat_state.unsetBit<CombatState::InCombat>();
                comp.motion_state = MotionState::Navigating;
            }
            else if (new_target_id == combat_comp.attack_target)
            {
                comp.motion_state = MotionState::Navigating;
                combat_comp.combat_state.unsetBit<CombatState::InCombat>();
            }
            else
            {
                m_enemy_system.setTarget(id, new_target_id);
            }
        }
    };
    shooter.ai.on_nav_target_reached = [&, this](EntityId attacker, AgentComponent &comp, CombatComponent &combat_comp)
    {
        if (comp.motion_state == MotionState::Flanking)
        {
            comp.motion_state = MotionState::Chasing;
            combat_comp.combat_state.setBit<CombatState::InCombat>();
        }
    };
    m_enemy_system.m_enemy_templates[(int)EnemyType::Shooter] = shooter;
    m_enemy_system.m_combat_templates.at((int)EnemyType::Shooter).attack_speed = 1.0f;
    m_enemy_system.m_combat_templates.at((int)EnemyType::Shooter).on_attack = [this](EntityId shooter_id, CombatComponent &comb_comp)
    {
        shootProjectileAtTarget(shooter_id, comb_comp.attack_target, ProjectileType::BluePlasmaBall, comb_comp.team_id);
    };

    m_enemy_system.m_enemy_templates[(int)EnemyType::SalvoShooter] = shooter;
    m_enemy_system.m_combat_templates.at((int)EnemyType::SalvoShooter).abilities = {AbilityId::Salvo};

    //! initialize blobs
    AgentTemplate magi;
    magi.radius = TILE_DIM * 0.45f;
    magi.attack_range = 8.f * TILE_DIM;
    magi.vision_range = 8.f * TILE_DIM;
    magi.max_speed = TILE_DIM * 3.f;
    magi.ai.on_target_appearance = [&, this](EntityId attacker_id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        Entity &attacker = m_world.get(attacker_id);
        Entity &target_entity = m_world.get(combat_comp.attack_target);
        //! generate flanking position
        Vec2 attack_dir = attacker.pos - target_entity.pos; //! points towards attacker
        attack_dir /= utils::norm(attack_dir);
        float angle = utils::randf(-3.14f, 3.14f);
        float target_dist = utils::dist(attacker.pos, target_entity.pos);
        float dist = utils::randf(target_dist, target_dist * 0.5f);
        Vec2 flanking_pos = target_entity.pos + dist * utils::rotate(attack_dir, angle);

        RayCastResultDirect cast = rayCastDirect(g_map, comp.pos, flanking_pos);
        if (cast.reached_target)
        {
            comp.next_nav_pos = flanking_pos;
            comp.motion_state = MotionState::Flanking;
        }
        else
        {
            comp.motion_state = MotionState::Chasing;
            //! activate particles
            m_particles_manager.getEmitter(attacker.child).active = true;
            m_particles_manager.getEmitter(m_world.get(attacker.child).next).active = true;
            combat_comp.combat_state.setBit<CombatState::InCombat>();
        }
    };
    magi.ai.on_target_disappearance = [&, this](EntityId attacker_id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        Entity &attacker = m_world.get(attacker_id);
        m_particles_manager.getEmitter(attacker.child).active = false;
        m_particles_manager.getEmitter(m_world.get(attacker.child).next).active = false;
        combat_comp.combat_state.unsetBit<CombatState::InCombat>();
        return NULL_ENTITY;
    };
    magi.ai.on_nav_target_reached = [&, this](EntityId attacker_id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        if (comp.motion_state == MotionState::Flanking)
        {
            comp.motion_state = MotionState::Chasing;
            //! activate particles
            Entity &attacker = m_world.get(attacker_id);
            m_particles_manager.getEmitter(attacker.child).active = true;
            m_particles_manager.getEmitter(m_world.get(attacker.child).next).active = true;
            combat_comp.combat_state.setBit<CombatState::InCombat>();
        }
    };
    m_enemy_system.m_enemy_templates[(int)EnemyType::Magi] = magi;
    m_enemy_system.m_combat_templates.at((int)EnemyType::Magi).abilities = {AbilityId::Fireball};
    m_enemy_system.m_combat_templates.at((int)EnemyType::Magi).attack_speed = 0.f;

    CombatTemplate tower;
    tower.on_target_appearance = [&, this](EntityId attacker_id, CombatComponent &combat_comp)
    {
        combat_comp.combat_state.setBit<CombatState::InCombat>();

        ActionComponent &action_comp = m_enemy_system.m_action_components.get(attacker_id);
    };
    tower.on_target_disappearance = [&, this](EntityId attacker_id, CombatComponent &combat_comp)
    {
        combat_comp.combat_state.unsetBit<CombatState::InCombat>();

        ActionComponent &action_comp = m_enemy_system.m_action_components.get(attacker_id);
        action_comp.performing_action = false;
        action_comp.action_timer = 0.f;
    };
    tower.attack_speed = 2;
    tower.on_attack = [this](EntityId shooter_id, CombatComponent &comb_comp)
    {
        EntityId bullet_id = shootProjectileAtTarget(shooter_id, comb_comp.attack_target, ProjectileType::TowerPlasmaBall, comb_comp.team_id);
        if (bullet_id == NULL_ENTITY)
        {
            return;
        }
        Projectile &proj = m_enemy_system.m_projectiles.get(bullet_id);
        proj.status.setBit<ProjectileStatus::Homing>();
        proj.target = comb_comp.attack_target;
    };
    tower.max_hp = 1000.f;
    tower.radius = TILE_DIM / 2.f;
    tower.vision_range = TILE_DIM * 12.f;
    tower.attack_range = TILE_DIM * 12.f;
    m_enemy_system.m_combat_templates[(int)EnemyType::Tower] = tower;
    CombatTemplate player;
    player.max_hp = 5000.f;
    player.radius = m_player.scale.x;
    m_enemy_system.m_combat_templates[(int)EnemyType::Player] = player;

    AgentTemplate blob;
    blob.attack_range = TILE_DIM / 10.f;
    blob.vision_range = 8.f * TILE_DIM;
    blob.radius = TILE_DIM / 5.f;
    blob.max_speed = TILE_DIM * 4.5f;
    blob.health = 10.f;
    blob.ai.on_target_appearance = [&, this](EntityId attacker_id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        combat_comp.combat_state.setBit<CombatState::InCombat>();
    };
    blob.ai.on_target_disappearance = [&, this](EntityId attacker_id, AgentComponent &comp, CombatComponent &combat_comp)
    {
        combat_comp.combat_state.unsetBit<CombatState::InCombat>();
    };
    m_enemy_system.m_enemy_templates[(int)EnemyType::Blob] = blob;
    m_enemy_system.m_combat_templates[(int)EnemyType::Blob].on_attack = [&, this](EntityId attacker, CombatComponent &combat_comp)
    {
        if (combat_comp.attack_target != NULL_ENTITY)
        {
            m_messenger.send(CombatEvent{.type = CombatEventType::DamageDealt,
                                         .damage = {.damage = 10, .attacker = attacker, .target = combat_comp.attack_target}});
        }
        return NULL_ENTITY;
    };

    AgentTemplate big_blob;
    big_blob.attack_range = TILE_DIM / 2.f;
    big_blob.vision_range = TILE_DIM / 2.f;
    big_blob.radius = TILE_DIM / 3.f;
    big_blob.max_speed = TILE_DIM * 5.f;
    m_enemy_system.m_enemy_templates[(int)EnemyType::BigBlob] = big_blob;
    m_enemy_system.m_combat_templates[(int)EnemyType::BigBlob].on_attack = [&, this](EntityId attacker, CombatComponent &combat_comp)
    {
        if (combat_comp.attack_target != NULL_ENTITY)
        {
            m_messenger.send(CombatEvent{.type = CombatEventType::DamageDealt,
                                         .damage = {.damage = 30, .attacker = attacker, .target = combat_comp.attack_target}});
        }
        return NULL_ENTITY;
    };
}

void Game::initializeAbilities()
{
    AbilityTemplate ability_def;
    auto shoot_frost_ray = [=, this](EntityId id, CombatComponent &comp)
    {
        Entity &entity = m_world.get(id);

        const RayTemplate &ray_def = m_enemy_system.m_ray_templates.at((int)RayType::FirePath);
        GameObjectSpec spec;
        spec.pos = comp.pos + entity.orient * comp.radius;
        spec.vel = {0.f};
        spec.size = ray_def.start_scale;
        spec.orient = entity.orient;
        shootLaserRay(spec, comp.team_id, id);
    };
    ability_def.cast_time = 0.f;
    ability_def.area_radius = TILE_DIM * 3.f;
    ability_def.targeted = false;
    ability_def.cooldown = 2.3f;
    ability_def.on_use = shoot_frost_ray;
    ability_def.range = TILE_DIM * 10.f;
    m_enemy_system.m_ability_registry.at((int)(AbilityId::FrostPath)) = ability_def;

    ability_def = {};
    auto shoot_salvo = [=, this](EntityId id, CombatComponent &comp)
    {
        Entity &entity = m_world.get(id);

        TimedEventComponent timer_comp;
        if (!m_world.contains<TimedEventComponent>(id))
        {
            m_world.insertComponentForced(timer_comp, id);
        }
        TimedEventId &timer_id = m_world.get<TimedEventComponent>(id).event_id;
        if (!m_scheduler.contains(timer_id))
        {
            auto shoot = [=, this](float t, int c)
            {
                Vec2 dir = m_world.get(id).orient;
                shootProjectileAtDirection(id, dir, ProjectileType::FireBall, comp.team_id);
                return true;
            };
            timer_id = m_scheduler.addEvent(shoot, 0.3f, 0.5f, 3).getId();
        }
    };
    ability_def.on_start = shoot_salvo;
    ability_def.cast_time = 2.f;
    ability_def.cooldown = 1.0f;
    m_enemy_system.m_ability_registry.at((int)(AbilityId::Salvo)) = ability_def;

    ability_def.on_start = [](auto, auto &) {};
    ability_def.cast_time = 0.f;
    ability_def.area_radius = TILE_DIM * 3.f;
    ability_def.targeted = false;
    ability_def.cooldown = 1.0f;
    ability_def.on_use = [=, this](EntityId id, CombatComponent &comp)
    {
        shootProjectileAtTarget(id, comp.attack_target, ProjectileType::RedPlasmaBall, comp.team_id);
    };
    ability_def.range = TILE_DIM * 20.f;
    m_enemy_system.m_ability_registry.at((int)(AbilityId::RedPlasmaBall)) = ability_def;

    ability_def.cast_time = 0.f;
    ability_def.area_radius = TILE_DIM * 3.f;
    ability_def.targeted = false;
    ability_def.cooldown = 0.5f;
    ability_def.on_use = [=, this](EntityId id, CombatComponent &comp)
    {
        shootProjectileAtTarget(id, comp.attack_target, ProjectileType::BluePlasmaBall, comp.team_id);
    };
    ability_def.range = TILE_DIM * 20.f;
    m_enemy_system.m_ability_registry.at((int)(AbilityId::BluePlasmaBall)) = ability_def;

    auto cast_fireball = [=, this](EntityId id, CombatComponent &comp)
    {
        Entity &entity = m_world.get(id);
        if (comp.attack_target == NULL_ENTITY)
        {
            return;
        }

        Vec2 dir = m_world.get(comp.attack_target).pos - entity.pos;
        dir /= utils::norm(dir) + 0.0001f * TILE_DIM;
        Vec2 left_dir = utils::rotate(dir, -std::numbers::pi_v<float> / 8.f);

        Vec2 right_dir = utils::rotate(dir, +std::numbers::pi_v<float> / 8.f);

        shootProjectileAtDirection(id, dir, ProjectileType::FireBall, comp.team_id);
        shootProjectileAtDirection(id, left_dir, ProjectileType::FireBall, comp.team_id);
        shootProjectileAtDirection(id, right_dir, ProjectileType::FireBall, comp.team_id);
    };
    ability_def.cast_time = 1.f;
    ability_def.area_radius = TILE_DIM * 3.f;
    ability_def.targeted = true;
    ability_def.cooldown = 2.f;
    ability_def.on_use = cast_fireball;
    ability_def.range = TILE_DIM * 10.f;

    m_enemy_system.m_ability_registry.at((int)(AbilityId::Fireball)) = ability_def;

    auto suicide_boom = [this](EntityId id, CombatComponent &comp)
    {
        Entity &entity = m_world.get(id);

        m_world.eraseEnqueue(id);

        //! explode cells around the enemy
        Vec2 pos = comp.pos;
        TileCoord center_coord = tileCoordAt(pos);

        ConvexPolygon collision_body{8u};
        collision_body.setPosition(pos);
        collision_body.setScale(Vec2{TILE_DIM * 5.f});
        auto nearest_entities = m_collision_system.findIntersectionsEntities({ResolverType::Enemy}, collision_body);
        for (int entity_id : nearest_entities)
        {
            if ((m_enemy_system.hasCombat(entity_id)) &&
                entity_id != id)
            {
                Vec2 dr = m_world.get(entity_id).pos - pos;
                dr /= utils::norm2(dr);
                utils::truncate(dr, 1.f);
                m_world.get(entity_id).vel += dr * 5.f * TILE_DIM;
            }
        }
        float player_dist = utils::dist(m_player.pos, pos);
        if (player_dist < TILE_DIM * 5.f)
        {
            Vec2 dr = m_player.pos - pos;
            dr /= player_dist;
            m_player.vel += dr * TILE_DIM * 4.f;
        }
        createExplosionEffect(pos, TILE_DIM * 5.f, TILE_DIM * 0.1f, 0.5f, 60);
    };
    ability_def.range = TILE_DIM * 0.2f;
    ability_def.cast_time = 0.1f;
    ability_def.area_radius = TILE_DIM * 4.f;
    ability_def.on_use = suicide_boom;
    m_enemy_system.m_ability_registry.at((int)(AbilityId::SuicideBoom)) = ability_def;

    ProjectileTemplate projectile_def;
    projectile_def.damage = 30.f;
    projectile_def.start_hit_ponits = 1;
    projectile_def.on_hit = [this](EntityId hit, Projectile &proj, CombatComponent &comp)
    {
        m_messenger.send(CombatEvent{
            .type = CombatEventType::ProjectileHit,
            .projectile = ProjectileHit{
                .shooter = proj.shooter,
                .hit = hit,
                .type = proj.type}});
        proj.hit_points--;

        Vec2 dr = comp.pos - proj.pos;
        dr /= utils::norm2(dr);
        m_world.get(hit).vel += dr * TILE_DIM * 1.0f;

        createExplosionEffect(proj.pos, TILE_DIM * 2.f, TILE_DIM / 30.f, 1.0f, 15);
    };
    projectile_def.on_wall_hit = [this](EntityId id, TileCoord tile_coord,
                                        TileType type, Projectile &proj)
    {
        //! kill the projectile
        if (type != TileType::Building)
        {
            proj.hit_points = 0;
            createExplosionEffect(proj.pos, TILE_DIM * 2.f, TILE_DIM / 30.f, 0.6f, 15);
        }
    };
    projectile_def.factory = [this](EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets)
    {
        createFireBall(bullet_id, team_id, world, layers, assets);
    };
    projectile_def.max_speed = TILE_DIM * 4.f;
    projectile_def.radius = TILE_DIM / 5.f;
    m_enemy_system.m_projectile_templates.at((int)ProjectileType::FireBall) = projectile_def;

    projectile_def.damage = 20.f;
    projectile_def.max_speed = TILE_DIM * 4.f;
    projectile_def.radius = TILE_DIM / 10.f;
    projectile_def.on_hit = [this](EntityId hit, Projectile &proj, CombatComponent &comp)
    {
        m_world.get(hit).vel += proj.vel / 2.f;
        proj.hit_points--;
    };
    projectile_def.on_wall_hit = [this](EntityId id, TileCoord tile_coord,
                                        TileType type, Projectile &proj)
    {
        proj.hit_points = 0;
    };
    projectile_def.factory = [this](EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets)
    {
        createBluePlasmaBall(bullet_id, team_id, world, layers, assets);
    };
    m_enemy_system.m_projectile_templates.at((int)ProjectileType::BluePlasmaBall) = projectile_def;

    projectile_def.max_speed = TILE_DIM * 10.f;
    m_enemy_system.m_projectile_templates.at((int)ProjectileType::TowerPlasmaBall) = projectile_def;

    projectile_def.damage = 10.f;
    projectile_def.max_speed = TILE_DIM * 4.f;
    projectile_def.radius = TILE_DIM / 10.f;
    projectile_def.on_hit = [this](EntityId hit, Projectile &proj, CombatComponent &comp) {};
    projectile_def.on_wall_hit = [this](EntityId id, TileCoord tile_coord,
                                        TileType type, Projectile &proj)
    {
        proj.hit_points = 0;
    };
    projectile_def.factory = [this](EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets)
    {
        createRedPlasmaBall(bullet_id, team_id, world, layers, assets);
    };
    m_enemy_system.m_projectile_templates.at((int)ProjectileType::RedPlasmaBall) = projectile_def;

    projectile_def.damage = 20.f;
    projectile_def.radius = TILE_DIM / 8.f;
    projectile_def.on_hit = [this](EntityId hit, Projectile &proj, CombatComponent &comp) {};
    projectile_def.on_wall_hit = [this](EntityId id, TileCoord tile_coord,
                                        TileType type, Projectile &proj) {

    };
    projectile_def.status.setBit<ProjectileStatus::Homing>();
    m_enemy_system.m_projectile_templates.at((int)ProjectileType::Rocket) = projectile_def;

    RayTemplate ray_def;
    ray_def.scale_change_speed = {TILE_DIM * 4.f, 0.f};
    ray_def.start_scale = {0.f, TILE_DIM * 0.2f};
    ray_def.on_tick = [this](EntityId ray_id, RayAttack &ray, CombatComponent &combat_comp)
    {
        combat_comp.health -= 10.f;
    };
    m_enemy_system.m_ray_templates.at((int)RayType::FirePath) = ray_def;
}

void Game::initializeInventory()
{
    m_player_inventory_id = g_inventories.insert({});
    Inventory &player_inventory = g_inventories.at(m_player_inventory_id);
    m_player_reaction_inventory_id = g_inventories.insert({});
    Inventory &player_reaction_inventory = g_inventories.at(m_player_reaction_inventory_id);

    g_inventory_entries.at((int)ItemId::Oxygen) = {
        .traits = (ItemTrait)(STACKABLE | SUBSTANCE),
        .icon = m_assets.atlases.getSprite("OxygenBubble")};
    g_inventory_entries.at((int)ItemId::IronIngot) = {
        .traits = (ItemTrait)(STACKABLE | SUBSTANCE),
        .icon = m_assets.atlases.getSprite("IronIngot")};
    g_inventory_entries.at((int)ItemId::Coal) = {
        .traits = (ItemTrait)(STACKABLE | SUBSTANCE),
        .icon = m_assets.atlases.getSprite("CoalIcon")};

    m_ui.get(0).layout.direction = ui::LayoutDirection::Column;
    m_ui.get(0).layout.arrangement = ui::Arrangement::Center;
    m_ui.get(0).layout.alignment = ui::Alignment::Center;
    m_ui.get(0).size_strategy_x = (float)m_window.getTargetSize().x;
    m_ui.get(0).size_strategy_y = (float)m_window.getTargetSize().y;
    m_ui.get(0).padding = {10, 10};

    auto [inventory, inventory_id] = m_ui.addElementToBack2(0);
    auto [items_grid, items_grid_id] = m_ui.addElementToBack2(inventory_id);
    auto [header, header_id] = m_ui.addElementToBack2(inventory_id);

    ui::UIElementId reactant1_id = makeInventoryUIRect(m_ui, header_id, m_player_reaction_inventory_id);
    auto [plus, plus_id] = m_ui.addElementToBack2(header_id);
    ui::UIElementId reactant2_id = makeInventoryUIRect(m_ui, header_id, m_player_reaction_inventory_id);
    auto [arrow, arrow_id] = m_ui.addElementToBack2(header_id);
    ui::UIElementId product2_id = makeInventoryUIRect(m_ui, header_id, m_player_reaction_inventory_id);

    inventory.position = ui::ParentAnchor{.type = ui::AnchorPosition::Center};
    inventory.size_strategy_x = GRID_WIDTH + ITEM_SIZE * 3;
    inventory.size_strategy_y = GRID_HEIGHT + 200.f + ITEM_SIZE * 2;
    inventory.layout.direction = ui::LayoutDirection::Column;
    inventory.layout.arrangement = ui::Arrangement::Center;
    inventory.padding = {ITEM_SIZE};
    inventory.draw = drawBackground;

    header.size_strategy_x = inventory.size_strategy_x;
    header.size_strategy_y = 160.f;
    header.layout.direction = ui::LayoutDirection::Row;
    header.layout.alignment = ui::Alignment::Center;
    header.layout.arrangement = ui::Arrangement::Center;

    plus.size_strategy_x = 2 * ITEM_SIZE;
    plus.size_strategy_y = ITEM_SIZE / 2.f;
    arrow.size_strategy_x = 2 * ITEM_SIZE;
    arrow.size_strategy_y = ITEM_SIZE / 2.f;
    arrow.draw = drawArrow;

    items_grid.size_strategy_x = GRID_WIDTH;
    items_grid.size_strategy_y = GRID_HEIGHT;
    items_grid.layout.direction = ui::LayoutDirection::Grid;
    items_grid.layout.arrangement = ui::Arrangement::Center;
    items_grid.layout.margin = {ITEM_MARGIN};

    for (int iy = 0; iy < INVENTORY_MAX_ROWS_COUNT; ++iy)
    {
        for (int ix = 0; ix < INVENTORY_MAX_COLS_COUNT; ++ix)
        {
            makeInventoryUIRect(m_ui, items_grid_id, m_player_inventory_id);
        }
    }

    insertToInventory(player_inventory, InventoryItem{
                                            .id = 0,
                                            .amount = 2,
                                            .inventory_coord = {0, 0},
                                            .is_grabbed = false});
    insertToInventory(player_inventory, InventoryItem{
                                            .id = 1,
                                            .amount = 1,
                                            .inventory_coord = {0, 1},
                                            .is_grabbed = false});
    insertToInventory(player_inventory, InventoryItem{
                                            .id = 2,
                                            .amount = 1,
                                            .inventory_coord = {3, 3},
                                            .is_grabbed = false});

    inventory.visible = false;
    header.visible = false;

    player_inventory.window_id = inventory_id;
    player_reaction_inventory.window_id = header_id;
    player_inventory.grid_id = items_grid_id;
    player_reaction_inventory.grid_id = header_id;
    m_ui_inventory_id = inventory_id;

    //! when player places the item outside of inventory we throw it out
    ui::MouseButtonUpCallback on_mouse_up = {
        [this](const SDL_MouseButtonEvent &, ui::UIElement &, utils::Vector2f, void *)
        {
            if (!s_grabbed_item_location)
            {
                return ui::EventListenerResult::Pass;
            }

            InventoryItem *item = getItem(s_grabbed_item_location);
            assert(item);
            Inventory &source_inv = g_inventories.at(s_grabbed_item_location.inventory);
            eraseFromInventory(source_inv, s_grabbed_item_location.id_in_inventory);

            Vec2 throw_dir = m_window.getMouseInWorld() - m_player.pos;
            throw_dir /= utils::norm(throw_dir);
            GameObjectSpec spec{
                .pos = m_player.pos + TILE_DIM * throw_dir,
                .size = {TILE_DIM / 4.f},
                .vel = throw_dir * TILE_DIM,
            };
            createPickableItem(spec, (ItemId)item->id);

            s_grabbed_item_location = {};

            return ui::EventListenerResult::ConsumeEvent;
        }};
    m_ui.addListener(0, ui::EventListener{.callback = on_mouse_up});
}

void Game::drawGameUI()
{
    auto old_view = m_window.m_view;
    m_window.m_view = m_window.getDefaultView();
    m_layers.getCanvas("Unit").m_view = m_window.getDefaultView();

    ui::DrawParams params = {.layers = m_layers, .canvas = m_window, .assets = m_assets, .win_size = m_window.getTargetSize()};
    m_ui.drawRecursion(m_window, params);
    m_window.drawAll();

    auto draw_inventory = [=, this](Inventory &inventory)
    {
        ui::UIElementId window_id = inventory.window_id;
        if (!m_ui.get(window_id).visible)
        {
            return;
        }

        Vec2 grid_location = m_ui.get(inventory.grid_id).pos;
        Vec2 grid_size = m_ui.get(inventory.grid_id).size;
        auto draw_inventory_item = [=, this](InventoryItem &item)
        {
            const InventoryEntry &entry = g_inventory_entries.at(item.id);

            Vec2 item_pos = m_ui.get(item.ui_id).getCenter();
            // Vec2 item_pos = Vec2{item.inventory_coord.x, INVENTORY_MAX_ROWS_COUNT - 1 - item.inventory_coord.y} * ITEM_SIZE + grid_location;
            Vec2i item_grid_size = g_inventory_entries.at(item.id).size;
            Vec2 item_size = item_grid_size * ITEM_SIZE;
            Vec2i item_grid_pos = item_pos;
            if (item.is_grabbed)
            {
                Vec2 dr = m_window.getMouseInWorld() - grid_location;
                utils::Vector2i grid_pos = {(int)(dr.x / ITEM_SIZE), (int)(dr.y / ITEM_SIZE)};
                grid_pos.x = std::clamp(grid_pos.x, 0, INVENTORY_MAX_COLS_COUNT - item_grid_size.x);
                grid_pos.y = std::clamp(grid_pos.y, item_grid_size.y - 1, INVENTORY_MAX_ROWS_COUNT - 1);
                item_grid_pos = grid_location + (grid_pos)*ITEM_SIZE;
                item_pos = m_window.getMouseInWorld();
                BlurredRect rect;
                rect.fill_color = {0, 0.5, 0, 0.5};
                item_grid_pos += Vec2{0, ITEM_SIZE} + Vec2{item_size.x / 2.f, -item_size.y / 2.f};
                rect.pos = item_grid_pos;
                rect.scale = item_size / 2.f;
                rect.depth = 1000.f;
                Sprite &icon = g_inventory_entries.at(item.id).icon;
                icon.setPosition(item_pos);
                icon.setScale(item_size / 2.f);
                icon.depth = 1000.f;
                m_window.drawBatched(rect, {}, &m_assets.shaders.getShader(ShaderId::RoundedRect));
                m_window.drawSprite(icon);
            }
            else
            {
                // item_pos += Vec2{0, ITEM_SIZE};// + Vec2{item_size.x / 2.f, -item_size.y / 2.f};
                Sprite &icon = g_inventory_entries.at(item.id).icon;
                icon.setPosition(item_pos);
                icon.setScale(item_size / 2.f);
                icon.depth = 1000.f;
                m_window.drawSprite(icon);
                if ((entry.traits & ItemTrait::STACKABLE) != 0)
                {
                    Text count{m_assets.fonts.at("Moonhouse").get(), std::to_string(item.amount)};
                    count.centerAround(icon.getPosition() + icon.getScale() / 2.f);
                    count.m_color = {255, 255, 255, 255};
                    count.m_edge_color = {0, 0, 0, 255};
                    count.m_depth = icon.depth + 1.f;
                    m_window.drawText2(count);
                }
            }
        };

        inventory.items.forEach(draw_inventory_item);
    };
    g_inventories.forEach(draw_inventory);
    m_window.drawAll();
    // m_ui.drawBoundingBoxes(m_window);
    m_window.m_view = old_view;
}

EntityId Game::createPickableItem(GameObjectSpec spec, ItemId item_id)
{
    EntityId new_id = m_world.insertEntity();
    Entity &item = m_world.get(new_id);

    item.pos = spec.pos;
    item.acc = {0.f};
    item.vel = spec.vel;
    item.scale = spec.size / 2.f;

    SpriteComponent s_comp;
    s_comp.p_canvas = m_layers.getCanvasP("Unit");
    // s_comp.sprite = g_inventory_entries.at(int(item_id)).icon2;
    s_comp.textures = g_inventory_entries.at(int(item_id)).icon.m_texture_handles;
    CollisionComponent c_comp;
    c_comp.resolver = ResolverType::Pickup;
    c_comp.on_collision = [this, item_id, new_id](int player_id)
    {
        m_world.eraseEnqueue(new_id);

        Inventory &player_inventory = g_inventories.at(m_player_inventory_id);
        //! add to inventory
        InventoryEntry &entry = g_inventory_entries.at((int)item_id);
        InventoryItem new_item;
        new_item.id = (int)item_id;
        auto find_item = [&](const InventoryItem &item)
        {
            return (item.id == (int)item_id);
        };
        InventoryItemId inv_id = player_inventory.items.find(find_item);
        if (inv_id == NULL_ITEM)
        {
            inv_id = insertToInventory(player_inventory, new_item);
        }
        else
        {
            player_inventory.items.at(inv_id).amount++;
        }
    };

    MotionComponent m_comp;
    m_comp.max_vel = TILE_DIM * 10.f;
    m_comp.break_factor = 2.f;
    LifetimeComponent l_comp = {.life_time = 120.f};

    m_world.insertComponent(new_id, s_comp, c_comp, m_comp, l_comp);

    return new_id;
}

EntityId Game::createPickableItem2(GameObjectSpec spec, TileType type)
{
    EntityId new_id = m_world.insertEntity();
    Entity &item = m_world.get(new_id);

    item.pos = spec.pos;
    item.acc = {0.f};
    item.vel = spec.vel;
    item.scale = spec.size / 2.f;

    Rectf tex_rect = render::g_tile_atlas.at((int)type);
    SpriteComponent s_comp;
    s_comp.p_canvas = m_layers.getCanvasP("Unit");
    s_comp.sprite.tex_coords = {tex_rect.pos_x, tex_rect.pos_y};
    s_comp.sprite.tex_size = {tex_rect.width, tex_rect.height};
    s_comp.textures = {m_assets.atlases.getTexture(TextureId::TileSet).getHandle(), 0};
    CollisionComponent c_comp;
    c_comp.resolver = ResolverType::Pickup;
    c_comp.on_collision = [this, type, new_id](int player_id)
    {
        m_world.eraseEnqueue(new_id);

        SoundSystem::play("UpShort");

        m_materials.at(type)++;

        // Inventory &player_inventory = g_inventories.at(m_player_inventory_id);
        //! add to inventory
        // InventoryEntry &entry = g_inventory_entries.at((int)item_id);
        // InventoryItem new_item;
        // new_item.id = (int)item_id;
        // auto find_item = [&](const InventoryItem &item)
        // {
        //     return (item.id == (int)item_id);
        // };
        // InventoryItemId inv_id = player_inventory.items.find(find_item);
        // if (inv_id == NULL_ITEM)
        // {
        //     inv_id = insertToInventory(player_inventory, new_item);
        // }
        // else
        // {
        //     player_inventory.items.at(inv_id).amount++;
        // }
    };

    MagnetComponent mag_comp = {
        .target_id = m_player_id,
        .strength = 10.f,
        .radius = 2.f * TILE_DIM,
    };

    MotionComponent m_comp;
    m_comp.max_vel = TILE_DIM * 10.f;
    m_comp.break_factor = 2.f;
    LifetimeComponent l_comp = {.life_time = 120.f};

    m_world.insertComponent(new_id, s_comp, c_comp, m_comp, l_comp, mag_comp, IntegrationComponent{});

    return new_id;
}

EntityId Game::createStorage(TileCoord tile_coord, int rows, int cols)
{
    StorageBuilding new_building = {
        .tile_coord = tile_coord,
    };
    new_building.inventory = g_inventories.insert({});

    auto [inventory, inventory_id] = m_ui.addElementToBack2(0);
    auto [items_grid, items_grid_id] = m_ui.addElementToBack2(inventory_id);
    auto [header, header_id] = m_ui.addElementToBack2(inventory_id);

    float grid_width = ITEM_SIZE * cols + 2.f * ITEM_MARGIN * (cols - 1);
    float grid_height = ITEM_SIZE * rows + 2.f * ITEM_MARGIN * (rows - 1);

    inventory.visible = false;
    inventory.position = ui::ParentAnchor{.type = ui::AnchorPosition::BottomLeft};
    inventory.size_strategy_x = grid_width + ITEM_SIZE * 3;
    inventory.size_strategy_y = grid_height + 200.f + ITEM_SIZE * 2;
    inventory.layout.direction = ui::LayoutDirection::Column;
    inventory.layout.arrangement = ui::Arrangement::Center;
    inventory.padding = {ITEM_SIZE};
    inventory.draw = drawBackground;

    header.size_strategy_x = inventory.size_strategy_x;
    header.size_strategy_y = 160.f;
    header.layout.direction = ui::LayoutDirection::Row;
    header.layout.alignment = ui::Alignment::Center;
    header.layout.arrangement = ui::Arrangement::Center;

    items_grid.size_strategy_x = grid_width;
    items_grid.size_strategy_y = grid_height;
    items_grid.layout.direction = ui::LayoutDirection::Grid;
    items_grid.layout.arrangement = ui::Arrangement::Center;
    items_grid.layout.margin = {ITEM_MARGIN};

    for (int iy = 0; iy < rows; ++iy)
    {
        for (int ix = 0; ix < cols; ++ix)
        {
            makeInventoryUIRect(m_ui, items_grid_id, new_building.inventory);
        }
    }
    g_inventories.at(new_building.inventory).window_id = inventory_id;
    g_inventories.at(new_building.inventory).grid_id = items_grid_id;

    m_storages.insert(new_building);

    return 0;
}

constexpr int ABILITY_BAR_ITEM_COUNT = 6;
std::array<ItemLocationId, ABILITY_BAR_ITEM_COUNT> g_ability_bar;
void Game::initializeAbilityBar()
{
    Inventory &player_inventory = g_inventories.at(m_player_inventory_id);

    auto [bar, bar_id] = m_ui.addElementToBack2(0);
    auto [items_grid, items_grid_id] = m_ui.addElementToBack2(bar_id);

    constexpr float BAR_WIDTH = ABILITY_BAR_ITEM_COUNT * ITEM_SIZE + (ABILITY_BAR_ITEM_COUNT - 1) * ITEM_MARGIN;
    bar.position = ui::ParentAnchor{.type = ui::AnchorPosition::BottomLeft};
    bar.size_strategy_x = BAR_WIDTH + ITEM_SIZE;
    bar.size_strategy_y = ITEM_SIZE + ITEM_SIZE * 0.3f;
    bar.layout.direction = ui::LayoutDirection::Column;
    bar.layout.arrangement = ui::Arrangement::Center;
    bar.padding = {ITEM_SIZE * 0.5, ITEM_SIZE * 0.15};
    bar.draw = drawBackground;

    items_grid.size_strategy_x = BAR_WIDTH;
    items_grid.size_strategy_y = ITEM_SIZE;
    items_grid.layout.direction = ui::LayoutDirection::Grid;
    items_grid.layout.arrangement = ui::Arrangement::Center;
    items_grid.layout.margin = {ITEM_MARGIN};

    for (int ix = 0; ix < ABILITY_BAR_ITEM_COUNT; ++ix)
    {
        makeAbilityUIRect(m_ui, items_grid_id, g_ability_bar.at(ix));
    }
}

void Game::initializePlayerUI()
{
    // auto [bar, bar_id] = m_ui.addElementToBack2(0);
    // auto [health_bar, health_bar_id] = m_ui.addElementToBack2(bar_id);

    // constexpr float BAR_WIDTH = ABILITY_BAR_ITEM_COUNT * ITEM_SIZE + (ABILITY_BAR_ITEM_COUNT - 1) * ITEM_MARGIN;
    // bar.position = ui::ParentAnchor{.type = ui::AnchorPosition::BottomLeft};
    // bar.size_strategy_x = BAR_WIDTH + ITEM_SIZE;
    // bar.size_strategy_y = ui::ParentHeightRatio{.ratio = 0.08f};
    // bar.layout.direction = ui::LayoutDirection::Column;
    // bar.layout.arrangement = ui::Arrangement::Center;
    // bar.padding = {ITEM_SIZE * 0.5, ITEM_SIZE * 0.15};
    // bar.draw = drawBackground;
}

ui::UIElementId Game::makeAbilityUIRect(ui::UI &ui, ui::UIElementId parent_id, ItemLocationId &content)
{
    auto [item, item_ui_id] = ui.addElementToBack2(parent_id);

    item.layout.margin = {ITEM_MARGIN};
    item.size_strategy_x = ITEM_SIZE;
    item.size_strategy_y = ITEM_SIZE;

    item.content = &content;
    item.draw = drawItem;

    ui::MouseButtonDownCallback on_mouse_down = {
        [=](const SDL_MouseButtonEvent &, ui::UIElement &el, utils::Vector2f, void *)
        {
            auto &item_location = *(ItemLocationId *)(el.content);
            auto [inventory, id] = *(ItemLocationId *)(el.content);
            if (inventory == NULL_INVENTORY || id == NULL_ITEM)
            {
                return ui::EventListenerResult::ConsumeEvent;
            }

            s_grabbed_item_location = item_location;
            getItem(item_location)->is_grabbed = true;
            return ui::EventListenerResult::ConsumeEvent;
        }};
    ui::MouseButtonUpCallback on_mouse_up = {
        [=, this](const SDL_MouseButtonEvent &, ui::UIElement &el, utils::Vector2f, void *)
        {
            auto &item_location = *(ItemLocationId *)(el.content);
            auto [inventory, id] = item_location;

            if (s_grabbed_item_location.inventory == NULL_INVENTORY ||
                s_grabbed_item_location.inventory == NULL_ITEM)
            {
                return ui::EventListenerResult::ConsumeEvent;
            }

            // if (inventory == NULL_INVENTORY || id == NULL_ITEM)
            // {
            //     //! spot is empty -> we fill it with grabbed thing
            //     return ui::EventListenerResult::ConsumeEvent;
            // }

            auto old_item_location_it =
                std::find(begin(g_ability_bar), end(g_ability_bar), s_grabbed_item_location);
            if (old_item_location_it != end(g_ability_bar))
            {
                //! we are moving around abilities within the bar
                *old_item_location_it = item_location;
            }

            //! we are replacing ability with something in inventory
            item_location = s_grabbed_item_location;
            getItem(s_grabbed_item_location)->is_grabbed = false;
            s_grabbed_item_location = {};
            return ui::EventListenerResult::ConsumeEvent;
        }};
    ui.addListener(item_ui_id, ui::EventListener{.callback = on_mouse_down});
    ui.addListener(item_ui_id, ui::EventListener{.callback = on_mouse_up});

    return item_ui_id;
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

void drawAnimatedBones(Renderer &canvas, Assets &assets)
{
    using namespace bones;

    bones::BoneNodeId curr = g_animations_bones_listhead_id;
    while (curr != bones::NULL_BONE)
    {
        const AnimationBone &bone = g_animation_bones.at(curr);
        const AnimationBoneWorld &bone_world = g_animation_bones_world.at(curr);
        curr = bone.next;

        glm::mat3 m = bone_world.world;
        BlurredRect rect;
        rect.angle = std::atan2(m[1][0], m[0][0]);
        rect.pos = {m[2][0], m[2][1]};
        rect.scale = {glm::length(glm::vec2(m[0][0], m[0][1])),
                      glm::length(glm::vec2(m[1][0], m[1][1]))};
        rect.corner_radius = 0.2;
        rect.fill_color = bone.data.color;
        canvas.drawBatched(rect, {}, &assets.shaders.getShader(ShaderId::RoundedRect));
    }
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
    PhysicsComponent p_comp = {.mass = 1, .moment_of_inertia = std::numeric_limits<float>::infinity(), .angle_vel = 0};
    CombatComponent comb_comp = {.health = 10000, .max_health = 10000, .vision_range = 7.f * TILE_DIM};

    LightSourceComponent light_comp;
    light_comp.radius = TILE_DIM * 0.6f;
    light_comp.color = Color{10000, 10000, 10000, 1};

    m_player_id = m_world.insertEntity();
    m_world.get(m_player_id).scale *= 0.5;
    m_player.scale *= 0.5;
    m_world.insertComponent(m_player_id, c_comp, p_comp, light_comp);
    m_enemy_system.insertCombat(m_player_id, comb_comp);

    GPUParticleEmitter emitter;
    emitter.emitter = [this](Vec2 pos, EntityId owner_id, float time)
    {
        GPUParticle particle;
        const Entity &entity = m_world.get(owner_id);

        particle.pos = pos + entity.orient * entity.scale.x / 2.f;
        particle.color1 = ColorByte{255, 25, 25, 255};
        particle.color2 = ColorByte{255, 255, 20, 255};
        particle.size = {TILE_DIM * 0.07f};
        particle.vel = utils::randf(TILE_DIM, TILE_DIM * 2.f) * utils::rotate(entity.orient, utils::randf(-3.14f / 2.f, 3.14f / 2.f));
        particle.v1 = 0.5;
        particle.v2 = 0.003;
        particle.life_time = 0.6f;
        return particle;
    };
    emitter.spawn_period = 0.01f;
    // m_shiny_particles_manager.insert(m_player_id, emitter);
    emitter.emitter = [this](Vec2 pos, EntityId owner_id, float time)
    {
        GPUParticle particle;
        const Entity &entity = m_world.get(owner_id);

        particle.pos = pos - entity.orient * 1.3f * entity.scale.x;
        particle.color1 = ColorByte{250, 155, 10, 25};
        particle.color2 = ColorByte{0, 0, 20, 0};
        particle.size = {TILE_DIM * 0.20f};
        particle.angle = utils::randf(0, 6.f);
        particle.vel = 0.8f * entity.vel + utils::randf(1 * TILE_DIM, TILE_DIM * 2.f) * utils::rotate(-entity.orient, utils::randf(-3.14f / 4.f, 3.14f / 4.f));
        particle.v1 = 0.5;
        particle.v2 = particle.size.x * 0.1f;
        particle.life_time = 0.4f;
        return particle;
    };
    GPUParticleUpdateData gpu_data;
    gpu_data.sprite_id = m_assets.atlases.getSpriteAtlasIndex(spriteId("fire_01"));
    gpu_data.angle_vel = 10.f;
    emitter.spawn_period = 0.002;
    m_particles_manager.insert(m_player_id, emitter, gpu_data);

    return m_player_id;
}

EntityId Game::createTower(Vec2 pos, BuildingType type)
{

    TileCoord coords = tileCoordAt(pos);

    SoundSystem::play("Build");

    TowerGPU tower;
    tower.attack_rate = 2;
    tower.range = TILE_DIM * 10.f;
    tower.sprite_id = 0;
    tower.damage = 50.f;
    AgentGPU agent;
    agent.pos = Vec2{coords} * TILE_DIM + Vec2{TILE_DIM / 2.f} - WORLD_CENTER;
    agent.radius = TILE_DIM / 2.f;
    agent.team_id = 0;
    agent.health = 2000;
    agents::insertTower(tower, agent);

    return NULL_ENTITY;
    // EntityId new_id = m_world.insertEntity();

    // BuildingComponent b_comp;
    // b_comp.pos = coords;
    // b_comp.size = {1, 1};
    // b_comp.rotates = true;
    // m_world.get(new_id).pos = b_comp.worldPosition();

    // CombatComponent a_comp;
    // a_comp.type = (uint8_t)EnemyType::Tower;
    // a_comp.team_id = 0;
    // // m_enemy_system.insertBuilding(new_id, b_comp, a_comp);

    // LightSourceComponent l_comp;
    // l_comp.radius = TILE_DIM * 2.f;

    // EntityId gun_id = m_world.insertEntity(new_id);

    // ParentOffsetComponent offset_comp;
    // offset_comp.turns_with_parent = true;

    // SpriteComponent s_comp;
    // s_comp.p_canvas = m_layers.getCanvasP("UnitTop");
    // s_comp.sprite = m_assets.atlases.getSpriteDrawable(spriteId("LaserGun"));
    // s_comp.textures = m_assets.atlases.getTextures("LaserGun");
    // m_world.get(gun_id).scale = {b_comp.size.x * TILE_DIM / 2.f, b_comp.size.y * TILE_DIM * s_comp.sprite.getAspect() / 2.f};
    // m_world.insertComponent(gun_id, offset_comp, l_comp);
    // m_world.insertOnDeathCallback(new_id, [&, this](EntityId id)
    //                               { m_enemy_system.erase(id); });

    // return new_id;
}

EntityId Game::createBuilding(Vec2 pos, uint8_t team_id, BuildingType type)
{
    // EntityId new_id = m_world.insertEntity();

    TileCoord coords = tileCoordAt(pos);

    SoundSystem::play("Build");

    SpawnerGPU spawner;
    spawner.spawn_rate = 2;
    spawner.lifetime = 100.f;
    spawner.timer = 0.f;
    AgentGPU agent;
    agent.pos = Vec2{coords} * TILE_DIM + Vec2{TILE_DIM / 2.f} - WORLD_CENTER;
    agent.radius = TILE_DIM / 2.f;
    agent.team_id = 1;
    agent.health = 2000;
    agents::insertSpawner(spawner, agent);
    return NULL_ENTITY;

    // if (tileAt(pos).type != TileType::None)
    // {
    //     return NULL_ENTITY;
    // }

    // SoundSystem::play("Build");

    // BuildingComponent b_comp;
    // b_comp.pos = coords;
    // b_comp.size = {2, 2};
    // b_comp.rotates = true;
    // m_world.get(new_id).pos = b_comp.worldPosition();

    // CombatComponent a_comp;
    // a_comp.type = (uint8_t)EnemyType::Tower;
    // a_comp.team_id = team_id;
    // m_enemy_system.insertBuilding(new_id, b_comp, a_comp);

    // LightSourceComponent l_comp;
    // l_comp.radius = TILE_DIM * 4.f;

    // SpriteComponent s_comp;
    // s_comp.p_canvas = m_layers.getCanvasP("UnitTop");
    // s_comp.sprite = m_assets.atlases.getSpriteDrawable(spriteId("Station"));
    // s_comp.textures = m_assets.atlases.getTextures("Station");
    // TowerGPU tower;
    // tower.attack_rate = 3;
    // tower.range = TILE_DIM * 10.f;
    // AgentGPU agent;
    // agent.pos = Vec2{coords} * TILE_DIM + Vec2{TILE_DIM / 2.f} - WORLD_CENTER;
    // agent.radius = TILE_DIM / 2.f;
    // agent.team_id = 1;
    // agent.health = 1000;
    // agents::insertTower(tower, agent);
    // return NULL_ENTITY;

    // auto spawn_wave = [=, this](float t, int c)
    // {
    //     //! activate only when player is close enough
    //     if (utils::dist(m_world.get(new_id).pos, m_world.get(m_player_id).pos) > TILE_DIM * 20.f)
    //     {
    //         return true;
    //     }
    //     EnemyWave wave = {
    //         .type_counts = {
    //             {EnemyType::Blob, 50},
    //             {EnemyType::Shooter, 20},
    //             {EnemyType::SalvoShooter, 10},
    //             {EnemyType::Magi, 30}},
    //         .center_pos = pos + utils::angle2dir(utils::randf(0, 6.28f)) * 2.f * TILE_DIM,
    //         .target = team_id == 1 ? m_player_id : NULL_ENTITY};
    //     for (auto &[type, count] : wave.type_counts)
    //     {
    //         GameObjectSpec spec;
    //         agents::addEnemies(spec.pos, randi(0,5) == 0 ? TILE_DIM/2.f : TILE_DIM * 0.22f, 3 * TILE_DIM, count, 1, 200);
    //         // for (uint32_t i = 0; i < count; ++i)
    //         // {
    //         //     spec.pos = wave.center_pos + 2.f * utils::randomPosInBox(-Vec2{TILE_DIM}, Vec2{TILE_DIM});
    //         //     if (tileAt(spec.pos).type == TileType::None)
    //         //     {
    //         //         EntityId new_id = createEnemy(spec, type, wave.target);
    //         //     }
    //         // }
    //     }
    //     return true;
    // };
    // TimedEventComponent timer_comp;
    // timer_comp.event_id = m_scheduler.addInfiniteEvent(spawn_wave, 8.f, 5.f);

    // m_world.insertComponent(new_id, s_comp, l_comp, timer_comp);
    // m_world.insertOnDeathCallback(new_id, [&, this](EntityId id)
    //                               { m_enemy_system.erase(id); });

    // return new_id;
}

void Game::createBluePlasmaBall(EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets)
{
    LifetimeComponent l_comp = {.life_time = 7.f};
    RectComponent s_comp;
    s_comp.p_canvas = layers.getCanvasP("Bloom");
    s_comp.rect = BlurredRect{
        .fill_color = team_id == 0 ? Color{0.2f, 1.4f, 0.7f, 1.f} : Color{2.2f, 0.3f, 0.5f, 1.f},
        .corner_radius = 0.5,
        .outline_width = world.get(bullet_id).scale.y,
    };
    s_comp.rect.outline_color = s_comp.rect.fill_color * 1.5f;

    m_world.insertComponent(bullet_id, s_comp, l_comp);

    GPUParticleEmitter emitter;
    emitter.emitter = [this](Vec2 pos, EntityId owner_id, float time)
    {
        GPUParticle particle;
        const Entity &entity = m_world.get(owner_id);

        particle.pos = pos - entity.orient * 1.3f * entity.scale.x;
        particle.color1 = ColorByte{1, 155, 80, 60};
        particle.color2 = ColorByte{0, 0, 20, 0};
        particle.size = {TILE_DIM * 0.10f};
        particle.angle = utils::randf(0, 6.f);
        particle.vel = 0.5f * entity.vel + utils::randf(1 * TILE_DIM, TILE_DIM * 2.f) * utils::rotate(-entity.vel, utils::randf(-3.14f / 4.f, 3.14f / 4.f));
        particle.v1 = 0.5;
        particle.v2 = particle.size.x * 0.1f;
        particle.life_time = 0.2f;
        return particle;
    };
    emitter.spawn_period = 0.01f;
    GPUParticleUpdateData gpu_data;
    gpu_data.sprite_id = assets.atlases.getSpriteAtlasIndex(spriteId("circle_02"));
    gpu_data.angle_vel = 10.f;
    gpu_data.alpha_change_speed1 = 0.1f / 0.2f;
    emitter.spawn_period = 0.005;

    m_particles_manager.insert(bullet_id, emitter, gpu_data);

    world.insertOnDeathCallback(bullet_id, [&, this](EntityId id)
                                { m_particles_manager.erase(id); });
}

void Game::createRedPlasmaBall(EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets)
{
    LifetimeComponent l_comp = {.life_time = 10.f};
    RectComponent s_comp;
    s_comp.p_canvas = layers.getCanvasP("Bloom");
    s_comp.rect = BlurredRect{
        .fill_color = team_id == 0 ? Color{3.3f, 1.9f, 0.1f, 1.f} : Color{3.2f, 1.3f, 0.1f, 1.f},
        .outline_color = Color{1.8, 0.0, 1.3, 0.8},
        .corner_radius = 0.45,
        .outline_width = world.get(bullet_id).scale.y / 2.f,
    };

    m_world.insertComponent(bullet_id, s_comp, l_comp);

    GPUParticleEmitter emitter;
    emitter.emitter = [this](Vec2 pos, EntityId owner_id, float time)
    {
        GPUParticle particle;
        const Entity &entity = m_world.get(owner_id);

        particle.pos = pos - entity.orient * 1.3f * entity.scale.x;
        particle.color1 = ColorByte{255, 110, 10, 60};
        particle.color2 = ColorByte{255, 79, 20, 0};
        particle.size = {TILE_DIM * 0.10f};
        particle.angle = utils::randf(0, 6.f);
        particle.vel = 0.5f * entity.vel + utils::randf(1 * TILE_DIM, TILE_DIM * 2.f) * utils::rotate(-entity.vel, utils::randf(-3.14f / 4.f, 3.14f / 4.f));
        particle.v1 = 0.5;
        particle.v2 = particle.size.x * 0.1f;
        particle.life_time = 0.2f;
        return particle;
    };
    emitter.spawn_period = 0.01f;
    GPUParticleUpdateData gpu_data;
    gpu_data.sprite_id = assets.atlases.getSpriteAtlasIndex(spriteId("fire_01"));
    gpu_data.angle_vel = 10.f;
    gpu_data.alpha_change_speed1 = 0.1f / 0.2f;
    emitter.spawn_period = 0.005;

    m_particles_manager.insert(bullet_id, emitter, gpu_data);

    m_world.insertOnDeathCallback(bullet_id, [&, this](EntityId id)
                                  { m_particles_manager.erase(id); });
}

void Game::createFireBall(EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets)
{
    RectComponent s_comp;
    s_comp.p_canvas = layers.getCanvasP("Bloom");
    s_comp.rect = BlurredRect{
        .fill_color = {1.5, 0.2, 0., 1.},
        .outline_color = {3.0, 0.7, 0.1, 1.},
        .corner_radius = 0.5,
        .outline_width = TILE_DIM * 0.3f,
    };

    LifetimeComponent l_comp = {.life_time = 10.f};
    world.insertComponent(bullet_id, s_comp, l_comp);
}

std::vector<TileCoord> Game::getTilesConnectedToPos(Vec2 pos, float min_radius, float max_radius)
{
    std::vector<TileCoord> connected_tiles;

    assert(min_radius >= 0.f && max_radius > min_radius);
    TileCoord curr_coord = tileCoordAt(pos);

    uint32_t min_dx = std::floor(min_radius / TILE_DIM);
    uint32_t max_dx = std::floor(max_radius / TILE_DIM);

    uint32_t min_x = curr_coord.x - std::min(min_dx, curr_coord.x);
    uint32_t max_x = std::min(curr_coord.x + max_dx, WORLD_CHUNK_COUNT * CHUNK_SIZE);
    uint32_t min_y = curr_coord.y - std::min(min_dx, curr_coord.y);
    uint32_t max_y = std::min(curr_coord.y + max_dx, WORLD_CHUNK_COUNT * CHUNK_SIZE);

    for (std::size_t iy = min_y; iy < max_y; ++iy)
    {
        for (std::size_t ix = min_x; ix < max_x; ++ix)
        {
            TileCoord coord = {ix, iy};
            if (g_map.tileAt(coord).type == TileType::None)
            {
            }
        }
    }

    std::unordered_set<std::size_t> visited;
    std::deque to_visit = {curr_coord};
    while (!to_visit.empty())
    {
        TileCoord curr = to_visit.front();
        to_visit.pop_front();
        std::size_t curr_id = curr.x + curr.y * (CHUNK_SIZE * WORLD_CHUNK_COUNT);

        if (visited.contains(curr_id))
        {
            continue;
        }

        visited.insert(curr_id);
        TileCoord left = {curr.x - 1, curr.y};
        TileCoord right = {curr.x + 1, curr.y};
        TileCoord down = {curr.x, curr.y - 1};
        TileCoord up = {curr.x, curr.y + 1};

        Vec2 center = centerPos(curr);
        float dist2 = utils::dot(center - pos, center - pos);

        if (dist2 > min_radius * min_radius && dist2 < max_radius * max_radius)
        {
            connected_tiles.push_back(curr);
        }

        if (left.x > min_x)
        {
            to_visit.push_back(left);
        }
        if (right.x < max_x)
        {
            to_visit.push_back(right);
        }
        if (down.y > min_y)
        {
            to_visit.push_back(down);
        }
        if (up.y < max_y)
        {
            to_visit.push_back(up);
        }
    }
    return connected_tiles;
};

void Game::spawnWave(EnemyWave wave, const std::vector<TileCoord> &spawn_coords, std::unordered_set<EntityId> &ids)
{
    for (auto &[type, count] : wave.type_counts)
    {
        TileCoord spawn_coord = utils::randomValue(spawn_coords);

        GameObjectSpec spec;
        for (uint32_t i = 0; i < count; ++i)
        {
            spec.pos = centerPos(spawn_coord) + 2.f * utils::randomPosInBox(-Vec2{TILE_DIM}, Vec2{TILE_DIM});
            if (tileAt(spec.pos).type == TileType::None)
            {
                EntityId new_id = createEnemy(spec, type, wave.target);
                ids.insert(new_id);
            }
        }
    }
}