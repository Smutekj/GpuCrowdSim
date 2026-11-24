#ifndef ENTITY_ID_H
#define ENTITY_ID_H

struct EntityId
{
    uint generation; 
    uint id; 
};

EntityId decodeId(uint entity_id)
{
    EntityId id; 
    id.generation = bitfieldExtract(entity_id, 24, 4);
    id.id = bitfieldExtract(entity_id, 0, 24);
    return id;
}

uint encodeId(EntityId id)
{
    return (id.generation << 24) | id.id;
}

uint encodeId(uint index, uint generation)
{
    return (generation << 24) | index;
}


#endif //ENTITY_ID_H