#include "GameWorld.h"

#include <utility>
#include <numeric>

#include "Utils/RandomTools.h"
#include "Utils/Time.h"
#include "Utils/Logging.h"


// template <class... EntityTypes>
// std::vector<std::unique_ptr<FactoryBase>> createFactories(GameWorld &world)
// {
//     std::vector<std::unique_ptr<FactoryBase>> factories(static_cast<int>(TypeId::Count));
//     ((factories.at(getTypeIndex<EntityTypes>()) = std::make_unique<EntityFactory2<EntityTypes>>(
//           world)),
//      ...);
//     return factories;
// }

GameWorld::GameWorld(PostOffice &messenger, Assets &assets, LayersHolder &layers)
    : p_messenger(&messenger),
      assets(assets),
      layers(layers)
{
    // registerSerializers();
}



void GameWorld::update(float dt)
{
}

void GameWorld::postUpdate(float dt)
{
}
