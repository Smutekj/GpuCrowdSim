#include "PathfindingGPU.h"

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
    constexpr uint32_t SET_TARGETS_COMMAND_DISPATCH_ID = MAX_FLOWFIELDS_COUNT;
    constexpr uint32_t PATH_COMMAND_DISPATCH_ID = MAX_FLOWFIELDS_COUNT + 1;

    inline static constexpr uint32_t ZERO = 0u;
    inline static constexpr uint32_t ONE = 1u;

    static std::array<uint32_t, MAX_FLOWFIELDS_COUNT> s_flowfield_targets_count; //! zero by default
    static std::array<std::array<FlowfieldTargetGPU, MAX_FLOWFIELD_TARGETS_COUNT>, MAX_FLOWFIELDS_COUNT> s_flowfield_targets;

    struct PathfindingTaskBuffers
    {
        GlBuffer frontier_in_ssbo;
        GlBuffer frontier_out_ssbo;
        GlBuffer bfs_grid_ssbo;
        GlBuffer flowfield_targets_ubo;
    };
    static std::array<PathfindingTaskBuffers, MAX_FLOWFIELDS_COUNT> s_buffers;
    static std::array<PathfindingTaskBuffers, MAX_FLOWFIELDS_COUNT> s_local_buffers;
    static GlBuffer s_pathfinding_grid_ssbo;
    static bool s_initialized = false;

    static GlBuffer s_command_buffer_ssbo;
    static GlBuffer s_path_ssbo;

    static GlBuffer s_grid_ubo;
    static GlBuffer s_flowfield_targets_ubo;

    static GLuint s_particles_vao;
    static GLuint s_particles_vbo;

    struct GridDimensions
    {
        alignas(16) utils::Vector2u grid_size;
        utils::Vector2u lower_left;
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

    struct FrontierEntryGPU
    {
        uint32_t grid_id;
        uint32_t parents_g_value;
        uint32_t g_value;
        uint32_t parent_ids[4];
        uint32_t parent_g_values[4];
        uint32_t g_values[4];
    };

    struct PathfindingCellGpu
    {
        alignas(8) Vec2 dir[MAX_FLOWFIELDS_COUNT];
        uint32_t is_goal[MAX_FLOWFIELDS_COUNT];
    };

    static void initVertexArray();
    static void updateGridSize(utils::Vector2u grid_size, utils::Vector2u grid_lower_left);

    static void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/pathfinding/"};

        std::array<std::vector<ShaderRepresentation>, (int)PathfindingShaderId::Count> pipelines;
        pipelines[(int)PathfindingShaderId::InitBfsGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"initBfsGrid.comp"}},
        };
        pipelines[(int)PathfindingShaderId::SetTargetTheta] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"setTargetTheta2.comp"}},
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

    void updateGridSize(utils::Vector2u grid_size, utils::Vector2u grid_lower_left)
    {
        //! set grid dimensions data
        GridDimensions grid_dims = {
            .grid_size = grid_size,
            .lower_left = grid_lower_left,
            .dim = TILE_DIM,
        };
        s_grid_ubo.bind(GlBufferType::UBO, BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_grid_ubo.setData(sizeof(GridDimensions), &grid_dims, 0);
        glCheckError();

        glCheckError();
    }

    void onMapSizeChanged(utils::Vector2u map_size)
    {
        s_map_size = map_size;
        updateGridSize(map_size, {0, 0});
        
        // reset command buffer so that it doesn't run (by setting z-value to 0)
        uint32_t dispatch_local_size[3] = {(s_map_size.x + 15u) / 16u, (s_map_size.y + 15u) / 16u, 0u};
        agents::s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        agents::s_indirect_dispatch_update_command_buffer.setData(sizeof(dispatch_local_size),
                                                                  dispatch_local_size,
                                                                  12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID);
    }

    void init()
    {
        if (s_initialized)
        {
            return;
        }
        glCheckError();
        loadShaders();
        initVertexArray();

        constexpr uint32_t MAX_MAP_TILES_COUNT = WORLD_SIZE * WORLD_SIZE;
        std::size_t pathfinding_grid_size_bytes = (std::size_t)(MAX_MAP_TILES_COUNT) * sizeof(PathfindingCellGpu);
        s_pathfinding_grid_ssbo.initialize(GlBufferType::SSBO, pathfinding_grid_size_bytes);

        std::size_t bfs_grid_size_bytes = (std::size_t)(MAX_MAP_TILES_COUNT) * sizeof(BfsGridCellGPU);
        std::size_t frontier_capacity = (std::size_t)(MAX_MAP_TILES_COUNT);
        std::size_t frontier_size_bytes = 16 + frontier_capacity * sizeof(FrontierEntryGPU);
        for (auto &buffers : s_buffers)
        {
            buffers.bfs_grid_ssbo.initialize(GlBufferType::SSBO, bfs_grid_size_bytes);
            buffers.frontier_in_ssbo.initialize(GlBufferType::SSBO, frontier_size_bytes);
            buffers.frontier_out_ssbo.initialize(GlBufferType::SSBO, frontier_size_bytes);
            buffers.flowfield_targets_ubo.initialize(GlBufferType::UBO, 16 + MAX_FLOWFIELD_TARGETS_COUNT * sizeof(FlowfieldTargetGPU));
        }
        constexpr std::size_t LOCAL_BFS_GRID_SIZE = 32 * 32;
        std::size_t local_bfs_grid_size_bytes = (LOCAL_BFS_GRID_SIZE) * sizeof(BfsGridCellGPU);
        std::size_t local_frontier_capacity = (std::size_t)(LOCAL_BFS_GRID_SIZE);
        std::size_t local_frontier_size_bytes = 16 + local_frontier_capacity * sizeof(FrontierEntryGPU);
        for (auto &buffers : s_local_buffers)
        {
            buffers.bfs_grid_ssbo.initialize(GlBufferType::SSBO, local_bfs_grid_size_bytes);
            buffers.frontier_in_ssbo.initialize(GlBufferType::SSBO, local_frontier_size_bytes);
            buffers.frontier_out_ssbo.initialize(GlBufferType::SSBO, local_frontier_size_bytes);
            buffers.flowfield_targets_ubo.initialize(GlBufferType::UBO, 16 + MAX_FLOWFIELD_TARGETS_COUNT * sizeof(FlowfieldTargetGPU));
        }

        s_grid_ubo.initialize(GlBufferType::UBO, sizeof(GridDimensions));
        s_flowfield_targets_ubo.initialize(GlBufferType::UBO, 16 + 64 * sizeof(FlowfieldTargetGPU));
        s_path_ssbo.initialize(GlBufferType::SSBO, 16 + 4 * WORLD_SIZE * sizeof(Vec2));

        uint32_t command_buffer_size = (sizeof(ComputeDispatchIndirectCommand)) * (MAX_FLOWFIELDS_COUNT + 2);
        s_command_buffer_ssbo.initialize(GlBufferType::SSBO, command_buffer_size);
        ComputeDispatchIndirectCommand default_command = {0, 1, 1};
        s_command_buffer_ssbo.setData(sizeof(default_command),
                                      &default_command,
                                      sizeof(ComputeDispatchIndirectCommand) * PATH_COMMAND_DISPATCH_ID);
        s_command_buffer_ssbo.setData(sizeof(default_command),
                                      &default_command,
                                      sizeof(ComputeDispatchIndirectCommand) * SET_TARGETS_COMMAND_DISPATCH_ID);

        glCheckError();
        s_initialized = true;
    }

    void deinit()
    {
        s_pathfinding_grid_ssbo.release();
        s_command_buffer_ssbo.release();
        s_path_ssbo.release();
        s_grid_ubo.release();
        s_flowfield_targets_ubo.release();
        for (auto &buffers : s_buffers)
        {
            buffers.frontier_in_ssbo.release();
            buffers.frontier_out_ssbo.release();
            buffers.bfs_grid_ssbo.release();
            buffers.flowfield_targets_ubo.release();
        }
        if (s_particles_vbo != 0)
        {
            glDeleteBuffers(1, &s_particles_vbo);
            s_particles_vbo = 0;
        }
        if (s_particles_vao != 0)
        {
            glDeleteVertexArrays(1, &s_particles_vao);
            s_particles_vao = 0;
        }
        s_flowfield_targets_count.fill(0);
        s_map_size = {};
        s_initialized = false;
    }

    static void reset(uint32_t flowfield_id)
    {
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT);

        glCheckError();
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, agents::s_indirect_dispatch_update_command_buffer.getHandle());

        GlBuffer &bfs_grid_ssbo = s_buffers.at(flowfield_id).bfs_grid_ssbo;
        GlBuffer &frontier_in_ssbo = s_buffers.at(flowfield_id).frontier_in_ssbo;

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
        s_shaders.getShader(PathfindingShaderId::InitBfsGrid).setUniform("u_flowfield_id", flowfield_id);
        s_shaders.getShader(PathfindingShaderId::InitBfsGrid).use();
        glDispatchComputeIndirect(12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        //! we run Set Target only when InitBfsGrid was run
        glCopyNamedBufferSubData(
            agents::s_indirect_dispatch_update_command_buffer.getHandle(),
            s_command_buffer_ssbo.getHandle(),
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8,
            12 * SET_TARGETS_COMMAND_DISPATCH_ID + 8,
            4);
        s_command_buffer_ssbo.setData(sizeof(uint32_t),
                                      &s_flowfield_targets_count.at(flowfield_id),
                                      sizeof(ComputeDispatchIndirectCommand) * SET_TARGETS_COMMAND_DISPATCH_ID);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);

        //! set Target by zeroing the g_value at the target cells and adding them to the frontier queue
        uint32_t targets_count = s_flowfield_targets_count.at(flowfield_id);
        const auto &targets = s_flowfield_targets.at(flowfield_id);
        GlBuffer &flowfield_targets_ubo = s_buffers.at(flowfield_id).flowfield_targets_ubo;
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        frontier_in_ssbo.bind(2);
        flowfield_targets_ubo.bind(FLOWFIELD_TARGETS_UNIFORM_BINDING);
        flowfield_targets_ubo.setData(4, &targets_count, 0);
        flowfield_targets_ubo.setData(sizeof(targets), targets.data(), 16);
        s_shaders.getShader(PathfindingShaderId::SetTargetTheta).setUniform("u_flowfield_id", flowfield_id);
        s_shaders.getShader(PathfindingShaderId::SetTargetTheta).use();
        // glDispatchComputeIndirect(SET_TARGETS_COMMAND_DISPATCH_ID * sizeof(ComputeDispatchIndirectCommand));
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glCheckError();
    }

    void reset()
    {
        for (uint32_t flowfield_id = 0; flowfield_id < s_buffers.size(); ++flowfield_id)
        {
            reset(flowfield_id);
        }
        agents::s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        agents::s_indirect_dispatch_update_command_buffer.setData(
            4,
            &ZERO,
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8);
    }

    static std::array<uint32_t, MAX_FLOWFIELDS_COUNT> s_frontier_iterations_count = {
        5, 1, 1};
    void update()
    {
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Pathfinding"), "Pathfinding");
        updateGridSize(s_map_size, utils::Vector2u{0, 0});
        reset();

        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);

        for (uint32_t flowfield_id = 0; flowfield_id < s_buffers.size(); ++flowfield_id)
        {
            s_command_buffer_ssbo.bind(GlBufferType::SSBO, BFS_COMMAND_DISPATCH_BUFFER_BINDING);
            glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_command_buffer_ssbo.getHandle());
            for (uint32_t gen = 0; gen < s_frontier_iterations_count[flowfield_id]; ++gen)
            {
                s_buffers.at(flowfield_id).frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
                s_buffers.at(flowfield_id).frontier_out_ssbo.bind(FRONTIER_OUT_BUFFER_BINDING);
                s_buffers.at(flowfield_id).bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);

                s_shaders.getShader(PathfindingShaderId::WriteCommand).setUniform("u_flowfield_id", flowfield_id);
                s_shaders.getShader(PathfindingShaderId::WriteCommand).use();
                glDispatchCompute(1, 1, 1);
                glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);

                s_shaders.getShader(PathfindingShaderId::StepBfsThetaRelax).use();
                glDispatchComputeIndirect(flowfield_id * sizeof(ComputeDispatchIndirectCommand));
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
                glCheckError();

                s_shaders.getShader(PathfindingShaderId::StepBfsThetaResolve).use();
                glDispatchComputeIndirect(flowfield_id * sizeof(ComputeDispatchIndirectCommand));
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
                glCheckError();

                swapBuffers(s_buffers.at(flowfield_id).frontier_in_ssbo,
                            s_buffers.at(flowfield_id).frontier_out_ssbo);
            }

            s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
            s_buffers.at(flowfield_id).bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
            s_shaders.getShader(PathfindingShaderId::ConstructField).setUniform("u_flowfield_id", flowfield_id);
            s_shaders.getShader(PathfindingShaderId::ConstructField).use();
            glDispatchCompute(
                (s_map_size.x + 15u) / 16u,
                (s_map_size.y + 15u) / 16u,
                1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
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

        s_grid_ubo.unbind();
        s_command_buffer_ssbo.unbind();
        s_pathfinding_grid_ssbo.unbind();
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);

        glPopDebugGroup();
    }

    void createLocalFlowfield(TileCoord target, TileCoord rect_size)
    {
/*         glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Pathfinding Local"), "Pathfinding Local");

        TileCoord lower_left = target - rect_size / 2u;
        updateGridSize(rect_size, lower_left);

        //! set targets and reset the grid
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, agents::s_indirect_dispatch_update_command_buffer.getHandle());

        GlBuffer &bfs_grid_ssbo = s_buffers.at(flowfield_id).bfs_grid_ssbo;
        GlBuffer &frontier_in_ssbo = s_buffers.at(flowfield_id).frontier_in_ssbo;

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
        s_shaders.getShader(PathfindingShaderId::InitBfsGrid).setUniform("u_flowfield_id", flowfield_id);
        s_shaders.getShader(PathfindingShaderId::InitBfsGrid).use();
        glDispatchComputeIndirect(12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        //! we run Set Target only when InitBfsGrid was run
        glCopyNamedBufferSubData(agents::s_indirect_dispatch_update_command_buffer.getHandle(),
                                 s_command_buffer_ssbo.getHandle(),
                                 12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8,
                                 12 * SET_TARGETS_COMMAND_DISPATCH_ID + 8,
                                 4);
        s_command_buffer_ssbo.setData(sizeof(uint32_t),
                                      &s_flowfield_targets_count.at(flowfield_id),
                                      sizeof(ComputeDispatchIndirectCommand) * SET_TARGETS_COMMAND_DISPATCH_ID);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);

        //! set Target by zeroing the g_value at the target cells and adding them to the frontier queue
        uint32_t targets_count = s_flowfield_targets_count.at(flowfield_id);
        const auto &targets = s_flowfield_targets.at(flowfield_id);
        GlBuffer &flowfield_targets_ubo = s_buffers.at(flowfield_id).flowfield_targets_ubo;
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        frontier_in_ssbo.bind(2);
        flowfield_targets_ubo.bind(FLOWFIELD_TARGETS_UNIFORM_BINDING);
        flowfield_targets_ubo.setData(4, &targets_count, 0);
        flowfield_targets_ubo.setData(sizeof(targets), targets.data(), 16);
        s_shaders.getShader(PathfindingShaderId::SetTargetTheta).setUniform("u_flowfield_id", flowfield_id);
        s_shaders.getShader(PathfindingShaderId::SetTargetTheta).use();
        // glDispatchComputeIndirect(SET_TARGETS_COMMAND_DISPATCH_ID * sizeof(ComputeDispatchIndirectCommand));
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        for (uint32_t flowfield_id = 0; flowfield_id < s_buffers.size(); ++flowfield_id)
        {
            s_command_buffer_ssbo.bind(GlBufferType::SSBO, BFS_COMMAND_DISPATCH_BUFFER_BINDING);
            glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_command_buffer_ssbo.getHandle());
            for (uint32_t gen = 0; gen < s_frontier_iterations_count[flowfield_id]; ++gen)
            {
                s_buffers.at(flowfield_id).frontier_in_ssbo.bind(FRONTIER_IN_BUFFER_BINDING);
                s_buffers.at(flowfield_id).frontier_out_ssbo.bind(FRONTIER_OUT_BUFFER_BINDING);
                s_buffers.at(flowfield_id).bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);

                s_shaders.getShader(PathfindingShaderId::WriteCommand).setUniform("u_flowfield_id", flowfield_id);
                s_shaders.getShader(PathfindingShaderId::WriteCommand).use();
                glDispatchCompute(1, 1, 1);
                glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);

                s_shaders.getShader(PathfindingShaderId::StepBfsThetaRelax).use();
                glDispatchComputeIndirect(flowfield_id * sizeof(ComputeDispatchIndirectCommand));
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
                glCheckError();

                s_shaders.getShader(PathfindingShaderId::StepBfsThetaResolve).use();
                glDispatchComputeIndirect(flowfield_id * sizeof(ComputeDispatchIndirectCommand));
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
                glCheckError();

                swapBuffers(s_buffers.at(flowfield_id).frontier_in_ssbo,
                            s_buffers.at(flowfield_id).frontier_out_ssbo);
            }

            s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
            s_buffers.at(flowfield_id).bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
            s_shaders.getShader(PathfindingShaderId::ConstructField).setUniform("u_flowfield_id", flowfield_id);
            s_shaders.getShader(PathfindingShaderId::ConstructField).use();
            glDispatchCompute(
                (s_map_size.x + 15u) / 16u,
                (s_map_size.y + 15u) / 16u,
                1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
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

        s_grid_ubo.unbind();
        s_command_buffer_ssbo.unbind();
        s_pathfinding_grid_ssbo.unbind();
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);

        glPopDebugGroup(); */
    }

    void draw(Renderer &window, const glm::mat4 &view_mat, uint32_t flowfield_id)
    {
        GlBuffer &bfs_grid_ssbo = s_buffers.at(flowfield_id).bfs_grid_ssbo;
        window.getTarget().bind();

        ShaderProgram &water_particle_shader = s_shaders.getShader(PathfindingShaderId::DrawFlowfield);
        water_particle_shader.setUniform("u_flowfield_id", flowfield_id);
        water_particle_shader.setUniform("u_view_projection", view_mat);
        water_particle_shader.use();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_grid_ubo.bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_pathfinding_grid_ssbo.bind(PATHFINDING_GRID_BUFFER_BINDING);
        bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        glBindVertexArray(s_particles_vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, s_map_size.x * s_map_size.y);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);
        glBindVertexArray(0);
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

    void clearFlowfieldTargets(uint32_t flowfield_id)
    {
        s_flowfield_targets_count.at(flowfield_id) = 0u;
    }
    void insertFlowfieldTarget(TileCoord target_coord, uint32_t flowfield_id)
    {
        uint32_t &targets_count = s_flowfield_targets_count.at(flowfield_id);
        if (target_coord.x >= s_map_size.x || target_coord.y >= s_map_size.y)
        {
            return;
        }
        std::span targets = {begin(s_flowfield_targets.at(flowfield_id)),
                             begin(s_flowfield_targets.at(flowfield_id)) + targets_count};
        if (targets_count >= s_flowfield_targets.at(flowfield_id).size())
        {
            LOGW("Too many flowfield targets! In flowfield id: %d", flowfield_id);
            return;
        }

        auto it = std::find_if(begin(targets), end(targets), [=](auto &target)
                               { return target.tile_coord == target_coord; });
        if (it != end(targets))
        {
            LOGW("Target exists in floawield: %d", flowfield_id);
            return;
        }
        targets[targets_count].tile_coord = target_coord;
        targets_count++;

        agents::s_indirect_dispatch_update_command_buffer.setData(
            4,
            &ONE,
            12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8);
    }

    void eraseFlowfieldTarget(TileCoord erased_coord, uint32_t flowfield_id)
    {
        uint32_t &targets_count = s_flowfield_targets_count.at(flowfield_id);
        std::span targets = {begin(s_flowfield_targets.at(flowfield_id)),
                             begin(s_flowfield_targets.at(flowfield_id)) + targets_count};
        auto it = std::find_if(begin(targets), end(targets), [=](auto &target)
                               { return target.tile_coord == erased_coord; });
        if (it == end(targets))
        {
            //! coord does not exist in targets
            return;
        }

        //! swap and pop deletion
        std::size_t pos = it - begin(targets);
        targets[pos] = targets[targets_count - 1];
        targets_count--;

        agents::s_indirect_dispatch_update_command_buffer.setData(4,
                                                                  &ONE,
                                                                  12 * RESET_PATHFINDING_COMMAND_DISPATCH_BUFFER_ID + 8);
    }

    void constructPath(Vec2 start, uint32_t flowfield_id)
    {
        GlBuffer &bfs_grid_ssbo = s_buffers.at(flowfield_id).bfs_grid_ssbo;

        s_shaders.getShader(PathfindingShaderId::ConstructPath).setUniform("u_start_pos", start);
        s_shaders.getShader(PathfindingShaderId::ConstructPath).use();
        bfs_grid_ssbo.bind(BFS_GRID_BUFFER_BINDING);
        s_path_ssbo.bind(5);
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }

}