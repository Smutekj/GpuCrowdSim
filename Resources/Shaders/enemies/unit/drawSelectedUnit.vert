#version 460 core 

precision highp float;   

#include "agent.glsl"
#include "unit.glsl"
#include "../commonBindings.h"
#include "bufferMacros.glsl"

MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ARRAY_BUFFER(unit, Unit, UNITS_ARRAY_BUFFER_BINDING, readonly);
layout (std430, binding = ALIVE_IN_BUFFER_BINDING) readonly buffer SelectedUnitIds
{
    uint selected_unit_ids_count;
    uint selected_unit_ids[];
};

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out float v_radius;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint unit_cpu_id = selected_unit_ids[gl_InstanceID];
    uint agent_index = decodeId(units[unit_cpu_id].agent_id).id;
    Agent comp = agents[agent_index];
    
    float radius = 1.1 * comp.radius;
    vec2 orient = vec2(1., 0.);
    vec2 scaled_pos = vec2(radius) * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + comp.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f * radius);
    v_uv = a_tex_pos;
    v_tex_coord = a_tex_pos;
    v_fill_color = vec4(0.,1.,0.1,0.7);
    v_radius = radius;
}                                             