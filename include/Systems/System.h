#pragma once

#include "ComponentHolder.h"
#include "Entity.h"

#include <span>

class PostOffice;
template <class System, class CompsT>
struct SystemI
{
    using CompT = CompsT;

    virtual void initialize(PostOffice& messenger){}

    void preUpdateI(float dt,
                EntityArray &entities,
                CompsHolder<CompsT> &comps)
    {
        m_components = comps.getSpan();
        System &the_system = static_cast<System &>(*this);
        the_system.preUpdate(dt, entities);
    }

    void updateI(float dt,
                EntityArray &entities,
                CompsHolder<CompsT> &comps)
    {
        m_components = comps.getSpan();
        System &the_system = static_cast<System &>(*this);
        the_system.update(dt, entities);
    }

    void postUpdateI(float dt,
                EntityArray &entities,
                CompsHolder<CompsT> &comps)
    {
        m_components = comps.getSpan();
        System &the_system = static_cast<System &>(*this);
        the_system.postUpdate(dt, entities);
    }

    std::span<typename CompsHolder<CompsT>::Component> m_components;
};
