cmake_minimum_required(VERSION 3.24)
# -----------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "No build type selected, defaulting to RelWithDebInfo")
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_definitions(DLS_DEBUG)
endif()

# -----------------------------------------------------------------------------
project(dlsSDL C CXX)


include ("../src/DLS_lib.cmake")
set (LINK_LIBS DirtyLittleScript)

set(PROJECT_SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SDL3Functions.cpp
)

# ------------- SDL3
find_package(SDL3 REQUIRED)

list(APPEND LINK_LIBS SDL3::SDL3)
add_compile_definitions(DREIZEHN_SDL3)


# if(WIN32 AND MSVC)
#
#     # my SDL3 line:
#     # ===========
#     # cmake -B build -S . `
#     # -DCMAKE_TOOLCHAIN_FILE="C:/opt/vcpkg/scripts/buildsystems/vcpkg.cmake" `
#     # -DVCPKG_TARGET_TRIPLET=x64-windows `
#     # -A x64
#
#    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
#     target_compile_options(${PROJECT_NAME}  PRIVATE "/Zc:wchar_t-")
#     target_compile_definitions(${PROJECT_NAME} PRIVATE
#         NOMINMAX
#         UNICODE
#         _UNICODE
#     )
#
#     add_compile_options(/MP)
# endif()


# ------------- Main
add_executable(${PROJECT_NAME}
    ${PROJECT_SRC}
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_include_directories(${PROJECT_NAME} PRIVATE
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ${LINK_LIBS}
)

