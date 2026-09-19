#include "EnemySystemGPU.h"

#include <span>

#include <Renderer.h>
#include <FrameBuffer.h>
#include <Shader.h>
#include <Rectangle.h>
#include <BlurredRect.h>
#include <ViewMatrix.h>
#include <Utils/Logging.h>

#include "MapRenderer.h"
#include "serializers.h"
#include "Utils/RandomTools.h"
#include "../Resources/Shaders/enemies/commonBindings.h"

struct AgentGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel = {0.f};
    alignas(8) Vec2 acc = {0.f};
    alignas(8) Vec2 orient = {1.f, 0.f};

    alignas(8) Vec2 nav_pos = {0.f};

    uint target_id;

    float radius;
    float health = 10.f;

    int id;
    int next_list_item;
};

static inline constexpr int MAX_GPU_AGENTS_COUNT = 1 << 14;
static inline constexpr int NULL_AGENT_ID = MAX_GPU_AGENTS_COUNT;
struct AgentsDataGPU
{
    uint agent_freelist_head = NULL_AGENT_ID;
    uint agents_count = 0;
    uint max_agents_count = 0;
    std::array<AgentGPU, MAX_GPU_AGENTS_COUNT> agents;
};

//! array that we stream to GPU each frame that contains new agent data
struct NewAgentsGPU
{
    alignas(8) uint32_t count;
    std::array<AgentGPU, MAX_GPU_AGENTS_COUNT> new_agents;
};
static NewAgentsGPU s_new_agents_gpu_data;

static inline constexpr int MAX_AGENT_IN_CELL_COUNT = MAX_ENTRIES_PER_COLLISION_GRID_CELL;
struct AgentNeighbourCellData
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;
    float radius;
};

struct CollisionGridCell
{
    std::array<AgentNeighbourCellData, MAX_AGENT_IN_CELL_COUNT> collision_grid;
};

namespace agents
{
    static GLuint s_agents_array_ssbo;
    static GLuint s_collision_grid_ssbo;
    static GLuint s_alive_in_ssbo;
    static GLuint s_alive_out_ssbo;
    static GLuint s_new_agents_ssbo;

    static GLuint s_particles_vao;
    static GLuint s_particles_vbo;

    static GLuint s_indirect_draw_command_buffer;
    static GLuint s_indirect_dispatch_update_command_buffer;

    static GLsync s_readback_fence = nullptr;
    static Vec2 s_grid_center;

    constexpr int COLLISION_GRID_SIZE = 128;
    constexpr float COLLISION_GRID_DIM = TILE_DIM / 4.f;
    using CollisionGridGPU = std::array<CollisionGridCell, COLLISION_GRID_SIZE * COLLISION_GRID_SIZE>;
    static CollisionGridGPU s_null_neighbours;

    static ShaderProgramHolder s_shaders;

    static AgentsDataGPU s_agents;

    EnemySimulationProperties s_simulation_properties;

    static void loadShaders();

