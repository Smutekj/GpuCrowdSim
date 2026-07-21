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

    using WaterId = uint32_t;

    float water_dt = 1.f;

    static inline constexpr WaterId NULL_WATER_ID = 0u;
    struct WaterTile
    {
        int value = 0;
        utils::Vector2f vel = {0.f};

        TileCoord tile_coord;

        std::array<WaterId, 4> neighbours = {
            NULL_WATER_ID,
            NULL_WATER_ID,
            NULL_WATER_ID,
            NULL_WATER_ID,
        };
    };

    std::vector<WaterId> m_water_blobs;
    std::array<WaterTile, 10000> m_water_tiles;
    WaterId m_watertile_freelist = NULL_WATER_ID;
    WaterId m_max_watertiles = 0;

    std::vector<WaterId> to_remove;
    std::vector<TileCoord> to_add;
    void updateWater(float dt)
    {
        assert(m_water_tiles.at(NULL_WATER_ID).value == 0);

        for (WaterId id = 1; id <= m_max_watertiles; ++id)
        {
            WaterTile &tile = m_water_tiles.at(id);

            //! check if we should remove the tile because neighbours are NULL or empty
            int neighbours_value =
                std::accumulate(begin(tile.neighbours), end(tile.neighbours), 0, [this](int prev_value, WaterId neighbour_id)
                                { return prev_value + m_water_tiles.at(neighbour_id).value; });
            if (tile.value == 0 && neighbours_value == 0)
            {
                to_remove.push_back(id);
                continue;
            }

            int value_right = m_water_tiles.at(tile.neighbours[0]).value;

            //! update fluxes
            const float MG = 1.f;
            Vec2 center = TILE_DIM * Vec2{tile.tile_coord.x, tile.tile_coord.y} - WORLD_CENTER;
            float distance_to_core = utils::dist(center, Vec2{0, 0});
            Vec2 flux_change = -3.f * tile.vel - (MG * center / (distance_to_core * distance_to_core * distance_to_core));
            if (tile.value != 0)
            {
                tile.vel += dt * (flux_change / tile.value);
            }

            int right_value = m_water_tiles.at(tile.neighbours[0]).value;
            Vec2 right_flux = right_value * m_water_tiles.at(tile.neighbours[0]).vel;
            int up_value = m_water_tiles.at(tile.neighbours[1]).value;
            Vec2 up_flux = up_value * m_water_tiles.at(tile.neighbours[1]).vel;
            int left_value = m_water_tiles.at(tile.neighbours[2]).value;
            Vec2 left_flux = left_value * m_water_tiles.at(tile.neighbours[2]).vel;
            int down_value = m_water_tiles.at(tile.neighbours[3]).value;
            Vec2 down_flux = down_value * m_water_tiles.at(tile.neighbours[3]).vel;

            if (
                tile.neighbours[0] != NULL_WATER_ID &&
                g_map.tileAt(m_water_tiles.at(tile.neighbours[0]).tile_coord).type != TileType::None)
            {
                right_flux = 0.f;
                tile.vel.x = std::min(tile.vel.x, 0.f);
            }
            if (
                tile.neighbours[1] != NULL_WATER_ID &&
                g_map.tileAt(m_water_tiles.at(tile.neighbours[1]).tile_coord).type != TileType::None)
            {
                up_flux = 0.f;
                tile.vel.y = std::min(tile.vel.y, 0.f);
            }
            if (
                tile.neighbours[2] != NULL_WATER_ID &&
                g_map.tileAt(m_water_tiles.at(tile.neighbours[2]).tile_coord).type != TileType::None)
            {
                left_flux = 0.f;
                tile.vel.x = std::max(tile.vel.x, 0.f);
            }
            if (
                tile.neighbours[3] != NULL_WATER_ID &&
                g_map.tileAt(m_water_tiles.at(tile.neighbours[3]).tile_coord).type != TileType::None)
            {
                down_flux = 0.f;
                tile.vel.y = std::max(tile.vel.y, 0.f);
            }
            float value_change =
                right_value * std::max(-right_flux.x, 0.f) +
                left_value * std::max(left_flux.x, 0.f) +
                up_value * std::max(-up_flux.y, 0.f) +
                down_value * std::max(down_flux.y, 0.f) -
                tile.value * std::abs(tile.vel.x) -
                tile.value * std::abs(tile.vel.y);
            int old_value = tile.value;
            tile.value += (int)(value_change * dt);
            tile.value = std::clamp(0, 8, tile.value);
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
            if (old_value == 0 && tile.value > 0)
            {
                for (int i = 0; i < 4; ++i)
                {
                    WaterId neighbour_id = tile.neighbours[i];
                    if (neighbour_id == NULL_WATER_ID)
                    {
                        to_add.push_back(neighbour_coords[i]);
                    }
                }
            }
        }

        for (WaterId id : to_remove)
        {
            removeWaterTile(id);
        }
        for (TileCoord coord : to_add)
        {
            addWaterTile(coord, 0);
        }
        to_remove.clear();
        to_add.clear();
    }
    void insertWaterTileToFreelist(WaterId id)
    {
        m_water_tiles.at(id).neighbours[0] = m_watertile_freelist;
        m_watertile_freelist = id;
    }
    WaterId takeWaterTileFromFreelist()
    {
        if (m_watertile_freelist == NULL_WATER_ID)
        {
            m_max_watertiles++;
            return m_max_watertiles;
        }
        WaterId new_id = m_watertile_freelist;
        m_watertile_freelist = m_water_tiles.at(m_watertile_freelist).neighbours[0];
        m_water_tiles.at(new_id).neighbours.fill(NULL_WATER_ID);
        return new_id;
    }
    WaterId addWaterTile(TileCoord tile_coord, int value)
    {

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
                        addWaterTile(neighbour_coords[i], 0);
                    }
                    else
                    {
                        to_visit.push_back({curr.neighbours[i], neighbour_coords[i]});
                    }
                }
            }
        }
    }
};
