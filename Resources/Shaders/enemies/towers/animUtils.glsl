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


#endif //ANIM_UTILS_H