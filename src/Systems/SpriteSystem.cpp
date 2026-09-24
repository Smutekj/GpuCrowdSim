#include "SpriteSystem.h"

#include "Renderer.h"
#include "ViewMatrix.h"
#include "DrawLayer.h"
#include "IncludesGl.h"
#include "Shader.h"

#include "Entity.h"
#include "Assets.h"
#include "MapCollisions.h"
#include "MapRenderer.h"
#include "../../Resources/Shaders/particles/commonBindings.h"
#include "serializers.h"

#ifndef DEBUG
#define DEBUG 1
#endif

GLuint g_tex_atlases_ubo = 0;

SpriteSystem::SpriteSystem(LayersHolder &layers)
    : m_layers(layers)
{
}

void SpriteSystem::preUpdate(float dt, EntityArray &entities)
{
}
void SpriteSystem::postUpdate(float dt, EntityArray &entities)
{
    auto &comps = m_components;
    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];

        comp.sprite.trans = entities.at(entity_id).pos;
        comp.sprite.angle = utils::dir2angle(entities.at(entity_id).orient);
        comp.sprite.scale = entities.at(entity_id).scale;
    }

    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        comp.p_canvas->drawBatched(comp.sprite, comp.textures, comp.p_shader);
    }
}

void SpriteSystem::update(float dt, EntityArray &entities)
{
}

RectSystem::RectSystem(LayersHolder &layers)
    : m_layers(layers)
{
}

void RectSystem::preUpdate(float dt, EntityArray &entities)
{
}
void RectSystem::postUpdate(float dt, EntityArray &entities)
{
    auto &comps = m_components;
    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];

        comp.rect.pos = entities.at(entity_id).pos;
        comp.rect.angle = utils::dir2angle(entities.at(entity_id).orient);
        comp.rect.scale = entities.at(entity_id).scale;
    }

    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        comp.p_canvas->drawBatched(comp.rect, {}, comp.p_shader);
    }
}

void RectSystem::update(float dt, EntityArray &entities)
{
}

GPUParticlesManager::GPUParticlesManager(Assets &assets)
{
    initialize(assets);
}

GPUParticlesManager::~GPUParticlesManager()
{
    glDeleteBuffers(1, &m_particles_in_ssbo);
    glDeleteBuffers(1, &m_particles_out_ssbo);
    glDeleteBuffers(1, &m_particles_emitted_ssbo);
    glDeleteBuffers(1, &m_owners_ssbo);
    glDeleteBuffers(1, &m_indirect_draw_command_buffer);
    glDeleteBuffers(1, &m_indirect_dispatch_update_command_buffer);
    glDeleteBuffers(1, &m_particles_vbo);
    glDeleteVertexArrays(1, &m_particles_vao);
}

