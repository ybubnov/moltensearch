cmake_minimum_required(VERSION 3.31 FATAL_ERROR)

project(moltensearch
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_WARN_DEPRECATED OFF)

find_package(VulkanHeaders CONFIG REQUIRED)
find_package(slang CONFIG REQUIRED)

# RapidHash is a header-only library and is not available as a standalone CMake target.
find_path(RAPIDHASH_INCLUDE_DIRS "rapidhash.h")
find_library(moltenvk_LIBRARY NAMES MoltenVK PATHS "/opt/homebrew/Cellar/molten-vk/1.4.1/lib")

add_subdirectory(shader)

set(project_custom_SHADERS Square.spv)
set_source_files_properties(${project_custom_SHADERS} PROPERTIES GENERATED TRUE)

add_executable(${CMAKE_PROJECT_NAME} main.cc)
add_dependencies(${CMAKE_PROJECT_NAME} ${project_custom_SHADERS})
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${project_custom_SHADERS})

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${RAPIDHASH_INCLUDE_DIRS})
target_link_libraries(${CMAKE_PROJECT_NAME}
                      Vulkan::Headers
                      ${moltenvk_LIBRARY})
