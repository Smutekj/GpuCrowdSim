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
#include "TimedEventSystem.h"
#include "CollisionSystem.h"
#include "LifetimeSystem.h"
#include "Animation.h"
#include "MotionSystem.h"
#include "MapRenderer.h"
#include "MapGenerator.h"
#include "MapCollisions.h"
#include "Menu/Layout.h"
#include "Inventory.h"
#include "ParticleSystemGPU.h"
#include "EnemySystemGPU.h"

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

enum class BuildStatus
{
    Success,
    InsufficientFunds,
    Blocked,
    InvalidSelection,
};
struct BuildCommandResult
{
    AgentId building_cpu_id = NULL_AGENT_ID;
    BuildStatus status;
};
struct BuildingState
{
    TileCoord pos;
    BuildingType type;
    TeamId team_id = PLAYER_TEAM_ID;
};
struct MapState
{
    Map map_tiles;
    std::vector<BuildingState> buildings;
};

struct MapEdit
{
    utils::Vector2u rect_size = {2};
    TileType tile_type = TileType::Rock;
    TeamId team_id = PLAYER_TEAM_ID;
    bool brush_on = false;
    bool draw_brush = true;
    bool draw_grid = true;
};

static Color lerp(const Color &a, const Color &b, float t)
{
    return a * (1.f - t) + b * t;
}
enum class DayPeriod
{
    Dawn,
    Day,
    Dusk,
    Night,
};
struct DayNightCycle
{
    float day_duration = 60;   // seconds
    float night_duration = 60; // seconds
    float dusk_duration = 15;
    float dawn_duration = 15;
    float day_light_hardness = 5.;
    float night_light_hardness = 0.5;
    Color day_ambient_color = {0.4, 0.4, 0.2, 1.};
    Color night_ambient_color = {0.0, 0., 0., 1.};

    float cycleDuration() const
    {
        return day_duration + night_duration + dusk_duration + dawn_duration;
    }

    uint32_t getDayNumber(double time) const
    {
        return std::floor(time / cycleDuration());
    }
    DayPeriod getPeriod(double time) const
    {
        float time_today = (float)time - (float)getDayNumber(time) * (float)cycleDuration();
        if (time_today < dawn_duration)
        {
            return DayPeriod::Dawn;
        }
        if (time_today < dawn_duration + day_duration)
        {
            return DayPeriod::Day;
        }
        if (time_today < dawn_duration + day_duration + dusk_duration)
        {
            return DayPeriod::Dusk;
        }
        return DayPeriod::Night;
    }

    Color getColor(double time)
    {
        float time_today = (float)time - (float)getDayNumber(time) * (float)cycleDuration();
        DayPeriod period = getPeriod(time);
        switch (period)
        {
        case DayPeriod::Dawn:
            return lerp(night_ambient_color, day_ambient_color, time_today / dawn_duration);
            break;
        case DayPeriod::Day:
            return day_ambient_color;
            break;
        case DayPeriod::Dusk:
            return lerp(day_ambient_color, night_ambient_color, (time_today - dawn_duration - day_duration) / dusk_duration);
            break;
        case DayPeriod::Night:
            return night_ambient_color;
            break;
        };
        assert(false);
        return Color{1.};
    }
    float getHardness(double time)
    {
        float time_today = (float)time - (float)getDayNumber(time) * (float)cycleDuration();
        DayPeriod period = getPeriod(time);
        switch (period)
        {
        case DayPeriod::Dawn:
            return std::lerp(night_light_hardness, day_light_hardness, time_today / dawn_duration);
            break;
        case DayPeriod::Day:
            return day_light_hardness;
            break;
        case DayPeriod::Dusk:
            return std::lerp(day_light_hardness, night_light_hardness, (time_today - dawn_duration - day_duration) / dusk_duration);
            break;
        case DayPeriod::Night:
            return night_light_hardness;
            break;
        };
        assert(false);
        return night_light_hardness;
    }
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

    Vec2 getMousePos() const;

    void updateImpl(const float dt) {}
    void drawImpl(Renderer &win) {}

    void drawUI();
    void drawGameUI();
    void drawPlayerUI();

    void restartGame();

    void registerSystems();
    void initializeLayers();
    void initializeGameListeners();
    void initializeUI();
    void positionUI();
    void initializeInventory();
    void initializeAbilityBar();
    void initializePlayerUI();

    void createBorders();

    void spawnEnemies(Vec2 pos);
    EntityId createPlayer();
    EntityId createMagnetTower(GameObjectSpec spec);

