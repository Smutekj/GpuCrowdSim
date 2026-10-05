#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "entity.glsl"
#include "commonBindings.h"

struct Projectile{

    vec2 pos;
    vec2 vel;

    uint target_id;
    
    uint status;
    uint team_id;
    
    float damage;
    float radius;
    int hit_points;

    uint entity_id;
    uint type;
};



#endif //PROJECTILE_H