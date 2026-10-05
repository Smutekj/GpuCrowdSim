#ifndef AREA_EFFECT_H
#define AREA_EFFECT_H

#include "../commonBindings.h"

struct AreaEffect
{
    vec2 pos;

    vec2 scale;
    vec2 radius_angle;
    
    float time;
    float lifetime;

    uint status;
    uint type;

    uint team_id;
    uint entity_id;
};

AreaEffect setStatusBit(AreaEffect effect, uint position)
{
    effect.status |= (1 << position);
    return effect;
}
AreaEffect unsetStatusBit(AreaEffect effect, uint position)
{
    effect.status &= (~(1 << position));    
    return effect;
}
bool getStatusBit(AreaEffect effect, uint position)
{
    return (effect.status & (1 << position)) != 0;    
}



#endif // AREA_EFFECT_H