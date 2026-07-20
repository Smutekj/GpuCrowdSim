#version 300 es 

precision highp float;    

in highp vec2 v_tex_coord;                          
in vec4 v_color;       

out vec4 FragColor;

uniform float u_time;

uniform sampler2D u_texture;

float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition)-Size+Radius,0.0))-Radius;
}

void main()
{
    vec2 uv = 2.*v_tex_coord - 1.;
    vec2 uv_rad = vec2(length(uv), atan(uv.y, uv.x));

    float k_r = 3.141592 / 0.2;
    float wave_speed = 3.141592*1.6;
    float circle = 1. - smoothstep(-0.05f, 0.05, uv_rad.x-0.9);
    float wave_r = (sin(uv_rad.x * k_r - wave_speed * u_time)*0.4 + 0.6) * circle;
    float wave_r2 = (sin(uv_rad.x * k_r/2.f - 4.*wave_speed * u_time)*0.5 + 0.5) * circle;
    
    vec3 wave_color = vec3(0.8667, 0.8667, 0.8431);
    vec3 col = (wave_r + wave_r2)*wave_color;

    // Output to screen
    FragColor = vec4(col*wave_r,wave_r);
}