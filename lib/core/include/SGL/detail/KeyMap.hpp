//
// Pure mapping tables: platform-specific codes to SGL::Key.
// The functions have no system dependency and are therefore unit-testable.
//
#pragma once

#include <SGL/Types.hpp>
#include <SGL/InputTypes.hpp>

namespace SGL
{
    [[nodiscard]] Key MapX11KeySym(u64 keySym) noexcept;
    [[nodiscard]] Key MapWin32VirtualKey(u32 virtualKey) noexcept;
    [[nodiscard]] Key MapMacKeyCode(u32 keyCode) noexcept;
}
