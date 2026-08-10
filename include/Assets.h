#pragma once

#include <Texture.h>
#include <Font.h>

#include "TextureAtlas.h"
#include "TextureHolder.h"
#include "Shader.h"

// #include "nlohmann/json.hpp"

struct Assets
{
    TextureHolder textures;
    std::unordered_map<std::string, std::shared_ptr<Font>> fonts;
    TextureHolder2 atlases;
    // std::unordered_map<std::string, nlohmann::json> jsons;
    //! sounds...
    ShaderProgramHolder shaders;
};

enum class LayerName
{
    Base = 0,
    Bloom = 1,
    Top = 2,
};

inline float asFloat(LayerName name)
{
    return (float)name;
}