    void init()
    {
        loadShaders();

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

        //! initialize SSBOs
        glGenBuffers(1, &s_agents_array_ssbo);
        glGenBuffers(1, &s_collision_grid_ssbo);
        glGenBuffers(1, &s_alive_in_ssbo);
        glGenBuffers(1, &s_alive_out_ssbo);
        glGenBuffers(1, &s_new_agents_ssbo);
        //! init arrays by settings freelist head to null and
        //! by using a specialized shader
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_agents_array_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(AgentsDataGPU), nullptr, GL_DYNAMIC_DRAW);
        struct
        {
            uint32_t freelist_head = NULL_AGENT_ID;
            uint32_t agents_count = 0;
            uint32_t agetns_max_count = 0;
        } init_data;
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(init_data), &init_data);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, s_agents_array_ssbo);
        glCheckError();
        s_shaders.getShader(EnemiesShaderId::InitAgentsData).use();
        glDispatchCompute(MAX_GPU_AGENTS_COUNT, 1, 1);
        glCheckError();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);

        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_collision_grid_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(CollisionGridGPU), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_alive_out_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(uint32_t) + MAX_GPU_AGENTS_COUNT * sizeof(uint32_t), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_alive_in_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(uint32_t) + MAX_GPU_AGENTS_COUNT * sizeof(uint32_t), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_new_agents_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(NewAgentsGPU), nullptr, GL_DYNAMIC_DRAW);

        //! initialize INDIRECT command buffers
        struct
        {
            GLuint x;
            GLuint y;
            GLuint z;
        } update_dispatch_command_buffer;
        update_dispatch_command_buffer.x = 0;
        update_dispatch_command_buffer.y = 0;
        update_dispatch_command_buffer.z = 0;
        glGenBuffers(1, &s_indirect_dispatch_update_command_buffer);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer);
        glBufferData(GL_DRAW_INDIRECT_BUFFER, sizeof(update_dispatch_command_buffer), (const void *)&update_dispatch_command_buffer, GL_STATIC_DRAW);
        glCheckError();

        struct
        {
            GLuint count;
            GLuint instanceCount;
            GLuint first;
            GLuint baseInstance;
        } draw_arrays_indirect_command;
        draw_arrays_indirect_command.count = 6;
        draw_arrays_indirect_command.instanceCount = 0;
        draw_arrays_indirect_command.first = 0;
        draw_arrays_indirect_command.baseInstance = 0;
        glGenBuffers(1, &s_indirect_draw_command_buffer);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer);
        glBufferData(GL_DRAW_INDIRECT_BUFFER, sizeof(draw_arrays_indirect_command), (const void *)&draw_arrays_indirect_command, GL_STATIC_DRAW);
        glCheckError();
    }

    void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/enemies/"};

        std::array<std::vector<ShaderRepresentation>, (int)EnemiesShaderId::Count> pipelines;
        pipelines[(int)EnemiesShaderId::InitAgentsData] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"initAgentsData.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DistributeOnGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"distributeOnGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::SpawnAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawnEntities.comp"}},
        };
        pipelines[(int)EnemiesShaderId::KillAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"killEntities.comp"}},
        };
        pipelines[(int)EnemiesShaderId::ZeroGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"zeroNeighbourGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateStep] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"simulationStep.comp"}},
        };
        pipelines[(int)EnemiesShaderId::VerletPosIntegration] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"verletIntegratePosStep.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommand] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"writeCommandBuffers.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawEnemy] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"particleRect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"waterParticle.frag"}},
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
            s_shaders.insertShader(enumToString((EnemiesShaderId)(i)), pipeline);
            i++;
        }
    }

    void update(float dt, Vec2 grid_center)
    {
        s_grid_center = grid_center;
        utils::Vector2i grid_size = {COLLISION_GRID_SIZE, COLLISION_GRID_SIZE};

        //! spawn new agents
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, s_agents_array_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NEW_AGENTS_BUFFER_BINDING, s_new_agents_ssbo);
        //! update count + add new agents
        glBufferSubData(GL_SHADER_STORAGE_BUFFER,
                        0,
                        8 + s_new_agents_gpu_data.count * sizeof(AgentGPU),
                        &s_new_agents_gpu_data);
        glCheckError();
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, s_alive_in_ssbo);
        s_shaders.getShader(EnemiesShaderId::SpawnAgents).use();
        glDispatchCompute(s_new_agents_gpu_data.count, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NEW_AGENTS_BUFFER_BINDING, 0);
        s_new_agents_gpu_data.count = 0;
        
        //! update command buffers --> shaders will be called alive_in_count times
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENT_DRAW_DISPATCH_BUFFER_BINDING, s_indirect_draw_command_buffer);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENT_COMMAND_DISPATCH_BUFFER_BINDING, s_indirect_dispatch_update_command_buffer);
        s_shaders.getShader(EnemiesShaderId::WriteCommand).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        //! zero the collision grid
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, COLLISION_GRID_BUFFER_BINDING, s_collision_grid_ssbo);
        s_shaders.getShader(EnemiesShaderId::ZeroGrid).use();
        glDispatchCompute(COLLISION_GRID_SIZE * COLLISION_GRID_SIZE / 64, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glCheckError();
        ShaderProgram &verlet_shader = s_shaders.getShader(EnemiesShaderId::VerletPosIntegration);
        verlet_shader.setUniform("u_collision_grid_dim", COLLISION_GRID_DIM);
        verlet_shader.setUniform("u_collision_grid_size", grid_size);
        verlet_shader.setUniform("u_collision_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * COLLISION_GRID_DIM);
        verlet_shader.setUniform("u_dt", dt);
        verlet_shader.use();
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer);
        glDispatchComputeIndirect((GLintptr) nullptr);
        glCheckError();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        // std::swap(s_particle_in_ssbo, s_particle_out_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, s_alive_in_ssbo);

        //! clear neighbour grid
        // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, s_null_neighbours.size() * sizeof(ParticleNeighbourData), s_null_neighbours.data());
        ShaderProgram &distribute_on_grid_shader = s_shaders.getShader(EnemiesShaderId::DistributeOnGrid);
        distribute_on_grid_shader.setUniform("u_collision_grid_dim", COLLISION_GRID_DIM);
        distribute_on_grid_shader.setUniform("u_collision_grid_size", grid_size);
        distribute_on_grid_shader.setUniform("u_collision_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * COLLISION_GRID_DIM);
        distribute_on_grid_shader.use();
        glDispatchComputeIndirect((GLintptr) nullptr);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        glCheckError();
        ShaderProgram &simulate_particles_shader = s_shaders.getShader(EnemiesShaderId::UpdateStep);
        simulate_particles_shader.setUniform("u_collision_grid_dim", COLLISION_GRID_DIM);
        simulate_particles_shader.setUniform("u_collision_grid_size", grid_size);
        simulate_particles_shader.setUniform("u_collision_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * COLLISION_GRID_DIM);
        //! interractions
        simulate_particles_shader.setUniform("u_repulsion", s_simulation_properties.m_repulsion_force);
        simulate_particles_shader.setUniform("u_slow", s_simulation_properties.m_slow);
        simulate_particles_shader.setUniform("u_max_vel", s_simulation_properties.m_max_particle_vel);
        simulate_particles_shader.setUniform("u_max_acc", s_simulation_properties.m_max_particle_acc);
        simulate_particles_shader.setUniform("u_dt", dt);
        //! map tiles
        simulate_particles_shader.setUniform("u_tile_dim", (float)TILE_DIM);
        simulate_particles_shader.setUniform("u_chunk_size", (int)CHUNK_SIZE);
        simulate_particles_shader.setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        simulate_particles_shader.setUniform("u_lower_left_chunk_coord", utils::Vector2i{g_map.lower_left_coord});
        simulate_particles_shader.setUniform("u_origin", Vec2{WORLD_CENTER});
        simulate_particles_shader.use();
        glDispatchComputeIndirect((GLintptr) nullptr);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, s_alive_out_ssbo);
        uint32_t zero = 0;
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(uint32_t),  &zero);
        ShaderProgram &kill_entities_shader = s_shaders.getShader(EnemiesShaderId::KillAgents);
        kill_entities_shader.use();
        glDispatchComputeIndirect((GLintptr) nullptr);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENT_DRAW_DISPATCH_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENT_COMMAND_DISPATCH_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NEW_AGENTS_BUFFER_BINDING, 0);
        
        std::swap(s_alive_in_ssbo, s_alive_out_ssbo);
    }

    void draw(Renderer &window)
    {
        window.getTarget().bind();

        ShaderProgram &water_particle_shader = s_shaders.getShader(EnemiesShaderId::DrawEnemy);
        water_particle_shader.setUniform("u_view_projection", getMatrix(window.m_view));
        water_particle_shader.use();

        // setBlendParams({
        //     BlendFactor::One,
        //     BlendFactor::One,
        //     BlendFactor::One,
        //     BlendFactor::One,
        // });
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, s_alive_in_ssbo);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer);
        glBindVertexArray(s_particles_vao);
        glDrawArraysIndirect(GL_TRIANGLES, (void *)nullptr);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
        glBindVertexArray(0);
    }

    void addEnemies(Vec2 pos, float size, float region_size, int count)
    {
        int added_count = 0;
        int old_count = s_new_agents_gpu_data.count;
        for (int i = 0; i < count; ++i)
        {
            Vec2 spawn_pos = pos + utils::randomPosInBox({-region_size / 2.f}, {region_size / 2.f});
            AgentGPU p = {
                .pos = spawn_pos, 
                .vel = {0.f},
                .radius = size};
            if (tileAt(p.pos).type == TileType::None)
            {
                s_new_agents_gpu_data.new_agents.at(old_count + added_count) = p;
                added_count++;
            }
        }

        s_new_agents_gpu_data.count += added_count;
    }

    void eraseEnemy(uint32_t id)
    {
        int array_offset = offsetof(AgentsDataGPU, agents);
        int entity_hp_offset = array_offset + id * sizeof(AgentGPU) + offsetof(AgentGPU, health);
        float zero_hp = -1.f;

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, s_agents_array_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, entity_hp_offset, sizeof(float), &zero_hp);
        glCheckError();
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);
    }

    void clearEnemies()
    {
        uint32_t m_particles_count = 0;
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, s_alive_in_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(uint32_t), &m_particles_count);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, s_alive_out_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(uint32_t), &m_particles_count);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, 0);
    }

} //! namespace agents