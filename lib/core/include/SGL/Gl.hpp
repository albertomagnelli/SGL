//
// Platform-independent OpenGL configuration and pure version negotiation.
//
#pragma once

#include <SGL/Types.hpp>

namespace SGL
{
    // Classic OpenGL type names for code using the generated gl:: bindings.
    using GLenum = u32;
    using GLuint = u32;
    using GLint = i32;
    using GLsizei = i32;
    using GLfloat = f32;
    using GLdouble = f64;
    using GLboolean = u8;
    using GLbyte = i8;
    using GLubyte = u8;
    using GLshort = i16;
    using GLushort = u16;
    using GLbitfield = u32;
    using GLchar = char;
    using GLvoid = void;
    using GLsizeiptr = i64;
    using GLintptr = i64;
    using GLint64 = i64;
    using GLuint64 = u64;
    using GLhalf = u16;
    using GLclampf = f32;
    using GLclampd = f64;
    using GLfixed = i32;

    enum class GlProfile : u8
    {
        Core = 0,
        Compatibility = 1
    };

    struct GlVersion
    {
        i32 major{4};
        i32 minor{6};
    };

    struct GlContextConfig
    {
        GlProfile profile{GlProfile::Core};
        GlVersion requested{4, 6};
        i32 samples{0};
        bool debug{false};
    };

    // Selects the highest available version that does not exceed the requested one.
    // Core starts at 3.2, Compatibility at 2.1. Without a valid level, {0,0} is returned.
    [[nodiscard]] GlVersion ResolveVersion(GlVersion requested, GlProfile profile, GlVersion maximum) noexcept;
}
