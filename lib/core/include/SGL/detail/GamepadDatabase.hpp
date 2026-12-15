//
// SDL3-compatible gamepad mapping database (data only, no SDL runtime library).
//
#pragma once

#include <SGL/Types.hpp>
#include <SGL/InputTypes.hpp>

#include <array>
#include <string>
#include <vector>

namespace SGL
{
    struct GamepadMapping
    {
        std::string guid;
        std::string name;
        std::string platform;
        // Index of the evdev button/axis in the device's sorted code list, or -1.
        std::array<i32, static_cast<usize>(GamepadButton::Count)> buttons{};
        std::array<i32, static_cast<usize>(GamepadAxis::Count)> axes{};
        std::array<bool, static_cast<usize>(GamepadAxis::Count)> inverted{};
        // SDL hat bits: up=1, right=2, down=4, left=8.
        std::array<u8, static_cast<usize>(GamepadButton::Count)> hatBits{};
        bool valid{false};
    };

    [[nodiscard]] GamepadMapping* FindMapping(std::vector<GamepadMapping>& mappings,
                                              const char* guid, const char* platform) noexcept;
    [[nodiscard]] const GamepadMapping* FindMapping(const std::vector<GamepadMapping>& mappings,
                                                    const char* guid, const char* platform) noexcept;

    // Builds an SDL GUID from Linux sysfs id values (little-endian fields).
    [[nodiscard]] std::string MakeSdlGuid(u16 busType, u16 vendor, u16 product, u16 version);

    class GamepadDatabase
    {
    public:
        static GamepadDatabase& instance();

        [[nodiscard]] bool load(const char* path = nullptr);
        [[nodiscard]] const GamepadMapping* find(const char* guid, const char* platform) const noexcept;
        [[nodiscard]] usize size() const noexcept { return m_mappings.size(); }

    private:
        std::vector<GamepadMapping> m_mappings;
    };
}
