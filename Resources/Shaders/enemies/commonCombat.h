#ifndef COMMON_COMBAT_H
#define COMMON_COMBAT_H

#define MAX_TEAMS_COUNT 2

#define SWARM_AGENT_DIED_EVENT_TYPE             0
#define BUILDING_DESTROYED_EVENT_TYPE           1
#define UNIT_DIED_EVENT_TYPE                    2
#define GUN_PROJECTILE_SHOT_EVENT_TYPE          3
#define ROCKET_PROJECTILE_SHOT_EVENT_TYPE       4
#define LIGHTNING_SHOT_EVENT_TYPE               5

//! combat state enum values
#define AGENT_STATE_IDLE                        0
#define AGENT_STATE_FIGHTING                    1
#define AGENT_STATE_CHASING                     2
#define AGENT_STATE_TURNING                     3

#define STUN_STATUS_TYPE                        0
#define SLOW_STATUS_TYPE                        1
#define SHOCK_STATUS_TYPE                       2
#define FREEZE_STATUS_TYPE                      3
#define BURN_STATUS_TYPE                        4
#define ROOT_STATUS_TYPE                        5
#define LIGHTNING_LINK_STATUS_TYPE              6
#define MIND_CONTROL_STATUS_TYPE                7

#define STUN_STATUS_BIT_OFFSET                  0
#define SLOW_STATUS_BIT_OFFSET                  1
#define SHOCK_STATUS_BIT_OFFSET                 2
#define FREEZE_STATUS_BIT_OFFSET                3
#define BURN_STATUS_BIT_OFFSET                  4
#define ROOT_STATUS_BIT_OFFSET                  5
#define COMBAT_STATE_TARGET_VISIBLE             6
#define COMBAT_STATE_AVOIDING_STATIC            7
#define COMBAT_STATE_AVOIDING_STATIC_RIGHT      8 
#define LIVING_STATUS_BIT_OFFSET                9
#define DAMAGE_RECEIVED_STATUS_BIT_OFFSET       10
#define IMMUNE_TO_PHYSICAL                      11
#define IMMUNE_TO_ENERGY                        12
#define CARRIES_COIN                            13
#define IS_CHANNELLING_BIT_OFFSET               14 
#define IS_CHAIN_LINKED_BIT_OFFSET              15
#define SELECTED_BIT_OFFSET                     16
#define MOTION_STATE_BIT_OFFSET                 17
#define MOTION_STATE_BIT_COUNT                  3

#define ANGLE_SCALE 7.
#define RADIUS_SCALE 0.3125
#define TWO_PI 6.28318530718

#define SPEED_SCALE 3.
#define MAX_SPEED_SCALE 3.

#define AGENT_GENERATION_BIT_OFFSET 28
#define AGENT_GENERATION_BIT_COUNT 4
#define AGENT_TEAM_ID_BIT_OFFSET 24
#define AGENT_TEAM_ID_BIT_COUNT 4
#define AGENT_TYPE_BIT_OFFSET 16
#define AGENT_TYPE_BIT_COUNT 8
#define AGENT_INV_MASS_BIT_OFFSET 0
#define AGENT_INV_MASS_BIT_COUNT 16
#define INV_MASS_SCALE 10.


