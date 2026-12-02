#ifndef CHAIN_LINK_ARRAY_H
#define CHAIN_LINK_ARRAY_H

#include "chain.glsl"
#include "commonBindings.h"

#define CHAIN_LINK_GENERATION_BIT_COUNT 4u

uint popChainLinkFreelist()
{
    uint new_slot = atomicAdd(chain_links_free_count, 1u);
    atomicMax(chain_links_max_count, new_slot+1u);
    return chain_links_free[new_slot];
}

void pushChainLinkFreelist(uint id)
{
    uint new_slot = atomicAdd(chain_links_free_count, -1u);
    chain_links_free[new_slot - 1u] = id;
}

uint insertChainLink(ChainLink new_chain_link)
{
    //! we take id from freelist and push the entity_id to the end of the chain_link-id-vector 
    uint new_id = popChainLinkFreelist();
    
    if(new_id == NULL_CHAIN_LINK_ID)
    {
        new_id = atomicAdd(chain_links_max_count, 1u) + 1u;
    }  

    new_chain_link.next_list_item = NULL_CHAIN_LINK_ID;
    setGeneration(new_chain_link, getGeneration(chain_links[new_id]));
    chain_links[new_id] = new_chain_link;
     
    return new_id;
}

void eraseChainLink(uint chain_link_index) 
{
    chain_link_index = decodeId(chain_link_index).id;

    uint generation =  getGeneration(chain_links[chain_link_index]);
    const uint max_generation = (1u << CHAIN_LINK_GENERATION_BIT_COUNT) - 1u;
    uint new_generation = ((generation == max_generation) ? 0u : generation + 1u);
    
    setGeneration(chain_links[chain_link_index], new_generation);

    pushChainLinkFreelist(chain_link_index);
    atomicAdd(chain_links_count, -1u);
}


#endif //CHAIN_LINK_ARRAY_H