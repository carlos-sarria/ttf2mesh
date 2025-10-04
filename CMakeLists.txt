cmake_minimum_required(VERSION 3.16)
project(ttf2mesh VERSION 1.0.0 LANGUAGES C)

# Set C17 standard
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Override default compiler flags to avoid conflicts
if(MSVC)
    set(CMAKE_C_FLAGS_DEBUG "/W3 /Zi /Od /MDd /RTC1")
    set(CMAKE_C_FLAGS_RELEASE "/W3 /O2 /MD /DNDEBUG")
endif()

add_definitions(-DUNICODE -D_UNICODE)

# Set up directories
set(THIRD_PARTY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
set(ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets")

set(TTF2MESH_SOURCE
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf2mesh.h
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_format.c
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_endian.c
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_parser.c
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_outline.c
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_mesher.c
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_api.c
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_svg.h
    ${THIRD_PARTY_DIR}/ttf2mesh/ttf_svg.c
)

add_library(ttf2mesh_lib STATIC ${TTF2MESH_SOURCE})

set(INCLUDE_DIRECTORIES
    ${THIRD_PARTY_DIR}/ttf2mesh
)

# Copy assets to build directory
file(COPY ${ASSETS_DIR} DESTINATION ${CMAKE_BINARY_DIR})

##################################################
# TESTS
##################################################
macro(BUILD_TEST test_name)
    add_executable(${test_name}
        ${CMAKE_CURRENT_SOURCE_DIR}/${test_name}.c
        ${SOURCE_FILES}  ${VULKAN_SOURCE_FILES}
    )

    # Include directories for tests (exclude Vulkan)
    target_include_directories(${test_name} PRIVATE
        ${INCLUDE_DIRECTORIES}
        ${THIRD_PARTY_DIR}/ttf2mesh
    )

    # Link libraries for tests (no Vulkan)
    target_link_libraries(${test_name} PRIVATE
        ttf2mesh_lib
    )

    target_compile_definitions(${test_name} PRIVATE
        ${COMPILER_FLAGS}
    )
endmacro()

BUILD_TEST(test_ttf2mesh)
BUILD_TEST(test_svg_triangulation)


