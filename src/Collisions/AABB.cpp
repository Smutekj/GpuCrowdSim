#include "AABB.h"

AABB::AABB(utils::Vector2f r_min, utils::Vector2f r_max)
    : r_min(r_min),
      r_max(r_max)
{
}

AABB::AABB(utils::Vector2f r_min, float width, float height)
    : r_min(r_min),
      r_max({r_min.x + width, r_min.y + height})
{
}

AABB &AABB::inflate(float scale)
{
  auto dr = (r_max - r_min);
  auto new_dr = dr * scale;
  auto overlap_dr = (new_dr - dr) / 2.f;
  r_min = r_min - overlap_dr;
  r_max = r_max + overlap_dr;
  return *this;
}

utils::Vector2f AABB::getCenter() const
{
  return (r_min + r_max) / 2.f;
}

utils::Vector2f AABB::getSize() const
{
  return (r_max - r_min);
}

bool AABB::isIn(const utils::Vector2f &r) const
{
  return r.x <= r_max.x && r.x > r_min.x && r.y <= r_max.y && r.y > r_min.y;
}
bool AABB::isInsideOf(const AABB &other) const
{
  return other.r_min.x <= r_min.x && other.r_min.y <= r_min.y && other.r_max.x >= r_max.x && other.r_max.y >= r_max.y;
}

float AABB::getVolume() const
{
  return (r_max.x - r_min.x) * (r_max.y - r_min.y);
}