cmake_minimum_required(VERSION 3.10)
project(juno-p2pool VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Werror -O3")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")
endif()

# Find dependencies
find_package(Threads REQUIRED)
find_package(CURL REQUIRED)

# JSON library (we'll use nlohmann/json header-only)
include(FetchContent)
FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

# libuv for async I/O (like Monero P2Pool)
FetchContent_Declare(
    libuv
    GIT_REPOSITORY https://github.com/libuv/libuv.git
    GIT_TAG v1.48.0
)
FetchContent_MakeAvailable(libuv)

# Source files
set(SOURCES
    src/main.cpp
    src/rpc_client.cpp
    src/wallet.cpp
    src/sidechain.cpp
    src/block_template.cpp
    src/stratum_server.cpp
    src/p2p_server.cpp
    src/pplns.cpp
    src/util.cpp
    src/log.cpp
)

# Headers
set(HEADERS
    src/common.h
    src/rpc_client.h
    src/wallet.h
    src/sidechain.h
    src/block_template.h
    src/stratum_server.h
    src/p2p_server.h
    src/pplns.h
    src/util.h
    src/log.h
)

# Executable
add_executable(juno-p2pool ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(juno-p2pool
    PRIVATE
        Threads::Threads
        CURL::libcurl
        nlohmann_json::nlohmann_json
        uv_a
)

# Include directories
target_include_directories(juno-p2pool
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Install
install(TARGETS juno-p2pool
    RUNTIME DESTINATION bin
)

# Testing (optional)
option(BUILD_TESTS "Build tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
