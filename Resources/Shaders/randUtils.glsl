
#ifndef RAND_UTILS_GLSL
#define RAND_UTILS_GLSL

const float RAND_UTILS_TWO_PI = 6.28318530718;

float rand(vec2 co){
    return fract(sin(dot(co, vec2(12.9898, 78.233))) * 43758.5453);
}

vec2 randDir(vec2 direction, float angle_spread, vec2 seed)
{
    float angle = atan(direction.y, direction.x)
                + angle_spread * (2.0 * rand(seed) - 1.0);
    return vec2(cos(angle), sin(angle));
}

vec2 randDir(vec2 seed)
{
    float angle = RAND_UTILS_TWO_PI * rand(seed);
    return vec2(cos(angle), sin(angle));
}

#endif