void GPUParticlesManager::initialize(Assets &assets)
{
    //! initialize particles VAOs/VBOs
    glCreateBuffers(1, &m_particles_vbo);
    glCreateVertexArrays(1, &m_particles_vao);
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

    glBindVertexArray(m_particles_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_particles_vbo);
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

    glCreateBuffers(1, &m_owners_ssbo);
    glCreateBuffers(1, &m_particles_in_ssbo);
    glCreateBuffers(1, &m_particles_out_ssbo);
    glCreateBuffers(1, &m_particles_emitted_ssbo);
    glCreateBuffers(1, &m_indirect_draw_command_buffer);
    glCreateBuffers(1, &m_indirect_dispatch_update_command_buffer);

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_owners_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(m_gpu_data.at(0)) * 1000, nullptr, GL_STREAM_DRAW);

    constexpr GLuint ZERO = 0u;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particles_in_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 4u + sizeof(GPUParticle) * PARTICLES_MAX_COUNT, nullptr, GL_STATIC_DRAW);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(GLuint), &ZERO);

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particles_out_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 4u + sizeof(GPUParticle) * PARTICLES_MAX_COUNT, nullptr, GL_STATIC_DRAW);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(GLuint), &ZERO);

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particles_emitted_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 4u + sizeof(GPUParticle) * PARTICLES_EMITTED_PER_FRAME_MAX_COUNT, nullptr, GL_STREAM_DRAW);
    glCheckError();

    struct
    {
        GLuint count;
        GLuint instanceCount;
        GLuint first;
        GLuint baseInstance;
    } draw_arrays_indirect_command;
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, m_indirect_draw_command_buffer);
    glBufferData(GL_DRAW_INDIRECT_BUFFER,
                 PARTICLES_DRAW_DISPATCH_BUFFER_SIZE * sizeof(draw_arrays_indirect_command),
                 nullptr,
                 GL_STATIC_DRAW);
    glCheckError();

    struct
    {
        GLuint x;
        GLuint y;
        GLuint z;
    } update_dispatch_command_buffer;
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, m_indirect_dispatch_update_command_buffer);
    glBufferData(GL_DRAW_INDIRECT_BUFFER,
                 PARTICLES_COMMAND_DISPATCH_BUFFER_SIZE * sizeof(update_dispatch_command_buffer),
                 nullptr,
                 GL_STATIC_DRAW);
    glCheckError();

    //! initialize sprite atlas ubo
    const std::vector<AtlasEntry> &atlas_entries = assets.atlases.getAtlas(TextureId::ParticlesAtlas);
    const Texture &atlas_texture = assets.atlases.getTexture(TextureId::ParticlesAtlas);
    m_textures = {atlas_texture.getHandle(), 0};
    alignas(16) std::array<Rectf, 100> sprite_tex_rects;
    int i = 0;
    for (AtlasEntry atlas_entry : atlas_entries)
    {
        sprite_tex_rects.at(i) = {
            atlas_entry.tex_rect.pos_x / atlas_texture.getSize().x,
            1.f - atlas_entry.tex_rect.pos_y / atlas_texture.getSize().y,
            atlas_entry.tex_rect.width / atlas_texture.getSize().x,
            atlas_entry.tex_rect.height / atlas_texture.getSize().y,
        };
        i++;
    }

    if (g_tex_atlases_ubo == 0)
    {
        glCreateBuffers(1, &g_tex_atlases_ubo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 7, g_tex_atlases_ubo);
        glBufferData(GL_UNIFORM_BUFFER,
                     sizeof(sprite_tex_rects),
                     sprite_tex_rects.data(),
                     GL_STATIC_DRAW);
        glCheckError();
    }
}

DESCRIBED_ENUM(
    ParticlesShaderId,
    uint8_t,
    SpawnParticles,
    UpdateAndKillParticle,
    WriteCommand,
    WriteCommandSpawners,
    KillSpawner,
    DrawParticle,
    Count, )

namespace particles
{

    static ShaderProgramHolder s_shaders;

    GlBuffer s_particle_spawners_array;
    GlBuffer s_particle_spawners_in;
    GlBuffer s_particle_spawners_out;

    static void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/particles/"};

        std::array<std::vector<ShaderRepresentation>, (int)ParticlesShaderId::Count> pipelines;
        //! load shaders
        pipelines[(int)ParticlesShaderId::SpawnParticles] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawnParticles.comp"}},
        };
        pipelines[(int)ParticlesShaderId::UpdateAndKillParticle] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"updateParticles.comp"}},
        };
        pipelines[(int)ParticlesShaderId::WriteCommand] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"writeCommandBuffers.comp"}},
        };
        pipelines[(int)ParticlesShaderId::WriteCommandSpawners] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"writeCommandSpanwers.comp"}},
        };
        pipelines[(int)ParticlesShaderId::KillSpawner] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"killSpawner.comp"}},
        };
        pipelines[(int)ParticlesShaderId::DrawParticle] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"drawParticles.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"drawParticles.frag"}},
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
            s_shaders.insertShader(enumToString((ParticlesShaderId)(i)), pipeline);
            i++;
        }
    }

    struct ParticleSpawnerGpu
    {
    };

    void init(Assets &assets)
    {

        loadShaders();

        //! create buffers
        s_particle_spawners_array.initialize(GlBufferType::SSBO, 16 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(ParticleSpawnerGpu));
        s_particle_spawners_in.initialize(GlBufferType::SSBO, 4 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(uint32_t));
        s_particle_spawners_out.initialize(GlBufferType::SSBO, 4 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(uint32_t));
    }

};

