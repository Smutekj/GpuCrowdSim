#version 460 core 

precision highp float;   

#include "agent.glsl"
#include "weapon.glsl"
#include "commonCombat.h"
#include "../commonBindings.h"
#include "bufferMacros.glsl"

MAKE_ALIVE_IN_BUFFER(weapon, HealingWeapon, ALIVE_IN_BUFFER_BINDING, readonly);
MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);

#line 15 0
layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


layout(std140, binding = TOWERS_TILE_ATLAS_UNIFORM_BINDING)uniform TileRects {
    vec4 tile_atlas[TOWERS_TILE_ATLAS_SIZE];
};

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out vec4 v_outline_color;
out float v_corner_radius;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    HealingWeapon weapon = weapons_alive_in[gl_InstanceID];
    Agent p = agents[decodeId(weapon.agent_id).id];
    
    Target target = getTarget(weapon.target_id);
    bool no_target = false;
    vec2 pos = p.pos;
    vec2 target_pos = p.pos;
    if(weapon.target_id != NULL_AGENT_ID)
    {
        target_pos = agents[target.entity_id].pos;
    }
    
    vec2 orient = normalize(pos - target_pos);
    vec2 center = (target_pos + pos)/2.f;
    vec2 scale = vec2(distance(pos, target_pos)/2.f, CONFIG_TILE_DIM*1.55f);

    vec2 scaled_pos =  scale * a_position;
    vec2 transformed_pos = vec2( orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                +orient.y * scaled_pos.x + orient.x * scaled_pos.y) + center;
    gl_Position = u_view_projection * vec4(transformed_pos, 0.0, 1.0);
    
    v_resolution = 2.f*scale;
    v_uv = a_tex_pos;
    v_tex_coord = v_uv;
    v_fill_color = no_target ? vec4(0.) : vec4(0.01, 4.7, 1.1, 0.9);
    v_outline_color  = no_target ? vec4(0.) : vec4(0.01, 3.2, 10.8, 0.9);
    v_corner_radius = 0.1;
}                                             