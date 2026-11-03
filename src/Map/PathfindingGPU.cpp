#include "PathfindingGPU.h"

#include <nvtx3/nvtx3.hpp>

#include <Utils/Logging.h>

#include "Buffer.h"
#include "Renderer.h"
#include "Shader.h"
#include "ViewMatrix.h"

#include "MapRenderer.h"
#include "serializers.h"
#include "EnemySystemGPU.h"
#include "../Resources/Shaders/pathfinding/commonBindings.h"
#include "../Resources/Shaders/map/commonBindings.h"
#include "../Resources/Shaders/enemies/commonBindings.h"

namespace pathfinding
{

    struct ComputeDispatchIndirectCommand
    {
        uint32_t num_groups_x;
        uint32_t num_groups_y;
        uint32_t num_groups_z;
    };

    constexpr uint32_t FRONTIER_COMMAND_DISPATCH_ID = 0;
    constexpr uint32_t PATH_COMMAND_DISPATCH_ID = 1;

    inline static constexpr uint32_t ZERO = 0u;
    inline static constexpr uint32_t ONE = 1u;

    static uint32_t s_flowfield_targets_count = 0;
    static std::array<FlowfieldTargetGPU, 64> s_flowfield_targets;

    static GlBuffer s_frontier_in_ssbo;
    static GlBuffer s_frontier_out_ssbo;
    static GlBuffer s_bfs_grid_ssbo;
    static GlBuffer s_pathfinding_grid_ssbo;
    static GlBuffer s_command_buffer_ssbo;
    static Vec2 s_start;
    static GlBuffer s_path_ssbo;

    static GlBuffer s_grid_ubo;
    static GlBuffer s_flowfield_targets_ubo;

    static GLuint s_particles_vao;
    static GLuint s_particles_vbo;

    struct GridDimensions
    {
        alignas(8) Vec2 lower_left;
        uint32_t size;
        float dim;
    };

    static Vec2i s_map_size;

    static ShaderProgramHolder s_shaders = ShaderProgramHolder(
        {std::filesystem::path{RESOURCES_DIR} / "Shaders/",
         std::filesystem::path{RESOURCES_DIR} / "Shaders/enemies/"});

    struct BfsGridCellGPU
    {
        uint32_t g_value;
        uint32_t prev;
        uint32_t blocked;
    };

    struct PathfindingCellGpu
    {
        alignas(8) Vec2 dir;
        uint32_t prev;
        float bias;
    };

    static void initVertexArray();
    static void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/pathfinding/"};

