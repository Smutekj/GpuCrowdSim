#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "entity.glsl"
#include "commonBindings.h"
#include "getSetMacros.glsl"
#include "commonCombat.h"


struct Projectile{

    vec2 pos;
    vec2 vel;
    vec2 target_pos;

    uint target_id;
    uint shooter_agent_id;
    
    uint status;
    uint team_id;
    
    float damage;
    float radius;
    uint entity_id; //! id of a dummy agent used to synchronize position with other stuff
    float lifetime;

    uint type;
    uint last_hit_agent_index;
    
    uint value1;
    uint value2;
    uint value3;
    uint value4;
};
void setStatus(inout Projectile proj, uint bit_position)
{
    proj.status |= (1u << bit_position);
}
bool isStatusSet(inout Projectile proj, uint bit_position)
{
    return (proj.status & (1u << bit_position)) != 0u;
}
void unsetStatus(inout Projectile proj, uint bit_position)
{
    proj.status &= (~(1u << bit_position));
}
    
MAKE_GETSET(Projectile, BurnDamage, value1, 0, 16, 100.)
MAKE_GETSET(Projectile, BurnDuration, value1, 16, 16, 10.)

MAKE_GETSET(Projectile, SlowFactor, value2, 0, 8, 1.)
MAKE_GETSET(Projectile, SlowDuration, value2, 8, 8, 10.)

MAKE_GETSET(Projectile, StunDuration, value2, 16, 16, 10.)

MAKE_GETSET(Projectile, ExplosionRadius, value3, 0, 16, CONFIG_TILE_DIM*20.f)
MAKE_GETSET(Projectile, ExplosionDamage, value3, 16, 16, 1000.f)


MAKE_GETSET_UINT(Projectile, SplitCount, value4, 0, 8)
MAKE_GETSET_UINT(Projectile, HitPoints, value4, 8, 16)
MAKE_GETSET(Projectile, PushForce, value4, 16, 16, 100.f)


#endif //PROJECTILE_H