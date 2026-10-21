#version 460 core 

precision highp float;   

#include "commonBindings.h"
#include "light.glsl"
#include "bufferMacros.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


MAKE_ARRAY_BUFFER(light, Light, LIGHTS_ARRAY_BUFFER_BINDING, readonly)
MAKE_ALIVE_IDS_IN_BUFFER(light, Light, ALIVE_IN_BUFFER_BINDING, readonly)

out vec2 v_resolution;
out vec2 v_uv;      
out vec4 v_fill_color;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint comp_id = lights_alive_in[gl_InstanceID];
    Light comp = lights[comp_id];

    vec2 scaled_pos = comp.radius * a_position;
    gl_Position = u_view_projection * vec4(scaled_pos + comp.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f * comp.radius);
    v_uv = a_tex_pos;
    v_fill_color = comp.color;
}                                             