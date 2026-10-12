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
    
    float damage;
    float instant_damage;

    uint status;
    uint type;

    uint team_id;
    uint entity_id;
};

struct Beam
{
    vec2 start_pos;
    vec2 end_pos;
    vec2 orient;     
    float width;     // length, width
    
    float damage;
    float lifetime;

    uint team_id;
    uint status;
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

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

bool isInEffect(vec2 pos, float radius, AreaEffect effect)
{
    vec2 effect_radius_angle = effect.radius_angle;
    float effect_radius = effect_radius_angle.x;
    float effect_angle = effect_radius_angle.y;
    vec2 effect_scale = effect.scale;

    vec2 dr = pos - effect.pos; 
    vec2 effect_rotation = vec2(cos(-effect_angle), sin(-effect_angle));
    dr = vec2(
        +dr.x * effect_rotation.x + dr.y * effect_rotation.y, 
        -dr.x * effect_rotation.y + dr.y * effect_rotation.x
    );
    
    float sdf = sdRoundedBox(dr, effect_scale, effect_radius);
    return sdf < radius;
}


#endif // AREA_EFFECT_H