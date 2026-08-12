#include "SpriteSystem.h"

#include "Renderer.h"
#include "DrawLayer.h"

#include "Entity.h"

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