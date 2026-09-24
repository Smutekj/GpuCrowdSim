#pragma once

#include <span>
#include <tuple>

#include "Buffer.h"

#include "Components.h"
#include "ComponentHolder.h"
#include "System.h"
#include "ArrayOfLists.h"

class LayersHolder;
class Assets;

class SpriteSystem : public SystemI<SpriteSystem, SpriteComponent>
{
public:
    SpriteSystem(LayersHolder &layers);

    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
    LayersHolder &m_layers;
};

class RectSystem : public SystemI<RectSystem, RectComponent>
{
public:
    RectSystem(LayersHolder &layers);

    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
    LayersHolder &m_layers;
};

#include "Particles.h"

class ParticleManager
{
public:
    void update(float dt, EntityArray &entities)
    {
        // for (m_sprite_particles.getSpan())
        //     {

        //     }
    }
    void draw(Renderer &canvas);

    template <class Drawable>
    void insert(Particles2<Drawable> particles, EntityId owner)
    {
        if constexpr (std::is_same_v<Drawable, SpriteDrawable>)
        {
            m_sprite_particles.insert(particles, owner);
        }
        else
        {
            m_rect_particles.insert(particles, owner);
        }
    }

    void erase(EntityId owner)
    {
        if (m_sprite_particles.contains(owner))
        {
            m_sprite_particles.erase(owner);
        }
        if (m_rect_particles.contains(owner))
        {
            m_rect_particles.erase(owner);
        }
    }

private:
    Components<Particles2<SpriteDrawable>, 1000> m_sprite_particles;
    Components<Particles2<BlurredRect>, 1000> m_rect_particles;
};

using GPUDataId = uint32_t;
struct GPUParticle
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;
    alignas(8) Vec2 acc;

    alignas(8) Vec2 size;

    alignas(16) Color color1;
    alignas(16) Color color2;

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
    alignas(8) Vec2 size_change_speed = {0.f};
    float slow_factor = 0.f;
    float alpha_change_speed1 = 0.f;
    float alpha_change_speed2 = 0.f;
    float angle_vel = 0.f;
    uint sprite_id;
};

class Shader;
class GPUParticlesManager
{
    static inline constexpr uint PARTICLES_MAX_COUNT = 100000;
    static inline constexpr uint PARTICLES_EMITTED_PER_FRAME_MAX_COUNT = 1000;

public:
    explicit GPUParticlesManager(Assets &assets);
    ~GPUParticlesManager();

    void initialize(Assets &assets);

    void insert(EntityId owner_id, GPUParticleEmitter particles, GPUParticleUpdateData gpu_data);
    bool erase(EntityId owner_id);
    void preUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void draw(Renderer &canvas, View view, Assets &assets);

    GPUParticleEmitter *getEmitterP(EntityId owner_id);
    GPUParticleEmitter &getEmitter(EntityId owner_id);

    GPUParticleUpdateData *getGPUParticlesDataP(EntityId owner_id);
    void setParticlesData(EntityId owner_id, GPUParticleUpdateData new_particles_data);

private:
    uint32_t m_emitted_particles_count = 0;
    alignas(8) std::array<GPUParticle, PARTICLES_EMITTED_PER_FRAME_MAX_COUNT> m_new_particles_buffer;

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

    TextureArray m_textures = {};
};

class TentaclesSystem : public SystemI<TentaclesSystem, TentaclesComponent>
{

public:
    TentaclesSystem(LayersHolder &layers, Assets &assets);

    void preUpdate(float dt, EntityArray &entities) {}
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);

    //!  dy = dt * v0
    //!  dv = dt * (y_target + k3 * v_target - y1 - k1 * v0) / k2
    void animateTentacle(const Entity &parent, TentaclesComponent &comp, float dt, float t);
    void drawTentacle(const TentaclesComponent &tentacle, const Entity &entity, Renderer &canvas);

private:
    double m_time = 0.;
    LayersHolder &m_layers;
    Assets &m_assets;
};

class FrameBuffer;
class LightSourceSystem : public SystemI<LightSourceSystem, LightSourceComponent>
{

public:
    LightSourceSystem(Assets &assets);

    void initializeBuffer(FrameBuffer &light_buffer);

    void preUpdate(float dt, EntityArray &entities) {}
    void update(float dt, EntityArray &entities) {}
    void postUpdate(float dt, EntityArray &entities);

private:
    Renderer m_light_canvas;
    Assets &m_assets;
};


namespace particles{

    void init(Assets& assets);
    
    extern GlBuffer s_particle_spawners_array;
    extern GlBuffer s_particle_spawners_out;
    extern GlBuffer s_particle_spawners_in;

}// namespace particles
    