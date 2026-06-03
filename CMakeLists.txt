cmake_minimum_required(VERSION 3.16)
project(ChatProject)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g")

# 输出目录都放在 bin
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)

# 头文件路径（服务端 + 客户端共用）
include_directories(
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/include/server
    ${PROJECT_SOURCE_DIR}/include/server/model
    ${PROJECT_SOURCE_DIR}/include/server/db
    ${PROJECT_SOURCE_DIR}/include/server/redis
    /usr/include
    /usr/local/include # muduo
)

# 库路径
link_directories(
    /usr/local/lib
    /usr/lib
)

# ==============================================
# 【1】编译 服务端 ChatServer
# ==============================================
file(GLOB_RECURSE SERVER_SOURCES 
    "src/server/*.cpp"
)

add_executable(ChatServer ${SERVER_SOURCES}${REDIS_LIST})

target_link_libraries(ChatServer
    muduo_net
    muduo_base
    pthread
    mysqlclient
    hiredis
)

# ==============================================
# 【2】编译 客户端 ChatClient
# ==============================================
aux_source_directory(src/client CLIENT_SOURCES)

add_executable(ChatClient ${CLIENT_SOURCES})

target_link_libraries(ChatClient
    pthread
)