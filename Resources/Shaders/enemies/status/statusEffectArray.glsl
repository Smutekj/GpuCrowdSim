#ifndef STATUS_EFFECT_ARRAY_H
#define STATUS_EFFECT_ARRAY_H

uint popStatusEffectFreelist()
{
    uint new_slot = atomicAdd(status_effects_free_count, 1u);
    return status_effects_free[new_slot];
    // uint old_head = atomicAdd(status_effects_freelist_head, 0);
    // while (old_head != NULL_EFFECT_ID)
    // {
    //     uint next_head = status_effects[old_head].next_list_item;
    //     uint prev = atomicCompSwap(status_effects_freelist_head, old_head, next_head);
    //     if (prev == old_head)
    //     {
    //         return old_head;
    //     }
    //     old_head = prev;
    // }
    // return NULL_EFFECT_ID;
}
void pushStatusEffectFreelist(uint id)
{
    uint new_slot = atomicAdd(status_effects_free_count, -1u);
    status_effects_free[new_slot-1u] = id;
    // while (true)
    // {
    //     uint old_head = atomicAdd(status_effects_freelist_head, 0);
    //     status_effects[id].next_list_item = old_head;
    //     uint prev = atomicCompSwap(status_effects_freelist_head, old_head, id);
    //     if (prev == old_head)
    //     {
    //         return;
    //     }
    //     old_head = prev;
    // }
}
uint insertStatusEffect(StatusEffect new_value)
{
    uint new_id = popStatusEffectFreelist();
    if (new_id == 0u)
    {
        new_id = atomicAdd(status_effects_max_count, 1) + 1;
    }
    status_effects[new_id] = new_value;

    atomicAdd(status_effects_count, 1);

    return new_id;
}



#endif //STATUS_EFFECT_ARRAY