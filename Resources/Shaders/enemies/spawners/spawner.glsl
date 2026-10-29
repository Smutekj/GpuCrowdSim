#ifndef SPAWNER_H
#define SPAWNER_H


struct Spawner
{
    uint agent_id;
    uint target_id;
    
    uint enemy_type;
    float spawn_rate;
    
    uint alive_count;
    uint max_alive_count;

    float timer;
    float lifetime;
    
    uint generation;
    uint type;
};

struct AgentTemplate
{
    float move_speed;
    float turn_rate;
    float attack_speed;
    float damage;
    float range;
    float inv_mass;
    uint type;
    uint status;
};

#define AGENT_TEMPLATES_UNIFORM_BINDING 10
#define AGENT_TYPE_MELEE_BLOB 0
#define AGENT_TYPE_RANGED_TRI 1
#define AGENT_TYPES_COUNT 2
layout (std140, binding = AGENT_TEMPLATES_UNIFORM_BINDING) uniform AgentTemplates
{
    AgentTemplate agent_templates[AGENT_TYPES_COUNT];
};

#endif //SPAWNER_H