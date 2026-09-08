#pragma once

#include <array>
#include <vector>
#include <cstdint>
#include <limits>

#include "Sprite.h"

#include "Chunk.h"

struct Assets;
namespace wires
{
    using NodeId = uint32_t;
    using EdgeId = uint32_t;
    constexpr inline static NodeId NULL_NODE = std::numeric_limits<NodeId>::max();

    enum class WireNodeType
    {
        Free = 0,
        End,
        I,
        T,
        X,
        L,
        Count
    };

    struct WireNode
    {
        std::array<NodeId, 4> neighbours = {
            NULL_NODE,
            NULL_NODE,
            NULL_NODE,
            NULL_NODE,
        };

        uint32_t neighboursCount() const;
        uint8_t getNeighbourState() const;
        WireNodeType getType() const;
        Vec2 getScale() const;
        float getRotation() const;

        bool active = false;
        int power = 1000;
        TileCoord tile_coord;
    };

    void init(Assets &assets);

    Sprite getNodeSprite(WireNode &node);
    void drawNode(WireNode node);

    void eraseWireNode(NodeId node_id);
    NodeId insertWireNode(TileCoord tile_coord);

    NodeId findNodeAt(TileCoord tile_coord);

    std::vector<WireNode> &getNodes();

    extern bool m_changing_wire;
    extern float m_changing_wire_time;
    extern float m_changing_wire_debounce_time;
}