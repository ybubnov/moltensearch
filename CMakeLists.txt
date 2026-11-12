cmake_minimum_required(VERSION 3.31 FATAL_ERROR)

project(moltensearch
        LANGUAGES CXX)

set(project_LIBRARY_VERSION "1.0.0")
set(project_LIBRARY_SOVERSION "1")
set(project_SHADER_LIBRARY "${CMAKE_PROJECT_NAME}.spvlib")


set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_WARN_DEPRECATED OFF)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(TurboQuant)
turboquant_generate_codebook(DIMENSIONS 128 BITS 4)

include(CheckCXXSymbolExists)
check_cxx_symbol_exists(__cpp_lib_move_only_function functional project_SUPPORTS_MOVE_ONLY_FUNCTION)

if (APPLE)
    find_library(moltenvk_LIBRARY
        NAMES MoltenVK
        PATHS
            "$ENV{VULKAN_SDK}/lib"
            "$ENV{HOMEBREW_PREFIX}/lib"
            "/opt/homebrew/lib"
            "/usr/local/lib"
        REQUIRED
    )
    add_library(Vulkan::Vulkan SHARED IMPORTED)
    set_target_properties(Vulkan::Vulkan PROPERTIES IMPORTED_LOCATION "${moltenvk_LIBRARY}")
else()
    find_package(Vulkan REQUIRED)
endif()

find_package(VulkanHeaders CONFIG REQUIRED)
find_package(slang CONFIG REQUIRED)
find_package(SPIRV-Headers CONFIG REQUIRED)
find_package(unofficial-spirv-reflect CONFIG REQUIRED)
find_package(libzip CONFIG REQUIRED)
find_package(gcem CONFIG REQUIRED)
if (NOT project_SUPPORTS_MOVE_ONLY_FUNCTION)
    find_package(function2 CONFIG REQUIRED)
endif()

# RapidHash is a header-only library and is not available as a standalone CMake target.
find_path(RAPIDHASH_INCLUDE_DIRS "rapidhash.h")

include_directories(${PROJECT_SOURCE_DIR}/include)

add_subdirectory(shader)
aux_source_directory(lib project_LIBRARY_SOURCES)

enable_testing()
add_subdirectory(test)

set_source_files_properties(${project_SHADER_LIBRARY} PROPERTIES GENERATED TRUE)

add_library(${CMAKE_PROJECT_NAME} SHARED ${project_LIBRARY_SOURCES})
add_dependencies(${CMAKE_PROJECT_NAME} ${project_SHADER_LIBRARY})
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${project_SHADER_LIBRARY})
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE TurboQuant::Codebooks)

set_target_properties(
    ${CMAKE_PROJECT_NAME}
    PROPERTIES
    VERSION ${project_LIBRARY_VERSION}
    SOVERSION ${project_LIBRARY_SOVERSION}
)


target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE SPIRV_REFLECT_USE_SYSTEM_SPIRV_H)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${RAPIDHASH_INCLUDE_DIRS})

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Vulkan::Headers)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Vulkan::Vulkan)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE SPIRV-Headers::SPIRV-Headers)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE unofficial::spirv-reflect)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE libzip::zip)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE gcem)

if (NOT project_SUPPORTS_MOVE_ONLY_FUNCTION)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE function2::function2)
endif()
