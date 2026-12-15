//
// Platform-independent input types and state structures.
//
#pragma once

#include <SGL/Types.hpp>

#include <array>

namespace SGL
{
    // Printable characters use their ASCII values, special keys start at 256.
    enum class Key : i32
    {
        Unknown = 0,
        Space = 32,
        Comma = 44,
        Minus = 45,
        Period = 46,
        Slash = 47,
        D0 = 48, D1 = 49, D2 = 50, D3 = 51, D4 = 52,
        D5 = 53, D6 = 54, D7 = 55, D8 = 56, D9 = 57,
        Semicolon = 59,
        Equal = 61,
        A = 65, B = 66, C = 67, D = 68, E = 69, F = 70, G = 71,
        H = 72, I = 73, J = 74, K = 75, L = 76, M = 77, N = 78,
        O = 79, P = 80, Q = 81, R = 82, S = 83, T = 84, U = 85,
        V = 86, W = 87, X = 88, Y = 89, Z = 90,
        LeftBracket = 91, Backslash = 92, RightBracket = 93,
        Escape = 256, Enter = 257, Tab = 258, Backspace = 259, Delete = 260,
        Insert = 261, Left = 262, Right = 263, Up = 264, Down = 265,
        Home = 266, End = 267, PageUp = 268, PageDown = 269,
        F1 = 270, F2 = 271, F3 = 272, F4 = 273, F5 = 274, F6 = 275,
        F7 = 276, F8 = 277, F9 = 278, F10 = 279, F11 = 280, F12 = 281,
        LeftShift = 340, RightShift = 341, LeftControl = 342, RightControl = 343,
        LeftAlt = 344, RightAlt = 345,
        Count = 512
    };

    enum class MouseButton : i32
    {
        Left = 0,
        Right = 1,
        Middle = 2,
        X1 = 3,
        X2 = 4,
        Count = 5
    };

    enum class GamepadButton : i32
    {
        A = 0, B = 1, X = 2, Y = 3,
        Back = 4, Start = 5, Guide = 6,
        LeftStick = 7, RightStick = 8,
        LeftShoulder = 9, RightShoulder = 10,
        DPadUp = 11, DPadRight = 12, DPadDown = 13, DPadLeft = 14,
        Count = 16
    };

    enum class GamepadAxis : i32
    {
        LeftX = 0, LeftY = 1, RightX = 2, RightY = 3,
        LeftTrigger = 4, RightTrigger = 5,
        Count = 6
    };

    enum class HatDirection : i32
    {
        Centered = 0, Up = 1, Right = 2, Down = 3, Left = 4,
        UpRight = 5, DownRight = 6, DownLeft = 7, UpLeft = 8,
        Count = 9
    };

    enum class ForceEffect : i32
    {
        Rumble = 0,
        Constant = 1,
        Periodic = 2,
        Spring = 3,
        Count = 4
    };

    struct GamepadState
    {
        bool connected{false};
        std::array<f32, static_cast<usize>(GamepadAxis::Count)> axes{};
        std::array<bool, static_cast<usize>(GamepadButton::Count)> buttons{};
        char name[64]{};
    };

    struct JoystickState
    {
        bool connected{false};
        std::array<f32, 16> axes{};
        std::array<bool, 32> buttons{};
        std::array<HatDirection, 4> hats{};
        char name[64]{};
    };
}
