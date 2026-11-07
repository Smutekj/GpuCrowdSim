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

#ifndef DEBUG
#define DEBUG 1
#endif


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
    m_light_canvas.m_view = render::getLightBufferView(g_map);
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