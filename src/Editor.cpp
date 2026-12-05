#include "Editor.h"

#include <algorithm>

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

    for (const nlohmann::json &building_data : data.value("building_slots", nlohmann::json::array_t{}))
    {
        game.map_slots.push_back(deserialize<MapSlot>(building_data));
    }

    //! load and sort the events
    for (const nlohmann::json &event_data : data.value("events", nlohmann::json::array_t{}))
    {
        GameplayEvent event = deserializeEvent(event_data);
        game.events.push_back(event);
    }
    std::sort(begin(game.events), end(game.events),
              [](const GameplayEvent &event1, const GameplayEvent &event2)
              {
                  return event1.time_stamp < event2.time_stamp;
              });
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
        }
        else
        {
            data["building_slots"].push_back(serialize(slot));
        }
    }
    for (const auto &event : game.events)
    {
        data["events"].push_back(serialize(event));
    }

    return data;
}

nlohmann::json serialize(const GameplayEvent &event)
{
    nlohmann::json json_data;

    std::size_t type_index = event.data.index();
    json_data["type_index"] = type_index;
    json_data["time_stamp"] = event.time_stamp;
    if (std::holds_alternative<SpawnEnemiesEvent>(event.data))
    {
        json_data["icon_position"] = toJson(event.icon_position);
    }

    auto event_visitor = [&](auto &&event_data)
    {
        using T = std::decay_t<decltype(event)>;
        json_data[GAME_EVENT_NAMES[type_index]] = serialize(event_data);
    };
    std::visit(event_visitor, event.data);

    return json_data;
}

GameplayEvent deserializeEvent(const nlohmann::json &json_data)
{
    GameplayEvent event;

    int type_index = json_data.at("type_index");
    event.time_stamp = json_data.at("time_stamp");

    event.data = variantFromIndex<GameplayEventData>(type_index);

    auto event_visitor = [&](auto &&event_data)
    {
        using T = std::decay_t<decltype(event_data)>;
        event.data = deserialize<T>(json_data[GAME_EVENT_NAMES[type_index]]);
    };
    std::visit(event_visitor, event.data);

    if (std::holds_alternative<SpawnEnemiesEvent>(event.data))
    {
        event.show_icon = true;
        if (json_data.contains("icon_position"))
        {
            event.icon_position = fromJson<utils::Vector2f>(json_data.at("icon_position"));
        }
        else
        {
            const auto &tile_coords = std::get<SpawnEnemiesEvent>(event.data).tile_coords;
            if (!tile_coords.empty())
            {
                auto sum_tile_pos = [](Vec2 sum, const TileCoord &coord)
                {
                    return sum + centerPos(coord);
                };
                Vec2 avg_pos = std::accumulate(begin(tile_coords), end(tile_coords), Vec2{0.f}, sum_tile_pos);
                event.icon_position = avg_pos / static_cast<float>(tile_coords.size());
            }
        }
    }

    return event;
}

//! \brief move everything by size so that there is some free space between map edge and actual game map
//
void makeHalo(GameData& data, utils::Vector2u size)
{
    //! move map
    Map old_map = data.map;
    data.map.map_size += 2*size;
    auto clear_tile = [&](auto& old_map, TileCoord coord)
    {
        data.map[coord] = Tile{};
    };
    forEachTile(data.map, clear_tile);
    auto move_tile = [&](auto& old_map, TileCoord coord)
    {
        TileCoord new_coord = coord + size;
        data.map[new_coord] = old_map[coord];
    };
    forEachTile(old_map, move_tile);

    
    //! move slots 
    for(auto& slot : data.map_slots)
    {
        slot.grid_pos += size;
    }
    
    //! move events
    for(auto& slot : data.events)
    {
        auto move_event = [&](auto&& event_data)
        {
            using T = std::decay_t<decltype(event_data)>;
            if constexpr (std::is_same_v<T, SpawnEnemiesEvent>)
            {
                auto& coords = event_data.tile_coords;
                std::for_each(begin(coords), end(coords), [&](TileCoord& coord){
                    coord += size;
                });
            }
            if constexpr (std::is_same_v<T, ChangeFlowfieldTargetsEvent>)
            {
                auto& coords = event_data.flowfield_target_coords;
                std::for_each(begin(coords), end(coords), [&](TileCoord& coord){
                    coord += size;
                });
            }
        };
        slot.icon_position += Vec2{size} * TILE_DIM;
        std::visit(move_event, slot.data);
    }
    
}