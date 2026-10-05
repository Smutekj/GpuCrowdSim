#version 460 core 

precision highp float;   

#include "areaEffect.glsl"
#include "bufferMacros.glsl"

MAKE_ARRAY_BUFFER(area_effect, AreaEffect, AREA_EFFECTS_ARRAY_BUFFER_BINDING, );
MAKE_ALIVE_IDS_IN_BUFFER(area_effect, AreaEffect, ALIVE_IN_BUFFER_BINDING, readonly);

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


layout(std140, binding = TOWERS_TILE_ATLAS_UNIFORM_BINDING)uniform TileRects {
    vec4 tile_atlas[TOWERS_TILE_ATLAS_SIZE];
};

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out float v_radius;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint comp_id = area_effects_alive_in[gl_InstanceID];
    AreaEffect comp = area_effects[comp_id];
    
    vec2 radius_angle = comp.radius_angle;
    vec2 orient = vec2(cos(radius_angle.y), sin(radius_angle.y)) ;
    vec2 scaled_pos = comp.scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + comp.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f * comp.scale);
    v_uv = a_tex_pos;
    v_tex_coord = a_tex_pos;
    v_fill_color = vec4(1.,0.,0.,0.5);
    v_radius = radius_angle.x;
}                                             