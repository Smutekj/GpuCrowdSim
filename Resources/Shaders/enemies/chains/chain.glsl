#ifndef CHAIN_H
#define CHAIN_H

#include "entityId.glsl"
#include "commonBindings.h"
#include "getSetMacros.glsl"

#define APPLY_BURN_CHAIN_STATUS_BIT                0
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
#define IS_LAST_LINK_CHAIN_STATUS_BIT              17
#define DAMAGE_APPLIED_LINK_CHAIN_STATUS_BIT       18
#define IS_CHANNELLED_CHAIN_STATUS_BIT             19

#define LIGHTNING_CHAIN_TYPE    0
#define HEALING_CHAIN_TYPE      1
#define SHACKLES_CHAIN_TYPE     2
#define FIRE_CHAIN_TYPE         3
#define CHAIN_TOWER_CHAIN_TYPE  4


#define DIES_WITH_APPLIER_CHAIN_STATUS_BIT 0

struct ChainLink{
    vec2 pos;
    vec2 prev_pos;

    uint agent_id;
    uint prev_agent_id;

    uint applier_agent_id;
    uint status_type_team_id;
    
    uint lifetime_age;
    float value1;
    uint value2;
    uint link_rank_max_rank_fork_count;
    float chain_period;

    float hop_range;
    uint chain_id;
};

MAKE_GETSET_UINT(ChainLink, TeamId,       status_type_team_id, 0, 4);
MAKE_GETSET_UINT(ChainLink, Type,         status_type_team_id, 4, 4);
MAKE_GETSET_UINT(ChainLink, StatusHelper, status_type_team_id, 8, 24);
MAKE_GETSET_UINT(ChainLink, Rank,  link_rank_max_rank_fork_count, 0, 8);
MAKE_GETSET_UINT(ChainLink, MaxRank,  link_rank_max_rank_fork_count, 8, 8);
MAKE_GETSET_UINT(ChainLink, ForkCount,  link_rank_max_rank_fork_count, 16, 4);
MAKE_GETSET(ChainLink, ForkTime,  link_rank_max_rank_fork_count, 20, 12, 80.);
MAKE_GETSET2(ChainLink, Lifetime,  lifetime_age, 0, 16, 0., 100.);
MAKE_GETSET2(ChainLink, Age,  lifetime_age, 16, 16, 0., 100.);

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