#pragma once

#include "Chunk.h"

class Renderer;
class Assets;

namespace render
{
   void init(Assets& assets);
   void deinit();

   void renderMap(const Map &map,
                  Rectf bounds,
                  Renderer &canvas,
                  Assets &assets);
   void renderMap2( Rectf bounds,
                   Renderer &canvas,
                   Assets &assets);

} // namespace render