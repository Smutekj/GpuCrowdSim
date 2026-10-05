#version 460 core 

precision highp float;   

#include "commonBindings.h"
#include "agent.glsl"
#include "bufferMacros.glsl"

layout(location = 0) in vec3 a_position; 
layout(location = 1) in vec3 a_normal; 
layout(location = 2) in vec2 a_tex_pos; 


MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IDS_IN_BUFFER(agent, Agent, ALIVE_IN_BUFFER_BINDING, readonly);


out vec2 v_resolution;
out vec2 v_tex_coord;      
out vec4 v_fill_color;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint entity_id = agents_alive_in[gl_InstanceID];
    Agent p = agents[entity_id];
    
    vec3 scaled_pos = p.radius * a_position;
    vec3 transformed_pos = vec3(p.orient.x * scaled_pos.x - p.orient.y * scaled_pos.y,
                                p.orient.y * scaled_pos.x + p.orient.x * scaled_pos.y, scaled_pos.z);
    
    gl_Position = u_view_projection * vec4(transformed_pos + vec3(p.pos, 0.), 1.0);
    
    // Target target = getTarget(p.target_id);
    v_resolution = vec2(2.f*p.radius);
    v_fill_color =  vec4(1.,0.5,0.4,0.);
    v_tex_coord = a_tex_pos;
}                                             