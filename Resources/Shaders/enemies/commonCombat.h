#ifndef COMMON_COMBAT_H
#define COMMON_COMBAT_H

#define MAX_TEAMS_COUNT 2

//! combat state enum values
#define AGENT_STATE_IDLE                        0
#define AGENT_STATE_FIGHTING                    1
#define AGENT_STATE_CHASING                     2

#define STUN_STATUS_TYPE                        0
#define SLOW_STATUS_TYPE                        1
#define SHOCK_STATUS_TYPE                       2
#define FREEZE_STATUS_TYPE                      3
#define BURN_STATUS_TYPE                        4
#define ROOT_STATUS_TYPE                      5

#define STUN_STATUS_BIT_OFFSET                  0
#define SLOW_STATUS_BIT_OFFSET                  1
#define SHOCK_STATUS_BIT_OFFSET                 5
#define FREEZE_STATUS_BIT_OFFSET                11
#define BURN_STATUS_BIT_OFFSET                  12
#define ROOT_STATUS_BIT_OFFSET                16
#define COMBAT_STATE_TARGET_VISIBLE             17 
#define COMBAT_STATE_AVOIDING_STATIC            18
#define COMBAT_STATE_AVOIDING_STATIC_RIGHT      19
#define TOUCHING_WALL_BIT_OFFSET                20
#define MOTION_STATE_BIT_OFFSET                 21
#define MOTION_STATE_BIT_COUNT                  3



#endif //!COMMON_COMBAT_H