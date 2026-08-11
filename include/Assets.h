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
               LaserAim,
               BlurredRect,
               Count);

BOOST_DESCRIBE_ENUM(ShaderType, Vertex, Fragment, Compute);

DESCRIBED_ENUM(TextureId,
               int,
               CONFIG_TEXTURE_IDS,
               Count)


struct Assets
{
    TextureHolder textures;
    std::unordered_map<std::string, std::shared_ptr<Font>> fonts;
    TextureHolder2 atlases;
    // std::unordered_map<std::string, nlohmann::json> jsons;
    //! sounds...
    ShaderProgramHolder shaders;
};
