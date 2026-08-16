// #include "Factories.h"

// #include "Components.h"
// #include "GameWorld.h"

// EntityId createBullet(GameObjectSpec spec,
//                       ResolverType type,
//                       EntityId parent,
//                       GameWorld &m_world,
//                       LayersHolder& m_layers,

//                     )
// {
//     EntityId new_id = m_world.insertEntity(parent);
//     Entity &bullet = m_world.get(new_id);

//     bullet.pos = spec.pos;
//     bullet.acc = spec.vel;
//     bullet.vel = spec.vel;
//     bullet.orient = spec.orient;
//     bullet.scale = spec.size / 2.f;

//     RectComponent s_comp;
//     s_comp.p_canvas = m_layers.getCanvasP("Bloom");
//     s_comp.rect = BlurredRect{
//         .fill_color = {0.7, 0.7, 0., 1.},
//         .outline_color = {2.0, 0.7, 0.1, 1.},
//         .corner_radius = 0.2,
//         .outline_width = spec.size.y,
//     };
//     CollisionComponent c_comp;
//     c_comp.resolver = type;
//     c_comp.on_wall_collision = [this, new_id](Tile &tile)
//     {
//         m_world.eraseEnqueue(new_id);
//     };
//     c_comp.on_collision = [this, new_id](EntityId id)
//     {
//         Entity &collided = m_world.get(id);
//         Entity bullet = m_world.get(new_id);
//         Vec2 dr = collided.pos - bullet.pos;
//         dr /= utils::norm(dr);
//         collided.vel += dr * TILE_DIM * 2.f;
//     };

//     // MotionComponent m_comp;
//     // m_comp.max_vel = TILE_DIM * 20.f;
//     // m_comp.break_factor = 0.f;
//     LifetimeComponent l_comp = {.life_time = 10.f};

//     m_world.insertComponent(new_id, s_comp, c_comp, l_comp, IntegrationComponent{});

//     return new_id;
// }