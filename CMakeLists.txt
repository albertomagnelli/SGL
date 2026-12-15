cmake_minimum_required(VERSION 3.25)
project(libSGL LANGUAGES CXX C)

find_path(SGL_GLM_INCLUDE_DIR glm/glm.hpp HINTS ENV GLM_ROOT)
if(NOT SGL_GLM_INCLUDE_DIR)
    message(FATAL_ERROR "GLM headers not found; install GLM or set GLM_ROOT")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SGL_BUILD_TESTS "Build Catch2 tests" ON)
option(SGL_BUILD_GL_TESTS "Build tests with a real OpenGL context" OFF)
option(SGL_BUILD_EXAMPLES "Build examples" ON)
option(SGL_BUILD_AUDIO_THIRDPARTY "Build the vendored audio codecs" ON)
set(SGL_LOG_LEVEL "Debug" CACHE STRING "Minimum log level (Trace, Debug, Info, Warning, Error, Critical)")

file(GLOB SGL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/*.cpp")
file(GLOB SGL_AUDIO_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lib/audio/src/*.cpp")

# Compile only the appropriate platform backend (not all files in the folder).
if(WIN32)
    list(APPEND SGL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/platform/BackendWin32.cpp")
elseif(APPLE)
    list(APPEND SGL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/platform/BackendMac.mm")
else()
    list(APPEND SGL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/platform/BackendLinux.cpp")
endif()

find_package(Threads REQUIRED)

if(SGL_BUILD_AUDIO_THIRDPARTY)
    add_library(sgl_audio_thirdparty STATIC
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/miniaudio.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/stb_vorbis.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/qoa_impl.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/jar_xm_impl.c")
    target_include_directories(sgl_audio_thirdparty PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio")
    set_target_properties(sgl_audio_thirdparty PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    if(UNIX AND NOT APPLE)
        target_link_libraries(sgl_audio_thirdparty PUBLIC Threads::Threads m ${CMAKE_DL_LIBS})
    endif()
    list(APPEND SGL_SOURCES ${SGL_AUDIO_SOURCES})
endif()

add_library(libSGL STATIC ${SGL_SOURCES})
target_include_directories(libSGL PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/lib/audio/include"
        "${SGL_GLM_INCLUDE_DIR}")

set(SGL_LOG_LEVEL_VALUE 0)
if(SGL_LOG_LEVEL STREQUAL "Debug")
    set(SGL_LOG_LEVEL_VALUE 1)
elseif(SGL_LOG_LEVEL STREQUAL "Info")
    set(SGL_LOG_LEVEL_VALUE 2)
elseif(SGL_LOG_LEVEL STREQUAL "Warning")
    set(SGL_LOG_LEVEL_VALUE 3)
elseif(SGL_LOG_LEVEL STREQUAL "Error")
    set(SGL_LOG_LEVEL_VALUE 4)
elseif(SGL_LOG_LEVEL STREQUAL "Critical")
    set(SGL_LOG_LEVEL_VALUE 5)
endif()
target_compile_definitions(libSGL PUBLIC SGL_LOG_MIN_LEVEL=${SGL_LOG_LEVEL_VALUE})
target_compile_definitions(libSGL PUBLIC
        SGL_GAMEPAD_DB_PATH="${CMAKE_CURRENT_SOURCE_DIR}/lib/core/data/gamecontrollerdb.txt")
target_compile_options(libSGL PRIVATE
        $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Werror>)

if(TARGET sgl_audio_thirdparty)
    target_link_libraries(libSGL PUBLIC sgl_audio_thirdparty)
endif()

if(WIN32)
    target_link_libraries(libSGL PUBLIC dinput8 opengl32 user32 gdi32)
elseif(APPLE)
    target_link_libraries(libSGL PUBLIC
            "-framework Cocoa" "-framework OpenGL" "-framework IOKit" "-framework ForceFeedback")
else()
    find_package(X11 REQUIRED)
    find_package(OpenGL REQUIRED COMPONENTS GLX)
    # GLVND installations without libOpenGL.so do not provide an OpenGL::GLX target.
    target_link_libraries(libSGL PUBLIC X11::X11 OpenGL::GL ${OPENGL_glx_LIBRARY})
endif()

if(SGL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(SGL_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
