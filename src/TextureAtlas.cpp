#include "TextureAtlas.h"

#include <fstream>

#include "Utils/IOUtils.h"

using json = nlohmann::json;

TextureAtlas::TextureAtlas(std::filesystem::path atlas_dir_path, std::string atlas_img_name, std::string atlas_data_name)
{
    m_atlas_path = (atlas_dir_path.string() + atlas_data_name);
    json atlas_data = utils::loadJson(m_atlas_path.c_str());

    auto &frame_array = atlas_data.at("frames");
    for (auto &frame_item : frame_array.items())
    {
        auto &frame = frame_item.value();
        std::string id = frame.at("filename");
        m_id2texture_rect[id] = parseFrame(frame.at("frame"));
    }

    m_atlas_texture = std::make_shared<Texture>(atlas_dir_path.string() + atlas_img_name);
};

TextureAtlas::TextureAtlas(std::shared_ptr<Texture> texture, const nlohmann::json &atlas_data)
    : m_atlas_texture(texture)
{
    auto &frame_array = atlas_data.at("frames");
    for (auto &frame_item : frame_array.items())
    {
        auto &frame = frame_item.value();
        std::string id = frame.at("filename");
        m_id2texture_rect[id] = parseFrame(frame.at("frame"));
    }
}

//! \brief Make atlas containing a single sprite
TextureAtlas::TextureAtlas(std::shared_ptr<Texture> texture, const std::string &frame_id)
    : m_atlas_texture(texture)
{
    m_id2texture_rect[frame_id] = {0, 0, texture->getSize().x, texture->getSize().y};
}

Rectf TextureAtlas::get(const std::string &id) const
{
    return m_id2texture_rect.at(id);
}

Texture &TextureAtlas::getTexture()
{
    return *m_atlas_texture;
}
std::shared_ptr<Texture> TextureAtlas::getTextureP()
{
    return m_atlas_texture;
}

Rectf TextureAtlas::parseFrame(const nlohmann::json &frame_data)
{
    return {frame_data.value("x", 0.f), frame_data.value("y", 0.f), frame_data.value("w", 1.f), frame_data.value("h", 1.f)};
}

bool TextureHolder2::addAtlas(std::filesystem::path file_path, std::string file_name)
{
    m_atlases.emplace_back(std::make_shared<TextureAtlas>(file_path, file_name + ".png", file_name + ".json"));

    m_atlas_ids[file_name] = m_atlases.size() - 1;

    const auto &ids = m_atlases.back()->getIds();
    for (const auto &[id, rect] : ids)
    {
        m_tex_id2atlas_id[id] = m_atlases.size() - 1;
    }

    return true;
}

bool TextureHolder2::addAtlas(std::shared_ptr<Texture> texture, const nlohmann::json &atlas_data)
{
    m_atlases.emplace_back(std::make_shared<TextureAtlas>(texture, atlas_data));

    std::string atlas_id = atlas_data.at("meta").at("image");
    atlas_id = utils::removeFileExtension(atlas_id);
    m_atlas_ids[atlas_id] = m_atlases.size() - 1;

    const auto &ids = m_atlases.back()->getIds();
    for (const auto &[id, rect] : ids)
    {
        m_tex_id2atlas_id[id] = m_atlases.size() - 1;
    }

    return true;
}
bool TextureHolder2::addAtlas(std::string prefix, std::shared_ptr<Texture> texture, const nlohmann::json &atlas_data)
{
    m_atlases.emplace_back(std::make_shared<TextureAtlas>(texture, atlas_data));

    std::string atlas_id = atlas_data.at("meta").at("image");
    atlas_id = utils::removeFileExtension(atlas_id);
    m_atlas_ids[atlas_id] = m_atlases.size() - 1;

    const auto &ids = m_atlases.back()->getIds();
    for (const auto &[id, rect] : ids)
    {
        m_tex_id2atlas_id[prefix + "_" + id] = m_atlases.size() - 1;
    }

    return true;
}

bool TextureHolder2::addTexture(const std::string &id, std::shared_ptr<Texture> texture)
{
    m_atlases.emplace_back(std::make_shared<TextureAtlas>(texture, id));
    m_atlas_ids[id] = m_atlases.size() - 1;
    m_tex_id2atlas_id[id] = m_atlases.size() - 1;
    return true;
}

const std::unordered_map<std::string, Rectf> &TextureAtlas::getIds() const
{
    return m_id2texture_rect;
}

Texture &TextureHolder2::getTexture(const std::string &id)
{
    return m_atlases.at(m_tex_id2atlas_id.at(id))->getTexture();
}
std::shared_ptr<Texture> TextureHolder2::getTextureP(const std::string &id)
{
    if (!m_tex_id2atlas_id.contains(id))
    {
        return nullptr;
    }
    return m_atlases.at(m_tex_id2atlas_id.at(id))->getTextureP();
}

TextureAtlas &TextureHolder2::getAtlas(const std::string &id)
{
    return *m_atlases.at(m_atlas_ids.at(id));
}

bool TextureHolder2::contains(const std::string &id) const
{
    return m_tex_id2atlas_id.contains(id);
}

Rectf TextureHolder2::getRect(const std::string &id) const
{
    return m_atlases.at(m_tex_id2atlas_id.at(id))->get(id);
}

Sprite TextureHolder2::getSprite(const std::string &id)
{
    Sprite new_sprite(getTexture(id));
    new_sprite.m_tex_rect = getRect(id);
    return new_sprite;
}

TextureArray TextureHolder2::getTextures(const std::string &id)
{
    Sprite new_sprite(getTexture(id));
    new_sprite.m_tex_rect = getRect(id);
    return new_sprite.m_texture_handles;
}

SpriteDrawable TextureHolder2::getSpriteDrawable(const std::string &id)
{
    SpriteDrawable new_sprite;
    Texture &tex = getTexture(id);
    Rectf tex_rect = getRect(id);
    Vec2 tex_size = tex.getSize();
    Vec2 tex_rect_size = {tex_rect.width, tex_rect.height};
    //! THE 1- thing is there because all texture atlases have 0,0 in the upper left corner. OpenGL does it in lower left.
    new_sprite.tex_coords = {tex_rect.pos_x / tex_size.x, 1. - tex_rect.pos_y / tex_size.y};
    new_sprite.tex_size = {tex_rect.height / tex_size.x, tex_rect.pos_y / tex_size.y};
    return new_sprite;
}