void GPUParticlesManager::preUpdate(float dt, EntityArray &entities)
{
}
void GPUParticlesManager::update(float dt, EntityArray &entities)
{
    m_emitted_particles_count = 0;

    auto emitters = m_emitters.getSpan();
    std::size_t emitter_count = m_emitters.size();

    //! emit particles
    for (std::size_t id = 0; id < emitter_count; ++id)
    {
        auto &[emitter, entity_id] = emitters[id];
        const Entity &entity = entities.at(entity_id);

        if (!emitter.active)
        {
            continue;
        }
        GPUDataId gpu_data_id = m_entity_gpu_data_ids.at(entity_id);

        uint32_t spawned_particles = std::floor((emitter.timer + dt) / emitter.spawn_period) -
                                     std::floor(emitter.timer / emitter.spawn_period);

        emitter.timer += dt;
        if (!emitter.periodic)
        {
            assert(emitter.max_spawn_count <= emitter.spawn_count);
            spawned_particles = std::min(spawned_particles, emitter.max_spawn_count - emitter.spawn_count);
        }
        emitter.timer -= (emitter.periodic) * (std::floor(emitter.timer / emitter.spawn_period) * emitter.spawn_period);

        emitter.spawn_count += spawned_particles;

        for (std::size_t part_id = 0; part_id < spawned_particles; part_id++)
        {
            m_new_particles_buffer[m_emitted_particles_count] = emitter.emitter(entity.pos, entity_id, emitter.timer);
            m_new_particles_buffer[m_emitted_particles_count].owner_id = gpu_data_id;
            m_emitted_particles_count++;
        }
    }

    constexpr int LOCAL_SIZE = 1;

    //! update particles
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_owners_ssbo);
    // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 4, &m_max_gpu_data_count);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(GPUParticleUpdateData) * m_max_gpu_data_count, m_gpu_data.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, m_particles_in_ssbo);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_OUT_BUFFER_BINDING, m_particles_out_ssbo);
    glCheckError();

    //! put cpu emitted particles to particles_out buffer
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_OUT_BUFFER_BINDING, m_particles_out_ssbo);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(GLuint), &m_emitted_particles_count);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 16, sizeof(m_new_particles_buffer[0]) * m_emitted_particles_count, m_new_particles_buffer.data());
    glCheckError();
    
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_COMMAND_DISPATCH_BUFFER_BINDING, m_indirect_dispatch_update_command_buffer);
    particles::s_particle_spawners_in.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
    particles::s_particle_spawners_out.bind(PARTICLE_SPAWNERS_OUT_BUFFER_BINDING);
    particles::s_shaders.getShader(ParticlesShaderId::WriteCommandSpawners).use();
    glDispatchCompute(1,1,1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
    glCheckError();
    
    //! update spawners
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, m_indirect_dispatch_update_command_buffer);
    particles::s_particle_spawners_array.bind(PARTICLE_SPAWNER_ARRAY_BUFFER_BINDING);
    particles::s_particle_spawners_in.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
    particles::s_particle_spawners_out.bind(PARTICLE_SPAWNERS_OUT_BUFFER_BINDING);
    particles::s_shaders.getShader(ParticlesShaderId::SpawnParticles).setUniform("u_dt", dt);
    particles::s_shaders.getShader(ParticlesShaderId::SpawnParticles).use();
    glDispatchComputeIndirect(12 * PARTICLE_SPAWNERS_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    glCheckError();
    
    //! kill spawners
    particles::s_shaders.getShader(ParticlesShaderId::KillSpawner).use();
    glDispatchComputeIndirect(12 * PARTICLE_SPAWNERS_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

    //! update step (this adds alive particles to the particle_out buffer)
    particles::s_shaders.getShader(ParticlesShaderId::UpdateAndKillParticle).setUniform("u_dt", dt);
    particles::s_shaders.getShader(ParticlesShaderId::UpdateAndKillParticle).use();
    glDispatchComputeIndirect(12 * PARTICLE_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    glCheckError();

    //! update command buffers on gpu
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_DRAW_DISPATCH_BUFFER_BINDING, m_indirect_draw_command_buffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_COMMAND_DISPATCH_BUFFER_BINDING, m_indirect_dispatch_update_command_buffer);
    particles::s_shaders.getShader(ParticlesShaderId::WriteCommand).use();
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
    glCheckError();

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_OUT_BUFFER_BINDING, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_DRAW_DISPATCH_BUFFER_BINDING, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_COMMAND_DISPATCH_BUFFER_BINDING, 0);
    glBindBufferBase(GL_UNIFORM_BUFFER, 7, 0);
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, 0);
}

void GPUParticlesManager::postUpdate(float dt, EntityArray &entities)
{
    std::swap(m_particles_in_ssbo, m_particles_out_ssbo);
    swapBuffers(particles::s_particle_spawners_in, particles::s_particle_spawners_out);
}

