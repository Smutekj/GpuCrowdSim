#ifndef MAP_COLLISION_H
#define MAP_COLLISION_H

#include "../map/commonBindings.h"

struct SDFData
{
    vec2 gradient;
    float sdf;
};
SDFData sdgRoundedBox(vec2 p, vec2 b, float radius)
{
    vec2 w = abs(p) - b + vec2(radius);
    vec2 s = vec2(p.x < 0.0 ? -1. : 1., p.y < 0.0 ? -1. : 1.);
    float g = max(w.x, w.y);
    vec2 q = max(w, vec2(0.0f));
    float l = length(q);
    vec2 side_gradient = (w.x > w.y) ? vec2(s.x, 0.) : vec2(0., s.y);
    SDFData result;
    result.sdf = (g > 0.0) ? l - radius : g - radius; 
    result.gradient = (g > 0.0) ? vec2(q.x * s.x, q.y * s.y) / l : side_gradient;
    return result;
};

#define SQRT2_F 1.41421356f 

vec2 closestPointOnSegment(vec2 pos, vec2 v1, vec2 v2)
{
    vec2 t = v2 - v1;
    
    vec2 dr1 = pos - v1; 
    vec2 dr2 = pos - v2; 
    
    float dr1_t = dot(dr1, t);
    float dr2_t = dot(dr2, t);
    
    if(dr1_t <= 0.)
    {
        //! v1 is closest
        return v1;
    }
    
    if(dr2_t >= 0.)
    {
        return v2;
    }
    
    return v1 + t * dr1_t/dot(t, t);
}

//! map collision
vec4 collideWithTile(vec2 tile_center, uint tile_type, uint tile_dir, float tile_dim, vec2 pos, vec2 vel, float radius)
{
    vec4 pos_vel = vec4(pos, vel);

    const vec2 diag_points_norm[5][3] = {
        {vec2(0.), vec2(0.), vec2(1., 0.)},
        {vec2(-1., +1.), vec2(+1., -1.), vec2(+1./SQRT2_F, +1./SQRT2_F)},
        {vec2(-1., -1.), vec2(+1., +1.), vec2(+1./SQRT2_F, -1./SQRT2_F)},
        {vec2(-1., +1.), vec2(+1., -1.), vec2(-1./SQRT2_F, -1./SQRT2_F)},
        {vec2(-1., -1.), vec2(+1., +1.), vec2(-1./SQRT2_F, +1./SQRT2_F)},
    };

    if (tile_type == TILE_TYPE_NONE && tile_dir == TILE_DIR_CENTER)
    {
        return pos_vel;
    }
    if(tile_type != TILE_TYPE_NONE && tile_dir != TILE_DIR_CENTER)
    {
        vec2 v1 = diag_points_norm[tile_dir][0];
        vec2 v2 = diag_points_norm[tile_dir][1];
        vec2 normal = diag_points_norm[tile_dir][2];
        
        vec2 closest_point = closestPointOnSegment(pos - tile_center, 0.5*tile_dim *v1, 0.5*tile_dim* v2);
        vec2 delta = pos - (tile_center + closest_point);
        float dist = length(delta);

        float penetration = radius - dist;
        if (penetration >= 0.f)
        {
            float vel_in_normal = dot(vel, normal);
            if (vel_in_normal < 0.0)
            {
                pos_vel.zw -= vel_in_normal * normal;
            }
            pos_vel.xy += penetration * normal;
        }
        return pos_vel;
    }

    
    SDFData sdf_data = sdgRoundedBox(pos - tile_center, vec2(tile_dim / 2.f), 0.);
    vec2 normal = sdf_data.gradient;
    float sdf = sdf_data.sdf;

    float vel_in_normal = dot(vel, normal);
    float overlap = (radius / 2.f - sdf);
    if (overlap > 0.f)
    {
        if (vel_in_normal < 0.f)
        {
            //! going into tile
            pos_vel.zw -= vel_in_normal * normal;
        }
        pos_vel.xy += overlap * normal;
    }
    return pos_vel;
}

#endif //MAP_COLLISION_H