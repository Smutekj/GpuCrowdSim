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

    LOGI("Curr dir: %s", std::filesystem::current_path().c_str());
    LOGI("Loading chunk from file: %s", chunk_path.c_str());
    if (!std::filesystem::exists(chunk_path))
    {
        return false;
    }
    std::ifstream file(chunk_path, std::ios::binary);
    file.read((char *)chunk.tiles.data(), sizeof(chunk.tiles));

    return true;
}

void loadChunksAroundPlayer(utils::Vector2f player_pos, utils::Vector2f distance)
{
    ChunkCoord ll = chunkCoordAt(player_pos - distance / 2.f);
    ChunkCoord ur = chunkCoordAt(player_pos + distance / 2.f);
    ChunkCoord center = chunkCoordAt(player_pos);

    g_map.lower_left_coord = center - ChunkCoord{CHUNKS_IN_MAP_COUNT / 2, CHUNKS_IN_MAP_COUNT / 2};
    int min_xi = CHUNKS_IN_MAP_COUNT / 2;
    int min_yi = CHUNKS_IN_MAP_COUNT / 2;
    for (int yi = 0; yi < CHUNKS_IN_MAP_COUNT; ++yi)
    {
        for (int xi = 0; xi < CHUNKS_IN_MAP_COUNT; ++xi)
        {
            MapChunk &chunk = g_map.chunks.at(yi * CHUNKS_IN_MAP_COUNT + xi);
            ChunkInfo &info = g_map.chunks_info.at(yi * CHUNKS_IN_MAP_COUNT + xi);
            ChunkCoord coord = g_map.lower_left_coord + ChunkCoord{xi, yi};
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
