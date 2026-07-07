#include "MapRenderer.h"

#include <IncludesGl.h>
#include <Renderer.h>

#include "Assets.h"

struct TileAttributes
{
    int id;
};

void renderMap(const Map &map, Rectf bounds, Renderer &canvas, Assets& assets)
{
    for (const MapChunk &chunk : map.chunks)
    {
        if (chunk.state != ChunkState::Loaded ||
            !chunk.intersetcts(bounds))
        {
            continue;
        }

        utils::Vector2f ll = chunk.lowerLeft();
        Sprite tile_sprite = assets.atlases.getSprite("Meteor");
        tile_sprite.setScale(TILE_SIZE / 2.f, TILE_SIZE / 2.f);
        for (int iy = 0; iy < CHUNK_SIZE; ++iy)
        {
            for (int ix = 0; ix < CHUNK_SIZE; ++ix)
            {
                tile_sprite.setPosition(ll + Vec2{(ix + 0.5f) * TILE_SIZE, (iy + 0.5f) * TILE_SIZE});
                tile_sprite.m_color.a = chunk.tiles[ix + iy * CHUNK_SIZE].type == TileType::Rock ? 255 : 0;
                canvas.drawSprite(tile_sprite);
            }
        }
    }
}