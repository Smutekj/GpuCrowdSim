#pragma once

#include <glm/mat4x4.hpp>

#include <cstdint>
#include <functional>

#include <Color.h>
#include <View.h>
#include <GLTypeDefs.h>
#include <Buffer.h>

#include "Entity.h"
#include "ComponentHolder.h"



using GPUDataId = uint32_t;
struct GPUParticle
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;

    alignas(8) Vec2 size;

    ColorByte color1;
    ColorByte color2;

    float angle = 0.f;
    float v1 = 0.5f;
    float v2 = 0.2f;

    float life_time = 1.f;
    float age = 0.f;

    uint owner_id;
};

struct GPUParticleEmitter
{
    std::function<GPUParticle(Vec2, EntityId, float)> emitter;
    double timer = 0.;
    float spawn_period = 0.06f;
    uint32_t spawn_count = 0;
    uint32_t max_spawn_count = 100;
    bool periodic = true;
    bool active = true;
};

struct GPUParticleUpdateData
{
    alignas(16) Color target_color1;
    alignas(16) Color target_color2;
    alignas(8) Vec2 force = {0.f, 0.f};
    alignas(8) Vec2 size_change_speed = {0.f, 0.f};
    float slow_factor = 0.f;
    float alpha_change_speed1 = 0.f;
    float alpha_change_speed2 = 0.f;
    float angle_vel = 0.f;
    uint sprite_id;
};


struct Assets;
class Renderer;
class LayersHolder;

class GPUParticlesManager
{
    static inline constexpr uint32_t PARTICLES_EMITTED_PER_FRAME_MAX_COUNT = 1000;

public:
    explicit GPUParticlesManager(Assets &assets);
    ~GPUParticlesManager();

    void initialize(Assets &assets);

    void insert(EntityId owner_id, GPUParticleEmitter particles, GPUParticleUpdateData gpu_data);
    bool erase(EntityId owner_id);

    void preUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);

    void draw(Renderer &canvas,  Assets &assets, const glm::mat4& view_proj);

    GPUParticleEmitter *getEmitterP(EntityId owner_id);
    GPUParticleEmitter &getEmitter(EntityId owner_id);

    GPUParticleUpdateData *getGPUParticlesDataP(EntityId owner_id);
    void setParticlesData(EntityId owner_id, GPUParticleUpdateData new_particles_data);

private:
    uint32_t m_emitted_particles_count = 0;
    std::array<GPUParticle, PARTICLES_EMITTED_PER_FRAME_MAX_COUNT> m_new_particles_buffer;

    Components<GPUParticleEmitter, 1000> m_emitters; //! emitters are owned by the CPU

    GPUDataId m_max_gpu_data_count = 0;
    std::unordered_map<EntityId, GPUDataId> m_entity_gpu_data_ids;
    std::vector<GPUDataId> m_free_gpu_data_ids;
    alignas(16) std::array<GPUParticleUpdateData, 1000> m_gpu_data; //!< this data is sent to GPU, it is owned by the entity contains data to update and draw particles


    //! opengl buffer handles
    GLuint m_owners_ssbo;                             //! binding 1
    GLuint m_particles_in_ssbo;                       //! binding 2
    GLuint m_particles_out_ssbo;                      //! binding 3
    GLuint m_particles_emitted_ssbo;                  //! binding 4
    GLuint m_indirect_draw_command_buffer;            //! binding 5
    GLuint m_indirect_dispatch_update_command_buffer; //! binding 6

    GLuint m_particles_vao;
    GLuint m_particles_vbo;

    GlBuffer m_tex_atlases_ubo;
    TextureArray m_textures = {};
};

namespace particles{

    void init(Assets& assets);
    
    void recompileShaders();
    extern GlBuffer s_new_particle_spawners;

}// namespace particles