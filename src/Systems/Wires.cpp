#include "Wires.h"

#include "Assets.h"

namespace wires
{
    bool m_changing_wire = false;
    float m_changing_wire_time = 0.f;
    float m_changing_wire_debounce_time = 0.2f;

    static std::array<Sprite, (int)(WireNodeType::Count)> m_node_sprites;
    static std::vector<WireNode> m_nodes;
    static NodeId m_node_freelist_head = NULL_NODE;

    static void insertNodeIntoFreelist(NodeId id);
    static NodeId takeNodeFromFreelist();

    uint32_t WireNode::neighboursCount() const
    {
        return std::count_if(begin(neighbours), end(neighbours), [](NodeId id)
                             { return id != NULL_NODE; });
    };
    uint8_t WireNode::getNeighbourState() const
    {
        return (1 << 3 * (neighbours[3] != NULL_NODE)) |
               (1 << 2 * (neighbours[2] != NULL_NODE)) |
               (1 << 1 * (neighbours[1] != NULL_NODE)) |
               (1 << 0 * (neighbours[0] != NULL_NODE));
    }

    WireNodeType WireNode::getType() const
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
                return WireNodeType::I;
            }
            return WireNodeType::L;
        }
        return (WireNodeType)neighbour_count;
    }
    Vec2 WireNode::getScale() const
    {
        bool right = neighbours[0] != NULL_NODE;
        bool up = neighbours[1] != NULL_NODE;
        bool left = neighbours[2] != NULL_NODE;
        bool down = neighbours[3] != NULL_NODE;

        constexpr float pi = std::numbers::pi_v<float>;
        Vec2 scale = Vec2{1.f};
        switch (getType())
        {
        case WireNodeType::L:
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
    float WireNode::getRotation() const
    {
        bool right = neighbours[0] != NULL_NODE;
        bool up = neighbours[1] != NULL_NODE;
        bool left = neighbours[2] != NULL_NODE;
        bool down = neighbours[3] != NULL_NODE;

        constexpr float pi = std::numbers::pi_v<float>;
        float rotation = 0.f;
        switch (getType())
        {
        case WireNodeType::X:
        {
            rotation = 0.f;
            break;
        }
        case WireNodeType::T:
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
        case WireNodeType::I:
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
        case WireNodeType::L:
        {
            assert(right + up + down + left == 2);
            rotation = 0.f;
            break;
        }
        case WireNodeType::End:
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

    void init(Assets &assets)
    {
        m_node_sprites = {
            assets.atlases.getSprite("XPart"),
            assets.atlases.getSprite("EndPart"),
            assets.atlases.getSprite("IPart"),
            assets.atlases.getSprite("TPart"),
            assets.atlases.getSprite("XPart"),
            assets.atlases.getSprite("LPart"),
        };
    }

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

    static NodeId takeNodeFromFreelist()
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

    std::vector<WireNode> &getNodes()
    {
        return m_nodes;
    }

} // namespace wires