#ifndef SIMULATE_AGENTS_HELPER_H
#define SIMULATE_AGENTS_HELPER_H

#define VEL_SCALE 10.
vec2 toFloat(ivec2 fixed_value)
{
    const float max_vel_fixed = float(1u << 30u);
    return vec2(
            float(fixed_value.x) / max_vel_fixed * VEL_SCALE,
            float(fixed_value.y) / max_vel_fixed * VEL_SCALE
            );
}
uvec2 toFixed(vec2 float_value)
{
    const float max_vel_fixed = float(1u << 30u);
    return vec2(  
        int(float_value.x / VEL_SCALE * max_vel_fixed),
        int(float_value.y / VEL_SCALE * max_vel_fixed)
                    ) ;
}

#endif //SIMULATE_AGENTS_HELPER