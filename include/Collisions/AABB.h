#pragma once

#include <Utils/Vector2.h>

#include <limits>
#include <cmath>
#include <vector>

struct AABB
{
public:
  AABB() = default;
  AABB(utils::Vector2f r_min, utils::Vector2f r_max);
  AABB(utils::Vector2f r_min, float width, float height);

  AABB &inflate(float scale);

  utils::Vector2f getCenter() const;
  utils::Vector2f getSize() const;
  float getVolume() const;

  bool isIn(const utils::Vector2f &r) const;
  bool isInsideOf(const AABB &other) const;

public:
  utils::Vector2f r_min = {0, 0};
  utils::Vector2f r_max = {0, 0};
};

inline AABB makeUnion(const AABB &r1, const AABB &r2)
{
  AABB r12;
  r12.r_min.x = std::min(r1.r_min.x, r2.r_min.x);
  r12.r_min.y = std::min(r1.r_min.y, r2.r_min.y);

  r12.r_max.x = std::max(r1.r_max.x, r2.r_max.x);
  r12.r_max.y = std::max(r1.r_max.y, r2.r_max.y);
  return r12;
}

// bool inline intersects(const AABB &r1, const AABB &r2)
// {
//   bool intersects_x = r1.r_min.x <= r2.r_max.x && r1.r_max.x >= r2.r_min.x;
//   bool intersects_y = r1.r_min.y <= r2.r_max.y && r1.r_max.y >= r2.r_min.y;
//   return intersects_x && intersects_y;
// }

inline bool intersects(const AABB& r1, const AABB& r2) {
    bool intersect_x =
        std::min(r1.r_max.x, r2.r_max.x) > std::max(r1.r_min.x, r2.r_min.x);
    bool intersect_y =
        std::min(r1.r_max.y, r2.r_max.y) > std::max(r1.r_min.y, r2.r_min.y);
    return intersect_x && intersect_y;
}


struct Projection1D
{
  float min = std::numeric_limits<float>::max();
  float max = -std::numeric_limits<float>::max();
};

bool inline overlap1D(const Projection1D &p1, const Projection1D &p2)
{
  return p1.min <= p2.max && p2.min <= p1.max;
}

float inline calcOverlap(const Projection1D &p1, const Projection1D &p2)
{
  assert(overlap1D(p1, p2));
  return std::min(p1.max, p2.max) - std::max(p1.min, p2.min);
}

Projection1D inline projectOnAxis(utils::Vector2f t, const std::vector<utils::Vector2f> &points)
{
  Projection1D projection;
  for (auto &point : points)
  {
    auto proj = utils::dot(t, point);
    projection.min = std::min(projection.min, proj);
    projection.max = std::max(projection.max, proj);
  }
  return projection;
}
