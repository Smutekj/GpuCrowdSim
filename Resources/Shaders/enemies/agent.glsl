#ifndef ENEMY_H
#define ENEMY_H

#include "commonCombat.h"
#include "entityId.glsl"
#include "getSetMacros.glsl"

#define REACH_REGION_GOAL_TYPE  0
#define KILL_AGENT_GOAL_TYPE    1

#define DIE_ON_FINISH_GOAL_STATUS_BIT 0 

#ifndef NULL_AGENT_ID
#define NULL_AGENT_ID 0
#endif
#ifndef NULL_ENTITY_ID
#define NULL_ENTITY_ID 0
#endif

struct AgentGoal
{
    uint flowfield_index;

    uint on_finish_status;
    uint goal_type;

    uint padding;
};
void setStatusBit(inout AgentGoal goal, uint bit_offset)
{
    goal.on_finish_status |= (1u << bit_offset);
}
void unsetStatusBit(inout AgentGoal goal, uint bit_offset)
{
    goal.on_finish_status &= (~(1u << bit_offset));
}
bool getStatusBit(inout AgentGoal goal, uint bit_offset)
{
    return (goal.on_finish_status & (1u << bit_offset)) != 0u;
}

#define MAKE_AGENT_GOAL_BUFFER(binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer AgentInfoBuffer                 \
{                                                                                       \
    AgentGoal agent_goals[];                                                            \
};

struct AgentDeath
{
    vec2 nav_pos;
    uint reason;
    uint killer_agent_id;
    uint killer_cpu_id;
    uint base_motion_state;
};

#define MAKE_AGENT_DEATH_BUFFER(binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer AgentDeathBuffer                 \
{                                                                                       \
    AgentDeath agent_deaths[];                                                            \
};

struct Agent{
    vec2 pos;
    vec2 vel;

    uint speed_max_speed;
    float health;
    float action_time;
    uint status;
    
    uint radius_angle;
    uint target_id;

    uint generation_team_id_type_inv_mass;
    float max_health;
    
    uint attack_speed_damage;
    uint range_armor;
    
    uint goal_id; 
    uint next_list_item;
};

#define ATTACK_SPEED_SCALE 500.
#define RANGE_SCALE 16.
#define DAMAGE_SCALE 1000.
#define ARMOR_SCALE 1000. 
MAKE_GETSET2(Agent, AttackSpeed, attack_speed_damage, 0, 16, 0., ATTACK_SPEED_SCALE)
MAKE_GETSET2(Agent, Damage, attack_speed_damage, 16, 16, 0., DAMAGE_SCALE)
MAKE_GETSET2(Agent, Range, range_armor, 0, 16, 0., RANGE_SCALE)
MAKE_GETSET2(Agent, Armor, range_armor, 16, 16, -ARMOR_SCALE, ARMOR_SCALE)

struct AgentBase
{
    float attack_speed;
    float damage;
    float health;
    float armor;

    float range;
    float speed;
    float radius;
    float inv_mass;

    uint status;
    uint damage_armor_type;
    uint logic_type;
    uint padding1;
};
//! all values are in fixed format because One agent can have multiple status effects 
struct AgentModifiers
{
    uint status;
    uint killer_agent_id;
    
    int speed;
    int speed_log;
    int attack_speed_log;
    int range;
    int armor;
    int damage_log;
    
    int damage_received;
    int health_healed;

    uint status_effects_list_head;
    float damage_received_timer;
};

#define LOG_SCALE  65536.0   // 16.16 fixed point
int encodeLog(float factor)
{
    factor = max(factor, 1e-3);                   // avoid log2(0) = -inf
    return int(round(log2(factor) * LOG_SCALE));
}
float decodeLog(int log_fixed)
{
    return exp2(float(log_fixed) / LOG_SCALE);
}

#define HP_SCALE 100.0   // 1/1024 hp resolution
int encodeDamage(float dmg)
{
    return int(round(dmg * HP_SCALE));
}
float decodeDamage(uint fx)
{
    return float(fx) / HP_SCALE;
}
float decodeRange(uint fx)
{
    return float(fx) / 65536.0;
}
float decodeArmor(int fx)
{
    return float(fx) / 65536.0;
}

