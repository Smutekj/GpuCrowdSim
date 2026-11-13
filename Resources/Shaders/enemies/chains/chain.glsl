#ifndef CHAIN_H
#define CHAIN_H

#include "entity.glsl"
#include "commonBindings.h"
#include "getSetMacros.glsl"

#define APPLY_BURN_CHAIN_STATUS_BIT                0
#define STEERS_TO_TARGET_CHAIN_STATUS_BIT          1 //! projectile flies towards it's target
#define PASSES_WALLS_CHAIN_STATUS_BIT              2 //! 
#define SPLIT_ON_DEATH_CHAIN_STATUS_BIT            3 //! 
#define EXPLODE_ON_DEATH_CHAIN_STATUS_BIT          4 //! 
#define EXPLODE_ON_KILL_CHAIN_STATUS_BIT           5 //! 
#define STUN_ON_DEATH_CHAIN_STATUS_BIT             6 //! 
#define STUN_ON_HIT_CHAIN_STATUS_BIT               7 //! 
#define SLOW_ON_KILL_CHAIN_STATUS_BIT              8 //! 
#define SLOW_ON_HIT_CHAIN_STATUS_BIT               9 //! 
#define BURN_ON_HIT_CHAIN_STATUS_BIT               10 //! 
#define BURN_ON_DEATH_CHAIN_STATUS_BIT             11 //! 
#define BURN_ON_KILL_CHAIN_STATUS_BIT              12 //! 
#define HAS_LIFETIME_CHAIN_STATUS_BIT              13 //! 
#define COLLIDES_WITH_AGENTS_CHAIN_STATUS_BIT      14
#define HAS_TARGET_AGENT_CHAIN_STATUS_BIT          15
#define DIES_ON_REACHING_TARGET_CHAIN_STATUS_BIT   16

#define LIGHTNING_CHAIN_TYPE    0
#define HEALING_CHAIN_TYPE      1
#define SHACKLES_CHAIN_TYPE     2
#define FIRE_CHAIN_TYPE         3


#define DIES_WITH_APPLIER_CHAIN_STATUS_BIT 0

struct ChainLink{
    vec2 pos;
    vec2 prev_pos;

    uint agent_id;
    uint prev_agent_id;

    uint applier_agent_id;
    uint status_type_team_id;
    
    float lifetime;
    float value1;
    uint value2;
    uint value3;
};

MAKE_GETSET_UINT(ChainLink, team_id,       status_type_team_id, 0, AGENT_TEAM_ID_BIT_COUNT);
MAKE_GETSET_UINT(ChainLink, type,          status_type_team_id, 0, 4);
MAKE_GETSET_UINT(ChainLink, StatusHelper,  status_type_team_id, 0, 24);

void setStatus(inout ChainLink link, uint bit_position)
{
    uint old_status = getStatusHelper(link);
    old_status |= (1u << bit_position);
    setStatusHelper(link, old_status);
}
bool isStatusSet(in ChainLink link, uint bit_position)
{
    uint status = getStatusHelper(link);
    return (status & (1u << bit_position)) != 0u;
}
void unsetStatus(inout ChainLink link, uint bit_position)
{
    uint old_status = getStatusHelper(link);
    old_status &= (~(1u << bit_position));
    setStatusHelper(link, old_status);
}
    
MAKE_GETSET(ChainLink, SlowFactor, value2, 0, 8, 1.)
MAKE_GETSET(ChainLink, SlowDuration, value2, 8, 8, 10.)
MAKE_GETSET(ChainLink, StunDuration, value2, 16, 16, 10.)


#endif //CHAIN_H