    EntityId createPickableItem(GameObjectSpec spec, ItemId item_id);
    EntityId createPickableItem2(GameObjectSpec spec, TileType type);
    EntityId createExplosionEffect(Vec2 pos, float radius, float part_size, float duration, std::size_t max_count);
    EntityId createTower(TileCoord grid_pos, BuildingType type, TeamId team_id);
    uint32_t createUnit(Vec2 pos, uint32_t type);
    EntityId createBuilding(Vec2 pos, uint8_t team_id);
    BuildCommandResult buildBuilding(Vec2 pos, BuildingType type);

    void finishSelection(Vec2 selection_end_pos);
    void selectBuildingOnClick(Vec2 click_pos);
    void setFocusToSelectedBuildings(Vec2 focus_pos);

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

    std::vector<std::unique_ptr<PostBoxI>> m_event_listeners;
    std::unique_ptr<PostBox<EntityDiedEvent>> m_player_died_postbox;
    std::unique_ptr<PostBox<MessageEvent>> m_message_listener;
    std::unique_ptr<PostBox<ComponentErasedEvent<TimedEventComponent>>> m_timer_destroyed_listener;

    GameWorld m_world;
    Scheduler m_scheduler;

    double m_dt = 0.;
    double m_time = 0.;
    float m_time_slow_factor = 1.f;
    Stats m_stats;

    PlayerShip m_player;
    EntityId m_player_id;
    std::vector<Tile> m_tiles;

    enum class ControlState
    {
        Building,
        Playing,
        Briefing,
        Editing,
    };
    ControlState m_control_state = ControlState::Playing;

    bool m_player_mining = true;
    bool m_shooting_hook = false;
    bool m_pulling_hook = false;
    bool m_hook_hit = false;
    float m_hook_max_travel_time;
    float m_hook_travel_time;
    float m_hook_speed = TILE_DIM * 30.f;
    float m_hook_range = TILE_DIM * 40.f;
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

    bool m_add_flowfield_target = false;
    bool m_show_flowfield = false;
    uint32_t m_drawn_flowfield_id = 0u;

    std::tuple<
        SpriteSystem,
        RectSystem,
        MotionSystem,
        ParentOffsetSystem,
        LifetimeSystem,
        AnimationSystem,
        IntegrationSystem,
        LightSourceSystem,
        MagnetSystem,
        TimedEventSystem>
        m_systems;
    collisions::CollisionSystem m_collision_system;

    bool m_show_paths = true;
    std::deque<utils::Vector2f> m_path;

    bool m_player_turns_with_mouse = false;
    bool m_player_holds_left = false;

    bool m_render_lights = true;
    Color m_light_mask_color = {0.1, 0.1, 0.1, 0.1};

    float turn_responsivity_factor = 1.5f;
    float turn_speed_factor = 8.5f;

    float m_mining_time = 0.3;
    float m_cumulative_mining_time = 0.f;
    float m_enemy_spawn_mining_timer = 5.f;
    Particles m_mining_particles;

    ui::UI m_ui;
    ui::UIElementId m_ui_inventory_id;

    glm::vec3 m_light_pos = glm::vec3(1.f, 1.f, 5.f);
    glm::vec3 m_light_dir = glm::normalize(glm::vec3(0.1f, 0.1f, -1.f));
    float m_light_dist_factor = 1.1f;
    BuildingType m_selected_bulding_type = BuildingType::Count;

    InventoryId m_player_inventory_id;
    InventoryId m_player_reaction_inventory_id;

    struct ParticleEffectData
    {
        EntityId id = NULL_ENTITY;
        float duration;
        Particles particles;
        Renderer *p_canvas = nullptr;
    };
    utils::ArrayList<ParticleEffectData, int, 300> m_particles;

    GPUParticlesManager m_particles_manager;

    TimedEventId m_spawner_id;

    EnumeratedArray<uint32_t, TileType, (int)TileType::Count> m_materials;

    bool m_continous_flowfield_update = true;
    int m_new_enemies_count = 5000;
    float m_new_enemies_insertion_density = 150;
    float m_new_enemy_speed = TILE_DIM * 3.f;
    float m_new_enemy_radius = TILE_DIM * 0.15f;
    float m_new_enemy_damage = 10.;
    float m_new_enemy_attack_speed = 0.5;
    float m_new_enemy_health = 50;

    bool m_selecting = false;
    utils::Vector2f m_selection_pivot;
    std::vector<AgentId> m_selection;
    std::vector<AgentId> m_selected_buildings;

    bool m_is_2d = true;
    Camera3D m_camera3d;
    glm::mat4 view_proj;

    Model m_tower_model;
    Model m_cube_model;

