#version 460 core 

precision highp float;   

#include "agent.glsl"
#include "tower.glsl"
#include "commonCombat.h"
#include "../commonBindings.h"
#include "bufferMacros.glsl"

MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


layout(std430, binding = ALIVE_IN_BUFFER_BINDING)buffer AliveTowersIn {
    uint alive_towers_in_count;
    uint padding1;
    uint padding2;
    uint padding3;
    Tower alive_towers_in[];
};

layout(std430, binding = ALIVE_IN_BUFFER_BINDING)buffer AliveIn {
    uint alive_in_count;
    uint alive_in_entity_ids[];
};


layout(std140, binding = TOWERS_TILE_ATLAS_UNIFORM_BINDING)uniform TileRects {
    vec4 tile_atlas[TOWERS_TILE_ATLAS_SIZE];
};

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out float v_corner_radius;
out float v_outline_width;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    Tower tower = alive_towers_in[gl_InstanceID];
    Agent p = agents[decodeId(tower.agent_id)];
    
    vec2 radius_angle = getRadiusAngle(p);
    float radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 orient = vec2(cos(angle), sin(angle));

    vec2 tex_rect_pos = tile_atlas[tower.sprite_id].xy;
    vec2 tex_rect_size = tile_atlas[tower.sprite_id].zw;
    float aspect = tex_rect_size.y / tex_rect_size.x;

    vec2 scaled_pos = radius * a_position;
    scaled_pos.y *= aspect;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f*radius);
    v_uv = a_tex_pos;
    v_fill_color = getStatusBit(p, BURN_STATUS_BIT_OFFSET) ? vec4(1.,0.,0.,1.) : vec4(1.);
    v_corner_radius = 0.1;
    v_outline_width = radius * 0.15f;
    
    v_tex_coord = vec2(tex_rect_pos.x + tex_rect_size.x * a_tex_pos.x, tex_rect_pos.y - tex_rect_size.y * (1.0 - a_tex_pos.y));
}                                             