cmake_minimum_required(VERSION 3.19)

project(projectx)

message(STATUS "Python: ${Python3_EXECUTABLE}")

if (${CMAKE_SYSTEM_NAME} MATCHES "Emscripten")
    set(RESOURCES_DIR "/Resources/")
else ()
    set(RESOURCES_DIR "${CMAKE_SOURCE_DIR}/Resources/")
endif()

execute_process(
    COMMAND python3 ${CMAKE_SOURCE_DIR}/Resources/getShaderIds.py ${CMAKE_SOURCE_DIR}/Resources/Shaders.json
    OUTPUT_VARIABLE SHADER_IDS
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
execute_process(
    COMMAND python3 ${CMAKE_SOURCE_DIR}/Resources/getTextureIds.py ${CMAKE_SOURCE_DIR}/Resources/
    OUTPUT_VARIABLE TEXTURE_IDS
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
execute_process(
    COMMAND python3 ${CMAKE_SOURCE_DIR}/Resources/getSpriteIds.py ${CMAKE_SOURCE_DIR}/Resources/
    OUTPUT_VARIABLE SPRITE_IDS
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
message("Shader Ids: \n${SHADER_IDS}\n")
message("Texture Ids: \n${TEXTURE_IDS}\n")
message("Sprite Ids: \n${SPRITE_IDS}\n")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)
### LINKER OPTIMIZATIONS
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
if(ipo_supported)
    if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo)$")
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    endif()
    message(INFO "\nLTO SUPPORTED\n")
else()
    message(WARNING "LTO not supported: ${ipo_error}")
endif()

include(cmake/External.cmake)
include(cmake/CompilerFlags.cmake)
include(cmake/Config.cmake)


add_subdirectory(${CMAKE_SOURCE_DIR}/Renderer)
add_subdirectory(${CMAKE_SOURCE_DIR}/external/SDL_net)
add_subdirectory(${CMAKE_SOURCE_DIR}/external/NVTX)


file(GLOB SRC CONFIGURE_DEPENDS
        "src/*.cpp"
        "src/Settings.cpp"
        # "src/Benchmarks/main.cpp"
        "src/Utils/*.cpp"
        "src/Menu/*.cpp"
        "src/Entities/*.cpp"
        "src/Map/*.cpp"
        "src/Systems/*.cpp"
        "src/Collisions/*.cpp"
        "src/Screens/*.cpp"
        "src/Bindings/PlayerState.cpp"
        "src/Editor/*.cpp"
        "src/Bindings/Desktop/DesktopBridge.cpp"
        "src/Net/Network.cpp"
)

set(PROJECT_NAME main)
add_executable(main ${SRC})
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    # target_compile_options(main PRIVATE
    #         -fsanitize=address,undefined
    #         -fno-omit-frame-pointer
    #         -O0 -g
    # )
    # target_link_options(main PRIVATE
    #         -fsanitize=address,undefined
    # )
endif ()

###======================================================###
###==============ADD DEFINITIONS=========================###
###======================================================###
function(comma_list_length INPUT OUTPUT_VAR)
    string(REPLACE "," ";" _list "${INPUT}")
    list(LENGTH _list _len)
    set(${OUTPUT_VAR} ${_len} PARENT_SCOPE)
endfunction()
target_compile_definitions(${PROJECT_NAME} PRIVATE RESOURCES_DIR="${RESOURCES_DIR}")
target_compile_definitions(${PROJECT_NAME} PRIVATE CONFIG_SHADER_IDS=${SHADER_IDS})
target_compile_definitions(${PROJECT_NAME} PRIVATE CONFIG_TEXTURE_IDS=${TEXTURE_IDS})
target_compile_definitions(${PROJECT_NAME} PRIVATE CONFIG_SPRITE_IDS="${SPRITE_IDS}")

comma_list_length(${FILENAMES}, TEXTURE_IDS_COUNT)
target_compile_definitions(${PROJECT_NAME} PRIVATE
    TEXTURE_IDS="${FILENAMES}"
    TEXTURE_IDS_COUNT=${TEXTURE_IDS_COUNT})
target_compile_definitions(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Debug>:DEBUG>
    $<$<CONFIG:RelWithDebInfo>:DEBUG>
)
set_target_compiler_flags(${PROJECT_NAME})
# target_compile_options(${PROJECT_NAME} PRIVATE -O3)
# target_compile_options(${PROJECT_NAME} PRIVATE -march=native)

# set_target_config(main)
# set_property(TARGET main PROPERTY RULE_LAUNCH_COMPILE "${CMAKE_COMMAND} -E time")
# target_precompile_headers( main
#     PRIVATE 
#     <vector>
#     <filesystem>
#     <algorithm>
#     <memory>
#     <cmath>
#     <functional>
#     <unordered_map>
#     <string>
#     <map>
# )

target_include_directories(${PROJECT_NAME} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Utils>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Systems>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Menu>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Collisions>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Map>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Net>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Editor>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Bindings>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Screens>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include/Entities>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Renderer/>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/external>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/external/boost>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/external/SDL2_net/include>
)

    target_link_libraries(${PROJECT_NAME} PRIVATE
            renderer
            SDL2_net
            nvtx3-cpp
            nlohmann_json::nlohmann_json)