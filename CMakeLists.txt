cmake_minimum_required(VERSION 3.10)
project(TCPServerClient)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 公共源文件
set(COMMON_SOURCES
    common/message.cpp
    common/config.cpp
)

# 服务器源文件
set(SERVER_SOURCES
    server/tcp_server.cpp
    server/main.cpp
    ${COMMON_SOURCES}
)

# 客户端源文件
set(CLIENT_SOURCES
    client/tcp_client.cpp
    client/main.cpp
    ${COMMON_SOURCES}
)

# 包含目录
include_directories(${CMAKE_SOURCE_DIR})

# Windows特定设置
if(WIN32)
    add_definitions(-D_WIN32_WINNT=0x0601)
endif()

# 构建服务器可执行文件
add_executable(tcp_server ${SERVER_SOURCES})

# 构建客户端可执行文件
add_executable(tcp_client ${CLIENT_SOURCES})

# Windows链接库
if(WIN32)
    target_link_libraries(tcp_server ws2_32)
    target_link_libraries(tcp_client ws2_32)
endif()

