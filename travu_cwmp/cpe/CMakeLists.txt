cmake_minimum_required(VERSION 3.16)
project(travu_tr69d VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBCURL REQUIRED libcurl)
pkg_check_modules(LIBXML2 REQUIRED libxml-2.0)
pkg_check_modules(OPENSSL REQUIRED openssl)

add_library(travu_common
    src/common/config.cpp
    src/common/digest.cpp
    src/common/http_client.cpp
    src/common/json.cpp
    src/common/log.cpp
    src/common/socket.cpp
    src/common/soap.cpp
    src/common/string_util.cpp
    src/common/transformer_client.cpp
)

target_include_directories(travu_common
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${LIBCURL_INCLUDE_DIRS}
        ${LIBXML2_INCLUDE_DIRS}
        ${OPENSSL_INCLUDE_DIRS}
)

target_compile_options(travu_common PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(travu_common PUBLIC ${LIBCURL_LIBRARIES} ${LIBXML2_LIBRARIES} ${OPENSSL_LIBRARIES})

add_executable(transformer src/transformer/main.cpp)
target_link_libraries(transformer PRIVATE travu_common)

add_executable(tr69d src/tr69d/main.cpp)
target_link_libraries(tr69d PRIVATE travu_common pthread)

add_executable(connreqd src/connreqd/main.cpp)
target_link_libraries(connreqd PRIVATE travu_common pthread)

install(TARGETS tr69d transformer connreqd RUNTIME DESTINATION sbin)
