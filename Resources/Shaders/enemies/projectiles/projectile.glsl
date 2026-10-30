#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "entity.glsl"
#include "commonBindings.h"

#define APPLY_BURN_PROJECTILE_STATUS_BIT        0
#define TARGETED_PROJECTILE_STATUS_BIT          1 //! projectile flies towards it's target
#define PASSES_WALLS_PROJECTILE_STATUS_BIT      2 //! 
#define SPLIT_ON_DEATH_PROJECTILE_STATUS_BIT    3 //! 
#define EXPLODE_ON_DEATH_PROJECTILE_STATUS_BIT  4 //! 
#define EXPLODE_ON_KILL_PROJECTILE_STATUS_BIT   5 //! 
#define STUN_ON_DEATH_PROJECTILE_STATUS_BIT     6 //! 
#define STUN_ON_HIT_PROJECTILE_STATUS_BIT       7 //! 
#define SLOW_ON_KILL_PROJECTILE_STATUS_BIT      8 //! 
#define SLOW_ON_HIT_PROJECTILE_STATUS_BIT       9 //! 
#define BURN_ON_HIT_PROJECTILE_STATUS_BIT       10 //! 
#define BURN_ON_DEATH_PROJECTILE_STATUS_BIT     11 //! 
#define BURN_ON_KILL_PROJECTILE_STATUS_BIT      12 //! 
#define HAS_LIFETIME_PROJECTILE_STATUS_BIT      13 //! 

#define BASIC_PROJECTILE_TYPE 0
#define FIRE_PROJECTILE_TYPE 1
#define ENEMY_PROJECTILE_TYPE 2
#define GUN_TOWER_PROJECTILE_TYPE 3

struct Projectile{

    vec2 pos;
    vec2 vel;

    uint target_id;
    uint shooter_agent_id;
    
    uint status;
    uint team_id;
    
    float damage;
    float radius;
    int hit_points;
    float lifetime;

    uint type;
    uint last_hit_agent_index;
    
    uint value1;
    uint value2;
    uint value3;
    uint value4;
};

#define MAKE_GETSET_UINT(Type, Name, value_name, bit_offset, bit_count) \
void set##Name(inout Type entry, uint new_value)                       \
{                                                                            \
    entry.##value_name## = bitfieldInsert(entry.##value_name##, new_value, bit_offset, bit_count); \
} \
uint get##Name(in Type entry) \
{ \
    return bitfieldExtract(entry.##value_name##, bit_offset, bit_count); \
}

#define MAKE_GETSET(Type, Name, value_name, bit_offset, bit_count, scale) \
void set##Name(inout Type entry, float new_value)                       \
{                                                                            \
    float normalized_value = clamp(new_value/scale, 0., 1.);        \
    uint encoded_value = uint(round(normalized_value* float((1 << (bit_count) - 1)))); \
    entry.##value_name## = bitfieldInsert(entry.##value_name##, encoded_value, bit_offset, bit_count); \
} \
float get##Name(in Type entry) \
{ \
    uint encoded_value = bitfieldExtract(entry.##value_name##, bit_offset, bit_count); \
    float value = float(encoded_value)  / float((1 << (bit_count)) - 1); \
    return value * scale; \
}
    
MAKE_GETSET(Projectile, BurnDamage, value1, 0, 16, 100.)
MAKE_GETSET(Projectile, BurnDuration, value1, 16, 16, 10.)

MAKE_GETSET(Projectile, SlowFactor, value2, 0, 8, 1.)
MAKE_GETSET(Projectile, SlowDuration, value2, 8, 8, 10.)

MAKE_GETSET(Projectile, StunDuration, value2, 16, 16, 10.)

MAKE_GETSET(Projectile, ExplosionRadius, value3, 0, 16, CONFIG_TILE_DIM*20.f)
MAKE_GETSET(Projectile, ExplosionDamage, value3, 16, 16, 1000.f)

MAKE_GETSET_UINT(Projectile, SplitCount, value4, 0, 8)


#endif //PROJECTILE_H