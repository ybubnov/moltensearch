# Provides turboquant_generate_codebook(DIMENSIONS <dimensions> BITS <bits>).
#
# Builds a small host executable (turboquant_gen) from turboquant.cc
# once, then for each call generates
#   ${CMAKE_BINARY_DIR}/turboquant_codebook_<dim>_<bits>.cc

if (NOT TARGET gcem)
    find_package(gcem CONFIG REQUIRED)
endif()

if (NOT TARGET mstch::mstch)
    find_package(mstch CONFIG REQUIRED)
endif()

if (NOT TARGET turboquant_codebooks)
    add_library(turboquant_codebooks INTERFACE)
    add_library(TurboQuant::Codebooks ALIAS turboquant_codebooks)
endif()

if (NOT TARGET turboquant_gen)
    add_executable(turboquant_gen
        ${CMAKE_CURRENT_LIST_DIR}/turboquant.cc
    )
    target_compile_features(turboquant_gen PRIVATE cxx_std_17)
    target_include_directories(turboquant_gen PRIVATE ${PROJECT_SOURCE_DIR})
    target_link_libraries(turboquant_gen PRIVATE gcem mstch::mstch)
endif()

function(turboquant_generate_codebook)
    cmake_parse_arguments(ARG "" "DIMENSIONS;BITS" "" ${ARGN})

    if (NOT DEFINED ARG_DIMENSIONS)
        message(FATAL_ERROR "turboquant_generate_codebook: DIMENSIONS is required")
    endif()
    if (NOT DEFINED ARG_BITS)
        message(FATAL_ERROR "turboquant_generate_codebook: BITS is required")
    endif()

    set(CODEBOOK "${CMAKE_BINARY_DIR}/turboquant_codebook_${ARG_DIMENSIONS}_${ARG_BITS}.cc")

    add_custom_command(
        OUTPUT  "${CODEBOOK}"
        COMMAND turboquant_gen "${ARG_DIMENSIONS}" "${ARG_BITS}" "${CODEBOOK}"
        DEPENDS turboquant_gen
        COMMENT "Generating TurboQuant codebook dim=${ARG_DIMENSIONS}, bits=${ARG_BITS}"
        VERBATIM
    )

    set_source_files_properties("${CODEBOOK}" PROPERTIES GENERATED TRUE)
    target_sources(turboquant_codebooks INTERFACE "${CODEBOOK}")
endfunction()
