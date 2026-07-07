#pragma once

#define OBJ_LIST(X) \
    X(GameObject)   \
    X(PlayerShip)   

#define TYPE_LIST GameObject, PlayerShip 
#define STRINGIFY(x) #x

/*-----------------*/
enum class TypeId : int
{
    Player = 0,
    TYPE_LIST,
    Count
};
using ObjectType = TypeId;
/*------------------- */
#include "describe.hpp"
BOOST_DESCRIBE_ENUM(TypeId, TYPE_LIST)
/*------------------- */