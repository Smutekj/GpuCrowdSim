#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "entity.glsl"
#include "commonBindings.h"

#define APPLY_BURN_PROJECTILE_STATUS_BIT 0

#define BASIC_PROJECTILE_TYPE 0
#define FIRE_PROJECTILE_TYPE 1
#define ENEMY_PROJECTILE_TYPE 2

struct Projectile{

    vec2 pos;
    vec2 vel;

    uint target_id;
    
    uint status;
    uint team_id;
    
    float damage;
    float radius;
    int hit_points;
    float lifetime;

    uint entity_id;
    uint type;
};



#endif //PROJECTILE_H