#define MAKE_AGENT_BASES(binding_point) \
layout(std140, binding = AGENT_BASES_UNIFORM_BINDING) uniform AgentBases \
{ \
    AgentBase agent_bases[AGENT_TYPES_MAX_COUNT]; \
};
#define MAKE_AGENT_MODIFIERS(binding_point, specifiers) \
layout(std430, binding = binding_point) specifiers buffer AgentModifiersBuffer \
{ \
    AgentModifiers agent_modifiers[]; \
};

struct AgentMappings
{
    uint entity_id;
    uint cpu_id;
};
#define MAKE_AGENT_ENTITY_IDS(binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer AgentEntityIds                 \
{                                                                                       \
    uint agent_entity_ids[];                                                            \
};

vec2 getRadiusAngle(in Agent agent)
{
    vec2 n = unpackUnorm2x16(agent.radius_angle);
    return vec2(n.x * RADIUS_SCALE, n.y * ANGLE_SCALE);
}
float getRadius(in Agent agent)
{
    return unpackUnorm2x16(agent.radius_angle).x * RADIUS_SCALE;
}
float getAngle(in Agent agent)
{
    return unpackUnorm2x16(agent.radius_angle).y * ANGLE_SCALE;
}

void setRadiusAngle(inout Agent agent, float radius, float angle)
{
    float wrapped_angle = mod(angle, TWO_PI);   // [0, 2π), also handles negatives
    agent.radius_angle = packUnorm2x16(vec2(radius / RADIUS_SCALE, wrapped_angle / ANGLE_SCALE));
}
void setAngle(inout Agent agent, float angle)
{
    vec2 n = unpackUnorm2x16(agent.radius_angle);
    float wrapped_angle = mod(angle, TWO_PI);
    agent.radius_angle = packUnorm2x16(vec2(n.x, wrapped_angle / ANGLE_SCALE));
}
void setRadius(inout Agent agent, float radius)
{
    vec2 n = unpackUnorm2x16(agent.radius_angle);
    agent.radius_angle = packUnorm2x16(vec2(radius / RADIUS_SCALE, n.y));
}

vec2 getSpeedMaxSpeed(in Agent agent)
{
    vec2 n = unpackUnorm2x16(agent.speed_max_speed);
    return vec2(n.x * SPEED_SCALE, n.y * MAX_SPEED_SCALE);
}
float getSpeed(in Agent agent)
{
    return unpackUnorm2x16(agent.speed_max_speed).x * SPEED_SCALE;
}
float getMaxSpeed(in Agent agent)
{
    return unpackUnorm2x16(agent.speed_max_speed).y * MAX_SPEED_SCALE;
}
void setSpeedMaxSpeed(inout Agent agent, float speed, float max_speed)
{
    agent.speed_max_speed = packUnorm2x16(vec2(speed / SPEED_SCALE, max_speed / MAX_SPEED_SCALE));
}
void setSpeed(inout Agent agent, float speed)
{
    vec2 n = unpackUnorm2x16(agent.speed_max_speed);
    agent.speed_max_speed = packUnorm2x16(vec2(speed / SPEED_SCALE, n.y));
}
void setMaxSpeed(inout Agent agent, float max_speed)
{
    vec2 n = unpackUnorm2x16(agent.speed_max_speed);
    agent.speed_max_speed = packUnorm2x16(vec2(n.x, max_speed / MAX_SPEED_SCALE));
}

uint getGeneration(in Agent agent)
{
    return bitfieldExtract(agent.generation_team_id_type_inv_mass, AGENT_GENERATION_BIT_OFFSET, AGENT_GENERATION_BIT_COUNT);
}
void setGeneration(inout Agent agent, in uint generation)
{
    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, generation, AGENT_GENERATION_BIT_OFFSET, AGENT_GENERATION_BIT_COUNT);
}
uint getTeamId(in Agent agent)
{
    return bitfieldExtract(agent.generation_team_id_type_inv_mass, AGENT_TEAM_ID_BIT_OFFSET, AGENT_TEAM_ID_BIT_COUNT);
}
void setTeamId(inout Agent agent, in uint team_id)
{
    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, team_id, AGENT_TEAM_ID_BIT_OFFSET, AGENT_TEAM_ID_BIT_COUNT);
}
uint getType(in Agent agent)
{
    return bitfieldExtract(agent.generation_team_id_type_inv_mass, AGENT_TYPE_BIT_OFFSET, AGENT_TYPE_BIT_COUNT);
}
void setType(inout Agent agent, in uint type)
{
    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, type, AGENT_TYPE_BIT_OFFSET, AGENT_TYPE_BIT_COUNT);
}
float getInvMass(in Agent agent)
{
    uint inv_mass_fixed = bitfieldExtract(agent.generation_team_id_type_inv_mass, AGENT_INV_MASS_BIT_OFFSET, AGENT_INV_MASS_BIT_COUNT);

    const float max_inv_mass = float(1u << AGENT_INV_MASS_BIT_COUNT) - 1.;
    float normalized_inv_mass = float(inv_mass_fixed) / max_inv_mass;
    return normalized_inv_mass * INV_MASS_SCALE;
}
void setInvMass(inout Agent agent, in float inv_mass)
{
    float clamped_inv_mass = clamp(inv_mass, 0., INV_MASS_SCALE);
    float normalized_inv_mass = clamped_inv_mass / INV_MASS_SCALE;
    const float max_inv_mass = float(1u << AGENT_INV_MASS_BIT_COUNT) - 1.;
    uint inv_mass_fixed = uint(floor(normalized_inv_mass * max_inv_mass));

    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, inv_mass_fixed, AGENT_INV_MASS_BIT_OFFSET, AGENT_INV_MASS_BIT_COUNT);
}


