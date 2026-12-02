#ifndef AREA_EFFECT_H
#define AREA_EFFECT_H

#include "../commonBindings.h"
#include "getSetMacros.glsl"

#line 7 50

struct CollisionPart
{
    uint collider_id;
    uint grid_id;
};

//! holds data that applies changes to affected agents
struct AreaEffectApplier
{
    uint applier_agent_id;
    uint damage_instant_damage;
    uint duration_type_team_id;
    uint value1_value2;
};

MAKE_GETSET(AreaEffectApplier, Damage, damage_instant_damage, 0, 16, 1000.);
MAKE_GETSET(AreaEffectApplier, InstantDamage, damage_instant_damage, 16, 16, 5000.);
MAKE_GETSET_UINT(AreaEffectApplier, TeamId, duration_type_team_id, 0, 2);
MAKE_GETSET_UINT(AreaEffectApplier, Type, duration_type_team_id, 2, 10);
MAKE_GETSET(AreaEffectApplier, Duration, duration_type_team_id, 12, 20, 1000.);
MAKE_GETSET2(AreaEffectApplier, StatusValue1, value1_value2, 0, 16, -100., 100.);
MAKE_GETSET2(AreaEffectApplier, StatusValue2, value1_value2, 16, 16, -100., 100.);

struct AreaEffect
{
    vec2 pos;
    vec2 scale;
    vec2 scale_change_speed;
    vec2 max_scale;

    float angle;
    float lifetime;
    uint status;
    uint owner_agent_id;

    AreaEffectApplier applier;
};

vec2 getPos(in AreaEffect effect) { return effect.pos; }
void setPos(inout AreaEffect effect, vec2 value) { effect.pos = value; }
vec2 getScale(in AreaEffect effect) { return effect.scale; }
void setScale(inout AreaEffect effect, vec2 value) { effect.scale = value; }
vec2 getScaleChangeSpeed(in AreaEffect effect) { return effect.scale_change_speed; }
void setScaleChangeSpeed(inout AreaEffect effect, vec2 value) { effect.scale_change_speed = value; }
vec2 getMaxScale(in AreaEffect effect) { return effect.max_scale; }
void setMaxScale(inout AreaEffect effect, vec2 value) { effect.max_scale = value; }
float getAngle(in AreaEffect effect) { return effect.angle; }
void setAngle(inout AreaEffect effect, float value) { effect.angle = value; }
vec2 getCenterPos(in AreaEffect effect)
{
    vec2 forward = vec2(cos(getAngle(effect)), sin(getAngle(effect)));
    return getPos(effect) + forward * getScale(effect).x;
}
float getLifetime(in AreaEffect effect) { return effect.lifetime; }
void setLifetime(inout AreaEffect effect, float value) { effect.lifetime = value; }
uint getStatus(in AreaEffect effect) { return effect.status; }
void setStatus(inout AreaEffect effect, uint value) { effect.status = value; }
uint getOwnerAgentId(in AreaEffect effect) { return effect.owner_agent_id; }
void setOwnerAgentId(inout AreaEffect effect, uint value) { effect.owner_agent_id = value; }

void setStatusBit(inout AreaEffect effect, uint offset)
{
    effect.status |= (1u << offset);
}
void unsetStatusBit(inout AreaEffect effect, uint offset)
{
    effect.status &= ~(1u << offset);
}
bool isStatusSet(in AreaEffect effect, uint offset)
{
    return (effect.status & (1u << offset)) != 0u;
}

#define DIES_WITH_OWNER_AREA_STATUS_BIT             0
#define MOVES_WITH_OWNER_AREA_STATUS_BIT            1
#define DAMAGE_APPLIED_AREA_STATUS_BIT              2
#define ANGLE_FLIPS_ON_LIMIT_AREA_STATUS_BIT        3
#define ANGLE_IS_LIMITED_AREA_STATUS_BIT            4
#define RADIUS_FLIPS_ON_LIMIT_AREA_STATUS_BIT       5

struct RadialAreaEffect
{
    vec2 pos;

    uint radius_angle;
    uint radius_speed_max_radius;
    uint angle_spread_max_angle;
    uint angle_speed_min_angle;

    uint lifetime_status_type;
    uint owner_agent_id;
    
    AreaEffectApplier applier;
};

MAKE_GETSET2(RadialAreaEffect, RadiusSpeed,  radius_speed_max_radius,      0, 16, -10., 10.);
MAKE_GETSET(RadialAreaEffect, MaxRadius,    radius_speed_max_radius,      16, 16, 10.);
MAKE_GETSET(RadialAreaEffect, Radius,       radius_angle,           0, 16, 50.);
MAKE_GETSET(RadialAreaEffect, Angle,        radius_angle,           16, 16, 10.);
MAKE_GETSET2(RadialAreaEffect, AngleSpeed,  angle_speed_min_angle,  0, 16, -100., 100.);
MAKE_GETSET(RadialAreaEffect, MinAngle,     angle_speed_min_angle,  16, 16, 10.);
MAKE_GETSET(RadialAreaEffect, MaxAngle,     angle_spread_max_angle, 16, 16, 10.);
MAKE_GETSET(RadialAreaEffect, AngleSpread,  angle_spread_max_angle, 0, 16, 10.);
//! minimum is negative because otherwise we wouldn't be able to apply instant damage
MAKE_GETSET2(RadialAreaEffect, Lifetime,  lifetime_status_type,  0, 20, -1., 1000.); 
MAKE_GETSET_UINT(RadialAreaEffect, StatusHelper,  lifetime_status_type,    20, 12);

void setStatusBit(inout RadialAreaEffect effect, uint offset)
{
    uint status = getStatusHelper(effect);
    status |= (1u << offset);
    setStatusHelper(effect, status);
}
void unsetStatusBit(inout RadialAreaEffect effect, uint offset)
{
    uint status = getStatusHelper(effect);
    status &= (~(1u << offset));
    setStatusHelper(effect, status);
}
bool isStatusSet(in RadialAreaEffect effect, uint offset)
{
    uint status = getStatusHelper(effect);
    return (status & (1u << offset)) != 0u ;
}

bool isInEffect(in vec2 pos, in float radius, in RadialAreaEffect effect)
{
    float effect_radius = getRadius(effect);
    float angle         = getAngle(effect);
    float angle_spread  = getAngleSpread(effect);
    vec2 effect_pos     = effect.pos;
    vec2 dr             = pos - effect.pos;
    
    float collision_radius = effect_radius + radius;

    float dist_sq = dot(pos - effect_pos, pos - effect_pos) ;
    if (dist_sq >= collision_radius * collision_radius)
    {
        return false;
    }
    // Inside the origin: direction is undefined, so count it as in effect
    if(dist_sq <= 1e-12)
    {
        return true;
    }

    vec2  dir  = vec2(cos(angle), sin(angle));
    float angle_diff = atan(dr.y * dir.x - dr.x * dir.y, dot(dir, dr));
    return abs(angle_diff) < angle_spread;
}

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

float sdBox(vec2 p, vec2 size)
{
    vec2 d = abs(p) - size;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

bool isInEffect(vec2 pos, float agent_radius, AreaEffect effect)
{
    vec2 dr = pos - getPos(effect);
    float angle = getAngle(effect);
    float cosine = cos(angle);
    float sine = sin(angle);
    vec2 local_pos = vec2(dr.x * cosine + dr.y * sine,
                          -dr.x * sine + dr.y * cosine);
    vec2 scale = getScale(effect);
    float sdf = sdBox(local_pos - vec2(scale.x, 0.), scale);
    return sdf < agent_radius;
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