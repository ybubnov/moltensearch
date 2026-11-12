include_directories(${PROJECT_SOURCE_DIR}/include)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_WARN_DEPRECATED OFF)
set(project_TEST_SPEC ${CATCH_TEST_SPEC})

find_package(Catch2 3 REQUIRED)

set(project_TEST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/test_accelerator.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/test_allocator.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/test_kernel_thread.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/test_tensor.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/test_turboquant.cc
)


foreach(project_TEST_SOURCE ${project_TEST_SOURCES})
    # Extract extension from the file name.
    get_filename_component(project_TEST ${project_TEST_SOURCE} NAME_WE)

    add_executable(${project_TEST} ${project_TEST_SOURCE})
    target_link_libraries(${project_TEST} Catch2::Catch2WithMain)
    target_link_libraries(${project_TEST} ${CMAKE_PROJECT_NAME})

    #target_compile_definitions(
    #    ${project_TEST}
    #    PUBLIC __lib_project_test_fixture_directory="${PROJECT_SOURCE_DIR}/test_fixture"
    #)

    # Define a new test from the source file.
    add_test(
        NAME ${project_TEST}
        COMMAND ${project_TEST} ${project_TEST_SPEC}
            --skip-benchmarks --allow-running-no-tests
        WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
    )
endforeach(project_TEST_SOURCE)
