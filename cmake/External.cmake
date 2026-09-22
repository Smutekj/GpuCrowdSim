include(FetchContent)
  
## RENDERER
#FetchContent_Declare(
#  renderer  
#  GIT_REPOSITORY https://github.com/Smutekj/simple-emscripten-renderer
#  GIT_TAG master
#)
#FetchContent_MakeAvailable(renderer)

############# json #############
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
FetchContent_MakeAvailable(json)

### CONSTRAINED DELAUNAY TRIANGULATION
# FetchContent_Declare(
#   CDT
#   GIT_REPOSITORY https://github.com/Smutekj/CDT
#   GIT_TAG main 
#   )
# FetchContent_MakeAvailable(CDT)

# # Fetch SDL_net_
#   set(SDL2NET_INSTALL OFF CACHE BOOL "" FORCE)
#   set(SDL2NET_DEPS_SHARED OFF CACHE BOOL "" FORCE)
#   set(SDL2NET_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
# FetchContent_Declare(
#     SDL_net
#     GIT_REPOSITORY https://github.com/libsdl-org/SDL_net
#     GIT_TAG        release-2.4.0  
#     GIT_SHALLOW    TRUE
# )
# FetchContent_MakeAvailable(SDL_net)

# find_package(CURL QUIET)

if(NOT CURL_FOUND)
    message(STATUS "System libcurl not found, fetching via FetchContent")
    set(CURL_USE_OPENSSL ON CACHE BOOL "" FORCE)
    set(BUILD_CURL_EXE OFF CACHE BOOL "" FORCE)
    set(CURL_USE_LIBPSL OFF CACHE BOOL "" FORCE)
    set(CURL_ENABLE_SSL OFF CACHE BOOL "" FORCE)
    #set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    # add_subdirectory(${CMAKE_SOURCE_DIR}/external/libcurl)
    # FetchContent_Declare(
    #     curl
    #     GIT_REPOSITORY https://github.com/curl/curl.git
    #     GIT_TAG curl-8_10_1
    # )
    # FetchContent_MakeAvailable(curl)
endif()

if(CURL_FOUND)
    set(CURL_LIB_NAME CURL::libcurl)
else()
    set(CURL_LIB_NAME libcurl)
endif()


