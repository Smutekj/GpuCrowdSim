#pragma once

#include <unordered_set>

struct Stats
{
    int enemies_killed = 0;
    int walls_hit = 0;
    int obstacle_hits = 0;
    int suicide_enemy_kills = 0;
    int patrol_enemy_kills = 0;
    int meteors_destroyed = 0;
    int satellite_destroyed = 0;
    int enemy_kills = 0;
    int turret_kills = 0;
    int ufo_kills = 0;
    int meteor_kills = 0;
    int box_kills = 0;
    int ufo_snipes = 0;
    int money_earned = 0;
    int fuel_picked_up = 0;
    int health_picked_up = 0;
    int speed_picked_up = 0;
    int money_picked_up = 0;
    int rocket_picked_up = 0;
    int pickups_picked_up = 0;
    int meteor_hit_count = 0;
    int box_hit_count = 0;
    float damage_sustained = 0.;
    int gates_passed = 0;
    float no_hit_time_wall = 0.f;
    float no_hit_time_bullet = 0.f;
    float no_hit_time_obstacle = 0.f;
    float max_no_hit_time_obstacle = 0.f;
    float max_no_hit_time_wall = 0;
    float distance = 0.f;
    float max_speed = 0.f;
    
    std::unordered_set<int> hit_ids;
};