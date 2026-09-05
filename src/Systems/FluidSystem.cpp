#include "FluidSystem.h"

#include <span>

#include <Renderer.h>
#include <FrameBuffer.h>
#include <Shader.h>
#include <Rectangle.h>
#include <BlurredRect.h>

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
    static inline constexpr int MAX_PARTICLE_IN_CELL_COUNT = 16;
    struct ParticleData
    {
        alignas(8) utils::Vector2f pos = {0.f, 0.f};
        float size = 0.f;
    };
    struct ParticleNeighbourData
    {
        int count = 0;
        std::array<ParticleData, MAX_PARTICLE_IN_CELL_COUNT> neighbours;
    };
    static GLuint s_particle_neighbours_ssbo;
    static GLuint s_particle_in_ssbo;
    static GLuint s_particle_out_ssbo;

    static std::unique_ptr<Renderer> m_water_canvas;
    static std::unique_ptr<FrameBuffer> m_water_buffer;
    static std::unique_ptr<Shader> m_water_shader;
    static ScreenSprite m_screen_sprite;

    constexpr int NEIGHBOUR_GRID_SIZE = 128;
    constexpr float NEIGHBOUR_GRID_DIM = TILE_DIM;
    static std::array<ParticleNeighbourData, NEIGHBOUR_GRID_SIZE * NEIGHBOUR_GRID_SIZE> s_null_neighbours;

    static ShaderProgramHolder s_shaders;

    inline static constexpr int MAX_PARTICLE_COUNT = 1 << 16;
    static std::size_t m_particles_count = 0;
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
        // bloom_options.internal_format = TextureFormat::R11G11B10F;
        // bloom_options.format = TextureFormat::RGB;
        bloom_tex_options.data_type = TextureDataTypes::HalfFloat;
        bloom_tex_options.mag_param = TexMappingParam::Linear;
        bloom_tex_options.min_param = TexMappingParam::Linear;
        bloom_tex_options.mipmap_levels = 0;

        loadShaders();

        m_water_buffer = std::make_unique<FrameBuffer>(width, height, bloom_tex_options);
        m_water_canvas = std::make_unique<Renderer>(*m_water_buffer);
        m_water_canvas->addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");
        m_water_canvas->addShader("waterEffect", "blurredRect.vert", "water/waterEffect.frag");
        m_water_canvas->addShader("waterEffectGPU", "water/particleRect.vert", "water/waterEffect.frag");
        // m_water_canvas->registerDrawable<BlurredRect>(s_shaders.getShader(ShaderId::RoundedRect));

        std::filesystem::path vert_water_path = std::string{RESOURCES_DIR} + "Shaders/water/water.vert";
        std::filesystem::path frag_water_path = std::string{RESOURCES_DIR} + "Shaders/water/waterShader.frag";
        m_water_shader = std::make_unique<Shader>(vert_water_path, frag_water_path);

        // std::filesystem::path draw_particles_vert_path = std::string{RESOURCES_DIR} + "Shaders/water/drawParticles.vert";
        // std::filesystem::path draw_particles_frag_path = std::string{RESOURCES_DIR} + "Shaders/water/drawParticles.frag";
        // m_draw_particles_shader.pushShader(draw_particles_vert_path, ShaderType::Vertex);
        // m_draw_particles_shader.pushShader(draw_particles_frag_path, ShaderType::Fragment);

        float neighbour_grid_dim = TILE_DIM / 2.f;
        utils::Vector2i neighbour_grid_size = {128, 128};

        glGenBuffers(1, &s_particle_neighbours_ssbo);
        glGenBuffers(1, &s_particle_in_ssbo);
        glGenBuffers(1, &s_particle_out_ssbo);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_particle_neighbours_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, neighbour_grid_size.x * neighbour_grid_size.y * sizeof(ParticleNeighbourData), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_particle_out_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, MAX_PARTICLE_COUNT * sizeof(WaterParticle), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_particle_in_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, MAX_PARTICLE_COUNT * sizeof(WaterParticle), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/water/"};

        std::array<std::vector<ShaderRepresentation>, (int)FluidShaderId::Count> pipelines;
        pipelines[(int)FluidShaderId::DistributeOnGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"distributeOnGrid"}},
        };
        pipelines[(int)FluidShaderId::UpdateStep] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"simlateParticles"}},
        };
        pipelines[(int)FluidShaderId::Water] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"particleRect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"waterEffectGPU"}},
        };
        pipelines[(int)FluidShaderId::WaterEffect] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"simlateParticles"}},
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

        //! clear neighbour grid
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, s_particle_neighbours_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, s_null_neighbours.size() * sizeof(ParticleNeighbourData), s_null_neighbours.data());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, m_particles_count * sizeof(WaterParticle), m_water_particles.data());
        utils::Vector2i grid_size = {NEIGHBOUR_GRID_SIZE, NEIGHBOUR_GRID_SIZE};
        ShaderProgram &distribute_on_grid_shader = s_shaders.getShader(FluidShaderId::DistributeOnGrid);
        distribute_on_grid_shader.setUniform("u_grid_dim", NEIGHBOUR_GRID_DIM);
        distribute_on_grid_shader.setUniform("u_grid_size", grid_size);
        distribute_on_grid_shader.setUniform("u_particle_count", (int)m_particles_count);
        distribute_on_grid_shader.setUniform("u_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * NEIGHBOUR_GRID_DIM);
        distribute_on_grid_shader.use();

        constexpr int LOCAL_SIZE = 64;
        uint32_t groups = (m_particles_count + LOCAL_SIZE - 1) / LOCAL_SIZE;
        glDispatchCompute(groups, 1, 1);
        glCheckError();
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_ATOMIC_COUNTER_BARRIER_BIT);
        glCheckError();
        //
        // glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, s_particle_neighbours_ssbo);
        // decltype(s_null_neighbours) test;
        // glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, test.size() * sizeof(ParticleNeighbourData), test.data());
        // int total_count_on_grid =
        //     std::accumulate(begin(test), end(test), 0, [](int prev_value, auto &d)
        //                     { return prev_value + d.count; });
        // int max_count_in_cell = std::max_element(begin(test), end(test), [](auto &d1, auto &d2)
        //                                          { return d1.count < d2.count; })
        //                             ->count;
        // Vec2 avg_pos = std::accumulate(begin(test), end(test), Vec2{0}, [](Vec2 prev_value, auto &d)
        //                                { return prev_value + d.neighbours[0].pos; }) /
        //                m_particles_count;
        // LOGI("Count: %d", total_count_on_grid);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, s_particle_out_ssbo);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, render::s_map_ssbo);
        glCheckError();
        ShaderProgram &simulate_particles_shader = s_shaders.getShader(FluidShaderId::UpdateStep);
        simulate_particles_shader.setUniform("u_grid_dim", NEIGHBOUR_GRID_DIM);
        simulate_particles_shader.setUniform("u_grid_size", grid_size);
        simulate_particles_shader.setUniform("u_grid_lower_left", grid_center - utils::Vector2f{grid_size / 2} * NEIGHBOUR_GRID_DIM);
        //! interractions
        simulate_particles_shader.setUniform("u_particle_count", (int)m_particles_count);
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
        //! tiles
        simulate_particles_shader.setUniform("u_tile_dim", (float)TILE_DIM);
        simulate_particles_shader.setUniform("u_chunk_size", (int)CHUNK_SIZE);
        simulate_particles_shader.setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        simulate_particles_shader.setUniform("u_lower_left_chunk_coord", utils::Vector2i{g_map.lower_left_coord});
        simulate_particles_shader.setUniform("u_origin", Vec2{WORLD_CENTER});
        simulate_particles_shader.use();
        glDispatchCompute(groups, 1, 1);
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_ATOMIC_COUNTER_BARRIER_BIT);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        m_water_particles.fill(WaterParticle{});
        glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, m_particles_count * sizeof(WaterParticle), m_water_particles.data());

        std::swap(s_particle_in_ssbo, s_particle_out_ssbo);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, 0);
    }

    void draw(Renderer &window)
    {
        m_water_canvas->m_blend_factors = {
            BlendFactor::One,
            BlendFactor::One,
            BlendFactor::One,
            BlendFactor::One,
        };

        m_water_canvas->clear(Color{0, 0, 0, 0});
        m_water_canvas->m_view = window.m_view;
        ShaderProgram &water_particle_shader = s_shaders.getShader(FluidShaderId::Water);
        water_particle_shader.setUniform("u_radius_perturbation", s_water_properties.m_radius_perturbation);
        water_particle_shader.setUniform("u_radius_size_factor", s_water_properties.m_radius_size_factor);
        water_particle_shader.setUniform("u_radius_time_factor", s_water_properties.m_radius_time_factor);
        water_particle_shader.setUniform("u_threshold_value", s_water_properties.m_threshold_value);
        water_particle_shader.setUniform("u_threshold_perturbation", s_water_properties.m_threshold_perturbation);
        water_particle_shader.setUniform("u_threshold_size_factor", s_water_properties.m_threshold_size_factor);
        water_particle_shader.setUniform("u_threshold_time_factor", s_water_properties.m_threshold_time_factor);

        BlurredRect rect;
        rect.corner_radius = 0.5;
        for (auto p_it = begin(m_water_particles); p_it != begin(m_water_particles) + m_particles_count; ++p_it)
        {
            rect.fill_color = {0, 1, 1, 1};
            rect.blur = std::distance(p_it, begin(m_water_particles));
            rect.pos = p_it->pos;
            rect.scale = Vec2{p_it->size * s_water_properties.m_render_particle_size_factor};
            m_water_canvas->drawBatched(rect, {}, &water_particle_shader);
        }
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, m_particles_count * sizeof(WaterParticle), m_water_particles.data());
        m_water_canvas->drawAll();
        BlendParams params = {
            BlendFactor::SrcAlpha,
            BlendFactor::OneMinusSrcAlpha,
            BlendFactor::SrcAlpha,
            BlendFactor::OneMinusSrcAlpha,
        };
        setBlendParams(params);
        m_screen_sprite.draw(window.getTarget(), *m_water_shader, m_water_buffer->getTexture());
    }

    bool playerInWater(Vec2 query)
    {
        for (std::size_t p_id = 0; p_id < m_particles_count; ++p_id)
        {
            float dist2 = utils::norm2(m_water_particles[p_id].pos - query);
            if (dist2 < TILE_DIM * TILE_DIM)
            {
                return true;
            }
        }
        return false;
    }

    void addWaterParticles(Vec2 pos, float size, int count)
    {
        int ix_max = std::sqrt(count);
        int iy_max = ix_max;
        for (int iy = 0; iy < iy_max; ++iy)
        {
            for (int ix = 0; ix < ix_max; ++ix)
            {
                WaterParticle p = {
                    .pos = pos + Vec2{ix * size / ix_max, iy * size / iy_max},
                    .vel = {0.f},
                    .size = size / ix_max};
                int p_id = ix + iy * ix_max;
                m_water_particles.at(m_particles_count + p_id) = p;
            }
        }

        m_particles_count += count;
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, s_particle_in_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, m_particles_count * sizeof(WaterParticle), m_water_particles.data());
    }

    void clearWaterParticles()
    {
        m_particles_count = 0;
    }

} //! namespace fluids