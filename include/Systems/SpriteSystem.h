#pragma once

#include <span>
#include <tuple>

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
    std::function<GPUParticle(Vec2, float)> emitter;
    double timer = 0.;
    float spawn_period = 0.06f;
    uint32_t spawn_count = 0;
    uint32_t max_spawn_count = 100;
    bool periodic = true;
    bool active = true;
};

struct GPUParticleUpdateData
{
    Vec2 force = {0.f, 0.f};
    float slow_factor = 0.f;
    //! some other stuff
};

#include "Shader.h"

class GPUParticlesManager
{
    static inline constexpr uint PARTICLES_MAX_COUNT = 100000;
    static inline constexpr uint PARTICLES_EMITTED_PER_FRAME_MAX_COUNT = 1000;

public:
    explicit GPUParticlesManager(Assets &assets);
    ~GPUParticlesManager();

    void initialize();

    void insert(EntityId owner, GPUParticleEmitter particles);
    void update(float dt, EntityArray &entities);
    void draw(Renderer &canvas, View view, Assets &assets);

private:
    uint32_t m_emitted_particles_count = 0;
    alignas(8) std::array<GPUParticle, PARTICLES_EMITTED_PER_FRAME_MAX_COUNT> m_new_particles_buffer;

    Components<GPUParticleEmitter, 1000> m_emitters;
    utils::ArrayList<GPUParticleUpdateData, EntityId, 1000> m_gpu_data; //!< this data is sent to GPU
                                                                        //

    ShaderProgram &m_update_shader;
    ShaderProgram &m_emit_shader;
    ShaderProgram &m_write_command_shader;

    GLuint m_owners_ssbo;                             //! binding 1
    GLuint m_particles_in_ssbo;                       //! binding 2
    GLuint m_particles_out_ssbo;                      //! binding 3
    GLuint m_particles_emitted_ssbo;                  //! binding 4
    GLuint m_indirect_draw_command_buffer;            //! binding 5
    GLuint m_indirect_dispatch_update_command_buffer; //! binding 6

    GLuint m_particles_vao;
    GLuint m_particles_vbo;
};