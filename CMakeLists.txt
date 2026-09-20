cmake_minimum_required(VERSION 3.31 FATAL_ERROR)

project(moltensearch
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_WARN_DEPRECATED OFF)

find_package(VulkanHeaders CONFIG REQUIRED)
find_package(slang CONFIG REQUIRED)
find_library(moltenvk_LIBRARY NAMES MoltenVK PATHS "/opt/homebrew/Cellar/molten-vk/1.4.1/lib")

add_subdirectory(shader)

set(project_custom_SHADERS Square.spv)
set_source_files_properties(${project_custom_SHADERS} PROPERTIES GENERATED TRUE)

add_executable(${CMAKE_PROJECT_NAME} main.cc)
add_dependencies(${CMAKE_PROJECT_NAME} ${project_custom_SHADERS})
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${project_custom_SHADERS})

target_link_libraries(${CMAKE_PROJECT_NAME}
                      Vulkan::Headers
                      ${moltenvk_LIBRARY})
