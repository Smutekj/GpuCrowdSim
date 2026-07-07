#pragma once

#include <functional>
#include <unordered_map>
#include <memory>

#include <describe.hpp>

#include <Utils/Vector2.h>
#include "ObjectRegistry.h"

class GameWorld;
class LayersHolder;
struct Assets;
struct CollisionData;

struct Transform2D
{
    utils::Vector2f trans;
    utils::Vector2f scale;
    float angle;           //! degrees!
    utils::Vector2f pivot; //! degrees!
};

class GameObject
{
public:
    struct Spec
    {
        virtual ~Spec() = default;

        utils::Vector2f pos = {0.f};
        utils::Vector2f size = {5.f};
        utils::Vector2f vel = {0.f};
        float angle = 0.f;
        float max_speed = 250.f;
        float max_acc = 70.f;

        TypeId obj_type = TypeId::GameObject;
    };

public:
    GameObject() = default;
    GameObject(GameWorld *world, const Spec &spec, int id, ObjectType type);
    virtual ~GameObject() = default;

    virtual void update(float dt);
    virtual void onCreation();
    virtual void onDestruction() {};
    virtual void draw(LayersHolder &target, Assets &assets);
    virtual void onCollisionWith(GameObject &obj, CollisionData &c_data);

    void integrate(float dt);

    void kill();
    bool isDead() const;

    void updateAll(float dt);

    const utils::Vector2f getPosition() const;
    const utils::Vector2f getOriginPosition() const;
    void setPosition(utils::Vector2f new_position);
    void move(utils::Vector2f by);

    float getAngle() const;
    void setAngle(float angle);

    int getId() const;
    ObjectType getType() const;

    void setSize(utils::Vector2f size);
    const utils::Vector2f &getSize() const;
    
    const utils::Vector2f getVel() const;

    bool isRoot() const;
    // void addChild(GameObject *child);
    void addChild(std::shared_ptr<GameObject> child);
    void removeChild(std::shared_ptr<GameObject> child);
    bool isParentOf(GameObject *child) const;

public:
    GameObject *m_parent = nullptr;
    GameWorld *m_world;

    utils::Vector2f m_pos;
    utils::Vector2f m_size = {1, 1};
    float m_angle = 0;

    utils::Vector2f m_pivot = {0.f, 0.f};
    
    utils::Vector2f m_vel = {0, 0};
    utils::Vector2f m_acc = {0, 0};
    
    float m_max_vel;
    int m_id;

private:
    ObjectType m_type;
};
using GameObjectSpec = GameObject::Spec;
BOOST_DESCRIBE_STRUCT(GameObject::Spec, (), (pos, size, vel, angle, max_speed, obj_type));

float distance(const GameObject &obj1, const GameObject &obj2);
float distance(const GameObject &obj, const utils::Vector2f &pos);
float distance(const utils::Vector2f &pos, const GameObject &obj);
