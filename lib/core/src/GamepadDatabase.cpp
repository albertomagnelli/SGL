//
// Parser for the SDL3-compatible gamecontrollerdb.txt mapping format.
// The database is data only; no SDL runtime code or library is used.
//
#include <SGL/detail/GamepadDatabase.hpp>
#include <SGL/Log.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <string>
#include <vector>

namespace SGL
{
    namespace
    {
        struct ButtonName
        {
            const char* name;
            GamepadButton button;
        };

        struct AxisName
        {
            const char* name;
            GamepadAxis axis;
        };

        constexpr std::array<ButtonName, 11> kButtons{{
            {"a", GamepadButton::A},
            {"b", GamepadButton::B},
            {"x", GamepadButton::X},
            {"y", GamepadButton::Y},
            {"back", GamepadButton::Back},
            {"start", GamepadButton::Start},
            {"guide", GamepadButton::Guide},
            {"leftstick", GamepadButton::LeftStick},
            {"rightstick", GamepadButton::RightStick},
            {"leftshoulder", GamepadButton::LeftShoulder},
            {"rightshoulder", GamepadButton::RightShoulder}
        }};

        constexpr std::array<ButtonName, 4> kHatButtons{{
            {"dpup", GamepadButton::DPadUp},
            {"dpright", GamepadButton::DPadRight},
            {"dpdown", GamepadButton::DPadDown},
            {"dpleft", GamepadButton::DPadLeft}
        }};

        constexpr std::array<AxisName, 6> kAxes{{
            {"leftx", GamepadAxis::LeftX},
            {"lefty", GamepadAxis::LeftY},
            {"rightx", GamepadAxis::RightX},
            {"righty", GamepadAxis::RightY},
            {"lefttrigger", GamepadAxis::LeftTrigger},
            {"righttrigger", GamepadAxis::RightTrigger}
        }};

