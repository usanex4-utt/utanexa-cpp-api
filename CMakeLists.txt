cmake_minimum_required(VERSION 3.20)

project(utanexa_cpp_api LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")

find_package(PkgConfig REQUIRED)
pkg_check_modules(HTTPLIB REQUIRED IMPORTED_TARGET cpp-httplib)
pkg_check_modules(LIBPQ REQUIRED IMPORTED_TARGET libpq)
pkg_check_modules(MMDB REQUIRED IMPORTED_TARGET libmaxminddb)

add_executable(utanexa_cpp_api
    src/main.cpp
    src/analytics/analytics.cpp
    src/db/database.cpp
    src/geo/geo.cpp
    src/http/response.cpp
    src/http/session.cpp
    src/routes/post_routes.cpp
    src/routes/reel_routes.cpp
)

target_include_directories(utanexa_cpp_api PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(utanexa_cpp_api PRIVATE PkgConfig::HTTPLIB PkgConfig::LIBPQ PkgConfig::MMDB)
target_compile_options(utanexa_cpp_api PRIVATE -Wall -Wextra)
