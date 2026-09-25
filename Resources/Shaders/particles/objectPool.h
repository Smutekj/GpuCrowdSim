#ifndef OBJECT_POOL_H
#define OBJECT_POOL_H

#define MAKE_OBJECT_POOL(Type, name,  pointer_field, binding_index, NULL_ID)                           \
layout(std430, binding = binding_index)buffer Type##Array                                             \
{                                                                                               \
    uint name##s_freelist_head;                                                                 \
    uint name##s_count;                                                                         \
    uint name##s_max_count;                                                                     \
    Type name##s[];                                                                             \
};                                                                                              \
uint pop##Type##Freelist()                                                                      \
{                                                                                               \
    uint old_head = atomicAdd(name##s_freelist_head, 0);                                        \
    while (old_head != 0)                                                                       \
    {                                                                                           \
        uint next_head = name##s[old_head].pointer_field;                                     \
        uint prev = atomicCompSwap(##name##s_freelist_head, old_head, next_head);                 \
        if (prev == old_head)                                                                   \
        {                                                                                       \
            return old_head;                                                                    \
        }                                                                                       \
        old_head = prev;                                                                        \
    }                                                                                           \
    return NULL_ID;                                                                             \
}                                                                                               \
void push##Type##Freelist(uint id)                                                              \
{                                                                                               \
    while (true)                                                                                \
    {                                                                                           \
        uint old_head = atomicAdd(name##s_freelist_head, 0);                                    \
        name##s[id].pointer_field = old_head;                                                  \
        uint prev = atomicCompSwap(name##s_freelist_head, old_head, id);                        \
        if (prev == old_head)                                                                   \
        {                                                                                       \
            return;                                                                             \
        }                                                                                       \
        old_head = prev;                                                                        \
    }                                                                                           \
}                                                                                               \
uint insert##Type(Type new_value)                                                             \
{                                                                                               \
    uint new_id = popParticleSpawnerFreelist();                                                 \
    if(new_id == NULL_ID)                                                                       \
    {                                                                                           \
        new_id = atomicAdd(name##s_max_count, 1) + 1;                                           \
    }                                                                                           \
    name##s[new_id] = new_value;                                                                \
    atomicAdd(name##s_count, 1);                                                                \
    uint new_count = atomicAdd(name##s_out_count, 1);                                           \
    name##s_out[new_count] = new_id;                                                            \
    return new_id;                                                                              \
}                                                                                               

#endif //OBJECT_POOL_H