        std::array<std::vector<ShaderRepresentation>, (int)PathfindingShaderId::Count> pipelines;
        pipelines[(int)PathfindingShaderId::BiasWithAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"biasBfsGridWithAgents.comp"}},
        };
        pipelines[(int)PathfindingShaderId::InitBfsGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"initBfsGrid.comp"}},
        };
        pipelines[(int)PathfindingShaderId::SetTarget] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"setTarget.comp"}},
        };
        pipelines[(int)PathfindingShaderId::SetTargetTheta] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"setTargetTheta2.comp"}},
        };
        pipelines[(int)PathfindingShaderId::SetTargetThetaUnits] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"setTargetThetaUnits.comp"}},
        };
        pipelines[(int)PathfindingShaderId::StepBfs] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"bfsFrontierStep.comp"}},
        };
        pipelines[(int)PathfindingShaderId::StepBfsThetaRelax] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"bfsFrontierStepThetaRelax.comp"}},
        };
        pipelines[(int)PathfindingShaderId::StepBfsThetaResolve] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"bfsFrontierStepThetaResolve.comp"}},
        };
        pipelines[(int)PathfindingShaderId::ConstructField] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"finalizeFlowfield.comp"}},
        };
        pipelines[(int)PathfindingShaderId::FinalizeFlowfield] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"finalizeFlowfield2.comp"}},
        };
        pipelines[(int)PathfindingShaderId::WriteCommand] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"writeCommand.comp"}},
        };
        pipelines[(int)PathfindingShaderId::DrawFlowfield] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"drawGridCell.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"drawGridCell.frag"}},
        };
        pipelines[(int)PathfindingShaderId::ConstructPath] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"constructFlowfieldPath.comp"}},
        };
        pipelines[(int)PathfindingShaderId::DrawPath] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"drawFlowfieldPath.comp"}},
        };

        int i = 0;
        for (auto &pipeline : pipelines)
        {
            for (ShaderRepresentation &item : pipeline)
            {
                //! prepend absolute path
                if (std::holds_alternative<std::filesystem::path>(item.code))
                {
                    auto path = std::get<std::filesystem::path>(item.code);
                    if (!std::filesystem::exists(path))
                    {
                        throw std::runtime_error{"Path: " + (path).string() + " does not exist!"};
                    }
                }
            }
            s_shaders.insertShader(enumToString((PathfindingShaderId)(i)), pipeline);
            i++;
        }
    }

    void init(uint32_t map_width, uint32_t map_height)
    {
        glCheckError();
        loadShaders();
        initVertexArray();

        s_map_size = {map_width, map_height};

        std::size_t pathfinding_grid_size_bytes = (std::size_t)(map_width * map_height) * sizeof(PathfindingCellGpu);
        s_pathfinding_grid_ssbo.initialize(GlBufferType::SSBO, pathfinding_grid_size_bytes);
        std::size_t bfs_grid_size_bytes = (std::size_t)(map_width * map_height) * sizeof(BfsGridCellGPU);
        s_bfs_grid_ssbo.initialize(GlBufferType::SSBO, bfs_grid_size_bytes);
        // std::size_t frontier_size_bytes = 4 + (std::size_t)(map_width * map_height) * sizeof(uint32_t);
        std::size_t frontier_size_bytes = 16 + (std::size_t)(map_width * map_height) * 8 * sizeof(uint32_t);
        s_frontier_in_ssbo.initialize(GlBufferType::SSBO, frontier_size_bytes);
        s_frontier_out_ssbo.initialize(GlBufferType::SSBO, frontier_size_bytes);
        s_command_buffer_ssbo.initialize(GlBufferType::SSBO, 2 * sizeof(ComputeDispatchIndirectCommand));
        s_path_ssbo.initialize(GlBufferType::SSBO, 16 + 4 * WORLD_SIZE * sizeof(Vec2));

        s_grid_ubo.initialize(GlBufferType::UBO, sizeof(GridDimensions));
        s_flowfield_targets_ubo.initialize(GlBufferType::UBO, 16 + 64 * sizeof(FlowfieldTargetGPU));

        ComputeDispatchIndirectCommand default_command;
        default_command.num_groups_x = 0;
        default_command.num_groups_y = 1;
        default_command.num_groups_z = 1;
        s_command_buffer_ssbo.setData(sizeof(default_command),
                                      &default_command,
                                      sizeof(ComputeDispatchIndirectCommand) * PATH_COMMAND_DISPATCH_ID);

        //! set grid dimensions data
        Vec2 grid_lower_left = {0.f};
        GridDimensions grid_dims = {
            .lower_left = grid_lower_left,
            .size = (uint32_t)s_map_size.x,
            .dim = TILE_DIM,
        };
        s_grid_ubo.bind(GlBufferType::UBO, BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_grid_ubo.setData(sizeof(GridDimensions), &grid_dims, 0);

        uint32_t dispatch_local_size[3] = {s_map_size.x / 16u, s_map_size.y / 16u, 0u};
        agents::s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        agents::s_indirect_dispatch_update_command_buffer.setData(
            sizeof(dispatch_local_size),
            dispatch_local_size,
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID);
        glCheckError();
    }

    void reset()
    {
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT);

        glCheckError();
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, agents::s_indirect_dispatch_update_command_buffer.getHandle());

        nvtx3::push_range("Init Bfs Grid");
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        s_frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        s_shaders.getShader(PathfindingShaderId::InitBfsGrid).use();
        glDispatchComputeIndirect(12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        //! we run Set Target only when InitBfsGrid was run
        glCopyNamedBufferSubData(
            agents::s_indirect_dispatch_update_command_buffer.getHandle(),
            agents::s_indirect_dispatch_update_command_buffer.getHandle(),
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8,
            12 * TOWERS_COMMAND_DISPATCH_BUFFER_ID + 8,
            4);

        //! copy the alive_in count into command dispatch buffer
        glCopyNamedBufferSubData(
            agents::s_towers_alive_in_ssbo.getHandle(),
            agents::s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            12 * TOWERS_COMMAND_DISPATCH_BUFFER_ID,
            4);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);

        //! set Target by zeroing the g_value at the target cells and adding them to the frontier queue
        agents::s_agents_array_ssbo.bind(0);
        agents::s_towers_alive_in_ssbo.bind(1);
        s_frontier_in_ssbo.bind(2);
        s_shaders.getShader(PathfindingShaderId::SetTargetTheta).use();
        // glDispatchComputeIndirect(12 * TOWERS_COMMAND_DISPATCH_BUFFER_ID);
        s_flowfield_targets_ubo.bind(FLOWFIELD_TARGETS_UNIFORM_BINDING);
        s_flowfield_targets_ubo.setData(4, &s_flowfield_targets_count, 0);
        s_flowfield_targets_ubo.setData(sizeof(s_flowfield_targets), s_flowfield_targets.data(), 16);
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        //! reset the z-value of the command buffer to 0
        agents::s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        agents::s_indirect_dispatch_update_command_buffer.setData(
            4,
            &ZERO,
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8);
        constexpr uint32_t ONE = 1u;
        agents::s_indirect_dispatch_update_command_buffer.setData(
            4,
            &ONE,
            12 * TOWERS_COMMAND_DISPATCH_BUFFER_ID + 8);

        glCheckError();
    }

    void update(Vec2 target)
    {
        NVTX3_FUNC_RANGE();
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Pathfinding"), "Pathfinding");
        reset();

        nvtx3::push_range("Pathfinding");
        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);

        s_frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
        s_frontier_out_ssbo.bind(FRONTIER_OUT_BUFFER_BINDING);

        s_command_buffer_ssbo.bind(GlBufferType::SSBO, BFS_COMMAND_DISPATCH_BUFFER_BINDING);
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_command_buffer_ssbo.getHandle());
        nvtx3::push_range("Iterate Bfs");
        for (uint32_t gen = 0; gen < 5; ++gen)
        {
            s_frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
            s_frontier_out_ssbo.bind(FRONTIER_OUT_BUFFER_BINDING);

            s_shaders.getShader(PathfindingShaderId::WriteCommand).use();
            glDispatchCompute(1, 1, 1);
            glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BUFFER);

            // s_shaders.getShader(PathfindingShaderId::StepBfs).use();
            // glDispatchComputeIndirect(0);
            // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            // glCheckError();

            s_shaders.getShader(PathfindingShaderId::StepBfsThetaRelax).use();
            glDispatchComputeIndirect(0);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();

            s_shaders.getShader(PathfindingShaderId::StepBfsThetaResolve).use();
            glDispatchComputeIndirect(0);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();

            // glCheckError();
            swapBuffers(s_frontier_in_ssbo, s_frontier_out_ssbo);
        }
        nvtx3::pop_range();

        nvtx3::push_range("Construct Flowfield");
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        s_shaders.getShader(PathfindingShaderId::ConstructField).use();
        glDispatchCompute(s_map_size.x / 16, s_map_size.y / 16, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();

        // glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, agents::s_indirect_dispatch_update_command_buffer.getHandle());
        // agents::s_alive_in_ssbo.bind(20);
        // agents::s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        // s_shaders.getShader(PathfindingShaderId::BiasWithAgents).use();
        // glDispatchComputeIndirect(12 * AGENTS_COMMAND_DISPATCH_BUFFER_ID);
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        // glCheckError();
        // nvtx3::pop_range();

        // s_shaders.getShader(PathfindingShaderId::FinalizeFlowfield).use();
        // glDispatchCompute(s_map_size.x * s_map_size.y, 1, 1);
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        // glCheckError();
        // nvtx3::pop_range();

        if (utils::dist(s_start, Vec2{0.f}) > 0.00001)
        {
            s_shaders.getShader(PathfindingShaderId::ConstructPath).setUniform("u_start_pos", s_start);
            s_shaders.getShader(PathfindingShaderId::ConstructPath).use();
            s_bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
            s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
            s_path_ssbo.bind(5);
            glDispatchCompute(1, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        }

        glCopyNamedBufferSubData(s_path_ssbo.getHandle(),
                                 s_command_buffer_ssbo.getHandle(),
                                 0,
                                 sizeof(ComputeDispatchIndirectCommand) * PATH_COMMAND_DISPATCH_ID,
                                 4);
        agents::s_draw_shape_instances_buffer.bind(0);
        s_path_ssbo.bind(1);
        s_shaders.getShader(PathfindingShaderId::DrawPath).use();
        glDispatchComputeIndirect(sizeof(ComputeDispatchIndirectCommand) * PATH_COMMAND_DISPATCH_ID);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        s_bfs_grid_ssbo.unbind();
        s_frontier_in_ssbo.unbind();
        s_frontier_out_ssbo.unbind();
        s_grid_ubo.unbind();
        s_command_buffer_ssbo.unbind();
        s_pathfinding_grid_ssbo.unbind();
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);

        nvtx3::pop_range();

        glPopDebugGroup();
    }

    void draw(Renderer &window, const glm::mat4 &view_mat)
    {
        window.getTarget().bind();

        ShaderProgram &water_particle_shader = s_shaders.getShader(PathfindingShaderId::DrawFlowfield);
        water_particle_shader.setUniform("u_view_projection", view_mat);
        water_particle_shader.use();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        s_bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        glBindVertexArray(s_particles_vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, s_map_size.x * s_map_size.y);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);
        glBindVertexArray(0);
        s_bfs_grid_ssbo.unbind();
        s_grid_ubo.unbind();
        s_pathfinding_grid_ssbo.unbind();
    }

    static void initVertexArray()
    {
        //! initialize VBO/VAOs
        glCreateBuffers(1, &s_particles_vbo);
        glCreateVertexArrays(1, &s_particles_vao);
        static constexpr float VERTEX_RECT[6 * 4] = {
            -1, -1, 0, 0,
            -1, +1, 0, 1,
            +1, -1, 1, 0,
            +1, +1, 1, 1,
            +1, -1, 1, 0,
            -1, +1, 0, 1};

        VAOId layout;
        layout.vertex_attirbutes = {
            makeAttribute(utils::Vector2f{}),
            makeAttribute(utils::Vector2f{})};
        layout.vertex_size = 2 * 4 + 2 * 4; //! 2 floats for pos, 2 float for tex

        glBindVertexArray(s_particles_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_particles_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     sizeof(VERTEX_RECT),
                     VERTEX_RECT,
                     GL_STATIC_DRAW);
        glCheckError();
        std::size_t offset = 0;
        std::size_t attrib_id = 0;
        for (auto attrib : layout.vertex_attirbutes)
        {
            glEnableVertexAttribArray(attrib_id);

            glVertexAttribPointer(attrib_id,
                                  attrib.count,
                                  attrib.type_id,
                                  attrib.is_normalized,
                                  layout.vertex_size, (void *)(offset));
            glCheckError();

            glVertexAttribDivisor(attrib_id, 0);
            attrib_id++;
            offset += attrib.size;
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    GlBuffer &getPathfindingGridBuffer()
    {
        return s_pathfinding_grid_ssbo;
    }

    GlBuffer &getPathfindingGridDimensionUniform()
    {
        return s_grid_ubo;
    }

    void recompileShaders()
    {
        s_shaders.refresh();
    }

    void insertFlowfieldTarget(TileCoord target_coord)
    {
        if (s_flowfield_targets_count >= s_flowfield_targets.size())
        {
            LOGW("Too many flowfield targets!");
            return;
        }
        s_flowfield_targets[s_flowfield_targets_count].tile_coord = target_coord;
        s_flowfield_targets_count++;

        agents::s_indirect_dispatch_update_command_buffer.setData(
            4,
            &ONE,
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8);
    }

    void eraseFlowfieldTarget(TileCoord erased_coord)
    {
        std::span targets = {begin(s_flowfield_targets), begin(s_flowfield_targets) + s_flowfield_targets_count};
        auto it = std::find_if(begin(targets), end(targets), [=](auto &target)
                               { return target.tile_coord == erased_coord; });
        if (it == end(targets))
        {
            //! coord does not exist in targets
            return;
        }

        //! swap and pop deletion
        std::size_t pos = it - begin(targets);
        targets[pos] = targets[s_flowfield_targets_count - 1];
        s_flowfield_targets_count--;

        agents::s_indirect_dispatch_update_command_buffer.setData(
            4,
            &ONE,
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8);
    }

    void constructPath(Vec2 start)
    {
        s_start = start;
    }

}