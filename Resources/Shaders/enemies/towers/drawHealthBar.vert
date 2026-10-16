#version 460 core 

precision highp float;   

#include "agent.glsl"
#include "tower.glsl"
#include "commonCombat.h"
#include "../commonBindings.h"
#include "bufferMacros.glsl"

MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IN_BUFFER(tower, Tower, ALIVE_IN_BUFFER_BINDING, readonly);
layout (std430, binding =  SPRITE_COMPS_ARRAY_BUFFER_BINDING) readonly buffer Cpu2GpuIds
{
    uint unit_to_agents_count;
    uint unit_to_agents[];
};

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


layout(std140, binding = TOWERS_TILE_ATLAS_UNIFORM_BINDING)uniform TileRects {
    vec4 tile_atlas[TOWERS_TILE_ATLAS_SIZE];
};

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out float v_corner_radius;
out float v_health_fraction;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    Tower tower = towers_alive_in[gl_InstanceID];
    Agent p = agents[tower.entity_id];

    vec2 radius_angle = getRadiusAngle(p);
    float radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 orient = vec2(cos(angle), sin(angle));
    
    vec2 tex_rect_pos = tile_atlas[tower.sprite_id].xy;
    vec2 tex_rect_size = tile_atlas[tower.sprite_id].zw;
    float aspect = tex_rect_size.y / tex_rect_size.x;

    vec2 scale = vec2(0.5 * CONFIG_TILE_DIM, 0.08 * CONFIG_TILE_DIM);
    vec2 scaled_pos =  scale * a_position;
    vec2 transformed_pos = vec2(scaled_pos.x,  scaled_pos.y);
    
    vec2 bar_offset = vec2(0., 1.1 * radius);
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos + bar_offset, 0.0, 1.0);
    
    v_resolution = 2.f*scale;
    v_uv = a_tex_pos;
    v_fill_color = vec4(1.);
    v_corner_radius = 0.1;
    v_health_fraction = p.health / p.max_health;
    
    v_tex_coord = vec2(tex_rect_pos.x + tex_rect_size.x * a_tex_pos.x, tex_rect_pos.y - tex_rect_size.y * (1.0 - a_tex_pos.y));
}                                             