#pragma once

#include <cmath>

#include <Utils/Vector2.h>
#include <Renderer.h>
#include <Text.h>

#include "Assets.h"
#include "Chunk.h"

using HexTileCoord = utils::Vector2i;

inline const float sqrt3 = std::sqrt(3.0f);
inline HexTileCoord hexCox(utils::Vector2f pos)
{
    pos /= TILE_DIM;
    float t = sqrt3 * pos.y + 1;       // scaled y, plus phase
    float temp1 = floor(t + pos.x);    // (y+x) diagonal, this calc needs floor
    float temp2 = (t - pos.x);         // (y-x) diagonal, no floor needed
    float temp3 = (2 * pos.x + 1);     // scaled horizontal, no floor needed, needs +1 to get correct phase
    float qf = (temp1 + temp3) / 3.0f; // pseudo x with fraction
    float rf = (temp1 + temp2) / 3.0f; // pseudo y with fractiion
    return HexTileCoord{floor(qf), floor(rf)};
}

inline utils::Vector2f worldFromHex(HexTileCoord hex)
{
    return TILE_DIM * Vec2{
                          sqrt3 * hex.x + sqrt3 * 0.5f * hex.y,
                          1.5f * hex.y};
}

// struct HexChunk
// {
//     std::array<Tile, CHUNK_SIZE * CHUNK_SIZE> tiles;

//     ChunkCoord coords;

//     ChunkState state = ChunkState::Unloaded;

//     ChunkId left;
//     ChunkId right;
//     ChunkId top;
//     ChunkId bot;

//     utils::Vector2f center() const
//     {
//         return {(coords.x + 0.5f) * CHUNK_DIM - WORLD_CENTER.x,
//                 (coords.y + 0.5f) * CHUNK_DIM - WORLD_CENTER.y};
//     }
//     utils::Vector2f lowerLeft() const
//     {
//         return {(coords.x) * CHUNK_DIM - WORLD_CENTER.x,
//                 (coords.y) * CHUNK_DIM - WORLD_CENTER.y};
//     }

//     bool isIn(const utils::Vector2f &query) const
//     {
//         utils::Vector2f ll = lowerLeft();
//         return query.x >= ll.x && query.x <= ll.x + CHUNK_DIM &&
//                query.y >= ll.y && query.y <= ll.y + CHUNK_DIM;
//     }
//     bool intersetcts(const Rectf &query) const
//     {
//         utils::Vector2f ll = lowerLeft();
//         Rectf chunk_bounds = {ll.x, ll.y, CHUNK_DIM, CHUNK_DIM};
//         return chunk_bounds.intersects(query);
//     }
// };

inline void drawHexagon(Renderer &canvas, utils::Vector2f center, Color color, float cell_size)
{
    std::vector<Vertex> tri_verts(6 * 3);
    for (std::size_t tri_id = 0; tri_id < 6; ++tri_id)
    {
        Vec2 p1 = center;
        Vec2 p2 = center + cell_size * utils::rotate(Vec2{1, 0}, utils::radians(-30 + 60 * (int)tri_id));
        Vec2 p3 = center + cell_size * utils::rotate(Vec2{1, 0}, utils::radians(+30 + 60 * (int)tri_id));

        tri_verts[tri_id * 3 + 0] = Vertex{.pos = p1, .color = color, .tex_coord = p1};
        tri_verts[tri_id * 3 + 1] = Vertex{.pos = p2, .color = color, .tex_coord = p2};
        tri_verts[tri_id * 3 + 2] = Vertex{.pos = p3, .color = color, .tex_coord = p3};
    }
    canvas.drawVertices(tri_verts);
    // for (std::size_t tri_id = 0; tri_id < 6; ++tri_id)
    // {
    //     Vec2 p1 = center + cell_size * utils::rotate(Vec2{1, 0}, utils::radians(-30 + 60 * (int)tri_id));
    //     Vec2 p2 = center + cell_size * utils::rotate(Vec2{1, 0}, utils::radians(+30 + 60 * (int)tri_id));

    //     canvas.drawLineBatched(p1, p2, cell_size/20.f, Color{0, 0, 0, 1});
    // }
}

// int leftCoord(int height)
// {
//     return -(height - 1) / 2;
// }

// using TileCoord = utils::Vector2i;

// TileCoord cellCoordAt(const utils::Vector2f &pos)
// {
//     utils::Vector2f hex = cart2Hex(pos);
//     float x = hex.x;
//     float z = hex.y;
//     float y = -x - z;

//     float rx = std::round(x);
//     float ry = std::round(y);
//     float rz = std::round(z);

//     float xDiff = std::abs(rx - x);
//     float yDiff = std::abs(ry - y);
//     float zDiff = std::abs(rz - z);

//     if (xDiff > yDiff && xDiff > zDiff)
//     {
//         rx = -ry - rz;
//     }
//     else if (yDiff > zDiff)
//     {
//         ry = -rx - rz;
//     }
//     else
//     {
//         rz = -rx - ry;
//     }

//     return {rx, rz};
// }

// CellId cellIdAt(const utils::Vector2f &pos)
// {
//     TileCoord cell_coords = cellCoordAt(pos);

//     int ix = leftCoord(cell_coords.y);

//     if (cell_coords.y < 0 || cell_coords.x - ix < 0)
//     {
//         return INVALID_CELL_ID;
//     }
//     return cell_coords.y * m_size.x + cell_coords.x - ix;
// }

// utils::Vector2f cart2Hex(const utils::Vector2f &cartesian_pos) const
// {
//     return {std::sqrt(3.f) / 3.f * cartesian_pos.x / m_cell_size - 1.f / 3.f * cartesian_pos.y / m_cell_size,
//             2.f / 3.f * cartesian_pos.y / m_cell_size};
// }

// int leftCoord(int height) const
// {
//     return -(height + 1) / 2;
// }

// void setType(CellId id, CellType type)
// {
//     if (!isIn(id))
//     {
//         return;
//     }
//     m_cells[id] = type;
// }

// void setColor(CellId id, ColorId c)
// {
//     if (!isIn(id))
//     {
//         return;
//     }
//     m_colors[id] = c;
// }

// std::array<TileCoord, 6> getNeighbours(TileCoord coords) const
// {
//     return {
//         CellCoord{coords.x + 1, coords.y},
//         {coords.x + 0, coords.y + 1},
//         {coords.x - 1, coords.y + 1},
//         {coords.x - 1, coords.y},
//         {coords.x + 0, coords.y - 1},
//         {coords.x + 1, coords.y - 1}};
// }

// std::array<TileCoord, 6> getNeighbours(CellId id) const
// {
//     size_t y_coord = id / m_size.x;
//     TileCoord coords = {id % m_size.x + leftCoord(y_coord), y_coord};
//     return getNeighbours(coords);
// }

// TileCoord id2Coord(CellId id) const
// {
//     size_t y_coord = id / m_size.x;
//     return {id % m_size.x + leftCoord(y_coord), y_coord};
// }
// CellId coord2Id(TileCoord coord) const
// {
//     return coord.y * m_size.x + coord.x - leftCoord(coord.y);
// }
