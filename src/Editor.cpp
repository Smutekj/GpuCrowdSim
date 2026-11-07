#include "Editor.h"


GameData importGameData(const nlohmann::json &data)
{
    GameData game;
    assert(data.contains("map_filename"));
    loadMap(game.map, data.at("map_filename"));

    for (const nlohmann::json &spawner_data : data.at("spawner_slots"))
    {
        game.map_slots.push_back(deserialize<MapSlot>(spawner_data));
    }

    return game;
}
nlohmann::json exportGameData(const GameData &game, std::string map_filename)
{
    saveMap(game.map, map_filename);

    nlohmann::json data;
    data["map_filename"] = map_filename;

    for (const MapSlot &slot : game.map_slots)
    {
        if(slot.building_type == BuildingType::Spawner)
        {
            data["spawner_slots"].push_back(serialize(slot));
        }
    }

    return data;
}