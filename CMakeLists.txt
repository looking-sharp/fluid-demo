cmake_minimum_required(VERSION 3.16)
project(FluidDemo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(OpenMP REQUIRED)
set(GLFW_BUILD_DOCS OFF)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_INSTALL OFF)
add_subdirectory(glfw-3.5.1)

add_executable(fluid_demo src/main.cpp src/fluid_solver.cpp src/fluid_solver.h)
target_link_libraries(fluid_demo PRIVATE glfw OpenGL::GL OpenMP::OpenMP_CXX)

if(APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    include(CheckIncludeFileCXX)
    check_include_file_cxx(vector HAVE_VECTOR_HEADER)
    if(NOT HAVE_VECTOR_HEADER)
        execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
            OUTPUT_VARIABLE macos_sdk OUTPUT_STRIP_TRAILING_WHITESPACE)
        target_include_directories(fluid_demo SYSTEM PRIVATE "${macos_sdk}/usr/include/c++/v1")
    endif()
endif()
