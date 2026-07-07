cmake_minimum_required(VERSION 3.19)

project(projectx)

message(STATUS "Python: ${Python3_EXECUTABLE}")
execute_process(
    COMMAND python3 ${CMAKE_SOURCE_DIR}/parseResources.py ${CMAKE_SOURCE_DIR}/Resources/Textures/Atlases/UI.json
    OUTPUT_VARIABLE FILENAMES
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_ANDROID_STL_TYPE c++_shared)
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

if (CMAKE_SYSTEM_NAME STREQUAL "Android")
    # Add the packages from the Android Game SDK
    find_package(games-frame-pacing REQUIRED CONFIG)
    find_package(games-performance-tuner REQUIRED CONFIG)
    find_library(EGL_LIB EGL)
endif ()

add_subdirectory(${CMAKE_SOURCE_DIR}/Renderer)
if (NOT CMAKE_SYSTEM_NAME  STREQUAL "Emscripten")
    add_subdirectory(${CMAKE_SOURCE_DIR}/external/SDL_net)
endif()


file(GLOB SRC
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
)
file(GLOB SRC_DESKTOP
        "src/Editor/*.cpp"
        "src/Bindings/Desktop/DesktopBridge.cpp"
        "src/Net/Network.cpp"
)
file(GLOB SRC_ANDROID
        "src/Bindings/Android/AndroidBridge.cpp"
        "src/Net/Network.cpp"
)

file(GLOB SRC_WEB
        "src/Bindings/Web/WebBridge.cpp"
        "src/Net/NetworkWeb.cpp"
)

set(PROJECT_NAME main)
if (CMAKE_SYSTEM_NAME STREQUAL "Android")
    add_library(main SHARED ${SRC} ${SRC_ANDROID})
    target_compile_definitions(${PROJECT_NAME} PRIVATE RESOURCES_DIR="")
    target_compile_options(main PRIVATE -O3)
elseif (${CMAKE_SYSTEM_NAME} MATCHES "Emscripten")
    add_executable(main ${SRC} ${SRC_WEB})
    target_compile_definitions(${PROJECT_NAME} PRIVATE RESOURCES_DIR="/Resources/")
else ()
    add_executable(main ${SRC} ${SRC_DESKTOP})
    target_compile_definitions(${PROJECT_NAME} PRIVATE RESOURCES_DIR="${CMAKE_SOURCE_DIR}/Resources/")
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
endif ()

function(comma_list_length INPUT OUTPUT_VAR)
    string(REPLACE "," ";" _list "${INPUT}")
    list(LENGTH _list _len)
    set(${OUTPUT_VAR} ${_len} PARENT_SCOPE)
endfunction()
comma_list_length(${FILENAMES}, TEXTURE_IDS_COUNT)
target_compile_definitions(${PROJECT_NAME} PRIVATE TEXTURE_IDS="${FILENAMES}" TEXTURE_IDS_COUNT=${TEXTURE_IDS_COUNT})

# set_target_config(main)
# set_target_compiler_flags(main)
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

    #    target_include_directories(${PROJECT_NAME} PUBLIC "/home/smutekj/opt/g}
if (CMAKE_SYSTEM_NAME STREQUAL "Android")
    target_link_libraries(${PROJECT_NAME} PRIVATE
            renderer
            android
            ${EGL_LIB}
            games-frame-pacing::swappy_static
            games-performance-tuner::tuningfork_static
            CDT
            log
            SDL2_net
            nlohmann_json::nlohmann_json)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    target_link_libraries(${PROJECT_NAME} PRIVATE
            renderer
            CDT
            nlohmann_json::nlohmann_json)
else ()
    target_link_libraries(${PROJECT_NAME} PRIVATE
            renderer
            CDT
            SDL2_net
            nlohmann_json::nlohmann_json)
endif ()

if (${CMAKE_SYSTEM_NAME} MATCHES "Emscripten")

    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --profiling  -sUSE_SDL=2")
    set(CMAKE_EXECUTABLE_SUFFIX .html)
    target_link_options(${PROJECT_NAME} PRIVATE
            "-sUSE_SDL=2"
            "-sUSE_SDL_MIXER=2"
            "-sSDL2_MIXER_FORMATS=[\"mp3\", \"ogg\"]"
            "-sFULL_ES3=1"
            "-sSTACK_SIZE=1048576"
            "-sWASM=1"
            "-sUSE_WEBGL2=1"
            "-sEXPORTED_RUNTIME_METHODS=['ccall','requestFullscreen', 'callMain']"
            "-sEXPORTED_FUNCTIONS=['_main',  '_emscripten_pause_main_loop','_emscripten_resume_main_loop']"
            "-sMIN_WEBGL_VERSION=2"
            "-sMAX_WEBGL_VERSION=2"
            "-sASSERTIONS=1"
            "-sFETCH=1"
            "-sOFFSCREEN_FRAMEBUFFER=1"
            "-sMODULARIZE=0"
            "-o=projectx.js"
            "-sALLOW_MEMORY_GROWTH=1"
            "-sASYNCIFY=0"
            # "-sASYNCIFY_STACK_SIZE=65536"
            "-sEXCEPTION_CATCHING_ALLOWED=yes"
    )
    target_link_options(${PROJECT_NAME} PRIVATE
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/external/lygia@../external/lygia
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/Shaders@../Resources/Shaders
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/Resources.json@../Resources/Resources.json
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/TextResources.json@../Resources/TextResources.json
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/Ships.json@../Resources/Ships.json
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/PlayerState.json@../Resources/PlayerState.json
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/GameConfig.json@../Resources/GameConfig.json
            --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/Resources/Levels@../Resources/Levels
            #  --post-js=${CMAKE_CURRENT_SOURCE_DIR}/patchBrowserUpdateScreen.js
    )
endif ()
