#pragma once

#include <vector>
#include <memory>

#include <glm/fwd.hpp>

#include <Color.h>
#include <IncludesGl.h>
#include <View.h>

#include "Chunk.h"

class Camera3D;
class Renderer;
class Assets;
class Shader;
class ShaderProgram;
class FrameBuffer;

namespace render
{
   DESCRIBED_ENUM(
       MapShaderId,
       int,
       Tiles,
       Ground,
       TilesShiny,
       TilesShadow,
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
   void renderMap(Rectf bounds, Renderer &canvas, Renderer &shiny_canvas, Assets &assets, const glm::mat4 &view_proj, const glm::mat4 &light_view);
   void renderMapShadow(Renderer &canvas, Assets &assets, const glm::mat4 &view_proj);
   void renderLights(Vec2 player_pos, Renderer &canvas, const glm::mat4 &view_proj, Assets &assets);

   ShaderProgram &getShader(MapShaderId id);
   FrameBuffer &getLightBuffer();
   View getLightBufferView();

   void recompileShaders();

   extern GLint s_lights_canvas_target_id;
   extern LightProperties s_light_properties;
   extern GLuint s_map_ssbo;
   extern std::array<Rectf, (int)TileType::Count> g_tile_atlas;
   extern float g_drop_shadow_offset;
   extern float g_shadow_color_factor;

}; // namespace render