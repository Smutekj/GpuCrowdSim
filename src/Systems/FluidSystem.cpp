#include "FluidSystem.h"

#include <span>

#include <Renderer.h>
#include <FrameBuffer.h>
#include <Shader.h>
#include <Rectangle.h>
#include <BlurredRect.h>
#include <ViewMatrix.h>

#include "MapRenderer.h"
#include "serializers.h"

enum class GLBufferType
{
    SSBO,
    UBO,
    VBO,
};
class GLBuffer
{
    GLBuffer() {}
    ~GLBuffer()
    {
        if (m_handle != 0)
        {
        }
    }

    void initialize(GLBufferType type, std::size_t max_element_count)
    {
        m_size = max_element_count * m_element_size;
        assert(m_element_size != 0); //! is registered

        m_type = type;
        glCreateBuffers(1, &m_handle);
        glBindBuffer((GLint)m_type, m_handle);
        glBufferData((GLint)m_type, m_size, nullptr, GL_STREAM_DRAW);
        glBindBuffer((GLint)m_type, 0);
    }

    template <class BufferElementT>
    void registerElement()
    {
        m_element_size = sizeof(BufferElementT);
        m_registered_type_id = typeid(BufferElementT);
    }

    template <class BufferElementT>
    void setData(std::span<BufferElementT> data, std::size_t first_element_id = 0)
    {
        assert(m_registered_type_id == typeid(BufferElementT));
        setData(data.size_bytes(), data.data(), first_element_id * m_element_size);
    }

    void setData(std::size_t bytes_size, const void *data, std::size_t offset)
    {
        assert(offset + bytes_size <= m_size);
        glBindBuffer((GLint)m_type, m_handle);
        glBufferSubData((GLint)m_type, offset, bytes_size, data);
        glBindBuffer((GLint)m_type, 0);
    }

    void bind()
    {
        glBindBuffer((GLint)m_type, m_handle);
    }

private:
    GLuint m_handle = 0;

    std::size_t m_size = 0;     //! in bytes
    std::size_t m_element_size; //! size of one
    std::type_index m_registered_type_id = typeid(int);

    GLBufferType m_type;
};

namespace fluids
{
    struct ParticleData
    {
        alignas(8) utils::Vector2f pos = {0.f, 0.f};
        alignas(8) utils::Vector2f vel = {0.f, 0.f};
        float size = 0.f;
        float pressure = 0.f;
    };
    static inline constexpr int MAX_PARTICLE_IN_CELL_COUNT = 12;
    struct ParticleNeighbourData
    {
        int count = 0;
        std::array<ParticleData, MAX_PARTICLE_IN_CELL_COUNT> neighbours;
    };
    static GLuint s_neighbour_grid_ssbo;
    static GLuint s_particle_in_ssbo;
    static GLuint s_particle_out_ssbo;

    static GLuint s_particles_vao;
    static GLuint s_particles_vbo;

    static GLuint s_indirect_draw_command_buffer;
    static GLuint s_indirect_dispatch_update_command_buffer;
    
    static GLsync s_readback_fence = nullptr;
    static Vec2 s_grid_center;

    static std::unique_ptr<Renderer> m_water_canvas;
    static std::unique_ptr<FrameBuffer> m_water_buffer;
    static std::unique_ptr<ScreenSprite> m_screen_sprite;

    constexpr int NEIGHBOUR_GRID_SIZE = 512;
    constexpr float NEIGHBOUR_GRID_DIM = TILE_DIM/4.f;
    static std::array<ParticleNeighbourData, NEIGHBOUR_GRID_SIZE * NEIGHBOUR_GRID_SIZE> s_null_neighbours;

    static ShaderProgramHolder s_shaders;

    inline static constexpr int MAX_PARTICLE_COUNT = 1 << 18;
    static uint32_t m_particles_count = 0;
    static std::array<WaterParticle, MAX_PARTICLE_COUNT> m_water_particles;


    WaterProperties s_water_properties;

    static void loadShaders();

