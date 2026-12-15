//
// Internal: OpenGL debug output in debug builds.
//
#pragma once

namespace SGL
{
    // Registers the debug callback only when NDEBUG is not defined and debugRequested is true.
    void SetupGlDebug(bool debugRequested);
}
