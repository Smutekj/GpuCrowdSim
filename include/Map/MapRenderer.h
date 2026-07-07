#pragma once

#include "Chunk.h"

class Renderer;
class Assets;

void renderMap(const Map &map,
               Rectf bounds,
               Renderer &canvas,
               Assets& assets
            );