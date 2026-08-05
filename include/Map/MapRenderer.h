#pragma once

#include <vector>
#include <memory>

#include <Color.h>
#include <IncludesGl.h>

#include "Chunk.h"

class Renderer;
class Assets;
class Shader;

namespace render
{
   struct LightSource
   {
      utils::Vector2f pos;
      float radius;
      Color color;
   };

   void init(Assets &assets, int width, int height);
   void initParticles(Assets &assets);
   void deinit();

   void clearLight(Color color);
   void renderMap(Rectf bounds,
                  Renderer &canvas,
                  Renderer &shiny_canvas,
                  Assets &assets);
   void renderLights(Rectf bounds,
                     Renderer &canvas,
                     Assets &assets,
                     const std::vector<LightSource> &lights);

   extern std::unique_ptr<Shader> s_light_add_shader;
   extern std::unique_ptr<Shader> s_light_simulation_shader;
   extern std::unique_ptr<Shader> s_chunk_shader;
   
   extern GLuint s_map_ssbo;

} // namespace render