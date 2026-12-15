function(add_sgl_example target folder)
    add_executable(${target} "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/main.cpp")
    target_link_libraries(${target} PRIVATE sgl_example_common)
endfunction()

add_library(sgl_example_common STATIC "${CMAKE_CURRENT_SOURCE_DIR}/common/Example.cpp")
target_include_directories(sgl_example_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/common")
target_link_libraries(sgl_example_common PUBLIC libSGL)

add_sgl_example(sgl_window_input_demo WindowInput)
add_sgl_example(sgl_gl_core GlCore)
add_sgl_example(sgl_gl_compatibility GlCompatibility)
add_sgl_example(sgl_gamepad_rumble GamepadRumble)
add_sgl_example(sgl_logging Logging)
