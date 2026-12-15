//
// Key mapping for X11, Win32, and macOS - deliberately without their respective system headers.
//
#include <SGL/detail/KeyMap.hpp>

namespace SGL
{
    namespace
    {
        [[nodiscard]] constexpr Key asciiKey(u64 code) noexcept
        {
            if (code >= 'A' && code <= 'Z')
            {
                return static_cast<Key>(code);
            }
            if (code >= 'a' && code <= 'z')
            {
                return static_cast<Key>(code - 'a' + 'A');
            }
            if (code >= '0' && code <= '9')
            {
                return static_cast<Key>(code);
            }
            switch (code)
            {
                case ' ': return Key::Space;
                case ',': return Key::Comma;
                case '-': return Key::Minus;
                case '.': return Key::Period;
                case '/': return Key::Slash;
                case ';': return Key::Semicolon;
                case '=': return Key::Equal;
                case '[': return Key::LeftBracket;
                case '\\': return Key::Backslash;
                case ']': return Key::RightBracket;
                default: return Key::Unknown;
            }
        }
    }

    Key MapX11KeySym(u64 keySym) noexcept
    {
        if (const Key ascii = asciiKey(keySym); ascii != Key::Unknown)
        {
            return ascii;
        }
        switch (keySym)
        {
            case 0xff08: return Key::Backspace;
            case 0xff09: return Key::Tab;
            case 0xff0d: return Key::Enter;
            case 0xff1b: return Key::Escape;
            case 0xffff: return Key::Delete;
            case 0xff63: return Key::Insert;
            case 0xff50: return Key::Home;
            case 0xff51: return Key::Left;
            case 0xff52: return Key::Up;
            case 0xff53: return Key::Right;
            case 0xff54: return Key::Down;
            case 0xff57: return Key::End;
            case 0xff55: return Key::PageUp;
            case 0xff56: return Key::PageDown;
            default: break;
        }
        if (keySym >= 0xffbe && keySym <= 0xffc9)
        {
            return static_cast<Key>(static_cast<i32>(Key::F1) + static_cast<i32>(keySym - 0xffbe));
        }
        switch (keySym)
        {
            case 0xffe1: return Key::LeftShift;
            case 0xffe2: return Key::RightShift;
            case 0xffe3: return Key::LeftControl;
            case 0xffe4: return Key::RightControl;
            case 0xffe9: return Key::LeftAlt;
            case 0xffea: return Key::RightAlt;
            default: return Key::Unknown;
        }
    }

    Key MapWin32VirtualKey(u32 virtualKey) noexcept
    {
        if (const Key ascii = asciiKey(virtualKey); ascii != Key::Unknown)
        {
            return ascii;
        }
        switch (virtualKey)
        {
            case 0x08: return Key::Backspace;
            case 0x09: return Key::Tab;
            case 0x0d: return Key::Enter;
            case 0x1b: return Key::Escape;
            case 0x2d: return Key::Insert;
            case 0x2e: return Key::Delete;
            case 0x25: return Key::Left;
            case 0x26: return Key::Up;
            case 0x27: return Key::Right;
            case 0x28: return Key::Down;
            case 0x24: return Key::Home;
            case 0x23: return Key::End;
            case 0x21: return Key::PageUp;
            case 0x22: return Key::PageDown;
            case 0xa0: return Key::LeftShift;
            case 0xa1: return Key::RightShift;
            case 0xa2: return Key::LeftControl;
            case 0xa3: return Key::RightControl;
            case 0xa4: return Key::LeftAlt;
            case 0xa5: return Key::RightAlt;
            default: break;
        }
        if (virtualKey >= 0x70 && virtualKey <= 0x7b)
        {
            return static_cast<Key>(static_cast<i32>(Key::F1) + static_cast<i32>(virtualKey - 0x70));
        }
        return Key::Unknown;
    }

    Key MapMacKeyCode(u32 keyCode) noexcept
    {
        switch (keyCode)
        {
            case 0x00: return Key::A;
            case 0x01: return Key::S;
            case 0x02: return Key::D;
            case 0x03: return Key::F;
            case 0x04: return Key::H;
            case 0x05: return Key::G;
            case 0x06: return Key::Z;
            case 0x07: return Key::X;
            case 0x08: return Key::C;
            case 0x09: return Key::V;
            case 0x0b: return Key::B;
            case 0x0e: return Key::Q;
            case 0x0f: return Key::W;
            case 0x10: return Key::E;
            case 0x11: return Key::R;
            case 0x12: return Key::Y;
            case 0x13: return Key::T;
            case 0x1a: return Key::U;
            case 0x1b: return Key::I;
            case 0x1c: return Key::O;
            case 0x1d: return Key::P;
            case 0x24: return Key::Enter;
            case 0x30: return Key::Tab;
            case 0x31: return Key::Space;
            case 0x33: return Key::Backspace;
            case 0x35: return Key::Escape;
            case 0x7b: return Key::Left;
            case 0x7c: return Key::Right;
            case 0x7d: return Key::Down;
            case 0x7e: return Key::Up;
            default: return Key::Unknown;
        }
    }
}
