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
option(SGL_BUILD_CORE "Build the core module (window, input, GL, math)" ON)
option(SGL_BUILD_AUDIO "Build the audio module (including the vendored codecs)" ON)
option(SGL_BUILD_GFX "Build the graphics module (Color, Image, ImageIO)" ON)
set(SGL_LOG_LEVEL "Debug" CACHE STRING "Minimum log level (Trace, Debug, Info, Warning, Error, Critical)")

find_package(Threads REQUIRED)

set(SGL_STRICT_WARNINGS
        $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Werror>)

# Adds one module: lib/<folder>/include and lib/<folder>/src/*.cpp.
# Every non-core module automatically depends on sgl_core.
function(add_sgl_module name folder)
    file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lib/${folder}/src/*.cpp")
    add_library(${name} STATIC ${sources} ${ARGN})
    add_library(SGL::${name} ALIAS ${name})
    target_include_directories(${name} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/lib/${folder}/include")
    target_compile_features(${name} PUBLIC cxx_std_23)
    target_compile_options(${name} PRIVATE ${SGL_STRICT_WARNINGS})
    if(NOT ${name} STREQUAL "sgl_core")
        target_link_libraries(${name} PUBLIC sgl_core)
    endif()
endfunction()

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

if(SGL_BUILD_AUDIO AND NOT SGL_BUILD_CORE)
    message(FATAL_ERROR "SGL_BUILD_AUDIO requires SGL_BUILD_CORE")
endif()
if(SGL_BUILD_GFX AND NOT SGL_BUILD_CORE)
    message(FATAL_ERROR "SGL_BUILD_GFX requires SGL_BUILD_CORE")
endif()

# Aggregate target: consumers keep linking libSGL, but can also link only
# SGL::core or SGL::audio when they need a smaller subset.
add_library(libSGL INTERFACE)
add_library(SGL::SGL ALIAS libSGL)

if(SGL_BUILD_CORE)
    # Compile only the appropriate platform backend (not all files in the folder).
    if(WIN32)
        set(SGL_PLATFORM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/platform/BackendWin32.cpp")
    elseif(APPLE)
        set(SGL_PLATFORM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/platform/BackendMac.mm")
    else()
        set(SGL_PLATFORM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/lib/core/src/platform/BackendLinux.cpp")
    endif()

    add_sgl_module(sgl_core core "${SGL_PLATFORM_SOURCE}")
    target_include_directories(sgl_core PUBLIC "${SGL_GLM_INCLUDE_DIR}")
    target_compile_definitions(sgl_core PUBLIC SGL_LOG_MIN_LEVEL=${SGL_LOG_LEVEL_VALUE})
    target_compile_definitions(sgl_core PUBLIC
            SGL_GAMEPAD_DB_PATH="${CMAKE_CURRENT_SOURCE_DIR}/lib/core/data/gamecontrollerdb.txt")

    if(WIN32)
        target_link_libraries(sgl_core PUBLIC dinput8 opengl32 user32 gdi32)
    elseif(APPLE)
        target_link_libraries(sgl_core PUBLIC
                "-framework Cocoa" "-framework OpenGL" "-framework IOKit" "-framework ForceFeedback")
    else()
        find_package(X11 REQUIRED)
        find_package(OpenGL REQUIRED COMPONENTS GLX)
        # GLVND installations without libOpenGL.so do not provide an OpenGL::GLX target.
        target_link_libraries(sgl_core PUBLIC X11::X11 OpenGL::GL ${OPENGL_glx_LIBRARY})
    endif()

    target_link_libraries(libSGL INTERFACE sgl_core)
endif()

if(SGL_BUILD_AUDIO)
    # The vendored codec C sources are part of the audio module, not a separate library.
    add_sgl_module(sgl_audio audio
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/miniaudio.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/stb_vorbis.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/qoa_impl.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio/jar_xm_impl.c")
    target_include_directories(sgl_audio PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/audio")
    set_target_properties(sgl_audio PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    if(UNIX AND NOT APPLE)
        target_link_libraries(sgl_audio PUBLIC Threads::Threads m ${CMAKE_DL_LIBS})
    endif()
    target_link_libraries(libSGL INTERFACE sgl_audio)
endif()

if(SGL_BUILD_GFX)
    add_sgl_module(sgl_gfx gfx)
    target_include_directories(sgl_gfx SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb")
    target_link_libraries(libSGL INTERFACE sgl_gfx)
endif()

if(SGL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(SGL_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
