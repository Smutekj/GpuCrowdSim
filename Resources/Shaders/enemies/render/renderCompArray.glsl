#ifndef RENDER_COMP_ARRAY_H 
#define RENDER_COMP_ARRAY_H 

uint popSpriteCompFreelist()
{
    uint old_head = atomicAdd(sprite_comps_freelist_head, 0);
    while (old_head != 0)
    {
        uint next_head = sprite_comps[old_head].data2;
        uint prev = atomicCompSwap(sprite_comps_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head;
        }
        old_head = prev;
    }
    return 0;
}
void pushSpriteCompFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(sprite_comps_freelist_head, 0);
        sprite_comps[id].data2 = old_head;
        uint prev = atomicCompSwap(sprite_comps_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertSpriteComp(SpriteComp new_value)
{
    uint new_id = popSpriteCompFreelist();
    if (new_id == 0)
    {
        new_id = atomicAdd(sprite_comps_max_count, 1u) + 1u;
    }
    sprite_comps[new_id] = new_value;
    atomicAdd(sprite_comps_count, 1u);

    return new_id;
}


#endif //RENDER_COMP_ARRAY_H