#define AGENT_TYPES_MAX_COUNT           256
#define AGENT_TYPE_WALL_TOWER           0
#define AGENT_TYPE_GUN_TOWER            1
#define AGENT_TYPE_FLAME_TOWER          2
#define AGENT_TYPE_LASER_TOWER          3
#define AGENT_TYPE_HEALER_TOWER         4
#define AGENT_TYPE_MAIN_BUILDING        5
#define AGENT_TYPE_LIGHT_TOWER          6        
#define AGENT_TYPE_FREEZE_TOWER         7
#define AGENT_TYPE_SPAWNER_TOWER        8
#define AGENT_TYPE_EXPLODER_ENEMY       9
#define AGENT_TYPE_RUNNER_ENEMY         10
#define AGENT_TYPE_EXPLODER2_ENEMY      11 
#define AGENT_TYPE_RUNNER2_ENEMY        12
#define AGENT_TYPE_SIEGE_ENEMY          13
#define AGENT_TYPE_BOSS_ENEMY           14
#define AGENT_TYPE_ROCKET_TOWER         15
#define AGENT_TYPE_LIGHTNING_TOWER      16
#define AGENT_TYPE_GUN_UNIT             17
#define AGENT_TYPE_FLAME_UNIT           18
#define AGENT_TYPE_ROCKET_UNIT          19
#define AGENT_TYPE_LASER_UNIT           20
#define AGENT_TYPE_LIGHTNING_UNIT       21
#define AGENT_TYPE_FORCE_TOWER          22
#define AGENT_TYPE_CHAIN_TOWER          23
#define AGENT_TYPE_COLLECTOR_TOWER      24
#define AGENT_TYPE_PUSH_TOWER           25
#define AGENT_TYPE_CANNON_TOWER         26
#define AGENT_TYPES_COUNT               27




#define WEAPON_TYPE_GUN     0
#define WEAPON_TYPE_FLAME   1
#define WEAPON_TYPE_REPAIR  2
#define WEAPON_TYPE_LASER   3
#define WEAPON_TYPE_MORTAR  4

#define TOWER_TYPE_WALL 0
#define TOWER_TYPE_GUN 1
#define TOWER_TYPE_FLAME 2
#define TOWER_TYPE_LASER 3
#define TOWER_TYPE_HEALER 4
#define TOWER_TYPE_MAIN_BUILDING 5
#define TOWER_TYPE_LIGHT 6
#define TOWER_TYPE_FREEZE 7
#define TOWER_TYPE_SPAWNER 8
#define TOWER_TYPE_ROCKET 9 
#define TOWER_TYPE_LIGHTNING 10
#define TOWER_TYPE_FORCE 11
#define TOWER_TYPE_CHAIN 12
#define TOWER_TYPE_COLLECTOR 13
#define TOWER_TYPE_PUSH 14
#define TOWER_TYPE_CANNON 15
#define TOWER_TYPES_COUNT 16

#define TOWER_STATUS_TURNS_IDLE             0
#define TOWER_STATUS_TURNS_TO_ENEMY         1
#define TOWER_STATUS_BUILDING               2
#define TOWER_STATUS_SEES_THROUGH_WALLS     3
#define TOWER_STATUS_TURNS_WHILE_FIGHTING   4
#define TOWER_STATUS_LOOKS_AT_TARGET        5 //! angle coincides with target vector
#define TOWER_STATUS_FIGHT_REQUIRES_AIM     6

#define CLOSEST_TARGET_SEARCH_MODE 0
#define FURTHEST_TARGET_SEARCH_MODE 1
#define MOST_HP_TARGET_SEARCH_MODE 2
#define LEAST_HP_TARGET_SEARCH_MODE 3

#define SELECTED_UNIT_STATUS_BIT_OFFSET     0
#define FOCUSED_UNIT_STATUS_BIT_OFFSET      1 //! target will be searched inside focused region
#define UNIT_MOVING_STATUS_BIT_OFFSET       2 //! t
                                         

#define FREEZE_AREA_EFFECT_TYPE                     0
#define BURN_AREA_EFFECT_TYPE                       1
#define STUN_AREA_EFFECT_TYPE                       2
#define SLOW_AREA_EFFECT_TYPE                       3
#define ATTACK_SPEED_AREA_EFFECT_TYPE               4
#define MOVE_SPEED_AREA_EFFECT_TYPE                 5
#define DAMAGE_AREA_EFFECT_TYPE                     6
#define HEALTH_AREA_EFFECT_TYPE                     7
#define FORCE_FIELD_AREA_EFFECT_TYPE                8
#define RADIAL_FORCE_FIELD_AREA_EFFECT_TYPE         9
#define MIND_CONTROL_AREA_EFFECT_TYPE               10

