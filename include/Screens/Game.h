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

    EntityId createPlayer();
    EntityId createShield(EntityId parent, float duration);
    EntityId createMagnetTower(GameObjectSpec spec);
    EntityId createBullet(GameObjectSpec spec, ResolverType type, EntityId parent = ROOT_ENTITY);
    EntityId shootPlasmaBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootRedPlasmaBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootLaserRay(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId shootFireBall(GameObjectSpec spec, uint8_t team_id, EntityId parent = ROOT_ENTITY);
    EntityId createRocket(GameObjectSpec spec, ResolverType type, EntityId parent = ROOT_ENTITY);
    EntityId createEnemy(GameObjectSpec spec, EnemyType type, EntityId parent = ROOT_ENTITY);
    EntityId createPickableItem(GameObjectSpec spec, ItemId item_id);
    EntityId createStorage(TileCoord tile_coord, int rows, int cols);
    EntityId createExplosionEffect(Vec2 pos, float radius, float part_size, float duration, std::size_t max_count);
    EntityId createTower(Vec2 pos, BuildingType type);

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
        TentaclesSystem,
        LightSourceSystem,
        TimedEventSystem>
        m_systems;

    collisions::CollisionSystem m_collision_system;

    EnemySystem m_enemy_system;
    friend EnemySystem;

    std::deque<utils::Vector2f> m_path;

    bool m_testing_raycast_speed = false;
    bool m_player_turns_with_mouse = false;
    bool m_player_holds_left = false;
    
    AbilityId m_selected_player_ability = AbilityId::BluePlasmaBall;

    bool m_render_lights = true;
    Color m_light_mask_color = {0.1, 0.1, 0.1, 0.1};

    float turn_responsivity_factor = 1.5f;
    float turn_speed_factor = 8.5f;

    float m_mining_time = 1.0;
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

    int m_particles_insert_count = 256;
    float m_particles_insert_size = TILE_DIM * 10.f;
    float m_particles_size = TILE_DIM/2.f;
    bool m_simulate_water = true ;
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
};