    void init(int width, int height)
    {
        TextureOptions bloom_tex_options;
        bloom_tex_options.wrap_x = TexWrapParam::ClampEdge;
        bloom_tex_options.wrap_y = TexWrapParam::ClampEdge;
        bloom_tex_options.internal_format = TextureFormat::RGBA16F;
        bloom_tex_options.format = TextureFormat::RGBA;
        bloom_tex_options.data_type = TextureDataTypes::HalfFloat;
        bloom_tex_options.mag_param = TexMappingParam::Linear;
        bloom_tex_options.min_param = TexMappingParam::Linear;
        bloom_tex_options.mipmap_levels = 0;

        loadShaders();

        m_water_buffer = std::make_unique<FrameBuffer>(width, height, bloom_tex_options);
        m_screen_sprite = std::make_unique<ScreenSprite>();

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
        glGenBuffers(1, &s_neighbour_grid_ssbo);
        glGenBuffers(1, &s_particle_in_ssbo);
        glGenBuffers(1, &s_particle_out_ssbo);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_neighbour_grid_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, NEIGHBOUR_GRID_SIZE * NEIGHBOUR_GRID_SIZE * sizeof(ParticleNeighbourData), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_particle_out_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, 2 * sizeof(uint32_t) + MAX_PARTICLE_COUNT * sizeof(WaterParticle), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_particle_in_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, 2 * sizeof(uint32_t) + MAX_PARTICLE_COUNT * sizeof(WaterParticle), nullptr, GL_DYNAMIC_DRAW);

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
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/water/"};