    float m_collision_grid_dim;
    utils::Vector2u m_collision_grid_size;
    using CollisionGridCoord = utils::Vector2i;
    using CollisionGridId = uint32_t;
    CollisionGridCoord collisionGridCoordAt(utils::Vector2f pos)
    {
        return {(int)std::floor(pos.x / m_collision_grid_dim),
                (int)std::floor(pos.y / m_collision_grid_dim)};
    }
    CollisionGridId collisionGridCoordToId(CollisionGridCoord coord)
    {
        return coord.x + coord.y * m_collision_grid_size.y;
    }
    CollisionGridCoord collisionGridIdToCoord(CollisionGridId id)
    {
        return {id % m_collision_grid_size.x, id / m_collision_grid_size.x};
    }
    bool isInCollisionGrid(CollisionGridCoord coord)
    {
        return coord.x > 0 && coord.x < m_collision_grid_size.x - 1 &&
               coord.y > 0 && coord.y < m_collision_grid_size.y - 1;
    }
    struct CollisionGridCell
    {
        uint32_t count;
        AgentId list_head;
    };
    struct CollisionAgentData
    {
        utils::Vector2f pos;
        utils::Vector2f vel;
        float radius;
        AgentId agent_index;
        uint32_t next;
        UnitMotionState motion_state;
    };
    std::vector<CollisionGridCell> m_collision_grid;
    std::vector<CollisionAgentData> m_collision_data;
    std::vector<CollisionAgentData> m_collision_data_prev;

    template <class Callable, class CumulationData>
    void forEachNeighbour(std::size_t agent_col_id,
                          const std::vector<CollisionAgentData> &collision_data_in,
                          std::vector<CollisionAgentData> &collision_data_out,
                          CumulationData &sum,
                          Callable action);
    template <class Callable>
    void forEachClosePair(const std::vector<CollisionAgentData> &collision_data_in,
                          std::vector<CollisionAgentData> &collision_data_out,
                          Callable action);
    void updateAgents(float dt);
    void updateSpawners(float dt);

    void findSelectionPath(Vec2 navigation_target);

    struct NavJob
    {
        std::vector<AgentId> group_unit_ids;
        utils::Vector2f target_center;
        float target_radius;
        uint32_t next_job_id = NULL_NAV_GOAL;

        void addUnitId(AgentId id)
        {
            group_unit_ids.push_back(id);
        }
        void eraseUnitId(AgentId id)
        {
            auto it = std::find(begin(group_unit_ids), end(group_unit_ids), id);
            if (it == end(group_unit_ids))
            {
                return;
            }
            group_unit_ids.erase(it);
        }
    };
    utils::ArrayList<NavJob, uint32_t, 300> m_nav_jobs;

    std::vector<std::vector<Vec2>> m_borders;
    std::vector<std::vector<Vertex>> m_border_verts;
    float m_border_width = 0.02;
    float m_border_radius = m_border_width;
    float m_border_smooth_width = m_border_width * 3.93f;
    Color m_border_color1 = {0, 19.6, 60.6, 1};
    Color m_border_color2 = {0, 19.6, 60.6, 1};

    float m_unit_turn_speed = 6.f;

    //! editor stuff
    bool m_editing_map = false;
    MapEdit m_map_edit;
    void updateEditor(float dt);
    void drawEditor(Renderer &window);
    void saveGame();

    std::function<void(EnemyType, Vec2)> m_on_swarm_enemy_death;
    uint32_t m_selected_team_id = 0u;
    std::size_t m_money = 2000;

    DayNightCycle m_day_cycle;
};

struct Spawner
{
    Vec2 pos;
    float radius;
    float spawn_rate;
    float time;

    uint32_t spawned_count;
    uint32_t max_spawned_count;

    uint32_t enemy_type;
    float enemy_damage;
    float enemy_radius;
    float enemy_range;
    float enemy_attack_speed;
    float enemy_health;
    float enemy_speed;

    void update(float dt)
    {
        uint32_t spawn_count = std::floor((time + dt) * spawn_rate) -
                               std::floor((time)*spawn_rate);
        time += dt;

        AgentGPU agent;
        for (uint32_t i = 0; i < spawn_count; ++i)
        {
            agent.pos = pos; // + radius*utils::angle2dir(utils::randf(0.f, 6.28f));
            agent.max_attack_speed = enemy_type;
            agent.max_damage = enemy_damage;
            agent.max_health = enemy_health;
            agent.health = enemy_health;
            setMaxSpeed(agent, enemy_speed);
            setType(agent, enemy_type);
            setRadius(agent, enemy_radius);
            setTeamId(agent, 1);
            agents::insertEnemy(agent);
        }
    }
};