//! ########################################## //!
//! ########## HELPER FUNCITONS ############## //!
//! ########################################## //!

uint setBit(uint bit_field, uint bit_position)
{
    return  bit_field | (1u << bit_position);
}
void setBitTo(inout uint bit_field, uint bit_position)
{
    bit_field |= (1u << bit_position);
}
uint unsetBit(uint bit_field, uint bit_position)
{
    return  bit_field & (~(1u << bit_position));
}
bool getBit(uint bit_field, uint bit_position)
{
    return  (bit_field & (1u << bit_position)) != 0u;
}

//! the motion state lives in 2 bits of status at MOTION_STATE_BIT_OFFSET
uint getMotionState(uint status)
{
    return bitfieldExtract(status, MOTION_STATE_BIT_OFFSET, MOTION_STATE_BIT_COUNT);
}
uint setMotionState(uint status, uint new_motion_state)
{
    return bitfieldInsert(status, new_motion_state, MOTION_STATE_BIT_OFFSET, MOTION_STATE_BIT_COUNT);
}

void setStatusBit(inout Agent agent, uint bit_position)
{
    agent.status |= (1u << bit_position);
}

void unsetStatusBit(inout Agent agent, uint bit_position)
{
    agent.status &= (~(1u << bit_position));
}

bool getStatusBit(Agent agent, uint bit_position)
{
    return (agent.status & (1u << bit_position)) != 0u;
}
bool getStatusBit(Agent agent, int bit_position)
{
    return (agent.status & (1 << bit_position)) != 0;
}

#define IS_SWARM_AGENT_ID_BIT       20
#define IS_SIMULATED_AGENT_ID_BIT   21
bool isSwarm(uint agent_id)
{
    return (agent_id & (1u << IS_SWARM_AGENT_ID_BIT)) != 0u;
}
bool isSimulated(uint agent_id)
{
    return (agent_id & (1u << IS_SIMULATED_AGENT_ID_BIT)) != 0u;
}

struct Target
{
    uint generation;
    uint entity_id;
};

Target getTarget(uint target_id)
{
    Target target;
    target.generation = bitfieldExtract(target_id, 24, 4);
    target.entity_id = bitfieldExtract(target_id, 0, 24);
    return target;
}

uint targetId(Target target)
{
    return (target.generation << 24) | target.entity_id;
}

//! 
struct AgentStats
{
    uint damage_dealt;    
    uint overkill_damage;
    uint kill_count;
    uint healing_done;
};

#define MAKE_AGENT_STATS(binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer StatsTable                 \
{                                                                                       \
    AgentStats agent_stats[];                                                         \
};

struct DamageEvent
{
    float damage;
    uint damage_type;
    uint applier_agent_id;
    uint receiver_agent_id;
};
#define MAKE_DAMAGE_EVENTS_BUFFER(binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer DamageEvents                 \
{                                                                                       \
    uint damage_events_count;                                                           \
    uint damage_events_padding1;                                                           \
    uint damage_events_padding2;                                                           \
    uint damage_events_padding3;                                                           \
    DamageEvent damage_events[];                                                         \
};

void pushDamageEvent(DamageEvent event)
{
    uint new_slot =  atomicAdd(damage_events_count, 1u);
    damage_events[new_slot] = event;
}



#endif //ENEMY_H