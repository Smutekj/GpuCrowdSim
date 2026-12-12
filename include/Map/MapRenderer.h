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
class RenderTarget;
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
       TilesEditor,
       Quad,
       Ground,
       TilesShadow,
       LightEnvironment,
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

   void init(Assets &assets, utils::Vector2u window_size);
   void onMapSizeChanged(utils::Vector2u map_size);
   void updateTileMapOnGpu(const Map &map);
   void deinit();

   void clearLight(Color color);
   void renderMap(const Map &map, Rectf bounds, Renderer &canvas, Assets &assets, const glm::mat4 &view_proj, const glm::mat4 &light_view);
   void drawTiles(const Map &map, Rectf bounds, Renderer &canvas, Assets &assets, const glm::mat4 &view_proj, const glm::mat4 &light_view);
   void drawTilesEditor(const Map &map, Rectf bounds, Renderer &canvas, Assets &assets, const glm::mat4 &view_proj);
   void renderMapShadow(const Map &map, Renderer &canvas, Assets &assets, const glm::mat4 &view_proj);
   void renderLights(const Map &map, Vec2 player_pos, Renderer &canvas, const glm::mat4 &view_proj, Assets &assets);
   void constructGround(const Map &map);
   void drawGround(RenderTarget &target, Assets &assets, const glm::mat4 &view_proj, const glm::mat4 &light_view);

   ShaderProgram &getShader(MapShaderId id);
   FrameBuffer &getLightBuffer();
   View getLightBufferView(const Map &map);

   void recompileShaders();

   extern GLint s_lights_canvas_target_id;
   extern LightProperties s_light_properties;
   extern GLuint s_map_ssbo;
   extern std::array<Rectf, (int)TileType::Count> g_tile_atlas;
   extern float g_drop_shadow_offset;
   extern float g_shadow_color_factor;
   extern Color g_ground_color;
   extern Color g_wall_color;

}; // namespace render