#define ALIVE_DEATH_REASON          0
#define KILLED_DEATH_REASON         1
#define LEFT_MAP_DEATH_REASON       2 
#define OVERLAPPED_DEATH_REASON     3

#define ACTIVATE_ON_APPROACH_SPAWNER_BIT_OFFSET     0u
#define ACTIVATE_ON_DAMAGE_SPAWNER_BIT_OFFSET       1u
#define IS_ACTIVE_SPAWNER_BIT_OFFSET                2u
#define DIE_AFTER_SPAWNING_AGENTS_BIT_OFFSET        3u
#define REBUILD_KILLED_AGENTS_BIT_OFFSET            4u

#define RECT_SHAPE_TYPE     0
#define TRI_SHAPE_TYPE      1    // isosceles triangle
#define BLOB_SHAPE_TYPE     2  
#define HEXAGON_SHAPE_TYPE  3
#define OCTAGON_SHAPE_TYPE  4
#define STAR_SHAPE_TYPE     5
#define HEART_SHAPE_TYPE    6
#define CROSS_SHAPE_TYPE    7
#define SPRITE_SHAPE_TYPE   8
#define AGENT_SHAPE_TYPE    9
#define PUSH_SHAPE_TYPE     10

//! for fixed float conversions of damage and modifiers
#define LOG_SCALE  65536.0   // 16.16 fixed point
#define HP_SCALE 1024.0   // 1/1024 hp resolution


#define APPLY_BURN_PROJECTILE_STATUS_BIT                0
#define STEERS_TO_TARGET_PROJECTILE_STATUS_BIT          1 //! projectile flies towards it's target
#define PASSES_WALLS_PROJECTILE_STATUS_BIT              2 //! 
#define SPLIT_ON_DEATH_PROJECTILE_STATUS_BIT            3 //! 
#define EXPLODE_ON_DEATH_PROJECTILE_STATUS_BIT          4 //! 
#define EXPLODE_ON_KILL_PROJECTILE_STATUS_BIT           5 //! 
#define STUN_ON_DEATH_PROJECTILE_STATUS_BIT             6 //! 
#define STUN_ON_HIT_PROJECTILE_STATUS_BIT               7 //! 
#define SLOW_ON_KILL_PROJECTILE_STATUS_BIT              8 //! 
#define SLOW_ON_HIT_PROJECTILE_STATUS_BIT               9 //! 
#define BURN_ON_HIT_PROJECTILE_STATUS_BIT               10 //! 
#define BURN_ON_DEATH_PROJECTILE_STATUS_BIT             11 //! 
#define BURN_ON_KILL_PROJECTILE_STATUS_BIT              12 //! 
#define HAS_LIFETIME_PROJECTILE_STATUS_BIT              13 //! 
#define COLLIDES_WITH_AGENTS_PROJECTILE_STATUS_BIT      14
#define HAS_TARGET_AGENT_PROJECTILE_STATUS_BIT          15
#define DIES_ON_REACHING_TARGET_PROJECTILE_STATUS_BIT   16
#define NO_HITPOINT_LOSS_ON_HIT_PROJECTILE_STATUS_BIT   17
#define PUSHES_ENEMIES_PROJECTILE_STATUS_BIT            18
#define BOUNCES_WALLS_PROJECTILE_STATUS_BIT             19

#define BASIC_PROJECTILE_TYPE       0   
#define FIRE_PROJECTILE_TYPE        1
#define ENEMY_PROJECTILE_TYPE       2
#define GUN_TOWER_PROJECTILE_TYPE   3
#define ROCKET_PROJECTILE_TYPE      4
#define CANNON_PROJECTILE_TYPE      5
#define PROJECTILES_TYPE_COUNT      6

#define ARMOR_TYPE_CIRCLE       0
#define ARMOR_TYPE_TRIANGLE     1
#define ARMOR_TYPE_SHIELD       2

#endif //!COMMON_COMBAT_H