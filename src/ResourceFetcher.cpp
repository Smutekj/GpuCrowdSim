#include "ResourceFetcher.h"

#include "SoundSystem.h"
#include "Utils/Logging.h"

#include <filesystem>
#include <fstream>
#include <iostream>

#include "Components.h"
#include "serializers.h"
#if defined(__EMSCRIPTEN__)
#include <emscripten/html5.h>
#include <emscripten/fetch.h>
#endif
#include "Utils/IOUtils.h"

ResourceFetcher::ResourceFetcher(nlohmann::json meta_data, Assets &assets, int to_fetch_count, bool local)
    : m_id(meta_data.at("id")),
      m_url(meta_data.value("path", "")),
      m_to_fetch_count(to_fetch_count),
      m_is_local(local),
      m_meta_data(meta_data),
      m_assets_holder(assets)
{
}

#if defined(__EMSCRIPTEN__)
void onLoadSuccess2(emscripten_fetch_t *fetch)
{
    ResourceFetcher &resource_info = *(ResourceFetcher *)fetch->userData;
    try
    {
        resource_info.initialize((const unsigned char *)fetch->data, fetch->numBytes);
    }
    catch (std::exception &e)
    {
        // std::cout << "Failed to fetch resource: " << resource_info.m_id << " " << e.what() << std::endl;
    }

    emscripten_fetch_close(fetch); // Free data associated with the fetch.
}
#endif

void ResourceFetcher::doFetch()
{
    if (m_is_local)
    {
        std::string local_path = m_url;
        std::filesystem::path url = std::string{RESOURCES_DIR} + local_path;
        auto file_bytes = utils::loadBuffer(url.c_str());
        initialize((const unsigned char *)file_bytes.data(), file_bytes.size());
    }
    else
    {
#if defined(EMSCRIPTEN)
        emscripten_fetch_attr_t attr;
        emscripten_fetch_attr_init(&attr);
        attr.userData = (void *)(this);
        strcpy(attr.requestMethod, "GET");
        attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY | EMSCRIPTEN_FETCH_PERSIST_FILE;
        attr.onsuccess = onLoadSuccess2;
        attr.onerror = [](emscripten_fetch_t *fetch)
        {
            // std::cout << "ASSET " << " not loaded! " << std::endl;
            emscripten_fetch_close(fetch);
        };
        // std::string url = "/Portfolio/SpaceTunnel/Resources/" + m_url.string();
        std::string url = "/Resources/" + m_url.string();
        std::cout << "Fetching: " << url << std::endl;
        emscripten_fetch(&attr, url.c_str());
#endif
    }
}

void ResourceFetcher::initialize(const unsigned char *data, std::size_t num_bytes)
{
    initializeImpl(data, num_bytes);
    m_on_load_success(data, num_bytes);
    m_loaded = true;
    m_to_fetch_count--;
}

bool ResourceFetcher::isLoaded() const
{
    return m_to_fetch_count == 0;
}

FontFetcher::FontFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 1, local) {}

void FontFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{
    std::string font_name = m_meta_data["id"];
    if (!m_meta_data.contains("charmap"))
    {
        int font_size = m_meta_data.value("size", 16);
        FreetypeMode font_mode = (FreetypeMode)m_meta_data.value("mode", 5);
        FontParams sdf_params;
        if (m_meta_data.contains("sdfParams"))
        {
            const nlohmann::json &params = m_meta_data.at("sdfParams");
            sdf_params.smooth_min = params.value("smooth_min", 0.465);
            sdf_params.smooth_max = params.value("smooth_max", 0.59);
            sdf_params.glow_min = params.value("glow_min", -0.1);
            sdf_params.glow_max = params.value("glow_max", 0.6);
            sdf_params.outline = params.value("outline", 0);
            sdf_params.smooth_edges = params.value("smooth_edges", 1);
            sdf_params.outer_glow = params.value("outer_glow", 1);
            sdf_params.outline_min0 = params.value("outline_min0", 0.45);
            sdf_params.outline_min1 = params.value("outline_min1", 0.48);
            sdf_params.outline_max0 = params.value("outline_max0", 0.495);
            sdf_params.outline_max1 = params.value("outline_max1", 0.53);
            sdf_params.thick = params.value("thick", 0.485);
        }
        auto font = std::make_shared<::Font>(data, num_bytes, font_size, font_mode, sdf_params);
        m_assets_holder.fonts[font_name] = font;
        return;
    }
    auto font = std::make_shared<::Font>(data, num_bytes);
    m_assets_holder.fonts[font_name] = font;

    ResourceFetcher *json_fetcher = new ResourceFetcher{m_meta_data, m_assets_holder, m_is_local};
    json_fetcher->m_id = m_id;
    json_fetcher->m_url = m_meta_data["charmap"].get<std::string>();
    json_fetcher->m_on_load_success = [this, json_fetcher, id = m_id, font](const unsigned char *data, std::size_t num_bytes)
    {
        font->loadCharMapFromBytes(data, num_bytes);
        m_to_fetch_count--;
        // delete json_fetcher;
    };
    json_fetcher->doFetch();
}

BOOST_DESCRIBE_STRUCT(TextureOptions, (), (wrap_x, wrap_y));

TextureFetcher::TextureFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 1, local) {}

void TextureFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{
    auto options = deserialize<TextureOptions>(m_meta_data["options"]);
    std::string id = m_meta_data["id"];
    std::size_t tex_id = (std::size_t)stringToEnum<TextureId>(id);
    Texture texture{data, num_bytes, options};
    Vec2 tex_size = texture.getSize();
    m_assets_holder.atlases.addTexture(tex_id, std::move(texture));
    m_assets_holder.atlases.addSprite(tex_id, spriteId(id.c_str()), Rectf{0, 0, tex_size.x, tex_size.y}, id);
}

JsonFetcher::JsonFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 1, local) {}

void JsonFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{

    // m_assets_holder.textures.add(id + "-atlas", data, num_bytes);
}
SoundFetcher::SoundFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 1, local) {}

void SoundFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{
    SoundSystem::registerSound(m_id, data, num_bytes);
}
MusicFetcher::MusicFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 1, local) {}

const static std::unordered_map<std::string, Mix_MusicType> EXTENSION_TO_FORMAT = {
    {".mp3", Mix_MusicType::MUS_MP3},
    {".ogg", Mix_MusicType::MUS_OGG},
    {".flac", Mix_MusicType::MUS_FLAC},
    {".wav", Mix_MusicType::MUS_WAV},
    {".wavpack", Mix_MusicType::MUS_WAVPACK}};

void MusicFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{
    std::string extension = m_url.extension();
    if (EXTENSION_TO_FORMAT.contains(extension))
    {
        SoundSystem::registerMusic(m_id, data, num_bytes, EXTENSION_TO_FORMAT.at(extension));
    }
    else
    {
        std::cout << "Music extension: " << extension << " not supported!" << std::endl;
    }
}

TextureAtlasFetcher::TextureAtlasFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 2, local) {}

void TextureAtlasFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{
    TextureOptions options;
    options.wrap_x = TexWrapParam::Repeat;
    options.wrap_y = TexWrapParam::Repeat;
    // m_assets_holder.textures.add(id + "-atlas", data, num_bytes, options);

    Texture new_texture(data, num_bytes, options);
    std::string id = m_meta_data["id"];
    std::size_t texture_id = (std::size_t)stringToEnum<TextureId>(id);
    m_assets_holder.atlases.addTexture(texture_id, std::move(new_texture));

    m_json_fetcher = std::make_unique<JsonFetcher>(m_meta_data, m_assets_holder, m_is_local);
    m_json_fetcher->m_id = m_id;
    m_json_fetcher->m_url = m_meta_data["json_path"].get<std::string>();
    m_json_fetcher->m_on_load_success = [=, this](const unsigned char *data, std::size_t num_bytes)
    {
        nlohmann::json atlas_data = nlohmann::json::parse(data, data + num_bytes);
        auto &frame_array = atlas_data.at("frames");
        for (auto &frame_data : frame_array)
        {
            std::string id_string = frame_data.at("filename");
            std::size_t sprite_id = spriteId(id_string.c_str());
            Rectf rect = {frame_data.at("frame").value("x", 0.f),
                          frame_data.at("frame").value("y", 0.f),
                          frame_data.at("frame").value("w", 1.f),
                          frame_data.at("frame").value("h", 1.f)};
            m_assets_holder.atlases.addSprite(texture_id, sprite_id, rect, id_string);
        }
        // try
        // {
        //     m_assets_holder.atlases.addAtlas(m_assets_holder.textures.get(id + "-atlas"), atlas_data);
        // }
        // catch (std::exception &e)
        // {
        //     LOGE("Failed to load texture atlas! \n %s", e.what());
        // }
        m_to_fetch_count--;
    };
    m_json_fetcher->doFetch();
}

AnimationFetcher::AnimationFetcher(nlohmann::json meta_data, Assets &assets, bool local)
    : ResourceFetcher(meta_data, assets, 2, local) {}

void AnimationFetcher::initializeImpl(const unsigned char *data, std::size_t num_bytes)
{
    assert(false);

    std::string id = m_meta_data["id"];
    m_assets_holder.textures.add(id + "-atlas", data, num_bytes);

    m_json_fetcher = std::make_unique<JsonFetcher>(m_meta_data, m_assets_holder, m_is_local);
    m_json_fetcher->m_id = m_id;
    m_json_fetcher->m_url = m_meta_data["json_path"].get<std::string>();
    m_json_fetcher->m_on_load_success = [this, id = m_id](const unsigned char *data, std::size_t num_bytes)
    {
        nlohmann::json atlas_data = nlohmann::json::parse(data, data + num_bytes);
        try
        {
            // std::cout << "Atlas " << id << " success!" << std::endl;
        }
        catch (std::exception &e)
        {
            // std::cout << e.what() << std::endl;
        }
        m_to_fetch_count--;
    };
    m_json_fetcher->doFetch();
}
std::shared_ptr<ResourceFetcher> makeFetcher(const std::string &type_name,
                                             nlohmann::json meta_data,
                                             Assets &assets,
                                             bool local)
{
    if (type_name == "Font")
    {
        return std::make_shared<FontFetcher>(meta_data, assets, local);
    }
    else if (type_name == "Sound")
    {
        return std::make_shared<SoundFetcher>(meta_data, assets, local);
    }
    else if (type_name == "Music")
    {
        return std::make_shared<MusicFetcher>(meta_data, assets, local);
    }
    else if (type_name == "Texture")
    {
        return std::make_shared<TextureFetcher>(meta_data, assets, local);
    }
    else if (type_name == "Atlas")
    {
        return std::make_shared<TextureAtlasFetcher>(meta_data, assets, local);
    }
    else if (type_name == "Animation")
    {
        return std::make_shared<AnimationFetcher>(meta_data, assets, local);
    }
    return nullptr;
}