void GPUParticlesManager::draw(Renderer &canvas, View view, Assets &assets)
{
    canvas.getTarget().bind();
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_owners_ssbo);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, m_particles_in_ssbo);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, m_indirect_draw_command_buffer);
    glBindBufferBase(GL_UNIFORM_BUFFER, 7, g_tex_atlases_ubo);
    glCheckError();

    using bf = BlendFactor;
    setBlendParams({bf::One, bf::One, bf::One, bf::OneMinusSrcAlpha});
    glm::mat4 view_mat = getMatrix(view);
    particles::s_shaders.getShader(ParticlesShaderId::DrawParticle).setUniform("u_view_projection", view_mat);
    particles::s_shaders.getShader(ParticlesShaderId::DrawParticle).use();
    glCheckError();

    //! bind vao
    glBindVertexArray(m_particles_vao);

    const Texture &atlas_texture = assets.atlases.getTexture(TextureId::ParticlesAtlas);
    glActiveTexture(GL_TEXTURE0 + 0);
    glBindTexture(GL_TEXTURE_2D, atlas_texture.getHandle());

    glDrawArraysIndirect(GL_TRIANGLES, (const void*)(16u * PARTICLE_DRAW_DISPATCH_BUFFER_ID));
    glCheckError();

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
    glBindVertexArray(0);
    glCheckError();
}

void GPUParticlesManager::insert(EntityId owner_id,
                                 GPUParticleEmitter particles,
                                 GPUParticleUpdateData gpu_data)
{
    m_emitters.insert(particles, owner_id);

    //! get new id
    GPUDataId new_gpu_id = m_max_gpu_data_count;
    if (!m_free_gpu_data_ids.empty())
    {
        new_gpu_id = m_free_gpu_data_ids.back();
        m_free_gpu_data_ids.pop_back();
    }
    else
    {
        m_max_gpu_data_count++;
    }
    assert(new_gpu_id < m_gpu_data.size());
    m_gpu_data.at(new_gpu_id) = gpu_data;
    m_entity_gpu_data_ids[owner_id] = new_gpu_id;

    //! send new data to gpu
    uint32_t byte_offset = sizeof(GPUParticleUpdateData) * new_gpu_id;
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_owners_ssbo);
    // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 4, &m_max_gpu_data_count);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0 + byte_offset, sizeof(GPUParticleUpdateData), m_gpu_data.data() + byte_offset);
}

void GPUParticlesManager::setParticlesData(EntityId owner_id,
                                           GPUParticleUpdateData new_particles_data)
{
    if (!m_entity_gpu_data_ids.contains(owner_id))
    {
        return;
    }
    GPUDataId gpu_id = m_entity_gpu_data_ids.at(owner_id);
    m_gpu_data.at(gpu_id) = new_particles_data;
    uint32_t byte_offset = sizeof(GPUParticleUpdateData) * gpu_id;
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_owners_ssbo);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, byte_offset, sizeof(GPUParticleUpdateData), m_gpu_data.data() + byte_offset);
}

bool GPUParticlesManager::erase(EntityId owner_id)
{
    if (!m_entity_gpu_data_ids.contains(owner_id))
    {
        return false;
    }
    GPUDataId gpu_id = m_entity_gpu_data_ids.at(owner_id);
    m_free_gpu_data_ids.push_back(gpu_id);
    m_entity_gpu_data_ids.erase(owner_id);
    m_emitters.erase(owner_id);
    return true;
}

GPUParticleEmitter &GPUParticlesManager::getEmitter(EntityId owner_id)
{
    return m_emitters.get(owner_id);
}
GPUParticleEmitter *GPUParticlesManager::getEmitterP(EntityId owner_id)
{
    if (!m_emitters.contains(owner_id))
    {
        return nullptr;
    }
    return &m_emitters.get(owner_id);
}

GPUParticleUpdateData *GPUParticlesManager::getGPUParticlesDataP(EntityId owner_id)
{
    if (!m_emitters.contains(owner_id))
    {
        return nullptr;
    }

    assert(m_entity_gpu_data_ids.contains(owner_id));
    return &m_gpu_data.at(m_entity_gpu_data_ids.at(owner_id));
}

TentaclesSystem::TentaclesSystem(LayersHolder &layers, Assets &assets)
    : m_layers(layers),
      m_assets(assets)
{
}

