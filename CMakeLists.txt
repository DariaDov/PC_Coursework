cmake_minimum_required(VERSION 3.10.0)
project(Coursework VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "-O2")

link_libraries(ssl crypto)

add_executable(Coursework server.cpp simdjson.cpp)
add_executable(Client client.cpp simdjson.cpp)

include(CTest)
enable_testing()

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})

include(CPack)