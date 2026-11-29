cmake_minimum_required(VERSION 3.20)
project(mtv_plus_plus CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

include(FetchContent)
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
FetchContent_MakeAvailable(nlohmann_json)

set(MTV_SOURCES
    src/config.cpp
    src/csv_output.cpp
    src/collect/rpc_client.cpp
    src/collect/block_collector.cpp
    src/collect/price_table.cpp
    src/processing/transaction_counting.cpp
        src/processing/MaxReorgExposure.cpp
        src/processing/MaxReorgExposure.h
        src/collect/RpcClientPrefetchBuffer.cpp
        src/collect/RpcClientPrefetchBuffer.hpp
        src/processing/CumulativeWealthGain.cpp
        src/processing/CumulativeWealthGain.h)

add_executable(mtv src/main.cpp ${MTV_SOURCES})
target_compile_options(mtv PRIVATE -Wall -Wextra)
target_link_libraries(mtv PRIVATE CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads)

add_executable(mtv_timed src/main_timed.cpp ${MTV_SOURCES})
target_compile_options(mtv_timed PRIVATE -Wall -Wextra)
target_link_libraries(mtv_timed PRIVATE CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads)
