#version 460 core 

precision highp float;   


layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

#include "commonBindings.h"
#include "renderComp.glsl"
#include "bufferMacros.glsl"

MAKE_ARRAY_BUFFER(sprite_comp, SpriteComp, SPRITE_COMPS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IDS_IN_BUFFER(sprite_comp, SpriteComp, SPRITES_ALIVE_OUT_BUFFER_BINDING, readonly);

layout(std140, binding = TOWERS_TILE_ATLAS_UNIFORM_BINDING)uniform TileRects {
    vec4 tile_atlas[TOWERS_TILE_ATLAS_SIZE];
};

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_tex_coord;      
out vec4 v_fill_color;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint comp_id = sprite_comps_alive_in[gl_InstanceID];
    SpriteComp comp = sprite_comps[comp_id];
    
    vec2 tex_rect_pos = tile_atlas[comp.sprite_id].xy;
    vec2 tex_rect_size = tile_atlas[comp.sprite_id].zw;
    float aspect = tex_rect_size.y / tex_rect_size.x;

    vec2 scaled_pos = comp.scale * a_position;
    scaled_pos.y *= aspect;
    vec2 transformed_pos = vec2(comp.orient.x * scaled_pos.x - comp.orient.y * scaled_pos.y,
                                comp.orient.y * scaled_pos.x + comp.orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + comp.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f * comp.scale);
    v_uv = a_tex_pos;
    v_tex_coord = vec2(tex_rect_pos.x + tex_rect_size.x * a_tex_pos.x, 1. - tex_rect_pos.y - tex_rect_size.y * (1.0 - a_tex_pos.y));
    v_fill_color = comp.color;
}                                             