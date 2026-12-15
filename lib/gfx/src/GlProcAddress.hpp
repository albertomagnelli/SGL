#pragma once
//
// Resolver for optional OpenGL extension procedures.
//
#include <string_view>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace SGL
{
    inline void* ResolveGlProc(std::string_view name) noexcept
    {
        const char* text = name.data();
#if defined(_WIN32)
        void* result = reinterpret_cast<void*>(wglGetProcAddress(text));
        if (result == nullptr)
        {
            result = reinterpret_cast<void*>(::GetProcAddress(GetModuleHandleA("opengl32.dll"), text));
        }
        return result;
#else
        return dlsym(RTLD_DEFAULT, text);
#endif
    }
}
