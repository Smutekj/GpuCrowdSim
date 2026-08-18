
struct Particle {
    vec2 pos;
    vec2 vel;
    vec2 acc;
    
    vec2 scale;
    
    vec4 color1;
    vec4 color2;
    
    float angle;
    float v1;
    float v2;
    
    float life_time;
    float age;
    
    uint owner_id;
};