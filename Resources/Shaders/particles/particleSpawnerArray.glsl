#ifndef PARTICLE_SPAWNER_ARRAY_H
#define PARTICLE_SPAWNER_ARRAY_H

#define NULL_PARTICLE_SPAWNER_ID 0
uint popParticleSpawnerFreelist() 
{
    uint old_head = atomicAdd(particle_spawners_freelist_head, 0); // atomic read
    while (old_head != NULL_PARTICLE_SPAWNER_ID)
    {
        uint next_head = particle_spawners[old_head].definition_index;
        uint prev = atomicCompSwap(particle_spawners_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head; // success, we own this slot
        }
        old_head = prev; // someone else won, retry with the new head
    }
    return NULL_PARTICLE_SPAWNER_ID;
}

void pushParticleSpawnerFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(particle_spawners_freelist_head, 0);
        particle_spawners[id].definition_index = old_head;
        uint prev = atomicCompSwap(particle_spawners_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertParticleSpawner(ParticleSpawner new_particle_spawner)
{
    //! we take id from freelist and push the entity_id to the end of the particle_spawner-id-vector 
    uint new_id = popParticleSpawnerFreelist();
    
    if(new_id == NULL_PARTICLE_SPAWNER_ID)
    {
        new_id = atomicAdd(particle_spawners_max_count, 1u) + 1u;
    }  

    particle_spawners[new_id] = new_particle_spawner;
    atomicAdd(particle_spawners_count, 1u);
    
    return new_id;
}


#endif //PARTICLE_SPAWNER_ARRAY_H