        [[nodiscard]] std::string trim(std::string text)
        {
            while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' '))
            {
                text.pop_back();
            }
            const auto first = text.find_first_not_of(' ');
            return first == std::string::npos ? std::string{} : text.substr(first);
        }

        [[nodiscard]] bool parseIndexedValue(const std::string& value, char prefix, i32& index)
        {
            if (value.size() < 2 || value[0] != prefix)
            {
                return false;
            }
            usize cursor = 1;
            i32 number = 0;
            bool digitSeen = false;
            while (cursor < value.size() && value[cursor] >= '0' && value[cursor] <= '9')
            {
                number = number * 10 + (value[cursor] - '0');
                ++cursor;
                digitSeen = true;
            }
            if (!digitSeen)
            {
                return false;
            }
            index = number;
            return true;
        }

        [[nodiscard]] bool loadFile(const char* path, std::vector<GamepadMapping>& target)
        {
            std::ifstream stream(path);
            if (!stream.is_open())
            {
                return false;
            }
            std::string line;
            while (std::getline(stream, line))
            {
                line = trim(std::move(line));
                if (line.empty() || line.front() == '#')
                {
                    continue;
                }
                std::vector<std::string> fields;
                usize start = 0;
                while (start <= line.size())
                {
                    const usize comma = line.find(',', start);
                    if (comma == std::string::npos)
                    {
                        fields.push_back(line.substr(start));
                        break;
                    }
                    fields.push_back(line.substr(start, comma - start));
                    start = comma + 1;
                }
                if (fields.size() < 3)
                {
                    continue;
                }

                GamepadMapping mapping;
                mapping.guid = fields[0];
                mapping.name = fields[1];
                mapping.buttons.fill(-1);
                mapping.axes.fill(-1);
                mapping.inverted.fill(false);
                mapping.hatBits.fill(0);

                bool platformSeen = false;
                for (usize field = 2; field < fields.size(); ++field)
                {
                    const auto colon = fields[field].find(':');
                    if (colon == std::string::npos)
                    {
                        continue;
                    }
                    const std::string key = fields[field].substr(0, colon);
                    const std::string value = fields[field].substr(colon + 1);
                    if (key == "platform")
                    {
                        mapping.platform = value;
                        platformSeen = true;
                        continue;
                    }

                    i32 index = -1;
                    const bool inverted = !value.empty() && value.back() == '~';
                    if (parseIndexedValue(value, 'b', index))
                    {
                        for (const auto& entry : kButtons)
                        {
                            if (key == entry.name && index >= 0 &&
                                static_cast<usize>(index) < mapping.buttons.size())
                            {
                                mapping.buttons[static_cast<usize>(entry.button)] = index;
                            }
                        }
                    }
                    else if (parseIndexedValue(value, 'a', index))
                    {
                        for (const auto& entry : kAxes)
                        {
                            if (key == entry.name && index >= 0 &&
                                static_cast<usize>(index) < mapping.axes.size())
                            {
                                mapping.axes[static_cast<usize>(entry.axis)] = index;
                                mapping.inverted[static_cast<usize>(entry.axis)] = inverted;
                            }
                        }
                    }
                    else if (value.rfind("h0.", 0) == 0 && value.size() > 3)
                    {
                        const u8 bit = static_cast<u8>(value[3] - '0');
                        for (const auto& entry : kHatButtons)
                        {
                            if (key == entry.name && bit >= 1 && bit <= 8)
                            {
                                mapping.hatBits[static_cast<usize>(entry.button)] = bit;
                            }
                        }
                    }
                }

                if (platformSeen)
                {
                    mapping.valid = true;
                    target.push_back(std::move(mapping));
                }
            }
            return !target.empty();
        }
    }

    GamepadMapping* FindMapping(std::vector<GamepadMapping>& mappings,
                                const char* guid, const char* platform) noexcept
    {
        if (!guid || !platform)
        {
            return nullptr;
        }
        const auto it = std::find_if(mappings.begin(), mappings.end(), [guid, platform](const auto& entry) {
            return entry.valid && entry.platform == platform && entry.guid == guid;
        });
        return it == mappings.end() ? nullptr : &*it;
    }

    const GamepadMapping* FindMapping(const std::vector<GamepadMapping>& mappings,
                                      const char* guid, const char* platform) noexcept
    {
        return FindMapping(const_cast<std::vector<GamepadMapping>&>(mappings), guid, platform);
    }

    std::string MakeSdlGuid(u16 busType, u16 vendor, u16 product, u16 version)
    {
        const auto littleEndian = [](u16 value) {
            return std::format("{:02x}{:02x}0000", value & 0xffu, (value >> 8u) & 0xffu);
        };
        return littleEndian(busType) + littleEndian(vendor) + littleEndian(product) +
               littleEndian(version);
    }

    GamepadDatabase& GamepadDatabase::instance()
    {
        static GamepadDatabase database;
        return database;
    }

    bool GamepadDatabase::load(const char* path)
    {
        std::vector<GamepadMapping> loaded;
        if (path && loadFile(path, loaded))
        {
            m_mappings = std::move(loaded);
            return true;
        }
        if (const char* fromEnv = std::getenv("SGL_GAMECONTROLLERDB"))
        {
            loaded.clear();
            if (loadFile(fromEnv, loaded))
            {
                m_mappings = std::move(loaded);
                return true;
            }
        }
#ifdef SGL_GAMEPAD_DB_PATH
        loaded.clear();
        if (loadFile(SGL_GAMEPAD_DB_PATH, loaded))
        {
            m_mappings = std::move(loaded);
            return true;
        }
#endif
        loaded.clear();
        if (loadFile("gamecontrollerdb.txt", loaded))
        {
            m_mappings = std::move(loaded);
            return true;
        }
        SGL_LOG_WARNING("SDL gamepad mapping database not found; using raw evdev button mapping");
        return false;
    }

    const GamepadMapping* GamepadDatabase::find(const char* guid, const char* platform) const noexcept
    {
        return FindMapping(m_mappings, guid, platform);
    }
}
