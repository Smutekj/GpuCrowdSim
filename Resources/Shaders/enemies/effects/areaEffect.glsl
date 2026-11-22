#ifndef AREA_EFFECT_H
#define AREA_EFFECT_H

#include "../commonBindings.h"

#define DIES_WITH_OWNER_AREA_STATUS_BIT    0
#define MOVES_WITH_OWNER_AREA_STATUS_BIT   1
#define DAMAGE_APPLIED_AREA_STATUS_BIT     2
#define OWNER_IS_PROJECTILE_AREA_STATUS_BIT 3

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
    uint owner_agent_id;
    
    uint applier_agent_id;
    float status_effect_duration;
    float status_effect_value1;
    float status_effect_value2;
    
    uint padding1;
    uint padding2;
};

#define BEAM_STATUS_ENTITY_DIES_WITH_BEAM_BIT_OFFSET    1
#define BEAM_STATUS_BOUNCES_AT_WALL_BIT_OFFSET          2
#define BEAM_STATUS_START_FIXED_BIT_OFFSET              3
#define BEAM_STATUS_END_FIXED_BIT_OFFSET                4
#define BEAM_STATUS_MOVES_RADIALLY_BIT_OFFSET           5
#define BEAM_STATUS_STUNS_BIT_OFFSET                    6
#define PASSES_WALLS_BEAM_STATUS_BIT                    0
#define DIES_WITH_OWNER_BEAM_STATUS_BIT                 7

struct Beam
{
    vec2 start_pos;
    vec2 dir;

    float beam_length;
    float max_beam_length;
    float width;     
    float length_grow_speed;
    
    float damage;
    float burn_damage;

    float age;
    float lifetime;

    uint team_id;
    uint status;
    uint type;
    uint owner_agent_id;
};

void setStatus(inout Beam beam, uint offset)
{
    beam.status |= (1u << offset);
}

void unsetStatus(inout Beam beam, uint offset)
{
    beam.status &= (~(1u << offset));
}

bool isStatusSet(in Beam beam, uint offset)
{
    return (beam.status & (1u << offset)) != 0u ;
}

AreaEffect setStatus(inout AreaEffect effect, uint position)
{
    effect.status |= (1 << position);
    return effect;
}
AreaEffect unsetStatus(inout AreaEffect effect, uint position)
{
    effect.status &= (~(1 << position));    
    return effect;
}
bool isStatusSet(AreaEffect effect, uint position)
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
    vec2 effect_rotation = vec2(cos(+effect_angle), sin(+effect_angle));
    dr = vec2(
        +dr.x * effect_rotation.x + dr.y * effect_rotation.y, 
        -dr.x * effect_rotation.y + dr.y * effect_rotation.x
    );
    
    float sdf = sdRoundedBox(dr, effect_scale, effect_radius);
    return sdf < radius;
}

//! links two agents and does somthing to them
struct AgentLink
{
    uint agent_id;              //! the agent this link is on
    uint prev_agent_id;          
    uint shooter_agent_id;      //! link dies when the shooter dies

    float damage;
    
};

#endif // AREA_EFFECT_H