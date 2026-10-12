#include "ParticleSystemGPU.h"

#include <cassert>

#include <Renderer.h>
#include <ViewMatrix.h>

#include "Assets.h"
#include "serializers.h"
#include "EnemySystemGPU.h"
#include "../../Resources/Shaders/particles/commonBindings.h"
#include "../../Resources/Shaders/enemies/commonBindings.h"

static inline constexpr uint32_t ZERO = 0u;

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
    glObjectLabel(GL_BUFFER, m_owners_ssbo, sizeof("particles_owners"), "particles_owners");

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particles_in_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 16u + sizeof(GPUParticle) * PARTICLES_MAX_COUNT, nullptr, GL_STATIC_DRAW);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(GLuint), &ZERO);
    glObjectLabel(GL_BUFFER, m_particles_in_ssbo, sizeof("particles_in_ssbo"), "particles_in_ssbo");

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particles_out_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 16u + sizeof(GPUParticle) * PARTICLES_MAX_COUNT, nullptr, GL_STATIC_DRAW);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(GLuint), &ZERO);
    glObjectLabel(GL_BUFFER, m_particles_out_ssbo, sizeof("particles_out_ssbo"), "particles_out_ssbo");

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particles_emitted_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 16u + sizeof(GPUParticle) * PARTICLES_EMITTED_PER_FRAME_MAX_COUNT, nullptr, GL_STREAM_DRAW);
    glObjectLabel(GL_BUFFER, m_particles_emitted_ssbo, sizeof("particles_emitted_ssbo"), "particles_emitted_ssbo");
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
        GLuint x = 0;
        GLuint y = 1;
        GLuint z = 1;
    } update_dispatch_command_buffer[PARTICLES_COMMAND_DISPATCH_BUFFER_SIZE];
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, m_indirect_dispatch_update_command_buffer);
    glBufferData(GL_DISPATCH_INDIRECT_BUFFER,
                 PARTICLES_COMMAND_DISPATCH_BUFFER_SIZE * sizeof(update_dispatch_command_buffer),
                 &update_dispatch_command_buffer,
                 GL_STATIC_DRAW);
    glCheckError();

    //! initialize sprite atlas ubo
    const std::vector<AtlasEntry> &atlas_entries = assets.atlases.getAtlas(TextureId::ParticlesAtlas);
    const Texture &atlas_texture = assets.atlases.getTexture(TextureId::ParticlesAtlas);
    m_textures = {atlas_texture.getHandle(), 0};
    std::array<Rectf, 100> sprite_tex_rects;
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

    m_tex_atlases_ubo.initialize(GlBufferType::UBO, sizeof(sprite_tex_rects));
    m_tex_atlases_ubo.bind(PARTICLE_SPRITE_ATLAS_UNIFORM_BINDING);
    m_tex_atlases_ubo.setData(sizeof(sprite_tex_rects), sprite_tex_rects.data(), 0);
}

DESCRIBED_ENUM(
    ParticlesShaderId,
    uint8_t,
    SpawnParticles,
    SpawnParticleSpawners,
    UpdateAndKillParticle,
    WriteCommand,
    WriteCommandSpawners,
    KillSpawner,
    DrawParticle,
    Count, )

namespace particles
{

    static ShaderProgramHolder s_shaders = ShaderProgramHolder{
        {{std::filesystem::path{RESOURCES_DIR} / "Shaders/"},
         {std::filesystem::path{RESOURCES_DIR} / "Shaders/enemies/"},
         {std::filesystem::path{RESOURCES_DIR} / "Shaders/general/"},
         {std::filesystem::path{RESOURCES_DIR} / "Shaders/lygia/"}}};

    GlBuffer s_particle_spawners_array;
    GlBuffer s_particle_spawners_in;
    GlBuffer s_particle_spawners_out;
    GlBuffer s_new_particle_spawners;

    static void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/particles/"};

        std::array<std::vector<ShaderRepresentation>, (int)ParticlesShaderId::Count> pipelines;
        //! load shaders
        pipelines[(int)ParticlesShaderId::SpawnParticles] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawnParticles.comp"}},
        };
        pipelines[(int)ParticlesShaderId::SpawnParticleSpawners] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawnParticleSpawners.comp"}},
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

    void recompileShaders()
    {
        s_shaders.refresh();
    }

#define STRINGIFY2(X) #X
#define STRINGIFYA(X) STRINGIFY2(X)
#define LABEL_BUFFER(buffer_name) \
    glObjectLabel(GL_BUFFER, buffer_name.getHandle(), sizeof(STRINGIFY2(buffer_name)), STRINGIFY2(buffer_name));

    void init(Assets &assets)
    {

        loadShaders();

        //! create buffers
        s_particle_spawners_array.initialize(GlBufferType::SSBO, 16 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(GPUParticleEmitter));
        s_particle_spawners_in.initialize(GlBufferType::SSBO, 4 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(uint32_t));
        s_particle_spawners_out.initialize(GlBufferType::SSBO, 4 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(uint32_t));
        s_new_particle_spawners.initialize(GlBufferType::SSBO, 16 + MAX_PARTICLE_SPAWNERS_COUNT * sizeof(GPUParticleEmitter));

        LABEL_BUFFER(s_particle_spawners_array);
        LABEL_BUFFER(s_particle_spawners_in);
        LABEL_BUFFER(s_particle_spawners_out);
        LABEL_BUFFER(s_new_particle_spawners);
    }

};

