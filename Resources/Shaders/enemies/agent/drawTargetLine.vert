#version 460 core 

precision highp float;   

#include "commonCombat.h"
#include "enemy.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(std430, binding = ALIVE_IN_BUFFER_BINDING)buffer AliveIn {
    uint alive_in_count;
    uint alive_in_entity_ids[];
};

out vec2 v_resolution;
out vec2 v_tex_coord;      
out vec4 v_fill_color;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint entity_id = alive_in_entity_ids[gl_InstanceID];
    Agent p = agents[entity_id];
    Target target = getTarget(p.target_id);
    vec2 start_pos = p.pos;
    vec2 end_pos = vec2(0., 0.);
    vec4 color = vec4(1.);
    if(target.entity_id != NULL_AGENT_ID)
    {
        end_pos = agents[target.entity_id].pos;
    }else{
        color = vec4(0);
    }

    vec2 scale = vec2(distance(start_pos, end_pos), 0.0015)/2.f;
    vec2 orient = normalize(end_pos - start_pos);
    
    vec2 scaled_pos = scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + (start_pos + end_pos)/2.f, 0.0, 1.0);
    
    bool is_visible =  getStatusBit(entity_id, COMBAT_STATE_TARGET_VISIBLE);
    v_fill_color = color * (is_visible ? vec4(1,0,1,1) : vec4(0.1,1.2,0.1,1.));
    v_tex_coord = a_tex_pos;
}                                             