#ifndef ENTITY_ID_H
#define ENTITY_ID_H

struct EntityId
{
    uint id; 
    uint generation; 
    uint flags;
};

EntityId decodeId(uint entity_id)
{
    EntityId id; 
    id.id = bitfieldExtract(entity_id, 0, 24);
    id.generation = bitfieldExtract(entity_id, 24, 4);
    id.flags = bitfieldExtract(entity_id, 28, 4);
    return id;
}

uint encodeId(EntityId id)
{
    return (id.flags << 28) | (id.generation << 24) | id.id ;
}

uint encodeId(uint index, uint generation)
{
    return (generation << 24) | index;
}


#endif //ENTITY_ID_H