        std::array<std::vector<ShaderRepresentation>, (int)FluidShaderId::Count> pipelines;
        pipelines[(int)FluidShaderId::DistributeOnGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"distributeOnGrid.comp"}},
        };
        pipelines[(int)FluidShaderId::ZeroGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"zeroNeighbourGrid.comp"}},
        };
        pipelines[(int)FluidShaderId::UpdateStep] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"simulateParticles.comp"}},
        };
        pipelines[(int)FluidShaderId::VerletPosIntegration] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"verletIntegratePosStep.comp"}},
        };
        pipelines[(int)FluidShaderId::WriteCommand] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"writeCommandBuffers.comp"}},
        };
        pipelines[(int)FluidShaderId::DrawWater] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"particleRect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"waterParticle.frag"}},
        };
        pipelines[(int)FluidShaderId::WaterEffect] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"screenRect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"waterEffect.frag"}},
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
            s_shaders.insertShader(enumToString((FluidShaderId)(i)), pipeline);
            i++;
        }
    }

    void update(float dt, Vec2 grid_center)
    {
        s_grid_center = grid_center;
        utils::Vector2i grid_size = {NEIGHBOUR_GRID_SIZE, NEIGHBOUR_GRID_SIZE};
        // if (s_readback_fence)
        // {
        //     // Poll only: timeout = 0 means this returns immediately whether
        //     // or not the fence is signaled. It never stalls the CPU.
        //     GLenum wait_result = glClientWaitSync(s_readback_fence, 0, 0);

        //     if (wait_result == GL_ALREADY_SIGNALED || wait_result == GL_CONDITION_SATISFIED)
        //     {
        //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        //         m_water_particles.fill(WaterParticle{});
        //         glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 2 * sizeof(uint32_t),
        //                            m_particles_count * sizeof(WaterParticle),
        //                            m_water_particles.data());

        //         glDeleteSync(s_readback_fence);
        //         s_readback_fence = nullptr;
        //     }
        //     else if (wait_result == GL_WAIT_FAILED)
        //     {
        //         fprintf(stderr, "glClientWaitSync failed on particle readback\n");
        //         glDeleteSync(s_readback_fence);
        //         s_readback_fence = nullptr;
        //     }
        //     // else: GL_TIMEOUT_EXPIRED -- not ready yet. Keep last frame's
        //     // m_water_particles as-is and just try again on the next update().
        // }

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, s_neighbour_grid_ssbo);
        s_shaders.getShader(FluidShaderId::ZeroGrid).use();
        glDispatchCompute(NEIGHBOUR_GRID_SIZE*NEIGHBOUR_GRID_SIZE / 64,1,1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, s_particle_out_ssbo);
        glCheckError();
        ShaderProgram &verlet_shader = s_shaders.getShader(FluidShaderId::VerletPosIntegration);
        verlet_shader.setUniform("u_grid_dim", NEIGHBOUR_GRID_DIM);
        verlet_shader.setUniform("u_grid_size", grid_size);
        verlet_shader.setUniform("u_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * NEIGHBOUR_GRID_DIM);
        verlet_shader.setUniform("u_dt", dt);
        verlet_shader.use();
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer);
        glDispatchComputeIndirect((GLintptr) nullptr);
        glCheckError();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        // std::swap(s_particle_in_ssbo, s_particle_out_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, s_particle_out_ssbo);

        //! clear neighbour grid
        // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, s_null_neighbours.size() * sizeof(ParticleNeighbourData), s_null_neighbours.data());
        ShaderProgram &distribute_on_grid_shader = s_shaders.getShader(FluidShaderId::DistributeOnGrid);
        distribute_on_grid_shader.setUniform("u_grid_dim", NEIGHBOUR_GRID_DIM);
        distribute_on_grid_shader.setUniform("u_grid_size", grid_size);
        distribute_on_grid_shader.setUniform("u_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * NEIGHBOUR_GRID_DIM);
        distribute_on_grid_shader.use();
        glDispatchComputeIndirect((GLintptr) nullptr);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, render::s_map_ssbo);
        glCheckError();
        ShaderProgram &simulate_particles_shader = s_shaders.getShader(FluidShaderId::UpdateStep);
        simulate_particles_shader.setUniform("u_grid_dim", NEIGHBOUR_GRID_DIM);
        simulate_particles_shader.setUniform("u_grid_size", grid_size);
        simulate_particles_shader.setUniform("u_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2.f} * NEIGHBOUR_GRID_DIM);
        //! interractions
        simulate_particles_shader.setUniform("u_repulsion", s_water_properties.m_water_repulsion);
        simulate_particles_shader.setUniform("u_attraction", s_water_properties.m_water_attraction);
        simulate_particles_shader.setUniform("u_slow", s_water_properties.m_water_slow);
        simulate_particles_shader.setUniform("u_gravity", s_water_properties.m_mass_gravity);
        simulate_particles_shader.setUniform("u_drinking_speed", s_water_properties.m_drinking_speed);
        simulate_particles_shader.setUniform("u_drinking_player_attraction", s_water_properties.m_drinking_player_attraction);
        simulate_particles_shader.setUniform("u_player_pos", grid_center);
        simulate_particles_shader.setUniform("u_player_vel", Vec2{0.f});
        simulate_particles_shader.setUniform("u_max_vel", s_water_properties.m_max_particle_vel);
        simulate_particles_shader.setUniform("u_max_acc", s_water_properties.m_max_particle_acc);
        simulate_particles_shader.setUniform("u_dt", s_water_properties.m_water_dt);
        simulate_particles_shader.setUniform("u_force_smooth_distance", s_water_properties.m_force_smooth_distance);
        simulate_particles_shader.setUniform("u_boundary_force", s_water_properties.m_repulsion_force);
        simulate_particles_shader.setUniform("u_viscosity", s_water_properties.m_viscosity);
        simulate_particles_shader.setUniform("u_reference_pressure_weight", s_water_properties.m_reference_pressure_weight);
        simulate_particles_shader.setUniform("u_pressure_coeff", s_water_properties.m_pressure_coeff);

        //! map tiles
        simulate_particles_shader.setUniform("u_tile_dim", (float)TILE_DIM);
        simulate_particles_shader.setUniform("u_chunk_size", (int)CHUNK_SIZE);
        simulate_particles_shader.setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        simulate_particles_shader.setUniform("u_lower_left_chunk_coord", utils::Vector2i{g_map.lower_left_coord});
        simulate_particles_shader.setUniform("u_origin", Vec2{WORLD_CENTER});
        simulate_particles_shader.use();
        glDispatchComputeIndirect((GLintptr) nullptr);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        uint32_t particle_count;
        glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 4, &particle_count);
        // glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 2 * sizeof(uint32_t), m_particles_count * sizeof(WaterParticle), m_water_particles.data());

        // if(s_readback_fence)
        // {
        //     glDeleteSync(s_readback_fence);            
        // }
        // s_readback_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);

        std::swap(s_particle_in_ssbo, s_particle_out_ssbo);

        //! update command buffers
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, s_indirect_draw_command_buffer);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 8, s_indirect_dispatch_update_command_buffer);
        s_shaders.getShader(FluidShaderId::WriteCommand).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 8, 0);
    }

    void draw(Renderer &window)
    {
        m_water_buffer->clear(Color{0, 0, 0, 0});
        m_water_buffer->bind();

        ShaderProgram &water_particle_shader = s_shaders.getShader(FluidShaderId::DrawWater);
        water_particle_shader.setUniform("u_view_projection", getMatrix(window.m_view));
        water_particle_shader.setUniform("u_radius_perturbation", s_water_properties.m_radius_perturbation);
        water_particle_shader.setUniform("u_radius_size_factor", s_water_properties.m_radius_size_factor);
        water_particle_shader.setUniform("u_radius_time_factor", s_water_properties.m_radius_time_factor);
        water_particle_shader.setUniform("u_threshold_value", s_water_properties.m_threshold_value);
        water_particle_shader.setUniform("u_particle_draw_size_factor", s_water_properties.m_render_particle_size_factor);
        water_particle_shader.setUniform("u_threshold_perturbation", s_water_properties.m_threshold_perturbation);
        water_particle_shader.setUniform("u_threshold_size_factor", s_water_properties.m_threshold_size_factor);
        water_particle_shader.setUniform("u_threshold_time_factor", s_water_properties.m_threshold_time_factor);
        water_particle_shader.use();

        setBlendParams({
            BlendFactor::One,
            BlendFactor::One,
            BlendFactor::One,
            BlendFactor::One,
        });
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer);
        glBindVertexArray(s_particles_vao);
        glDrawArraysIndirect(GL_TRIANGLES, (void *)nullptr);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, 0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
        glBindVertexArray(0);

        BlendParams params = {
            BlendFactor::One,
            BlendFactor::OneMinusSrcAlpha,
            BlendFactor::One,
            BlendFactor::OneMinusSrcAlpha,
        };
        setBlendParams(params);
        m_screen_sprite->draw(window.getTarget(), s_shaders.getShader(FluidShaderId::WaterEffect), m_water_buffer->getTexture());
        
        BlurredRect r;
        r.pos = s_grid_center;
        r.scale = NEIGHBOUR_GRID_SIZE * NEIGHBOUR_GRID_DIM / 2.f;
        r.fill_color = {0,0,0,0};
        r.outline_color  = {0,1,0,1};
        r.outline_width = NEIGHBOUR_GRID_DIM / 2.f;
        r.corner_radius = 0.f;
        window.drawBatched(r);
        window.drawAll();
    }

    bool playerInWater(Vec2 query)
    {
        // for (std::size_t p_id = 0; p_id < m_particles_count; ++p_id)
        // {
        //     float dist2 = utils::norm2(m_water_particles[p_id].pos - query);
        //     if (dist2 < TILE_DIM * TILE_DIM)
        //     {
        //         return true;
        //     }
        // }
        return false;
    }

    void addWaterParticles(Vec2 pos, float size, float region_size, int count)
    {
        int ix_max = std::sqrt(count);
        int iy_max = ix_max;
        int added_count = 0;
        for (int iy = 0; iy < iy_max; ++iy)
        {
            for (int ix = 0; ix < ix_max; ++ix)
            {
                WaterParticle p = {
                    .pos = pos + Vec2{ix * region_size / ix_max, iy * region_size / iy_max} - Vec2{region_size/2.f},
                    .vel = {0.f},
                    .size = size};
                if(tileAt(p.pos).type == TileType::None)
                {
                    m_water_particles.at(m_particles_count + added_count) = p;
                    added_count++;
                }
            }
        }

        uint32_t old_particles_count = m_particles_count;
        m_particles_count += added_count;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_particle_in_ssbo);
        //! update count + add new particles to the back of the particles buffer
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(uint32_t), &m_particles_count);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER,
                        8 + old_particles_count * sizeof(WaterParticle), //! 8 because WaterParticle is 8 byte aligned (so there is 4 bytes padding for particle_count)
                        added_count * sizeof(WaterParticle),
                        m_water_particles.data() + old_particles_count * sizeof(WaterParticle));
        glCheckError();
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, 0);
    }

    void clearWaterParticles()
    {
        m_particles_count = 0;
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(uint32_t), &m_particles_count);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, s_particle_out_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(uint32_t), &m_particles_count);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, 0);
    }

} //! namespace fluids