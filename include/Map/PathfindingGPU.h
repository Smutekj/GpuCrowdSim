#pragma once

#include <cstdint>

#include "Utils/Vector2.h"

#include "Settings.h"
#include "Camera3D.h"

class Renderer;
class GlBuffer;

DESCRIBED_ENUM(
    PathfindingShaderId,
    uint8_t,
    BiasWithAgents,
    FinalizeFlowfield,
    SetTarget,
    SetTargetTheta,
    SetTargetThetaUnits,
    InitBfsGrid,
    StepBfs,
    StepBfsThetaRelax,
    StepBfsThetaResolve,
    ConstructField,
    WriteCommand,
    DrawFlowfield,
    Count);

namespace pathfinding
{
    void init(uint32_t map_width, uint32_t map_height);
    void reset();

    void update(Vec2 target_pos);

    void draw(Renderer &window, const glm::mat4 &view_mat);

    void recompileShaders();

    GlBuffer &getPathfindingGridBuffer();
    GlBuffer &getPathfindingGridDimensionUniform();
} // namespace pathfinding