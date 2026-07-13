#pragma once

#include <vector>

#include <Color.h>

#include "Chunk.h"

class Renderer;
class Assets;

namespace render
{
   struct LightSource
   {
      utils::Vector2f pos;
      float radius;
      Color color;
   };
   
   void init(Assets &assets);
   void deinit();

   void renderMap(const Map &map,
                  Rectf bounds,
                  Renderer &canvas,
                  Assets &assets);
   void renderMap2(Rectf bounds,
                   Renderer &canvas,
                   Assets &assets);
   void renderLights(Rectf bounds,
                     Renderer &canvas,
                     Assets &assets,
                     const std::vector<LightSource> &lights);

} // namespace render