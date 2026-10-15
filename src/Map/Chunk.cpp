#include "Chunk.h"

#include <filesystem>
#include <fstream>

#include "Utils/Logging.h"

static constexpr char MAP_FILENAME[] = "../WorldState/chunk";

Map g_map;

std::filesystem::path chunkPath(ChunkCoord chunk_coord)
{
    return std::string{MAP_FILENAME} +
           "_" + std::to_string(chunk_coord.x) +
           "_" + std::to_string(chunk_coord.y) +
           ".dat";
}

bool loadChunk(ChunkCoord chunk_coord, MapChunk &chunk)
{
    std::filesystem::path chunk_path = chunkPath(chunk_coord);

    if (!std::filesystem::exists(chunk_path))
    {
        return false;
    }
    std::ifstream file(chunk_path, std::ios::binary);
    file.read((char *)chunk.tiles.data(), sizeof(chunk.tiles));

    return true;
}

void loadMap(utils::Vector2f player_pos)
{
    
}
void loadChunksAroundPlayer(utils::Vector2f player_pos, utils::Vector2f distance)
{
    int min_xi = CHUNKS_IN_MAP_COUNT / 2;
    int min_yi = CHUNKS_IN_MAP_COUNT / 2;
    for (int yi = 0; yi < CHUNKS_IN_MAP_COUNT; ++yi)
    {
        for (int xi = 0; xi < CHUNKS_IN_MAP_COUNT; ++xi)
        {
            MapChunk &chunk = g_map.chunks.at(yi * CHUNKS_IN_MAP_COUNT + xi);
            ChunkInfo &info = g_map.chunks_info.at(yi * CHUNKS_IN_MAP_COUNT + xi);
            ChunkCoord coord = {xi, yi};
            if(!loadChunk(coord, chunk))
            {
                LOGE("FAILED TO LOAD CHUNK AT: [%d, %d]", coord.x, coord.y);
            }

            info.coords = coord;
            info.state = ChunkState::Loaded;
        }
    }
}

void saveChunk(const MapChunk &chunk, ChunkCoord coord)
{
    std::filesystem::path chunk_path = chunkPath(coord);

    std::ofstream file(chunk_path, std::ios::binary);
    file.write((const char *)chunk.tiles.data(), sizeof(chunk.tiles));
    file.flush();
}

void saveMap(const Map &map, std::string map_filename)
{
    std::filesystem::path map_path = std::filesystem::path{RESOURCES_DIR} / "../WorldState" / map_filename;

    std::ofstream file(map_path, std::ios::binary);
    file.write((const char *)&map.map_size, sizeof(map.map_size));
    file.write((const char *)map.chunks.data(), sizeof(map.chunks));
    file.flush();
}

void loadMap(Map &map, std::string map_filename)
{
    std::filesystem::path map_path = std::filesystem::path{RESOURCES_DIR} / "../WorldState" / map_filename;
    if(!std::filesystem::exists(map_path))
    {
        LOGW("Nonexistant map path: %s ", map_path.c_str());
        return;
    }

    std::ifstream file(map_path, std::ios::binary);
    file.read((char *)&map.map_size, sizeof(map.map_size));
    file.read((char *)map.chunks.data(), sizeof(map.chunks));
    file.close();
}