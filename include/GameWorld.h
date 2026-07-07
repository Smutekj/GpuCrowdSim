#pragma once

#include <queue>

#include "Utils/ObjectPool.h"
#include "ComponentSystem.h"
#include "CollisionSystem.h"
#include "PostOffice.h"
#include "IndexSet.h"
#include "Entity.h"

class ToolBoxUI;
struct Assets;
class LayersHolder;
class PlayerShip;

class GameWorld
{
    using ChildrenList = std::vector<std::shared_ptr<GameObject>>;
    using DeathWatcherList = utils::VectorMap<std::function<void(GameObject &)>>;

public:
    GameWorld(PostOffice &messenger, Assets &assets, LayersHolder &layers);

    void update(float dt);
    void postUpdate(float dt);

    EntityId addEntity(EntityId parent_id = NULL_ENTITY)
    {
        EntityId new_id = takeFromFreelist();
        Entity &parent = m_entities.at(parent_id);
        EntityId first_child_id = parent.child;
        Entity &first_child = m_entities.at(first_child_id);
        Entity &last_child = m_entities.at(first_child.prev);
        Entity &new_entity = m_entities.at(new_id);

        parent.child = new_id;
        new_entity.next = first_child_id;
        new_entity.parent = parent_id;
        new_entity.prev = first_child.prev;
        first_child.prev = new_id;

        return new_id;
    }
    void removeEntity(EntityId id)
    {
        Entity &removed_entity = m_entities.at(id);
        Entity &parent = m_entities.at(removed_entity.parent);
        EntityId first_child_id = parent.child;
        Entity &first_child = m_entities.at(first_child_id);
        EntityId next_sibling_id = removed_entity.next;
        EntityId prev_sibling_id = removed_entity.prev;
        Entity &next_sibling = m_entities.at(next_sibling_id);
        Entity &prev_sibling = m_entities.at(prev_sibling_id);

        if (id == first_child_id)
        {
            parent.child = next_sibling_id;
        }
        prev_sibling.next = next_sibling_id;
        next_sibling.prev = prev_sibling_id;

        //! remove it's children as well
        std::queue<EntityId> to_remove;
        while (!to_remove.empty())
        {
            EntityId removed = to_remove.front();
            to_remove.pop();

            if (removed == NULL_ENTITY)
            {
                continue;
            }

            EntityId curr = m_entities.at(removed).child;
            EntityId first_child = curr;
            do
            {
                to_remove.push(curr);
                curr = m_entities.at(curr).next;
            } while (curr != first_child);

            putOnFreeList(removed);
        }
    }

    // EntityArray &getNextEntities()
    // {
    //     return m_entities.at(1 - m_current_entity_array);
    // }

    EntityArray &getEntities() 
    {
        return m_entities;
    }

    Entity &get(EntityId id)
    {
        return m_entities.at(id);
    }
    const Entity &get(EntityId id) const
    {
        return m_entities.at(id);
    }

private:
    void addQueuedEntities();
    void removeQueuedEntities();

    void putOnFreeList(EntityId id)
    {
        m_entities.at(id).parent = NULL_ENTITY;
        m_entities.at(id).next = m_freelist_head;
        m_freelist_head = id;
    }
    EntityId takeFromFreelist()
    {
        EntityId new_id = m_freelist_head;
        if (new_id == NULL_ENTITY)
        {
            m_max_entity_count++;
            return m_max_entity_count - 1;
        }
        m_freelist_head = m_entities.at(m_freelist_head).next;
        return new_id;
    }

public:
    PostOffice *p_messenger = nullptr;

    Assets &assets;
    LayersHolder &layers;

private:
    int m_current_entity_array = 0;
    EntityArray m_entities;

    EntityId m_freelist_head = NULL_ENTITY;
    EntityId m_max_entity_count = 0;

    std::deque<EntityId> to_remove;

    friend ToolBoxUI;
};
