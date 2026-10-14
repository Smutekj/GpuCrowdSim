#version 460 core 

precision highp float;   

#include "commonBindings.h"
#include "agent.glsl"
#include "towers/tower.glsl"
#include "bufferMacros.glsl"

layout(location = 0) in vec3 a_position; 
layout(location = 1) in vec3 a_normal; 
layout(location = 2) in vec2 a_tex_pos; 
layout(location = 3) in vec4 a_color; 


MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IN_BUFFER(tower, Tower, ALIVE_IN_BUFFER_BINDING, readonly);


out vec2 v_resolution;
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out vec3 v_world_pos;
out vec3 v_normal;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint agent_id = towers_alive_in[gl_InstanceID].entity_id;
    uint agent_index = decodeId(agent_id).id;
    Agent p = agents[agent_index];
    
    vec2 radius_angle = getRadiusAngle(p);
    float radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 orient = vec2(cos(angle), sin(angle));

    mat3 correction_from_gltf = {
        {0,1,0},
        {-1,0,0},
        {0,0,-1},
    };
    vec3 scaled_pos = 0.5*radius * (correction_from_gltf * a_position);
    vec3 transformed_pos = vec3(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y, scaled_pos.z);
    
    vec4 world_pos = u_view_projection * vec4(transformed_pos + vec3(p.pos, 0.011), 1.0);
    gl_Position = world_pos; 
    

    // Target target = getTarget(p.target_id);
    v_resolution = vec2(2.f*radius);
    v_fill_color =  a_color;
    v_tex_coord = a_tex_pos;
    v_world_pos = world_pos.xyz;
    v_normal = a_normal;
}                                             