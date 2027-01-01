cmake_minimum_required(VERSION 3.20)

project(MarketTools LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(TOOLS_UTILS_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../Utils")
set(TOOLS_FMT_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../XAPI/FMTLogger/include")

find_package(Threads REQUIRED)

add_executable(SHMReader SHMReader.cpp)
target_include_directories(SHMReader PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${TOOLS_UTILS_INCLUDE_DIR}"
    "${TOOLS_FMT_INCLUDE_DIR}"
)
target_compile_definitions(SHMReader PRIVATE FMT_HEADER_ONLY)
target_link_libraries(SHMReader PRIVATE Threads::Threads)


