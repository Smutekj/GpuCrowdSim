#ifndef PROJECTILE_ARRAY_H
#define PROJECTILE_ARRAY_H

#include "commonBindings.h"

uint popProjectileFreelist() 
{
    uint old_head = atomicAdd(projectiles_freelist_head, 0); // atomic read
    while (old_head != NULL_PROJECTILE_ID)
    {
        uint next_head = projectiles[old_head].type;
        uint prev = atomicCompSwap(projectiles_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head; // success, we own this slot
        }
        old_head = prev; // someone else won, retry with the new head
    }
    return NULL_PROJECTILE_ID;
}

void pushProjectileFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(projectiles_freelist_head, 0u);
        projectiles[id].type = old_head;
        uint prev = atomicCompSwap(projectiles_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertProjectile(Projectile new_projectile)
{
    //! we take id from freelist and push the entity_id to the end of the projectile-id-vector 
    uint new_id = popProjectileFreelist();
    
    if(new_id == NULL_PROJECTILE_ID)
    {
        new_id = atomicAdd(projectiles_max_count, 1u) + 1u;
    }  

    new_projectile.type = NULL_PROJECTILE_ID;
    projectiles[new_id] = new_projectile;

    atomicAdd(projectiles_count, 1);
    
    return new_id;
}


#endif //PROJECTILE_ARRAY_H