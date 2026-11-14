#ifndef ANIM_UTILS_H
#define ANIM_UTILS_H

float rect(float t, float min_t, float max_t)
{
    return step(min_t, t) - step(max_t, t);
}

float bump(float t, float t_start, float width, float maximum)
{
    float y = -4. * maximum / (width  * width) * (t - t_start) * (t - t_start - width);
    return rect(t, t_start, t_start + width) * y;
}

float peak(float t, float t_start, float width, float maximum)
{
    float y = maximum * (1. - abs(t - t_start - width * 0.5f) * 2. / width);
    return rect(t, t_start, t_start + width) * y;
}

float peak(float t, float t_start, float t_peak, float t_end, float maximum)
{
    float y1 = maximum * (t - t_start) / (t_peak - t_start);
    float y2 = maximum * (t_end - t) / (t_end- t_peak);
    return rect(t, t_start, t_peak) * y1 + rect(t, t_peak, t_end) * y2;
}


#define BUILDING_BUILD_TIME 1.
#define ANIM_BLEND_DURATION 0.2
#define ANIM_STATE_IDLE 0
#define ANIM_STATE_FIGHTING 1
#define ANIM_STATE_BUILDING 2

float buildingAnim(float t,  float time_scale)
{
    const float KICK_TIME = 0.25;
    const float DAMPING   = 1.5;
    const float SPRING    = 12.0;
    const float AMPLITUDE = 1.4;

    // Convert real time to animation time
    t /= max(time_scale, 0.0001);

    // Phase 1: fast ease-out kick (0 -> 1)
    float k = clamp(t / KICK_TIME, 0.0, 1.0);
    float kick = AMPLITUDE *(1.0 - pow(1.0 - k, 3.0));

    // Phase 2: damped spring return (1 -> 0, small overshoot)
    float r = max(t - KICK_TIME, 0.0);
    float damped_oscilations = exp(-DAMPING * r) * cos(SPRING * r);
    float oscilate_back = 1. + (kick - 1.) * damped_oscilations ;

    return (t < KICK_TIME ? kick : oscilate_back);
}

struct TowerPose
{
    float scale;
    float offset;
};

struct UnitPose
{
    float scale;
    float offset;
};

#endif //ANIM_UTILS_H