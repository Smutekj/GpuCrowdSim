#pragma once

#include <tuple>

#include "DrawLayer.h"

#include "Render3D.h"
#include "Commands.h"
#include "Camera3D.h"
#include "GameWorld.h"
#include "Camera.h"
#include "Assets.h"
#include "Screen.h"
#include "PostOffice.h"
#include "PostBox.h"
#include "Menu/UIButtons.h"
#include "Scheduler.h"
#include "Utils/ArrayOfLists.h"
#include "PlayerShip.h"
#include "Chunk.h"
#include "Screens/GameDevUI.h"
#include "SpriteSystem.h"
#include "TargetSystem.h"
#include "TimedEventSystem.h"
#include "CollisionSystem.h"
#include "EnemySystem.h"
#include "LifetimeSystem.h"
#include "Animation.h"
#include "MotionSystem.h"
#include "MapRenderer.h"
#include "MapGenerator.h"
#include "MapCollisions.h"
#include "Menu/Layout.h"
#include "Inventory.h"
#include "ParticleSystemGPU.h"

class GameWorld;

template <class T,
          class IndexT,
          std::size_t MAX_COUNT,
          std::enable_if_t<std::is_enum_v<IndexT>, bool> = true>
class EnumeratedArray
{
public:
    T &at(const IndexT &index)
    {
        return m_data.at((std::size_t)index);
    }

    std::size_t size() const
    {
        return MAX_COUNT;
    }

private:
    std::array<T, MAX_COUNT> m_data;
};

class Game : public Screen
{

public:
    Game(Renderer &window,
         KeyBindings &bindings,
         Assets &assets,
         PostOffice &messenger);

    void update(float dt) override;
    void activate() override;

    void handleEvent(const SDL_Event &event) override;
    void handleEventImpl(const SDL_Event &event) {}

    void onMouseButtonEvent(const SDL_MouseButtonEvent &mouse);
    void onMouseWheelEvent(const SDL_MouseWheelEvent &wheel);
    void onMouseMotionEvent(const SDL_MouseMotionEvent &motion);
    void onKeyboardEvent(const SDL_KeyboardEvent &key);
    void onWindowEvent(const SDL_WindowEvent &window);

    void draw(Renderer &window) override;

    void updateImpl(const float dt) {}
    void drawImpl(Renderer &win) {}

    void initializeLayers();

    void registerSystems();

    void restartGame();

    void initializeGameListeners();

    void initializeUI();
    void positionUI();
    void drawUI();
    void drawGameUI();
    void initializeInventory();
    void initializeAbilityBar();
    void initializePlayerUI();

    void initializeEnemyTemplates();
    void initializeEnemySuicide();
    void initializeAbilities();

    void drawParticles();

    void usePlayerAbilities(float dt);

    EntityId createPlayer();
    EntityId createShield(EntityId parent, float duration);
    EntityId createMagnetTower(GameObjectSpec spec);
    EntityId createBullet(GameObjectSpec spec, ResolverType type, EntityId parent = ROOT_ENTITY);

    EntityId shootProjectileAtDirection(EntityId shooter_id, Vec2 dir, ProjectileType type, uint8_t team_id);
    EntityId shootProjectileAtTarget(EntityId shooter, EntityId target, ProjectileType type, uint8_t team_id);

    EntityId shootRedPlasmaBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootLaserRay(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootFireBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);

    void createBluePlasmaBall(EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets);
    void createRedPlasmaBall(EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets);
    void createFireBall(EntityId bullet_id, uint8_t team_id, GameWorld &world, LayersHolder &layers, Assets &assets);
    EntityId createRocket(GameObjectSpec spec, ResolverType type, EntityId parent = ROOT_ENTITY);
    EntityId createEnemy(GameObjectSpec spec, EnemyType type, EntityId parent = NULL_ENTITY, uint8_t team_id = 1);
    EntityId createPickableItem(GameObjectSpec spec, ItemId item_id);
    EntityId createPickableItem2(GameObjectSpec spec, TileType type);
    EntityId createStorage(TileCoord tile_coord, int rows, int cols);
    EntityId createExplosionEffect(Vec2 pos, float radius, float part_size, float duration, std::size_t max_count);
    EntityId createTower(Vec2 pos, BuildingType type);
    EntityId createBuilding(Vec2 pos, uint8_t team_id, BuildingType type);

    struct EnemyWave
    {
        std::vector<std::pair<EnemyType, uint32_t>> type_counts;
        Vec2 center_pos;
        EntityId target;
    };
    std::vector<TileCoord> getTilesConnectedToPos(Vec2 pos, float min_radius, float max_radius);
    EnemyWave createWave(float t, int c);
    void spawnWave(EnemyWave wave, const std::vector<TileCoord> &spawn_coords, std::unordered_set<EntityId> &ids);

    // void createEnemyWave(Vec2 pos);

    void eraseFromInventory(Inventory &inventory, InventoryItemId id);
    InventoryItemId insertToInventory(Inventory &inventory, InventoryItem item);
    InventoryItemId insertToInventory(Inventory &inventory, InventoryItem item, ui::UIElementId position_id);
    ui::UIElementId makeInventoryUIRect(ui::UI &ui, ui::UIElementId parent_id, InventoryId inventory_id);
    ui::UIElementId makeAbilityUIRect(ui::UI &ui, ui::UIElementId parent_id, ItemLocationId &content);

public:
    PostOffice &m_messenger;

