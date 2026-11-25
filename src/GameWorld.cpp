#include "GameWorld.h"

#include <utility>
#include <numeric>

#include "Utils/RandomTools.h"
#include "Utils/Time.h"
#include "Utils/Logging.h"

#include "PostOffice.h"

constexpr void setGeneration(Entity &entity, Generation generation)
{
    entity.generation = generation;
}
constexpr void updateGeneration(Entity &entity)
{
    Generation old_gen = getGeneration(entity);
    Generation new_gen = old_gen == std::numeric_limits<Generation>::max() ? 0u : old_gen + 1;
    setGeneration(entity, new_gen);
}

GameWorld::GameWorld(PostOffice &messenger)
    : m_messenger(messenger)
{
}

void GameWorld::update(float dt)
{
    EntityId first = m_entities.at(ROOT_ENTITY).child;
    EntityId curr = first;
    if (first == NULL_ENTITY)
    {
        return;
    }
    do
    {
        Entity &entity = m_entities.at(curr);
        curr = entity.next;
    } while (curr != first);
}

void GameWorld::checkEntities()
{
    EntityId curr = m_entities.at(ROOT_ENTITY).child;
    for (EntityId i = 0; i < m_entity_count; ++i)
    {
        Entity &entity = m_entities.at(curr);
        curr = entity.next;
    }
    //! check freelist
    int free_count = 0;
    curr = m_freelist_head;
    while (curr != NULL_ENTITY)
    {
        free_count++;
        curr = m_entities.at(curr).next;
    }
    assert(free_count + m_entity_count == m_max_entity_count);
}
void GameWorld::postUpdate(float dt)
{
    //! integrate positions
    EntityId first = m_entities.at(ROOT_ENTITY).child;

    if (first == NULL_ENTITY)
    {
        return;
    }
    EntityId curr = first;
    do
    {
        Entity &entity = m_entities.at(curr);
        curr = entity.next;
    } while (curr != first);
}

EntityId GameWorld::insertEnqueue(EntityId parent_id)
{
    assert(false);
    return NULL_ENTITY;
}
void GameWorld::putOnFreeList(EntityId id)
{
    m_entities.at(id).parent = NULL_ENTITY;
    m_entities.at(id).child = NULL_ENTITY;
    m_entities.at(id).prev = NULL_ENTITY;
    m_entities.at(id).next = m_freelist_head;
    updateGeneration(m_entities[id]);
    m_freelist_head = id;
}

EntityId GameWorld::takeFromFreelist()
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

EntityId GameWorld::insertEntity(EntityId parent_id)
{
    EntityId new_id = takeFromFreelist();
    assert(!ids.contains(new_id));
    Entity &parent = m_entities.at(parent_id);
    EntityId first_child_id = parent.child;
    Entity &new_entity = m_entities.at(new_id);

    parent.child = new_id;
    new_entity.parent = parent_id;
    if (first_child_id == NULL_ENTITY)
    {
        new_entity.next = new_id;
        new_entity.prev = new_id;
    }
    else
    {
        Entity &first_child = m_entities.at(first_child_id);
        Entity &last_child = m_entities.at(first_child.prev);
        new_entity.next = first_child_id;
        new_entity.prev = first_child.prev;
        first_child.prev = new_id;
        last_child.next = new_id;
    }

    ids.insert(new_id);
    m_entity_count++;
    return new_id;
}

void GameWorld::eraseEnqueue(EntityId id)
{
    m_to_erase.push_back(id);
    // if (m_on_death_callbacks.at(id))
    // {
    //     m_on_death_callbacks.at(id)(id);
    //     m_on_death_callbacks.at(id) = nullptr;
    // }
}

void GameWorld::erase(EntityId id)
{
    Entity &removed_entity = m_entities.at(id);
    if (!contains(id))
    {
        return;
    }
    assert(ids.contains(id));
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
        if (next_sibling_id == id)
        {
            //! I am the only child
            parent.child = NULL_ENTITY;
        }
    }
    prev_sibling.next = next_sibling_id;
    next_sibling.prev = prev_sibling_id;

    //! remove it's children as well
    std::deque<EntityId> to_remove;
    to_remove.push_back(id);
    while (!to_remove.empty())
    {
        EntityId removed = to_remove.front();
        to_remove.pop_front();

        if (removed == NULL_ENTITY)
        {
            continue;
        }
        m_entity_count--;

        EntityId curr = m_entities.at(removed).child;
        EntityId first_child = curr;
        if (first_child != NULL_ENTITY)
        {
            do
            {
                to_remove.push_back(curr);
                curr = m_entities.at(curr).next;
            } while (curr != first_child);
        }

        if (m_on_death_callbacks.at(removed))
        {
            m_on_death_callbacks.at(removed)(removed);
            m_on_death_callbacks.at(removed) = nullptr;
        }
        putOnFreeList(removed);
        m_messenger.sendNow(EntityDiedEvent{.id = removed});

        auto erase_component = [removed, this](auto &...comps_holder)
        {
            auto erase_one = [&, this](auto &holder)
            {
                if (holder.contains(removed))
                {
                    auto component = holder.get(removed);
                    using CompT = std::decay_t<decltype(component)>;

                    holder.erase(removed);
                    m_messenger.sendNow(ComponentErasedEvent<CompT>{component, removed});
                }
            };
            (erase_one(comps_holder), ...);
        };
        std::apply(erase_component, m_components);

        ids.erase(removed);
    }
}

EntityArray &GameWorld::getEntities()
{
    return m_entities;
}

Entity &GameWorld::get(EntityId id)
{
    return m_entities.at(id);
}

const Entity &GameWorld::get(EntityId id) const
{
    return m_entities.at(id);
}

EntityId GameWorld::getId(const Entity &entity) const
{
    EntityId id = (&entity - m_entities.data());
    assert(id >= 0 && id < ROOT_ENTITY);
    id = std::min(id, ROOT_ENTITY);
    return id;
}

void GameWorld::insertQueuedEntities()
{
    auto add_queued_comps = [this](auto &...comps)
    {
        auto add_one = [&, this](auto &holder)
        {
            for (auto &[comp, id] : holder.to_insert)
            {
                using CompT = std::decay_t<decltype(comp)>;
                holder.insert(comp, id);
                m_messenger.sendNow(ComponentInsertedEvent<CompT>{comp, id});
            }
            holder.to_insert.clear();
        };
        ((add_one(comps)), ...);
    };
    std::apply(add_queued_comps, m_components);
}

void GameWorld::eraseQueuedEntities()
{
    for (EntityId erased_id : m_to_erase)
    {
        erase(erased_id);

        auto erase_component = [erased_id, this](auto &...comps_holder)
        {
            auto erase_one = [&, this](auto &holder)
            {
                if (holder.contains(erased_id))
                {
                    auto component = holder.get(erased_id);
                    using CompT = std::decay_t<decltype(component)>;

                    holder.erase(erased_id);
                    m_messenger.sendNow(ComponentErasedEvent<CompT>{component, erased_id});
                }
            };

            (erase_one(comps_holder), ...);
        };
        std::apply(erase_component, m_components);
    }
    m_to_erase.clear();
}

size_t GameWorld::insertOnDeathCallback(EntityId id, OnDeathCallbackFn callback)
{
    m_on_death_callbacks.at(id) = callback;
    return 0;
}

bool GameWorld::removeOnDeathCallbacks(EntityId id)
{
    m_on_death_callbacks.at(id) = nullptr;
    return true;
}