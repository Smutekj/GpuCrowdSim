#ifndef RENDERCOMP_H
#define RENDERCOMP_H

#include "entity.glsl"

struct SpriteComp
{
    vec4 color;
    vec2 pos;
    vec2 scale;
    vec2 orient;


    uint entity_id;
    uint sprite_id;
    
    float time;
    uint data2;
};



#endif // RENDERCOMP_H