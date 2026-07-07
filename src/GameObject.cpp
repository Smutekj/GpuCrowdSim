#include "GameObject.h"

#include "GameWorld.h"

GameObject::GameObject(GameWorld *world, const GameObject::Spec &spec, int id, ObjectType type)
    : m_pos(spec.pos),
      m_vel(spec.vel),
      m_size(spec.size),
      m_angle(spec.angle),
      m_max_vel(spec.max_speed),
      m_world(world), m_id(id), m_type(type)
{
}

void GameObject::update(float dt)
{
    m_vel += m_acc * dt;
};

void GameObject::integrate(float dt)
{
    //! soft fall-off of speed
    float speed = utils::norm(m_vel) + 0.00001f;
    m_vel -= (speed - m_max_vel > 0.f) * (speed - m_max_vel) * m_vel / speed * dt * 50;
    m_pos += m_vel * dt;
}

void GameObject::onCollisionWith(GameObject &obj, CollisionData &c_data) {
};

void GameObject::onCreation() {}
void GameObject::draw(LayersHolder &target, Assets &assets) {}

void GameObject::updateAll(float dt)
{
    if (m_parent)
    {
        // m_vel = m_parent->m_vel;
    }
    update(dt);
}

bool GameObject::isRoot() const
{
    return m_parent == nullptr;
}

const utils::Vector2f GameObject::getPosition() const
{
    if (m_parent)
    {
        utils::Vector2f origin = {m_pivot.x * m_size.x, m_pivot.y * m_size.y};
        auto r = utils::rotate(-origin, m_angle) + m_pos;
        auto pr = m_parent->getPosition();
        return pr + utils::rotate(r, m_parent->getAngle());
    }
    return m_pos;
}

const utils::Vector2f GameObject::getOriginPosition() const
{
    utils::Vector2f origin = {m_pivot.x * m_size.x, m_pivot.y * m_size.y};
    if (m_parent)
    {
        auto r = m_pos;
        auto pr = m_parent->getPosition();
        return pr + r;
    }
    return m_pos - utils::rotate(origin, m_angle);
}

float GameObject::getAngle() const
{
    if (m_parent)
    {
        return m_angle + m_parent->getAngle();
    }
    return m_angle;
}

const utils::Vector2f GameObject::getVel() const
{
    if (m_parent)
    {
        return m_parent->getVel() + m_vel;
    }
    return m_vel;
}

int GameObject::getId() const
{
    return m_id;
}

ObjectType GameObject::getType() const
{
    return m_type;
}


bool GameObject::isParentOf(GameObject *child) const
{
    //! walk through queried object parents, if we find ourselves we are a parent of the child
    GameObject *curr = child->m_parent;
    while (curr)
    {
        if (curr == this)
        {
            return true;
        }
        curr = curr->m_parent;
    }
    return false;
}

void GameObject::kill()
{
}

void GameObject::setPosition(utils::Vector2f new_position)
{
    m_pos = new_position;
}

void GameObject::setSize(utils::Vector2f size)
{
    m_size = size;
}

const utils::Vector2f &GameObject::getSize() const
{
    return m_size;
}

void GameObject::setAngle(float angle)
{
    m_angle = angle;
}

void GameObject::move(utils::Vector2f by)
{
    setPosition(getPosition() + by);
}

float distance(const GameObject &obj1, const GameObject &obj2)
{
    return utils::dist(obj1.getPosition(), obj2.getPosition());
}
float distance(const GameObject &obj, const utils::Vector2f &pos)
{
    return utils::dist(obj.getPosition(), pos);
}
float distance(const utils::Vector2f &pos, const GameObject &obj)
{
    return utils::dist(obj.getPosition(), pos);
}