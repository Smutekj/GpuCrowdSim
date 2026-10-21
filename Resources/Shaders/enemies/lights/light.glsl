#ifndef LIGHT_COMP_H
#define LIGHT_COMP_H


struct Light
{
    vec4 color;
    vec2 pos;

    float radius;
    uint entity_id;
};


#endif // LIGHT_COMP_H