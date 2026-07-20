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
#include "LifetimeSystem.h"
#include "Animation.h"
#include "MotionSystem.h"
#include "MapRenderer.h"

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

    EntityId createShield(EntityId parent, float duration);
    EntityId createMagnetTower(GameObjectSpec spec);
    EntityId createEnemy(GameObjectSpec spec);
    EntityId createBullet(GameObjectSpec spec);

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
    std::unique_ptr<PostBox<ChangeGameStateEvent>> m_game_state_listener;
    std::unique_ptr<PostBox<MessageEvent>> m_message_listener;

    double m_dt = 0.;
    double m_time = 0.;

    GameWorld m_world;
    Scheduler m_scheduler;

    float m_time_slow_factor = 1.f;
    Stats m_stats;

    PlayerShip m_player;
    std::vector<Tile> m_tiles;

    bool m_building = false;
    bool m_mining = true;
    bool m_player_holds_left_shift = false;
    TileCoord m_mined_tile_coord;
    TileType m_mined_tile = TileType::None;
    double m_mine_start_time = 0.f;

    std::tuple<
        SpriteSystem,
        TargetSystem,
        MotionSystem,
        ParentOffsetSystem,
        LifetimeSystem,
        AnimationSystem,
        NavigationSystem,
        TimedEventSystem>
        m_systems;

    collisions::CollisionSystem m_collision_system;

    std::vector<EntityId> m_enemy_ids;

    std::deque<utils::Vector2f> m_path;

    bool m_render_lights = true;
    bool m_testing_raycast_speed = false;
    bool m_player_turns_with_mouse = false;
    bool m_player_holds_left = false;

    DevUI m_dev_ui;

    std::vector<render::LightSource> m_lights;

    float absorptivity = 40000.f;
    float player_light_radius = TILE_DIM * 2.f;
    float light_cutoff = 0.1f;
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
};
