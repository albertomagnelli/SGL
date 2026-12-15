//
// Window state attributes shared by the public API and the platform backends.
//
#pragma once

#include <SGL/Types.hpp>

namespace SGL
{
    using NativeHandle = void*;

    enum class WindowAttrib : i32
    {
        Focused = 0x00020001,
        Iconified = 0x00020002,
        Resizable = 0x00020003,
        Visible = 0x00020004,
        Decorated = 0x00020005,
        AutoIconify = 0x00020006,
        Floating = 0x00020007,
        Maximized = 0x00020008,
        Fullscreen = 0x0002000E,
        CenterCursor = 0x00020009,
        TransparentFramebuffer = 0x0002000A,
        Hovered = 0x0002000B,
        FocusOnShow = 0x0002000C,
        MousePassthrough = 0x0002000D,
        ScaleToMonitor = 0x0002200C,
        Doublebuffer = 0x00021010,
        ClientApi = 0x00022001,
        ContextCreationApi = 0x0002200B,
        ContextVersionMajor = 0x00022002,
        ContextVersionMinor = 0x00022003,
        ContextRevision = 0x00022004,
        ContextRobustness = 0x00022005,
        ContextReleaseBehavior = 0x00022009,
        ContextDebug = 0x00022007,
        ContextNoError = 0x0002200A,
        ContextForwardCompat = 0x00022006,
        OpenGLProfile = 0x00022008,
        Samples = 0x0002100D,
        RedBits = 0x00021001,
        GreenBits = 0x00021002,
        BlueBits = 0x00021003,
        AlphaBits = 0x00021004,
        DepthBits = 0x00021005,
        StencilBits = 0x00021006,
        AccumRedBits = 0x00021007,
        AccumGreenBits = 0x00021008,
        AccumBlueBits = 0x00021009,
        AccumAlphaBits = 0x0002100A,
        AuxBuffers = 0x0002100B,
        Stereo = 0x0002100C,
        SRGBCapable = 0x0002100E,
        RefreshRate = 0x0002100F
    };
}
