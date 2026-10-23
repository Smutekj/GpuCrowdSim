#include "MapCollisions.h"

static Vec2 min(const Vec2 &v1, const Vec2 &v2)
{
    return {std::min(v1.x, v2.x), std::min(v1.y, v2.y)};
}
static Vec2 max(const Vec2 &v1, const Vec2 &v2)
{
    return {std::max(v1.x, v2.x), std::max(v1.y, v2.y)};
}
static Vec2 abs(const Vec2 &v1)
{
    return {std::abs(v1.x), std::abs(v1.y)};
}

static float sdRoundedBox(Vec2 p, Vec2 size, float corner_radius)
{
    Vec2 q = abs(p) - size + Vec2{corner_radius};
    return std::min(std::max(q.x, q.y), 0.0f) + utils::norm(max(q, Vec2{0.0f})) - corner_radius;
}

struct SDFData
{
    float sdf;
    Vec2 gradient;
};
static SDFData sdgRoundedBox(Vec2 p, Vec2 b, float radius)
{
    Vec2 w = abs(p) - b + Vec2{radius};
    Vec2 s = Vec2(p.x < 0.0f ? -1 : 1, p.y < 0.0f ? -1 : 1);
    float g = std::max(w.x, w.y);
    Vec2 q = max(w, Vec2{0.0f});
    float l = norm(q);
    Vec2 side_gradient = (w.x > w.y) ? Vec2{s.x, 0} : Vec2{0, s.y};
    return {
        .sdf = (g > 0.0) ? l - radius : g - radius,
        .gradient = (g > 0.0f) ? Vec2{q.x * s.x, q.y * s.y} / l : side_gradient};
};

void collideWithMap(Map &map,
                    utils::Vector2f &pos,
                    utils::Vector2f &vel,
                    utils::Vector2f size,
                    std::function<void(TileCoord, Tile &)> on_collision)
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
            if (tile.type == TileType::None || tile.type == TileType::Building)
            {
                continue;
            }

            Vec2 tile_center = centerPos(tile_coord);

            auto [sdf, normal] = sdgRoundedBox(pos - tile_center, Vec2{TILE_DIM / 2.f}, TILE_DIM / 8.f);
            float vel_in_normal = utils::dot(vel, normal);
            if (sdf < size.x / 2.f)
            {
                //! overlap
                if (vel_in_normal < 0.f)
                {
                    //! going into tile
                    vel -= vel_in_normal * normal;
                }
                pos += (size.x / 2.f - sdf) * normal;
            }
            if (sdf < 1.5 * size.x / 2.f)
            {
                vel += 3 * (1.5 * size.x / 2.f - sdf) * normal * std::abs(vel_in_normal);
            }
            // float dx = tile_center.x - pos.x;
            // float overlap_x = (TILE_DIM + size.x) * 0.5f - std::abs(dx);

            // float dy = tile_center.y - pos.y;
            // float overlap_y = (TILE_DIM + size.y) * 0.5f - std::abs(dy);

            // if (overlap_x <= 0 || overlap_y <= 0)
            // {
            //     continue;
            // }

            // if (overlap_x < overlap_y)
            // {
            //     pos.x += 0.1f * (dx > 0 ? -overlap_x : overlap_x);
            //     if (vel.x * dx > 0.f)
            //     {
            //         vel.x = 0;
            //     }
            // }
            // else
            // {
            //     pos.y += 0.1f * (dy > 0 ? -overlap_y : overlap_y);
            //     if (vel.y * dy > 0.f)
            //     {
            //         vel.y = 0;
            //     }
            // }
            on_collision(tile_coord, tile);
        }
    }

    if (std::isnan(vel.x) || std::isnan(vel.y))
    {
        vel = {0.f};
    }
}
