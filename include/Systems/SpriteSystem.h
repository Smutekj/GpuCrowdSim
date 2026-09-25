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
    