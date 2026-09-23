#include "TextureAtlas.h"

#include <fstream>

#include "Utils/IOUtils.h"
#include "Assets.h"

void TextureHolder2::addTexture(uint32_t id, Texture &&texture)
{
    assert(id < m_textures.size());
    m_textures.at(id) = std::move(texture);
}

void TextureHolder2::addSprite(uint32_t texture_id,
                               std::size_t sprite_id,
                               Rectf rect,
                               const std::string &sprite_name)
{
    m_sprite_entries.at(sprite_id) = {texture_id, (uint32_t)m_atlases.at(texture_id).size(), rect};
    m_atlases.at(texture_id).emplace_back(texture_id, rect, sprite_name);
}

Rectf TextureHolder2::getRect(uint32_t sprite_id) const
{
    return m_sprite_entries.at(sprite_id).tex_rect;
}

Rectf TextureHolder2::getNormalizedRect(uint32_t sprite_id) const
{
    Rectf rect = m_sprite_entries.at(sprite_id).tex_rect;
    Vec2 tex_size = m_textures.at(m_sprite_entries.at(sprite_id).tex_id).getSize();
    return {rect.pos_x / tex_size.x,
            rect.pos_y / tex_size.y,
            rect.width / tex_size.x,
            rect.height / tex_size.y};
}

TextureArray TextureHolder2::getTextures(std::size_t id) const
{
    return {m_textures.at(m_sprite_entries.at(id).tex_id).getHandle(), 0};
}

uint32_t TextureHolder2::getSpriteAtlasIndex(uint32_t sprite_id) const
{
    return m_sprite_entries.at(sprite_id).atlas_id;
}

TextureArray TextureHolder2::getTextures(const char *sprite_id) const
{
    return getTextures(spriteId(sprite_id));
}

Sprite TextureHolder2::getSprite(const char *id) const
{
    SpriteDrawable drawable = getSpriteDrawable(spriteId(id));
    SpriteEntry entry = m_sprite_entries.at(spriteId(id));
    Sprite sprite(m_textures.at(entry.tex_id));
    sprite.m_tex_rect = entry.tex_rect;
    return sprite;
}

SpriteDrawable TextureHolder2::getSpriteDrawable(const char *id) const
{
    return getSpriteDrawable(spriteId(id));
}

SpriteDrawable TextureHolder2::getSpriteDrawable(std::size_t id) const
{
    assert(id < m_sprite_entries.size());

    SpriteEntry entry = m_sprite_entries.at(id);
    SpriteDrawable new_sprite;
    const Texture &tex = m_textures.at(entry.tex_id);
    Rectf tex_rect = entry.tex_rect;
    Vec2 tex_size = tex.getSize();
    new_sprite.scale = {tex_size.x / 2.f, tex_size.y / 2.f};
    //! THE 1- thing is there because all texture atlases have 0,0 in the upper left corner. OpenGL does it in lower left.
    new_sprite.tex_coords = {tex_rect.pos_x / tex_size.x, 1.f - tex_rect.pos_y / tex_size.y};
    new_sprite.tex_size = {tex_rect.width / tex_size.x, tex_rect.height / tex_size.y};
    return new_sprite;
}