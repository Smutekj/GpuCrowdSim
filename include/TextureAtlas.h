#pragma once

#include <Texture.h>
#include <Sprite.h>
#include <Sprites.h>

#include <unordered_map>
#include <string>
#include <vector>
#include <memory>
#include <filesystem>

struct SpriteEntry
{
    uint32_t tex_id;
    uint32_t atlas_id;
    Rectf tex_rect;
};
struct AtlasEntry
{
    uint32_t tex_id;
    Rectf tex_rect;
    std::string sprite_name;
};

//! \class TextureHolder
//! \brief holds textures based on id given by string
class TextureHolder2
{
    template <class T, typename EnumType>
    struct Registration
    {
        static inline bool registered = false;
    };

public:
    void addTexture(uint32_t id, Texture &&texture);
    void addSprite(uint32_t texture_id,
            std::size_t sprite_id,
            Rectf rect,
            const std::string& sprite_name);

    Rectf getRect(uint32_t id) const;
    Rectf getNormalizedRect(uint32_t sprite_id) const;
    Sprite getSprite(const char *id) const;
    SpriteDrawable getSpriteDrawable(const char *id) const;
    SpriteDrawable getSpriteDrawable(std::size_t id) const;
    TextureArray getTextures(std::size_t id) const;
    TextureArray getTextures(const char *sprite_id) const;
    uint32_t getSpriteAtlasIndex(uint32_t sprite_id)const;

    template <
        class EnumType,
        class = typename std::enable_if_t<std::is_enum_v<EnumType>>>
    Texture &getTexture(EnumType id) 
    {
        assert(isTextureIdRegistered<EnumType>());
        assert((std::size_t)id < m_textures.size());

        return m_textures.at((std::size_t)id);
    }

    template <
        class EnumType,
        class = typename std::enable_if_t<std::is_enum_v<EnumType>>>
    const std::vector<AtlasEntry> &getAtlas(EnumType id) const
    {
        assert(isTextureIdRegistered<EnumType>());
        assert((std::size_t)id < m_textures.size());

        return m_atlases.at((std::size_t)id);
    }

    template <
        class EnumType,
        class = typename std::enable_if_t<std::is_enum_v<EnumType>>>
    SpriteDrawable getSpriteDrawable(EnumType id) const
    {
        assert(isSpriteIdRegistered<EnumType>());
        assert((std::size_t)id < m_sprite_entries.size());

        SpriteEntry entry = m_sprite_entries.at((std::size_t)id);
        SpriteDrawable new_sprite;
        Texture &tex = getTexture(id);
        Rectf tex_rect = entry.tex_rect;
        Vec2 tex_size = tex.getSize();
        Vec2 tex_rect_size = {tex_rect.width, tex_rect.height};
        //! THE 1- thing is there because all texture atlases have 0,0 in the upper left corner. OpenGL does it in lower left.
        new_sprite.tex_coords = {tex_rect.pos_x / tex_size.x, 1. - tex_rect.pos_y / tex_size.y};
        new_sprite.tex_size = {tex_rect.height / tex_size.x, tex_rect.pos_y / tex_size.y};
        return new_sprite;
    }

    template <
        class EnumType,
        class = typename std::enable_if_t<std::is_enum_v<EnumType>>>
    void registerSpriteId()
    {
        m_sprite_entries.resize((std::size_t)EnumType::Count);
        Registration<SpriteDrawable, EnumType>::registered = true;
    }
    template <
        class EnumType,
        class = typename std::enable_if_t<std::is_enum_v<EnumType>>>
    void registerTextureId()
    {
        m_textures.resize((std::size_t)EnumType::Count);
        m_atlases.resize(m_textures.size());
        Registration<Texture, EnumType>::registered = true;
    }

    template <class EnumType>
    bool isSpriteIdRegistered() const
    {
        return Registration<SpriteDrawable, EnumType>::registration;
    }
    template <class EnumType>
    bool isTextureIdRegistered() const
    {
        return Registration<Texture, EnumType>::registered;
    }

private:
    std::vector<Texture> m_textures;
    std::vector<SpriteEntry> m_sprite_entries;

    std::vector<std::vector<AtlasEntry>> m_atlases;

    std::filesystem::path m_resources_path;
};
