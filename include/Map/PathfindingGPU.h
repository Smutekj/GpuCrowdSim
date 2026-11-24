#pragma once

#include <cstdint>

#include "Utils/Vector2.h"

#include "Settings.h"
#include "Camera3D.h"
#include "Chunk.h"

class Renderer;
class GlBuffer;

DESCRIBED_ENUM(
    PathfindingShaderId,
    uint8_t,
    SetTargetTheta,
    InitBfsGrid,
    StepBfs,
    StepBfsThetaRelax,
    StepBfsThetaResolve,
    ConstructField,
    ConstructPath,
    DrawPath,
    WriteCommand,
    DrawFlowfield,
    Count);

struct FlowfieldTargetGPU
{
    TileCoord tile_coord;
    uint32_t value1;
    uint32_t value2;
};
namespace pathfinding
{
    void init();
    void onMapSizeChanged(utils::Vector2u map_size);
    void deinit();

    void reset();
    void update();

    void draw(Renderer &window, const glm::mat4 &view_mat, uint32_t flowfield_id);

    void recompileShaders();

    GlBuffer &getPathfindingGridBuffer();
    GlBuffer &getPathfindingGridDimensionUniform();

    void clearFlowfieldTargets(uint32_t flowfield_id);
    void insertFlowfieldTarget(TileCoord target_coord, uint32_t flowfield_id);
    void eraseFlowfieldTarget(TileCoord target_coord, uint32_t flowfield_id);

    void constructPath(Vec2 start, uint32_t flowfield_id);
} // namespace pathfinding