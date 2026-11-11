#include "Editor.h"

namespace fs = std::filesystem;

std::vector<fs::path> readFilesFromDirectory(const fs::path &directory, const std::string &extension)
{
    std::vector<fs::path> file_list;

    if (!fs::exists(directory) || !fs::is_directory(directory))
    {
        return file_list;
    }

    for (const auto &entry : fs::directory_iterator(directory))
    {
        if (entry.is_regular_file() && entry.path().extension() == extension)
        {
            file_list.push_back(entry.path());
        }
    }

    return file_list;
}

GameData importGameData(const nlohmann::json &data)
{
    GameData game;
    assert(data.contains("map_filename"));
    loadMap(game.map, data.at("map_filename"));

    if (data.contains("spawner_slots"))
    {
        for (const nlohmann::json &spawner_data : data.at("spawner_slots"))
        {
            game.map_slots.push_back(deserialize<MapSlot>(spawner_data));
        }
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
        if (slot.building_type == BuildingType::Spawner)
        {
            data["spawner_slots"].push_back(serialize(slot));
        }else{
            data["building_slots"].push_back(serialize(slot));
        }
    }

    return data;
}