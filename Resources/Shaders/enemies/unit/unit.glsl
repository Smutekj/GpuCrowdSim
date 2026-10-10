#ifndef UNIT_H
#define UNIT_H

#define UNIT_STATUS_IS_SELECTED 0



struct Unit{
    vec2 focus_center;
    vec2 focus_dir;
    float focus_radius;
    float focus_angle_spread;

    vec2 pos;
    vec2 vel;
    vec2 orient;
    float radius;

    uint status;
};


#endif //UNIT_H