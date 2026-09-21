#pragma once

#include <cstdint>

#include "Utils/Vector2.h"

#include "Settings.h"

class Renderer;

DESCRIBED_ENUM(
    PathfindingShaderId,
    uint8_t,
    InitBfsGrid,
    StepBfs,
    ConstructField,
    WriteCommand,
    DrawFlowfield,
    Count);

namespace pathfinding
{
    void init(uint32_t map_width, uint32_t map_height);

    void update(float dt, Vec2 target_pos);

    void draw(Renderer &window);
} // namespace pathfinding