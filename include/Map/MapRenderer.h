#pragma once

#include <vector>
#include <memory>

#include <Color.h>
#include <IncludesGl.h>

#include "Chunk.h"

class Renderer;
class Assets;
class Shader;
class ShaderProgram;

namespace render
{
   DESCRIBED_ENUM(
       MapShaderId,
       int,
       Tiles,
       TilesShiny,
       LightEnvironment,
       LightEnvironmentShiny,
       LightSimulation,
       LightAdd,
       Count);

   struct LightSource
   {
      utils::Vector2f pos;
      float radius;
      Color color;
   };

   struct LightProperties
   {
      LightProperties();

      float absorptivity;
      float diffusivity;
      Color ambient_light;
      float cutoff;
      float hardness;
      int simulation_iterations;
      
      float shininess;
   };

   void init(Assets &assets, int width, int height);
   void updateTileMapOnGpu();
   void deinit();

   void clearLight(Color color);
   void renderMap(Rectf bounds,
                  Renderer &canvas,
                  Renderer &shiny_canvas,
                  Assets &assets);
   void renderLights(Vec2 player_pos,
                     Renderer &canvas,
                     Assets &assets,
                     const std::vector<LightSource> &lights);

   ShaderProgram &getShader(MapShaderId id);

   extern LightProperties s_light_properties;

   extern GLuint s_map_ssbo;

}; // namespace render