void GPUParticlesManager::preUpdate(float dt, EntityArray &entities)
{
}
void GPUParticlesManager::update(float dt, EntityArray &entities)
{
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Particles Update"), "Particles Update");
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
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
    glCheckError();

    //! update spawners
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Update Particle Spawners"), "Update Particle Spawners");
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, m_indirect_dispatch_update_command_buffer);
    agents::s_entity_array_ssbo.bind(ENTITY_ARRAY_BUFFER_BINDING);
    particles::s_particle_spawners_array.bind(PARTICLE_SPAWNERS_ARRAY_BUFFER_BINDING);
    particles::s_particle_spawners_in.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_OUT_BUFFER_BINDING, m_particles_out_ssbo);
    particles::s_shaders.getShader(ParticlesShaderId::SpawnParticles).setUniform("u_dt", dt);
    particles::s_shaders.getShader(ParticlesShaderId::SpawnParticles).use();
    glDispatchComputeIndirect(12 * PARTICLE_SPAWNERS_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    glCheckError();
    glPopDebugGroup();

    //! kill spawners
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Kill Particle Spawners"), "Kill Particle Spawners");
    agents::s_entity_array_ssbo.bind(ENTITY_ARRAY_BUFFER_BINDING);
    particles::s_particle_spawners_array.bind(PARTICLE_SPAWNERS_ARRAY_BUFFER_BINDING);
    particles::s_particle_spawners_in.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
    particles::s_particle_spawners_out.bind(PARTICLE_SPAWNERS_OUT_BUFFER_BINDING);
    particles::s_shaders.getShader(ParticlesShaderId::KillSpawner).use();
    glDispatchComputeIndirect(12 * PARTICLE_SPAWNERS_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    glPopDebugGroup();

    //! update command buffers on gpu
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_DRAW_DISPATCH_BUFFER_BINDING, m_indirect_draw_command_buffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_COMMAND_DISPATCH_BUFFER_BINDING, m_indirect_dispatch_update_command_buffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, m_particles_in_ssbo);
    particles::s_shaders.getShader(ParticlesShaderId::WriteCommand).use();
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
    glCheckError();

    //! update step (this adds alive particles to the particle_out buffer)
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Simulate Particles"), "Simulate Particles");
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, m_particles_in_ssbo);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_OUT_BUFFER_BINDING, m_particles_out_ssbo);
    particles::s_shaders.getShader(ParticlesShaderId::UpdateAndKillParticle).setUniform("u_dt", dt);
    particles::s_shaders.getShader(ParticlesShaderId::UpdateAndKillParticle).use();
    glDispatchComputeIndirect(12 * PARTICLE_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    glCheckError();
    glPopDebugGroup();

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_OUT_BUFFER_BINDING, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_DRAW_DISPATCH_BUFFER_BINDING, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_COMMAND_DISPATCH_BUFFER_BINDING, 0);
    glBindBufferBase(GL_UNIFORM_BUFFER, PARTICLE_SPRITE_ATLAS_UNIFORM_BINDING, 0);
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, 0);

    glPopDebugGroup();
}

void GPUParticlesManager::postUpdate(float dt, EntityArray &entities)
{
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Particles Postupdate"), "Particles Postupdate");
    //! populate the command buffer
    glCopyNamedBufferSubData(
        particles::s_new_particle_spawners.getHandle(),
        m_indirect_dispatch_update_command_buffer,
        0,
        12 * NEW_PARTICLE_SPAWNERS_COMMAND_DISPATCH_BUFFER_ID + 0,
        4);
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, m_indirect_dispatch_update_command_buffer);

    particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
    particles::s_particle_spawners_out.bind(PARTICLE_SPAWNERS_OUT_BUFFER_BINDING);
    particles::s_particle_spawners_array.bind(PARTICLE_SPAWNERS_ARRAY_BUFFER_BINDING);
    particles::s_shaders.getShader(ParticlesShaderId::SpawnParticleSpawners).use();
    glDispatchComputeIndirect(12 * NEW_PARTICLE_SPAWNERS_COMMAND_DISPATCH_BUFFER_ID);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    particles::s_new_particle_spawners.setData(4, &ZERO, 0);

    std::swap(m_particles_in_ssbo, m_particles_out_ssbo);
    swapBuffers(particles::s_particle_spawners_in, particles::s_particle_spawners_out);

    glPopDebugGroup();
}

void GPUParticlesManager::draw(Renderer &canvas, Assets &assets, const glm::mat4 &view_proj)
{
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Draw Particles"), "Draw Particles");

    glViewport(0, 0, canvas.getTargetSize().x, canvas.getTargetSize().y);

    canvas.getTarget().bind();
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_owners_ssbo);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PARTICLES_IN_BUFFER_BINDING, m_particles_in_ssbo);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, m_indirect_draw_command_buffer);
    m_tex_atlases_ubo.bind(PARTICLE_SPRITE_ATLAS_UNIFORM_BINDING);
    glCheckError();

    using bf = BlendFactor;
    setBlendParams({bf::One, bf::One, bf::One, bf::OneMinusSrcAlpha});
    particles::s_shaders.getShader(ParticlesShaderId::DrawParticle).setUniform("u_view_projection", view_proj);
    particles::s_shaders.getShader(ParticlesShaderId::DrawParticle).use();
    glCheckError();

    //! bind vao
    glBindVertexArray(m_particles_vao);

    const Texture &atlas_texture = assets.atlases.getTexture(TextureId::ParticlesAtlas);
    glActiveTexture(GL_TEXTURE0 + 0);
    glBindTexture(GL_TEXTURE_2D, atlas_texture.getHandle());

    glDrawArraysIndirect(GL_TRIANGLES, (const void *)(16u * PARTICLE_DRAW_DISPATCH_BUFFER_ID));
    glCheckError();

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
    glBindVertexArray(0);
    glCheckError();

    glPopDebugGroup();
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


