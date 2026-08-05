#include "CollisionComponent.h"

CollisionComponent::CollisionComponent(ResolverType type)
    : resolver(type)
{
}

CollisionComponent::CollisionComponent(ResolverType type, std::size_t vert_count)
    : shape(vert_count),
      resolver(type)
{
}

CollisionComponent::CollisionComponent(ResolverType type, std::initializer_list<utils::Vector2f> verts)
    : shape(verts.size(), verts),
      resolver(type)
{
}