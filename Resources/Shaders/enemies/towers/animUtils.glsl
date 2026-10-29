#ifndef ANIM_UTILS_H
#define ANIM_UTILS_H

float rect(float t, float min_t, float max_t)
{
    return step(min_t, t) - step(max_t, t);
}

#endif //ANIM_UTILS_H