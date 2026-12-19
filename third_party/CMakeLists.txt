cmake_minimum_required(VERSION 3.16)

# Miniz
add_library(miniz STATIC
    miniz/miniz.c
    miniz/miniz.h
)
target_include_directories(miniz PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/miniz
)
find_package(ZLIB REQUIRED)
target_link_libraries(miniz PRIVATE ZLIB::ZLIB)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(miniz PRIVATE -w)
endif()

# Clipper2
add_library(clipper2 STATIC
    clipper2/clipper.engine.cpp
    clipper2/clipper.offset.cpp
    clipper2/clipper.rectclip.cpp
)
target_include_directories(clipper2 PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/clipper2
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(clipper2 PRIVATE -w)
endif()
