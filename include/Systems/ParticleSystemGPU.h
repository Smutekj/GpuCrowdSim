#pragma once

#include <glm/mat4x4.hpp>

#include <cstdint>
#include <functional>
#include <string>

#include <algorithm>
#include <cmath>

#include <Color.h>
#include <View.h>
#include <GLTypeDefs.h>
#include <Buffer.h>

#include "Entity.h"
#include "ComponentHolder.h"
#include "GPUBridge.h"
#include "../Resources/Shaders/particles/commonBindings.h"

using GPUDataId = uint32_t;
enum class ParticleType : uint32_t
{
    Sprite = PARTICLE_TYPE_SPRITE,
    RoundedRect = PARTICLE_TYPE_ROUNDED_RECT,
    Triangle = PARTICLE_TYPE_TRIANGLE,
};

struct GPUParticle
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;

    alignas(8) Vec2 size;

    ColorByte color1;
    ColorByte color2;

    float angle = 0.f;
    uint32_t v1_v2 = 0u;

    float life_time = 1.f;
    float age = 0.f;

    uint owner_id;
    ParticleType type = ParticleType::Sprite;
};

MAKE_GETSET2(GPUParticle, V1, v1_v2, 0, 16, 0.f, 1.f);
MAKE_GETSET2(GPUParticle, V2, v1_v2, 16, 16, 0.f, 1.f);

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
    Vec2 force = {0.f, 0.f};
    Vec2 final_size_factor = {0.f, 0.f};
    float slow_factor = 0.f;
    float alpha_change_speed1 = 0.f;
    float alpha_change_speed2 = 0.f;
    float angle_vel = 0.f;
    uint sprite_id = 0;
    ParticleType type = ParticleType::Sprite;
};

struct ParticleOwner
{
    std::string name;
    uint32_t next;
};
struct ParticleOwnersStorage
{
    uint32_t alive_count = 0;
    std::array<GPUParticleUpdateData, PARTICLE_DEFINITIONS_MAX_COUNT> data;
    std::array<ParticleOwner, PARTICLE_DEFINITIONS_MAX_COUNT> owners;

    GPUParticleUpdateData* getOwner(uint32_t owner_id)
    {
        if(owner_id >= owners.size())
        {
            return nullptr;
        }

        return &data.at(owner_id);
    }
   GPUParticleUpdateData* getOwner(std::string name)
    {
        auto it = std::find_if(begin(owners), begin(owners) + alive_count, [&](auto &a)
                     { return a.name == name; });
        if(it == begin(owners) + alive_count)
        {
            return nullptr;
        }
        std::size_t index = it - begin(owners);
        return &(data.at(index));
    }
    uint32_t addOwner(GPUParticleUpdateData new_data, std::string name)
    {
        if (alive_count >= owners.size())
        {
            return owners.size();
        }

        uint32_t new_id = alive_count;
        alive_count++;

        data.at(new_id) = new_data;
        owners.at(new_id).name = name;

        return new_id;
    }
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
    void deinit();

    void insert(EntityId owner_id, GPUParticleEmitter particles);
    bool erase(EntityId owner_id);

    void preUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);

    void draw(Renderer &canvas, Assets &assets, const glm::mat4 &view_proj);

    GPUParticleEmitter *getEmitterP(EntityId owner_id);
    GPUParticleEmitter &getEmitter(EntityId owner_id);

private:
    uint32_t m_emitted_particles_count = 0;
    std::array<GPUParticle, PARTICLES_EMITTED_PER_FRAME_MAX_COUNT> m_new_particles_buffer;

    Components<GPUParticleEmitter, 1000> m_emitters; //! emitters are owned by the CPU

    GlBuffer m_particles_emitted_ssbo;                  //! binding 4
    GlBuffer m_indirect_draw_command_buffer;            //! binding 5
    GlBuffer m_indirect_dispatch_update_command_buffer; //! binding 6

    GLuint m_particles_vao;
    GlBuffer m_particles_vbo;

    GlBuffer m_tex_atlases_ubo;
    TextureArray m_textures = {};
};

namespace particles
{

    void init(Assets &assets);
    void deinit();
    
    void setOwners(ParticleOwnersStorage& particles);

    void recompileShaders();
    extern GlBuffer s_new_particle_spawners;
    extern GlBuffer s_particles_in_ssbo;                       
    extern GlBuffer s_particles_out_ssbo;                     
    extern GlBuffer s_particle_owners_ubo;                     

} // namespace particles