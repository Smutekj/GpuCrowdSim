#ifndef UNIT_H
#define UNIT_H

#include "commonCombat.h"


struct Unit{
    vec2 focus_center;
    vec2 focus_dir;
    float focus_radius;
    float focus_angle_spread;

    vec2 pos;
    vec2 vel;
    vec2 orient;
    float radius;

    uint target_mode;
    uint status;
};


#endif //UNIT_H