#include "SpriteSystem.h"

#include "Renderer.h"
#include "DrawLayer.h"
#include "Particles.h"

SpriteSystem::SpriteSystem(utils::ContiguousColony<SpriteComponent, int> &sprites,
                           LayersHolder &layers)
    : m_components(sprites),
      m_layers(layers)
{
}

void SpriteSystem::preUpdate(float dt, EntityArray &entities)
{
}
void SpriteSystem::postUpdate(float dt, EntityArray &entities)
{
    auto &comps = m_components.data;
    auto &ids = m_components.data_ind2id;
    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &comp = comps[comp_id];
        comp.sprite.setPosition(entities.at(ids[comp_id]).pos);
        comp.sprite.setRotation(utils::dir2angle(entities.at(ids[comp_id]).orient));
        comp.sprite.setScale(entities.at(ids[comp_id]).scale);
    }

    Sprite sprite;
    for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
    {
        auto &comp = comps[comp_id];
        comp.p_canvas->drawSprite(comp.sprite, comp.shader_id);
    }
}

void SpriteSystem::update(float dt)
{
}