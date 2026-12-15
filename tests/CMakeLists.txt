# Catch2 (vendored, for tests only) as a separate C++ library
add_library(sgl_catch2 STATIC
        "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/catch2/catch_amalgamated.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/CatchMain.cpp")
target_include_directories(sgl_catch2 SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/catch2")
add_library(Catch2::Catch2WithMain ALIAS sgl_catch2)

set(SGL_CORE_TEST_SOURCES
        test_log.cpp
        test_gl_config.cpp
        test_input.cpp
        test_gamepad_db.cpp
        test_mathematics.cpp)

if(TARGET sgl_audio)
    list(APPEND SGL_CORE_TEST_SOURCES test_audio_thirdparty.cpp test_audio_io.cpp)
endif()
if(TARGET sgl_gfx)
    list(APPEND SGL_CORE_TEST_SOURCES test_image.cpp test_geometry.cpp)
endif()

add_executable(sgl_core_tests ${SGL_CORE_TEST_SOURCES})
target_link_libraries(sgl_core_tests PRIVATE libSGL Catch2::Catch2WithMain)
target_compile_definitions(sgl_core_tests PRIVATE SGL_AUDIO_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/audio")
if(TARGET sgl_gfx)
    target_compile_definitions(sgl_core_tests PRIVATE SGL_GFX_TEST_DIR="${CMAKE_CURRENT_BINARY_DIR}/gfx_test")
endif()
add_test(NAME sgl_core_tests COMMAND sgl_core_tests)

if(SGL_BUILD_GL_TESTS)
    set(SGL_GL_TEST_SOURCES test_gl_context.cpp test_window_api.cpp)
    if(TARGET sgl_gfx)
        list(APPEND SGL_GL_TEST_SOURCES test_gfx_gl.cpp)
    endif()
    add_executable(sgl_gl_tests ${SGL_GL_TEST_SOURCES})
    target_link_libraries(sgl_gl_tests PRIVATE libSGL Catch2::Catch2WithMain)
    add_test(NAME sgl_gl_tests COMMAND sgl_gl_tests)
    set_tests_properties(sgl_gl_tests PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED|Skipped")
endif()
