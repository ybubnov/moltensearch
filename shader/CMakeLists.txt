set(project_SHADER_LIBRARY "${CMAKE_PROJECT_NAME}.spvlib")

set(project_SHADER_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/add_f32.slang
)

foreach(project_SHADER_SOURCE ${project_SHADER_SOURCES})
    get_filename_component(project_SHADER_NAME ${project_SHADER_SOURCE} NAME_WE)
    set(project_SHADER_OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${project_SHADER_NAME}.spv)

    add_custom_command(
        OUTPUT  ${project_SHADER_OUTPUT}
        DEPENDS ${project_SHADER_SOURCE}
        COMMAND ${SLANG_EXECUTABLE} ${project_SHADER_SOURCE}
            -lang slang
            -profile glsl_450
            -capability SPV_KHR_bfloat16
            -fspv-reflect
            -fvk-use-entrypoint-name
            -fvk-use-scalar-layout
            -target spirv
            -stage compute
            -entry Main
            -preserve-params
            -o ${project_SHADER_OUTPUT}
        VERBATIM
    )

    list(APPEND project_SHADERS ${project_SHADER_OUTPUT})
endforeach()

add_custom_command(
    OUTPUT  ${CMAKE_BINARY_DIR}/${project_SHADER_LIBRARY}
    DEPENDS ${project_SHADERS}
    COMMAND zip -r
        --quiet
        --compression-method store
        --junk-paths
        --filesync
        ${CMAKE_BINARY_DIR}/${project_SHADER_LIBRARY}
        ${CMAKE_CURRENT_BINARY_DIR}
        --include '\*.spv'
    VERBATIM
)

add_custom_target(
    ${project_SHADER_LIBRARY} ALL
    DEPENDS ${CMAKE_BINARY_DIR}/${project_SHADER_LIBRARY}
)
