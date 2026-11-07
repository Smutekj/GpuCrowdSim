#version 460 core 

precision highp float;   

#include "commonBindings.h"
#include "agent.glsl"
#include "bufferMacros.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IDS_IN_BUFFER(agent, Agent, ALIVE_IN_BUFFER_BINDING, readonly);


out vec2 v_resolution;
out vec2 v_tex_coord;      
out vec2 v_uv;      
out vec4 v_fill_color;
out vec4 v_outline_color;
out float v_outline_width;

uniform mat4 u_view_projection;
uniform ivec2 u_map_size;
uniform float u_outline_width = 0.f;

void main()                                   
{                                     
    uint entity_id = agents_alive_in[gl_InstanceID];
    Agent p = agents[entity_id];

    uint team_id = getTeamId(p);
    vec2 radius_angle = getRadiusAngle(p);
    float radius = CONFIG_TILE_DIM; //radius_angle.x;
    float angle = radius_angle.y;
    vec2 orient = vec2(cos(angle), sin(angle));
    
    vec2 scaled_pos = radius * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f*radius);
    v_uv = a_tex_pos;
    v_fill_color =  team_id == 0 ? vec4(0.,1.,0.,1.0) : vec4(1.,0.,0.,1.0);
    v_outline_width = radius * 0.25f;
    v_tex_coord = a_tex_pos;
}                                             