void TentaclesSystem::update(float dt, EntityArray &entities)
{
    m_time += dt;
    for (std::size_t i = 0; i < m_components.size(); ++i)
    {
        auto &[comp, entity_id] = m_components[i];
        animateTentacle(entities.at(entity_id), comp, dt, m_time);
    }
}

void TentaclesSystem::postUpdate(float dt, EntityArray &entities)
{
    for (std::size_t i = 0; i < m_components.size(); ++i)
    {
        auto &[comp, entity_id] = m_components[i];
        drawTentacle(comp, entities.at(entity_id), m_layers.getCanvas("Unit"));
    }
}

//!  dy = dt * v0
//!  dv = dt * (y_target + k3 * v_target - y1 - k1 * v0) / k2
void TentaclesSystem::animateTentacle(const Entity &parent, TentaclesComponent &comp, float dt, float t)
{
    constexpr float pi = std::numbers::pi_v<float>;
    float k1 = comp.damp / (pi * comp.freq);
    float k2 = 1.f / ((2.f * pi * comp.freq) * (2.f * pi * comp.freq));
    float k3 = comp.r_factor * comp.damp / (2.f * pi * comp.freq);

    std::vector<TentacleLink> &links = comp.tentacles;

    Vec2 right = {parent.orient.y, -parent.orient.x};
    Vec2 target_foot_pos = parent.pos + comp.wiggle_amplitude * right * sin(2.f * pi * comp.wiggle_freq * t);
    Vec2 target_foot_vel = parent.vel;
    links[0].pos += dt * links[0].vel;
    links[0].vel += dt / k2 * (target_foot_pos + k3 * target_foot_vel - links[0].pos - k1 * links[0].vel);

    for (std::size_t i = 1; i < links.size(); ++i)
    {
        Vec2 prev_link_pos = links[i - 1].pos;
        Vec2 prev_link_vel = links[i - 1].vel;

        Vec2 dr = (links[i].pos - prev_link_pos);
        Vec2 target_pos = prev_link_pos + dr * (links[i].distance) / (utils::norm(dr) + 0.0000001f);
        links[i].pos += dt * links[i].vel;
        links[i].vel += dt / k2 * (target_pos + +k3 * prev_link_vel - links[i].pos - k1 * links[i].vel);

        collideWithMap(g_map, links[i].pos, links[i].vel, {links[i].collision_radius});
    }
}

void TentaclesSystem::drawTentacle(const TentaclesComponent &comp, const Entity &entity, Renderer &canvas)
{
    const std::vector<TentacleLink> &links = comp.tentacles;
    for (std::size_t i = 0; i < links.size(); ++i)
    {
        BlurredRect r;
        r.pos = links[i].pos;
        r.scale = {TILE_DIM / 12.f, TILE_DIM / 12.f};
        r.angle = utils::dir2angle(entity.orient);
        r.corner_radius = 0.3;
        r.fill_color = {0.4, 0.0, 0.8, ((float)i) / links.size()};
        r.outline_color = {1., 0., 0.7, 1.};
        r.outline_width = TILE_DIM / 10.f;
        r.depth = -i;
        canvas.drawBatched(r, {}, nullptr);
    }
}
LightSourceSystem::LightSourceSystem(Assets &assets)
    : m_assets(assets)

{
}

void LightSourceSystem::initializeBuffer(FrameBuffer &light_buffer)
{
    m_light_canvas.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    BlendParams blend = {BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha, BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha};
    m_light_canvas.m_blend_factors = blend;
}

void LightSourceSystem::postUpdate(float dt, EntityArray &entities)
{
    m_light_canvas.m_view = render::getLightBufferView();
    m_light_canvas.setTarget(render::getLightBuffer());
    for (std::size_t comp_id = 0; comp_id < m_components.size(); ++comp_id)
    {
        auto &[comp, entity_id] = m_components[comp_id];

        BlurredRect light;
        light.pos = entities.at(entity_id).pos;
        light.corner_radius = 0.5f;
        light.scale = {comp.radius};
        light.fill_color = comp.color;
        light.blur = comp.fall_off_distance1;
        light.outline_width = comp.fall_off_distance2;
        m_light_canvas.drawBatched(light, {}, &m_assets.shaders.getShader(ShaderId::LightCircle));
    }
    m_light_canvas.drawAll();
}