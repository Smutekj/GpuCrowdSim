#pragma once

#include <tuple>

#include "DrawLayer.h"

#include "Commands.h"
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

static inline constexpr int MAX_PARTICLE_IN_CELL_COUNT = 16;
struct ParticleData
{
    alignas(8) utils::Vector2f pos = {0.f, 0.f};
    float size = 0.f;
};
struct ParticleNeighbourData
{
    int count = 0;
    std::array<ParticleData, MAX_PARTICLE_IN_CELL_COUNT> neighbours;
};
class GameWorld;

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

    EntityId createShield(EntityId parent, float duration);
    EntityId createMagnetTower(GameObjectSpec spec);
    EntityId createBullet(GameObjectSpec spec, ResolverType type, EntityId parent = ROOT_ENTITY);
    EntityId shootPlasmaBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootLaserRay(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootFireBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId createRocket(GameObjectSpec spec, ResolverType type, EntityId parent = ROOT_ENTITY);
    EntityId createEnemy(GameObjectSpec spec, EnemyType type, EntityId parent = ROOT_ENTITY);
    EntityId createPickableItem(GameObjectSpec spec, ItemId item_id);
    EntityId createStorage(TileCoord tile_coord, int rows, int cols);
    EntityId createExplosionEffect(Vec2 pos, float radius, float part_size, float duration, std::size_t max_count);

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

    ScreenSprite m_background;
    std::shared_ptr<Texture> m_background_tex;
    utils::Vector2f m_background_rect_pos;
    utils::Vector2f m_background_rect_size;

    std::filesystem::path m_segment_file = std::string{RESOURCES_DIR} + "Levels/segments.json";

    std::vector<std::unique_ptr<PostBoxI>> m_event_listeners;
    std::unique_ptr<PostBox<EntityDiedEvent>> m_player_died_postbox;
    std::unique_ptr<PostBox<MessageEvent>> m_message_listener;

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
    float m_shoot_cooldown = 0.5f;
    int m_right_move = 0;
    int m_left_move = 0;
    int m_up_move = 0;
    int m_down_move = 0;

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
        TimedEventSystem>
        m_systems;

    collisions::CollisionSystem m_collision_system;

    EnemySystem m_enemy_system;
    friend EnemySystem;

    std::deque<utils::Vector2f> m_path;

    bool m_render_lights = true;
    bool m_testing_raycast_speed = false;
    bool m_player_turns_with_mouse = false;
    bool m_player_holds_left = false;

    std::vector<render::LightSource> m_lights;

    float absorptivity = 200000.f;
    float player_light_radius = TILE_DIM * 1.5f;
    float light_cutoff = 0.2f;
    float light_hardness = 0.10f;
    Color ambient_light = Color{0.1, 0.1, 0.1, 1.};

    float turn_responsivity_factor = 1.5f;
    float turn_speed_factor = 8.5f;

    float mining_time = 1.0;

    Particles m_mining_particles;

    using NodeId = uint32_t;
    using EdgeId = uint32_t;
    constexpr inline static NodeId NULL_NODE = std::numeric_limits<NodeId>::max();

    enum class Type
    {
        Free = 0,
        End,
        I,
        T,
        X,
        L,
        Count
    };

    struct WireGraphComponent
    {
    };

    struct WireNode
    {
        std::array<NodeId, 4> neighbours = {
            NULL_NODE,
            NULL_NODE,
            NULL_NODE,
            NULL_NODE,
        };
        bool active = false;

        int power = 1000;

        uint32_t neighboursCount() const
        {
            return std::count_if(begin(neighbours), end(neighbours), [](NodeId id)
                                 { return id != NULL_NODE; });
        };
        uint8_t getNeighbourState()
        {
            return (1 << 3 * (neighbours[3] != NULL_NODE)) |
                   (1 << 2 * (neighbours[2] != NULL_NODE)) |
                   (1 << 1 * (neighbours[1] != NULL_NODE)) |
                   (1 << 0 * (neighbours[0] != NULL_NODE));
        }

        Type getType() const
        {
            auto neighbour_count = neighboursCount();
            if (neighbour_count == 2)
            {
                bool right = neighbours[0] != NULL_NODE;
                bool up = neighbours[1] != NULL_NODE;
                bool left = neighbours[2] != NULL_NODE;
                bool down = neighbours[3] != NULL_NODE;

                if ((right && left) || (up && down))
                {
                    return Type::I;
                }
                return Type::L;
            }
            return (Type)neighbour_count;
        }
        Vec2 getScale() const
        {
            bool right = neighbours[0] != NULL_NODE;
            bool up = neighbours[1] != NULL_NODE;
            bool left = neighbours[2] != NULL_NODE;
            bool down = neighbours[3] != NULL_NODE;

            constexpr float pi = std::numbers::pi_v<float>;
            Vec2 scale = Vec2{1.f};
            switch (getType())
            {
            case Type::L:
            {
                if (up && right)
                {
                    assert(!left && !down);
                }
                if (up && left)
                {
                    assert(!right && !down);
                    scale = Vec2{-1.f, 1.f};
                }
                else if (down && right)
                {
                    assert(!left && !up);
                    scale = Vec2{1.f, -1.f};
                }
                else if (down && left)
                {
                    assert(!right && !up);
                    scale = Vec2{-1.f, -1.f};
                }
            }
            }
            return scale;
        }
        float getRotation() const
        {
            bool right = neighbours[0] != NULL_NODE;
            bool up = neighbours[1] != NULL_NODE;
            bool left = neighbours[2] != NULL_NODE;
            bool down = neighbours[3] != NULL_NODE;

            constexpr float pi = std::numbers::pi_v<float>;
            float rotation = 0.f;
            switch (getType())
            {
            case Type::X:
            {
                rotation = 0.f;
                break;
            }
            case Type::T:
            {
                assert(right + up + down + left == 3);
                if (!down)
                {
                    rotation = 0.f;
                }
                else if (!up)
                {
                    rotation = pi;
                }
                else if (!right)
                {
                    rotation = pi / 2.f;
                }
                else if (!left)
                {
                    rotation = -pi / 2.f;
                }
                break;
            }
            case Type::I:
            {
                assert(right + up + down + left == 2);
                if (!down)
                {
                    assert(!up);
                    rotation = 0.f;
                }
                else
                {
                    assert(!right && !left);
                    rotation = pi / 2.f;
                }
                break;
            }
            case Type::L:
            {
                assert(right + up + down + left == 2);
                rotation = 0.f;
                break;
            }
            case Type::End:
            {
                assert(right + up + down + left == 1);
                if (right)
                {
                    rotation = 0.f;
                }
                else if (up)
                {
                    rotation = pi / 2.f;
                }
                else if (left)
                {
                    rotation = pi;
                }
                else if (down)
                {
                    rotation = 3.f * pi / 2.f;
                }
                break;
            }
            }
            return rotation;
        }
        TileCoord tile_coord;
    };

    std::array<Sprite, (int)(Type::Count)> m_node_sprites;
    bool m_changing_wire = false;
    float m_changing_wire_time = 0.f;
    float m_changing_wire_debounce_time = 0.2f;

    Sprite getNodeSprite(WireNode &node)
    {
        Vec2 pos = centerPos(node.tile_coord);
        Sprite sprite = m_node_sprites.at((int)node.getType());
        sprite.setPosition(centerPos(node.tile_coord));
        sprite.setRotation(node.getRotation());
        sprite.setScale(TILE_DIM * node.getScale() / 2.f);
        return sprite;
    }

    void drawNode(WireNode node)
    {
    }

    std::vector<WireNode> m_nodes;

    NodeId m_node_freelist_head = NULL_NODE;

    void insertNodeIntoFreelist(NodeId id)
    {
        m_nodes.at(id).active = false;
        m_nodes.at(id).neighbours.fill(NULL_NODE);
        m_nodes.at(id).neighbours[0] = m_node_freelist_head;
        m_node_freelist_head = id;
    }

    void eraseWireNode(NodeId node_id)
    {
        for (int neighbour_id = 0; neighbour_id < 4; ++neighbour_id)
        {
            int changed_neighbour_id = (neighbour_id + 2) % 4;
            NodeId neighbour_node_id = m_nodes.at(node_id).neighbours[neighbour_id];
            if (neighbour_node_id == NULL_NODE)
            {
                continue;
            }
            m_nodes.at(neighbour_node_id).neighbours[changed_neighbour_id] = NULL_NODE;
        }

        insertNodeIntoFreelist(node_id);
    }
    NodeId insertWireNode(TileCoord tile_coord)
    {
        NodeId node_id = takeNodeFromFreelist();

        std::array<TileCoord, 4> neighbour_coords = {
            TileCoord{tile_coord.x + 1, tile_coord.y},
            TileCoord{tile_coord.x, tile_coord.y + 1},
            TileCoord{tile_coord.x - 1, tile_coord.y},
            TileCoord{tile_coord.x, tile_coord.y - 1},
        };

        m_nodes.at(node_id).tile_coord = tile_coord;

        for (int neighbour_id = 0; neighbour_id < neighbour_coords.size(); ++neighbour_id)
        {
            NodeId neighbour_node_id = findNodeAt(neighbour_coords[neighbour_id]);
            m_nodes.at(node_id).neighbours[neighbour_id] = neighbour_node_id;

            if (neighbour_node_id == NULL_NODE)
            {
                continue;
            }

            //! change neighbours node to new id
            int changed_neighbour_id = (neighbour_id + 2) % 4;
            assert(m_nodes.at(neighbour_node_id).neighbours[changed_neighbour_id] == NULL_NODE);

            m_nodes.at(neighbour_node_id).neighbours[changed_neighbour_id] = node_id;
        }
        return node_id;
    }

    NodeId takeNodeFromFreelist()
    {
        NodeId free_id = m_node_freelist_head;
        if (free_id == NULL_NODE)
        {
            free_id = m_nodes.size();
            m_nodes.resize(m_nodes.size() + 1);
        }
        m_node_freelist_head = m_nodes.at(free_id).neighbours[0];

        m_nodes.at(free_id).active = true;
        m_nodes.at(free_id).neighbours.fill(NULL_NODE);
        return free_id;
    }

    NodeId findNodeAt(TileCoord tile_coord)
    {
        auto it = std::find_if(begin(m_nodes), end(m_nodes),
                               [=](WireNode &node)
                               { return node.active && node.tile_coord == tile_coord; });
        if (it == end(m_nodes))
        {
            return NULL_NODE;
        }
        return it - begin(m_nodes);
    }

    using WaterId = uint32_t;

    static inline constexpr WaterId NULL_WATER_ID = 0u;
    struct WaterTile
    {
        float value = 0;
        float value_change = 0;
        utils::Vector2f vel = {0.f};
        utils::Vector2f momentum_change;

        bool is_surface = false;
        bool is_active = false;
        TileCoord tile_coord;

        std::array<WaterId, 4> neighbours = {
            NULL_WATER_ID,
            NULL_WATER_ID,
            NULL_WATER_ID,
            NULL_WATER_ID,
        };
    };

    std::vector<WaterId> m_water_blobs;
    float m_max_water_value = 100.f;
    float m_overflow_threshold = 1.01f * m_max_water_value;
    float m_min_water_value = 0.f; // m_overflow_threshold - m_max_water_value;
    float m_mass_gravity = 0.1;
    float m_surface_tension = 0.00001f;
    float m_water_dt = 0.016f;
    bool m_simulate_water = false;
    float m_drinking_speed = TILE_DIM * TILE_DIM / 2.f;
    float m_drinking_player_attraction = TILE_DIM;
    std::array<WaterTile, 10000> m_water_tiles;
    WaterId m_watertile_freelist = NULL_WATER_ID;
    WaterId m_max_watertiles = 0;

    struct NewTileData
    {
        TileCoord tile_coord;
        bool is_surface;
        int value;
    };
    std::vector<WaterId> to_remove;
    std::vector<NewTileData> to_add;

    float totalWaterValue() const
    {
        float total_value = 0.f;
        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            const WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }
            total_value += tile.value;
        }
        return total_value;
    }
    float totalSurfaceEnergyValue() const
    {
        float total_value = 0.f;
        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            const WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }
            const float MG = m_mass_gravity;
            Vec2 center = TILE_DIM * Vec2{tile.tile_coord.x, tile.tile_coord.y} - WORLD_CENTER;
            float distance_to_core = utils::dist(center, Vec2{0, 0});

            float surface_size = TILE_DIM *
                                 std::count_if(begin(tile.neighbours), end(tile.neighbours), [this](WaterId neighbour_id)
                                               { return neighbour_id == NULL_WATER_ID; });
            Vec2 surface_force = (tile.neighbours[0] == NULL_WATER_ID) * Vec2{-1.f, 0.f} +
                                 (tile.neighbours[1] == NULL_WATER_ID) * Vec2{0.f, -1.f} +
                                 (tile.neighbours[2] == NULL_WATER_ID) * Vec2{+1.f, 0.f} +
                                 (tile.neighbours[3] == NULL_WATER_ID) * Vec2{0.f, +1.f};
            if (surface_size > 0)
            {
                surface_force /= utils::norm(surface_force);
            }
            total_value += tile.value * surface_size * m_surface_tension;
        }
        return total_value;
    }
    float totalGravityEnergy() const
    {
        float total_value = 0.f;
        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            const WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }
            Vec2 center = TILE_DIM * Vec2{tile.tile_coord.x, tile.tile_coord.y} - WORLD_CENTER;
            float distance_to_core = utils::dist(center, Vec2{0, 0});
            total_value += tile.value * (m_mass_gravity * distance_to_core);
        }
        return total_value;
    }

    void updateParticles(float dt)
    {
        for (std::size_t id1 = 0; id1 < m_particles_count; ++id1)
        {
            WaterParticle &p1 = m_water_particles[id1];

            for (std::size_t id2 = 0; id2 < m_particles_count; ++id2)
            {
                if (id1 == id2)
                {
                    continue;
                }
                const WaterParticle &p2 = m_water_particles[id2];

                Vec2 dr = p2.pos - p1.pos;
                float distance = utils::norm(dr);

                float d = std::max(0.1f, (distance / p1.size));
                float d3 = d * d * d;
                float d6 = d3 * d3;
                p1.acc_new += m_water_attraction * (dr / distance) / (distance) / d3 -
                              m_water_repulsion * (dr / distance) / (distance) / d6;
                utils::truncate(p1.vel, TILE_DIM * 1.f);
                if (distance < p1.size + p2.size && utils::dot(p2.vel - p1.vel, dr) < 0.f)
                {
                    float intersection = (p1.size + p2.size) - distance;
                    p1.vel -= m_repulsion_force * intersection / (p1.size + p2.size) * dr / (distance + m_force_smooth_distance) * (distance + m_force_smooth_distance);
                }
            }
            Vec2 gravity_center = Vec2{0.f} - p1.pos;
            p1.acc_new -= p1.vel * m_water_slow;
            p1.acc_new += gravity_center * m_mass_gravity;
        }

        for (std::size_t id1 = 0; id1 < m_particles_count; ++id1)
        {
            WaterParticle &p1 = m_water_particles[id1];

            p1.vel += 0.5 * (p1.acc + p1.acc_new) * dt;
            collideWithMap(g_map, p1.pos, p1.vel, p1.size);
            p1.pos += p1.vel * dt + 0.5f * p1.acc * dt * dt;

            p1.acc = p1.acc_new;
            p1.acc_new = {0.f};
        }
        assert(m_water_tiles.at(NULL_WATER_ID).value == 0);
    }

    void updateWater(float dt)
    {
        if (m_cpu_particle_update)
        {
            updateParticles(dt);
        }
        else
        {
            drawParticles();
        }

        //! update grid
        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }

            float right_value = m_water_tiles.at(tile.neighbours[0]).value;
            Vec2 right_vel = m_water_tiles.at(tile.neighbours[0]).vel;
            float right_influx = right_value * std::max(-right_vel.x, 0.f);
            float up_value = m_water_tiles.at(tile.neighbours[1]).value;
            Vec2 up_vel = m_water_tiles.at(tile.neighbours[1]).vel;
            float up_influx = up_value * std::max(-up_vel.y, 0.f);
            float left_value = m_water_tiles.at(tile.neighbours[2]).value;
            Vec2 left_vel = m_water_tiles.at(tile.neighbours[2]).vel;
            float left_influx = left_value * std::max(left_vel.x, 0.f);
            WaterTile &down_tile = m_water_tiles.at(tile.neighbours[3]);
            float down_value = down_tile.value;
            Vec2 down_vel = down_tile.vel;
            float down_influx = down_value * std::max(down_vel.y, 0.f);

            float right_outflux = std::max(tile.vel.x, 0.f) * tile.value;
            float up_outflux = std::max(tile.vel.y, 0.f) * tile.value;
            float left_outflux = std::max(-tile.vel.x, 0.f) * tile.value;
            float down_outflux = std::max(-tile.vel.y, 0.f) * tile.value;

            //! update fluxes
            const float MG = m_mass_gravity;
            Vec2 center = TILE_DIM * Vec2{tile.tile_coord.x, tile.tile_coord.y} - WORLD_CENTER;
            float distance_to_core = utils::dist(center, Vec2{0, 0});

            float surface_size = TILE_DIM *
                                 std::count_if(begin(tile.neighbours), end(tile.neighbours), [this](WaterId neighbour_id)
                                               { return neighbour_id == NULL_WATER_ID; });
            Vec2 surface_force = (tile.neighbours[0] == NULL_WATER_ID) * Vec2{-1.f, 0.f} +
                                 (tile.neighbours[1] == NULL_WATER_ID) * Vec2{0.f, -1.f} +
                                 (tile.neighbours[2] == NULL_WATER_ID) * Vec2{+1.f, 0.f} +
                                 (tile.neighbours[3] == NULL_WATER_ID) * Vec2{0.f, +1.f};
            if (surface_size > 0)
            {
                surface_force /= utils::norm(surface_force);
            }
            Vec2 force = -(MG * center / (distance_to_core));
            Vec2 momentum_change = right_influx * right_vel * dt * (TILE_DIM) +
                                   up_influx * up_vel * dt * (TILE_DIM) +
                                   left_influx * left_vel * dt * (TILE_DIM) +
                                   down_influx * down_vel * dt * (TILE_DIM) -
                                   ((right_outflux + up_outflux + left_outflux + down_outflux) * tile.vel) * dt * TILE_DIM +
                                   tile.value * (TILE_DIM * TILE_DIM) * force * dt +
                                   surface_size * m_surface_tension * surface_force * tile.value;

            float mass_change =
                (right_influx + left_influx + up_influx + down_influx) * dt * (TILE_DIM) -
                (right_outflux + left_outflux + up_outflux + down_outflux) * dt * (TILE_DIM);
            float old_value = tile.value;
            tile.momentum_change = momentum_change;
            tile.value_change = mass_change / (TILE_DIM * TILE_DIM);
            if (g_map.tileAt(tile.tile_coord).type != TileType::None)
            {
                tile.value = 0;
                tile.vel = 0;
            }

            TileCoord tile_coord = tile.tile_coord;
            std::array<TileCoord, 4> neighbour_coords = {
                TileCoord{tile_coord.x + 1, tile_coord.y},
                TileCoord{tile_coord.x, tile_coord.y + 1},
                TileCoord{tile_coord.x - 1, tile_coord.y},
                TileCoord{tile_coord.x, tile_coord.y - 1},
            };
        }
        //! force boundary conditions
        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }
            if (
                tile.neighbours[0] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[0]).tile_coord).type != TileType::None)
            {
                tile.vel.x = std::min(tile.vel.x, 0.f);
            }
            if (
                tile.neighbours[1] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[1]).tile_coord).type != TileType::None)
            {
                tile.vel.y = std::min(tile.vel.y, 0.f);
            }
            if (
                tile.neighbours[2] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[2]).tile_coord).type != TileType::None)
            {
                tile.vel.x = std::max(tile.vel.x, 0.f);
            }
            if (
                tile.neighbours[3] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[3]).tile_coord).type != TileType::None)
            {
                tile.vel.y = std::max(tile.vel.y, 0.f);
            }
        }

        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }

            //! check if we should remove the tile because neighbours are NULL or empty
            int neighbours_value =
                std::accumulate(begin(tile.neighbours), end(tile.neighbours), 0, [this](int prev_value, WaterId neighbour_id)
                                { return prev_value + m_water_tiles.at(neighbour_id).value; });
            if (tile.is_surface && tile.value <= 0 && neighbours_value <= 0)
            {
                to_remove.push_back(id);
                continue;
            }

            TileCoord tile_coord = tile.tile_coord;
            std::array<TileCoord, 4> neighbour_coords = {
                TileCoord{tile_coord.x + 1, tile_coord.y},
                TileCoord{tile_coord.x, tile_coord.y + 1},
                TileCoord{tile_coord.x - 1, tile_coord.y},
                TileCoord{tile_coord.x, tile_coord.y - 1},
            };
            float new_value = tile.value + tile.value_change;

            //! apply boundary conditions
            float right_value = m_water_tiles.at(tile.neighbours[0]).value;
            Vec2 right_vel = m_water_tiles.at(tile.neighbours[0]).vel;
            Vec2 right_influx = right_value * right_vel;
            float up_value = m_water_tiles.at(tile.neighbours[1]).value;
            Vec2 up_vel = m_water_tiles.at(tile.neighbours[1]).vel;
            Vec2 up_influx = up_value * up_vel;
            float left_value = m_water_tiles.at(tile.neighbours[2]).value;
            Vec2 left_vel = m_water_tiles.at(tile.neighbours[2]).vel;
            Vec2 left_influx = left_value * left_vel;
            float down_value = m_water_tiles.at(tile.neighbours[3]).value;
            Vec2 down_vel = m_water_tiles.at(tile.neighbours[3]).vel;
            Vec2 down_influx = down_value * down_vel;
            auto old_value = tile.value;
            if (tile.value > m_min_water_value)
            {
                tile.vel += (tile.momentum_change / (tile.value * TILE_DIM * TILE_DIM));
            }
            else
            {
                tile.vel = {0.f};
            }

            if (!tile.is_surface)
            {
                tile.momentum_change = {0.f};
                tile.value_change = 0;
                // tile.value = std::clamp(tile.value, 0.f, m_max_water_value);
                // continue;
            }

            tile.value = new_value;

            if (new_value < m_min_water_value && tile.is_surface)
            {
                //! cell evaporated
                tile.value = 0;
                float rest = new_value - m_min_water_value;
                int new_surfaces_count =
                    std::count_if(begin(tile.neighbours), end(tile.neighbours), [&](WaterId id)
                                  { return id != NULL_WATER_ID && !m_water_tiles.at(id).is_surface; });
                for (int i = 0; i < 4; ++i)
                {
                    WaterId neighbour_id = tile.neighbours[i];
                    if (neighbour_id != NULL_WATER_ID)
                    {
                        WaterTile &neighbour_tile = m_water_tiles.at(neighbour_id);
                        if (!neighbour_tile.is_surface)
                        {
                            neighbour_tile.is_surface = true;
                            neighbour_tile.value += rest / new_surfaces_count;
                            std::max(neighbour_tile.value, 0.f);
                        }
                    }
                }
                to_remove.push_back(id);
            }
            else if (new_value > m_overflow_threshold && tile.is_surface)
            {
                //! cell filled
                //! distribute the rest to new neighbours
                tile.value = m_max_water_value;
                float rest = new_value - m_overflow_threshold;
                tile.is_surface = false;
                int new_surfaces_count =
                    std::count_if(begin(tile.neighbours), end(tile.neighbours), [&](WaterId id)
                                  { return id == NULL_WATER_ID || m_water_tiles.at(id).is_surface; });
                for (int i = 0; i < 4; ++i)
                {
                    if (tile.neighbours[i] == NULL_WATER_ID)
                    {
                        to_add.emplace_back(neighbour_coords[i], true, rest / new_surfaces_count);
                    }
                    else
                    {
                        m_water_tiles.at(tile.neighbours[i]).value += rest / new_surfaces_count;
                        std::min(m_water_tiles.at(tile.neighbours[i]).value, m_max_water_value);
                    }
                }
            }
            // tile.value = std::clamp(tile.value, 0.f, m_max_water_value);
            tile.value = std::max(tile.value, 0.f);

            tile.momentum_change = {0.f};
            tile.value_change = 0;
        }

        //! force boundary conditions
        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            WaterTile &tile = m_water_tiles.at(id);
            if (!tile.is_active)
            {
                continue;
            }
            if (
                tile.neighbours[0] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[0]).tile_coord).type != TileType::None)
            {
                tile.vel.x = std::min(tile.vel.x, 0.f);
            }
            if (
                tile.neighbours[1] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[1]).tile_coord).type != TileType::None)
            {
                tile.vel.y = std::min(tile.vel.y, 0.f);
            }
            if (
                tile.neighbours[2] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[2]).tile_coord).type != TileType::None)
            {
                tile.vel.x = std::max(tile.vel.x, 0.f);
            }
            if (
                tile.neighbours[3] == NULL_WATER_ID ||
                g_map.tileAt(m_water_tiles.at(tile.neighbours[3]).tile_coord).type != TileType::None)
            {
                tile.vel.y = std::max(tile.vel.y, 0.f);
            }
        }

        for (WaterId id : to_remove)
        {
            removeWaterTile(id);
        }
        WaterId new_id = NULL_WATER_ID;
        for (auto [coord, is_surface, value] : to_add)
        {
            new_id = addWaterTile(coord, is_surface, value);
        }
        if (new_id != NULL_WATER_ID)
        {
            fixSurface(new_id);
        }
        to_remove.clear();
        to_add.clear();
    }
    void insertWaterTileToFreelist(WaterId id)
    {
        m_water_tiles.at(id).neighbours[0] = m_watertile_freelist;
        m_watertile_freelist = id;
        m_water_tiles.at(id).is_active = false;
    }
    WaterId takeWaterTileFromFreelist()
    {
        WaterId new_id = m_watertile_freelist;
        if (m_watertile_freelist == NULL_WATER_ID)
        {
            m_max_watertiles++;
            new_id = m_max_watertiles;
        }
        m_watertile_freelist = m_water_tiles.at(m_watertile_freelist).neighbours[0];
        m_water_tiles.at(new_id).neighbours.fill(NULL_WATER_ID);
        m_water_tiles.at(new_id).is_active = true;
        return new_id;
    }

    WaterId addWaterTile(TileCoord tile_coord, bool is_surface = false, float value = 1.f)
    {
        if (g_map.tileAt(tile_coord).type != TileType::None)
        {
            return NULL_WATER_ID;
        }

        auto it =
            std::find_if(begin(m_water_tiles), end(m_water_tiles), [tile_coord](const WaterTile &tile)
                         { return tile.tile_coord == tile_coord; });
        WaterId id = it - begin(m_water_tiles);
        if (id == m_water_tiles.size())
        {
            //! this tile is not yet active
            id = takeWaterTileFromFreelist();
        }
        std::array<TileCoord, 4> neighbour_coords = {
            TileCoord{tile_coord.x + 1, tile_coord.y},
            TileCoord{tile_coord.x, tile_coord.y + 1},
            TileCoord{tile_coord.x - 1, tile_coord.y},
            TileCoord{tile_coord.x, tile_coord.y - 1},
        };

        WaterTile &tile = m_water_tiles.at(id);
        tile.value = value;
        tile.tile_coord = tile_coord;
        tile.is_surface = is_surface;
        tile.is_active = true;
        for (int i = 0; i < 4; ++i)
        {
            it =
                std::find_if(begin(m_water_tiles), end(m_water_tiles), [tile_coord = neighbour_coords[i]](const WaterTile &tile)
                             { return tile.tile_coord == tile_coord; });

            if (it == end(m_water_tiles))
            {
                tile.neighbours[i] = NULL_WATER_ID;
            }
            else
            {
                WaterId neighbour_id = it - begin(m_water_tiles);
                int opposite_i = (i + 2) % neighbour_coords.size();
                it->neighbours[opposite_i] = id;
                tile.neighbours[i] = neighbour_id;
            }
        }

        return id;
    };

    void removeWaterTile(WaterId id)
    {
        WaterTile &tile = m_water_tiles.at(id);
        for (int i = 0; i < tile.neighbours.size(); ++i)
        {
            WaterId neighbour = tile.neighbours[i];
            if (neighbour != NULL_WATER_ID)
            {
                int opposite_i = (i + 2) % tile.neighbours.size();
                m_water_tiles.at(neighbour).neighbours[opposite_i] = NULL_WATER_ID;
                m_water_tiles.at(neighbour).is_surface = true;
            }
        }

        insertWaterTileToFreelist(id);
    }

    void fixSurface(WaterId id)
    {
        struct Node
        {
            WaterId id;
            TileCoord coord;
        };
        std::deque<Node> to_visit;
        to_visit.push_back(Node{id, m_water_tiles.at(id).tile_coord});

        std::unordered_set<WaterId> visited;

        while (!to_visit.empty())
        {
            auto [curr_id, tile_coord] = to_visit.front();
            to_visit.pop_front();

            if (visited.contains(curr_id))
            {
                continue;
            }
            visited.insert(curr_id);

            WaterTile &curr = m_water_tiles.at(curr_id);
            std::array<TileCoord, 4> neighbour_coords = {
                TileCoord{tile_coord.x + 1, tile_coord.y},
                TileCoord{tile_coord.x, tile_coord.y + 1},
                TileCoord{tile_coord.x - 1, tile_coord.y},
                TileCoord{tile_coord.x, tile_coord.y - 1},
            };

            if (curr.value > 0)
            {
                for (int i = 0; i < curr.neighbours.size(); ++i)
                {
                    if (curr.neighbours[i] == NULL_WATER_ID)
                    {
                        curr.is_surface = true;
                    }
                    else
                    {
                        to_visit.push_back({curr.neighbours[i], neighbour_coords[i]});
                    }
                }
            }
        }
    }

    struct WaterParticle
    {
        alignas(8) utils::Vector2f pos;
        utils::Vector2f vel = {0.f};
        utils::Vector2f acc = {0.f};
        utils::Vector2f acc_new = {0.f};
        float size;
    };
    std::size_t m_particles_count = 0;
    inline static constexpr int MAX_PARTICLE_COUNT = 1 << 16;
    std::array<WaterParticle, MAX_PARTICLE_COUNT> m_water_particles;
    bool m_cpu_particle_update = false;
    float m_water_attraction = 0.0000000001;
    float m_water_repulsion = 0.0000000005;
    float m_force_smooth_distance = TILE_DIM * 0.1;
    float m_repulsion_force = 0.00005;

    void clearWaterParticles();
    void addWaterParticles(Vec2 pos, float size, int count);

    float m_water_slow = 0.5;
    float m_max_particle_vel = TILE_DIM;
    float m_max_particle_acc = TILE_DIM / 10.f;
    int m_particles_insert_count = 16;
    float m_particles_insert_size = TILE_DIM * 5.f;
    float m_render_particle_size_factor = 1.2f;

    float m_radius_perturbation = 0.01;
    float m_radius_size_factor = 2.f;
    float m_radius_time_factor = 1.f;
    float m_threshold_value = 0.5;
    float m_threshold_perturbation = 0.1;
    float m_threshold_size_factor = 1.f;
    float m_threshold_time_factor = 1.f;
    float m_water_range = 2.f;

    std::unique_ptr<Renderer> m_water_canvas;
    std::unique_ptr<FrameBuffer> m_water_buffer;
    std::unique_ptr<Shader> m_water_shader;
    ScreenSprite m_screen_sprite;

    ShaderProgram m_distribute_on_grid_shader;
    ShaderProgram m_simulate_particles_shader;
    ShaderProgram m_draw_particles_shader;

    bool m_player_in_water = false;

    float particlesGravityEnergy()
    {
        float energy = 0.f;

        Vec2 gravity_center = {0.f, 0.f};
        for (auto p_it = begin(m_water_particles); p_it != begin(m_water_particles) + m_particles_count; p_it++)
        {
            float r = utils::dist(p_it->pos, gravity_center);
            energy += r * m_mass_gravity;
        }

        return energy;
    }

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

    struct SuicideEnemy
    {
        enum State
        {
            IDLE,
            CHASING,
            SUICIDING,
            CHARGING,
        };
        State state = IDLE;
    };
    utils::ArrayList<SuicideEnemy, int, 100> m_suicide_enemies;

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

    struct LinkCoords
    {
        float distance = TILE_DIM * 0.1f;

        Vec2 pos;
        Vec2 vel;
    };

    float m_tentacle_freq = 2.f;
    float m_tentacle_damp = 0.5f;
    float m_tentacle_r_factor  = 0.f;
    std::vector<LinkCoords> m_tentacle;
    void animateTentacle(const Entity &parent, std::vector<LinkCoords> &links, Vec2 target_foot_pos, Vec2 target_foot_vel, float dt);
    void drawTentacle(const std::vector<LinkCoords> &links, Renderer &canvas);
};
