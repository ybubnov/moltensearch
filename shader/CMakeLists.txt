file(GLOB project_SHADER_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/*.slang)


foreach(project_SHADER_SOURCE ${project_SHADER_SOURCES})
    get_filename_component(project_SHADER_NAME ${project_SHADER_SOURCE} NAME_WE)

    add_custom_target(
        ${project_SHADER_NAME}.spv
        DEPENDS ${project_SHADER_SOURCE}
        COMMAND ${SLANG_EXECUTABLE} ${project_SHADER_SOURCE}
            -lang slang
            -profile glsl_450
            -capability SPV_KHR_bfloat16
            -fspv-reflect
            -fvk-use-entrypoint-name
            -target spirv
            -stage compute
            -entry Main
            -o ${CMAKE_BINARY_DIR}/${project_SHADER_NAME}.spv
        VERBATIM
    )

    list(APPEND project_SHADERS ${CMAKE_CURRENT_BINARY_DIR}/${project_SHADER_NAME}.spv)
endforeach()
