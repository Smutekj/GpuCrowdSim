#pragma once

#include <Texture.h>
#include <Sprite.h>
#include <Sprites.h>

#include <nlohmann/json_fwd.hpp>
#include <unordered_map>
#include <string>
#include <vector>
#include <memory>
#include <filesystem>

struct TextureAtlas
{
    TextureAtlas(std::filesystem::path atlas_dir_path, std::string atlas_img_name, std::string atlas_data_name);
    TextureAtlas(std::shared_ptr<Texture> texture, const nlohmann::json &frame_data);
    TextureAtlas(std::shared_ptr<Texture> texture, const std::string &frame_id);

    Rectf get(const std::string &id) const;
    Texture &getTexture();
    std::shared_ptr<Texture> getTextureP();

    const std::unordered_map<std::string, Rectf> &getIds() const;

private:
    Rectf parseFrame(const nlohmann::json &frame_data);

private:
    std::shared_ptr<Texture> m_atlas_texture;
    std::unordered_map<std::string, Rectf> m_id2texture_rect;
    std::filesystem::path m_atlas_path;
};

//! \class TextureHolder
//! \brief holds textures based on id given by string
class TextureHolder2
{
    template <typename EnumType>
    struct Registration : public RegistrationI
    {
        static inline bool registered = false;
    };

public:
    bool addAtlas(std::filesystem::path file_path, std::string file_name);
    bool addAtlas(std::shared_ptr<Texture> texture, const nlohmann::json &atlas_data);
    bool addAtlas(std::string atlas_id, std::shared_ptr<Texture> texture, const nlohmann::json &atlas_data);
    bool addTexture(const std::string &id, std::shared_ptr<Texture> texture);

    TextureAtlas &getAtlas(const std::string &id);

    Texture &getTexture(const std::string &id);
    std::shared_ptr<Texture> getTextureP(const std::string &id);
    bool contains(const std::string &id) const;
    Rectf getRect(const std::string &id) const;
    Sprite getSprite(const std::string &id);
    SpriteDrawable getSpriteDrawable(const std::string &id);
    TextureArray getTextures(const std::string &id);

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
    Texture &getSpriteDrawable(EnumType id)
    {
        assert(isSpriteIdRegistered<EnumType>());
        assert((std::size_t)id < m_textures.size());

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
        m_sprite_entries.resize(EnumType::Count);
        Registration<SpriteDrawable, EnumType>::registered = true;
    }
    template <
        class EnumType,
        class = typename std::enable_if_t<std::is_enum_v<EnumType>>>
    void registerTextureId()
    {
        m_textures.resize(EnumType::Count);
        Registration<Texture, EnumType>::registered = true;
    }

    template <class EnumType>
    bool isSpriteIdRegistered()
    {
        return Registration<SpriteDrawable, EnumType>::registration;
    }
    template <class EnumType>
    bool isTextureIdRegistered()
    {
        return Registration<Texture, EnumType>::registration;
    }

    struct SpriteEntry
    {
        std::size_t tex_id;
        Rectf tex_rect;
    };

private:
    std::vector<Texture> m_textures;
    std::vector<SpriteEntry> m_sprite_entries;

    std::vector<std::shared_ptr<TextureAtlas>> m_atlases;
    std::unordered_map<std::string, std::size_t> m_tex_id2atlas_id;
    std::unordered_map<std::string, std::size_t> m_atlas_ids;

    std::filesystem::path m_resources_path;
};
