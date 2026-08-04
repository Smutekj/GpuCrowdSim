#include "MapCollisions.h"

void collideWithMap(Map &map,
                    utils::Vector2f &pos,
                    utils::Vector2f &vel,
                    utils::Vector2f size,
                    std::function<void(Tile &)> on_collision)
{
    Vec2 ll = pos - size / 2.f;
    Vec2 ur = pos + size / 2.f;

    TileCoord min_coord = tileCoordAt(ll);
    TileCoord max_coord = tileCoordAt(ur);
    for (auto iy = min_coord.y; iy <= max_coord.y; ++iy)
    {
        for (auto ix = min_coord.x; ix <= max_coord.x; ++ix)
        {
            TileCoord tile_coord = TileCoord{ix, iy};
            Tile &tile = g_map.tileAt(tile_coord);
            if (tile.type == TileType::None)
            {
                continue;
            }

            Vec2 tile_center = centerPos(tile_coord);

            float dx = tile_center.x - pos.x;
            float overlap_x = (TILE_DIM + size.x) * 0.5f - std::abs(dx);

            float dy = tile_center.y - pos.y;
            float overlap_y = (TILE_DIM + size.y) * 0.5f - std::abs(dy);

            if (overlap_x <= 0 || overlap_y <= 0)
            {
                continue;
            }

            if (overlap_x < overlap_y)
            {
                pos.x += 0.1f * (dx > 0 ? -overlap_x : overlap_x);
                if (vel.x * dx > 0.f)
                {
                    vel.x = 0;
                }
            }
            else
            {
                pos.y += 0.1f * (dy > 0 ? -overlap_y : overlap_y);
                if (vel.y * dy > 0.f)
                {
                    vel.y = 0;
                }
            }
            on_collision(tile);

        }
    }

    assert(!std::isnan(vel.x) && !std::isnan(vel.y));
}
