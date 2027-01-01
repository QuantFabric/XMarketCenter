cmake_minimum_required(VERSION 3.20)
PROJECT(XTPMarket)

set(CMAKE_CXX_FLAGS "-fPIC")
add_compile_options(-fno-gnu-unique)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

SET(AppVersion 0.1.0)
SET(MarketGateWay_Version ${PROJECT_NAME}_${AppVersion})

# 默认输出debug版
#SET(CMAKE_BUILD_TYPE "Release")
#SET(CMAKE_BUILD_TYPE "debug")
SET(CMAKE_BUILD_TYPE "RelWithDebInfo")
set(CMAKE_CXX_STANDARD 17)
add_definitions(-D_GLIBCXX_USE_CXX11_ABI=0)
add_definitions(-DFMT_HEADER_ONLY)
add_definitions(-DFMTLOG_HEADER_ONLY)

macro(Get_CommitID SO_COMMITID)
    find_package(Git QUIET)     # 查找Git，QUIET静默方式不报错
    if(GIT_FOUND)
      execute_process(          # 执行一个子进程
        COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD # 命令
        OUTPUT_VARIABLE ${SO_COMMITID}        # 输出字符串存入变量
        OUTPUT_STRIP_TRAILING_WHITESPACE    # 删除字符串尾的换行符
        ERROR_QUIET                         # 对执行错误静默
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} # 执行路径
        )
    endif()
endmacro()

macro(Get_UtilsCommitID GIT_UTILSCOMMITID)
    find_package(Git QUIET)     # 查找Git，QUIET静默方式不报错
    if(GIT_FOUND)
      execute_process(          # 执行一个子进程
        COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD # 命令
        OUTPUT_VARIABLE ${GIT_UTILSCOMMITID}        # 输出字符串存入变量
        OUTPUT_STRIP_TRAILING_WHITESPACE    # 删除字符串尾的换行符
        ERROR_QUIET                         # 对执行错误静默
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../../../Utils/ # 执行路径
        )
    endif()
endmacro()


set(SO_COMMITID "")
Get_CommitID(SO_COMMITID)
message(STATUS "SoCommitID is ${SO_COMMITID}")

set(SO_UTILS_COMMITID "")
Get_UtilsCommitID(SO_UTILS_COMMITID)
message(STATUS "SoUtilsCommitID is ${SO_UTILS_COMMITID}")

add_definitions(-DSO_COMMITID=\"${SO_COMMITID}\")
add_definitions(-DSO_UTILS_COMMITID=\"${SO_UTILS_COMMITID}\")


include_directories(${CMAKE_SOURCE_DIR}/../Utils/)
include_directories(${CMAKE_SOURCE_DIR}/MarketAPI/)
include_directories(${CMAKE_SOURCE_DIR}/)

# FMTLogger
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../../XAPI/FMTLogger/include/)
link_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../../XAPI/FMTLogger/lib)

# YAML-CPP
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../../XAPI/YAML-CPP/0.9.0/include/)
link_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../../XAPI/YAML-CPP/0.9.0/lib)

# XTP2.2.36.1
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../../XAPI/XTP/2.2.36.1/include/)
link_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../../XAPI/XTP/2.2.36.1/lib/)
SET(APIVersion XTP2.2.36.1)
add_definitions(-DAPIVERSION=\"${APIVersion}\")
add_definitions(-DHFTRADER_VERSION=\"${PROJECT_NAME}_${AppVersion}\")

set(SOURCES XTPMarketGateWay.cpp)
add_library(${MarketGateWay_Version} SHARED ${SOURCES})

target_link_libraries(${MarketGateWay_Version} yaml-cpp xtpquoteapi)   