    Camera m_camera;
    Renderer &m_window;
    KeyBindings &m_key_binding;

    Assets &m_assets;
    LayersHolder m_layers;

    bool m_draw_background = true;
    float m_background_size_factor = 500.f;
    utils::Vector2f m_background_rect_pos;
    utils::Vector2f m_background_rect_size;

    std::filesystem::path m_segment_file = std::string{RESOURCES_DIR} + "Levels/segments.json";

    std::vector<std::unique_ptr<PostBoxI>> m_event_listeners;
    std::unique_ptr<PostBox<EntityDiedEvent>> m_player_died_postbox;
    std::unique_ptr<PostBox<MessageEvent>> m_message_listener;
    std::unique_ptr<PostBox<ComponentErasedEvent<TimedEventComponent>>> m_timer_destroyed_listener;

    double m_dt = 0.;
    double m_time = 0.;

    GameWorld m_world;
    Scheduler m_scheduler;

    float m_time_slow_factor = 1.f;
    Stats m_stats;

    PlayerShip m_player;
    EntityId m_player_id;
    std::vector<Tile> m_tiles;

    bool m_building = false;
    bool m_player_mining = true;
    bool m_shooting_hook = false;
    bool m_pulling_hook = false;
    bool m_hook_hit = false;
    float m_hook_max_travel_time;
    float m_hook_travel_time;
    float m_hook_speed = TILE_DIM * 24.f;
    float m_hook_range = TILE_DIM * 10.f;
    Vec2 m_hook_target;
    Vec2 m_hook_vel;
    Vec2 m_hook_pos;
    bool m_player_shooting = false;
    bool m_player_holds_left_shift = false;
    TileCoord m_mined_tile_coord;
    TileType m_mined_tile = TileType::None;
    double m_mine_start_time = 0.f;
    float m_shoot_timer = 0.2f;
    float m_player_attack_speed = 20.f;
    float m_player_damage = 50.f;
    float m_player_projectile_speed = TILE_DIM * 16.f;
    float m_shoot_cooldown = 0.5f;
    int m_right_move = 0;
    int m_left_move = 0;
    int m_up_move = 0;
    int m_down_move = 0;

    bool m_show_flowfield = false;

    std::tuple<
        SpriteSystem,
        RectSystem,
        TargetSystem,
        MotionSystem,
        ParentOffsetSystem,
        LifetimeSystem,
        AnimationSystem,
        NavigationSystem,
        BoidSystem,
        IntegrationSystem,
        TentaclesSystem,
        LightSourceSystem,
        MagnetSystem,
        TimedEventSystem>
        m_systems;

    collisions::CollisionSystem m_collision_system;
    EnemySystem m_enemy_system;
    friend EnemySystem;

    bool m_show_paths = true;
    std::deque<utils::Vector2f> m_path;

    bool m_testing_raycast_speed = false;
    bool m_player_turns_with_mouse = false;
    bool m_player_holds_left = false;

    AbilityId m_selected_player_ability = AbilityId::BluePlasmaBall;

    bool m_render_lights = true;
    Color m_light_mask_color = {0.1, 0.1, 0.1, 0.1};

    float turn_responsivity_factor = 1.5f;
    float turn_speed_factor = 8.5f;

    float m_mining_time = 0.3;
    float m_cumulative_mining_time = 0.f;
    float m_enemy_spawn_mining_timer = 5.f;
    Particles m_mining_particles;

    int m_particles_insert_count = 256;
    float m_particles_insert_size = TILE_DIM * 10.f;
    float m_particles_size = TILE_DIM / 2.f;
    bool m_simulate_water = false;
    bool m_player_in_water = false;

    ui::UI m_ui;
    ui::UIElementId m_ui_inventory_id;

    InventoryId m_player_inventory_id;
    InventoryId m_player_reaction_inventory_id;

    struct StorageBuilding
    {
        bool inventory_visible = false;
        InventoryId inventory;

        TileCoord tile_coord;
        Vec2i size = {2, 2};

        bool containsItem(ItemId item_id) const;
    };

    utils::ArrayList<StorageBuilding, int, 100> m_storages;

    float m_boid_repulsion_radius = TILE_DIM / 2.f;
    float m_boid_repulsion_strength = 1.6f;
    float m_boid_align_radius = TILE_DIM;
    float m_boid_align_strength = 1.f;
    float m_boid_target_strength = 1.f;
    float m_boid_avoid_obstacle_strength = 1.f;
    float m_boid_avoid_obstacle_distance = TILE_DIM;
    float m_enemy_break_factor = 6.0;

    struct ParticleEffectData
    {
        EntityId id = NULL_ENTITY;
        float duration;
        Particles particles;
        Renderer *p_canvas = nullptr;
    };
    utils::ArrayList<ParticleEffectData, int, 300> m_particles;

    GPUParticlesManager m_particles_manager;
    GPUParticlesManager m_shiny_particles_manager;

    TimedEventId m_spawner_id;

    EnumeratedArray<uint32_t, TileType, (int)TileType::Count> m_materials;

    bool m_continous_flowfield_update = true;
    int m_new_enemies_count = 50000;
    float m_new_enemies_insertion_density = 150;
    float m_new_enemy_speed = TILE_DIM * 2.f;
    float m_new_enemy_radius = TILE_DIM * 0.2f;
    
    Camera3D m_camera3d;
    Model m_model;
};
