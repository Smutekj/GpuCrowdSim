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

        comp.sprite.setPosition(entities.at(entity_id).pos);
        comp.sprite.setRotation(utils::dir2angle(entities.at(entity_id).orient));
        comp.sprite.setScale(entities.at(entity_id).scale);
    }

    Sprite sprite;
    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &[comp, entity_id] = comps[comp_id];
        comp.p_canvas->drawSprite(comp.sprite, comp.shader_id);
    }
}

void SpriteSystem::update(float dt, EntityArray &entities)
{
}