#pragma once

#include "boost/describe.hpp"

#include <Texture.h>
#include <Font.h>

#include "TextureAtlas.h"
#include "TextureHolder.h"
#include "Shader.h"

#include "Settings.h"
// #include "nlohmann/json.hpp"

DESCRIBED_ENUM(ShaderId,
               int,
               RoundedRect,
               SmoothLine,
               Field,
               HealthBar,
               UiBackground,
               FuelBar,
               UiCooldownButton,
               WaterEffect,
               WaterEffectGPU,
               ElectroWall,
               Blob,
               BlackHole,
               FieryBlob,
               LightningBolt,
               LightCircle,
               MiningLaser,
               LaserAim,
               BlurredRect,
               UpdateParticles,
               EmitParticles,
               DrawParticles,
               WriteCommandBuffersParticles,
               Count);

BOOST_DESCRIBE_ENUM(ShaderType, Vertex, Fragment, Compute);

DESCRIBED_ENUM(TextureId,
               int,
               CONFIG_TEXTURE_IDS,
               Count);

//! this is bullshit only because BOOST_DESCRIBE has a limit of 64 for enums
constexpr std::array SPRITE_IDS_ARRAY = {
    CONFIG_SPRITE_IDS
};

template <size_t N>
constexpr std::size_t index_of(const std::array<const char*, N> &arr,
                          std::string_view value)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        if (std::string_view{arr[i]} == value)
        {
            return i;
        }
    }

    return N;
}

constexpr std::size_t spriteId(const char* id)
{
    return index_of(SPRITE_IDS_ARRAY, id);
}


struct Assets
{
    TextureHolder textures;
    std::unordered_map<std::string, std::shared_ptr<Font>> fonts;
    TextureHolder2 atlases;
    // std::unordered_map<std::string, nlohmann::json> jsons;
    //! sounds...
    ShaderProgramHolder shaders;
};
