#!/usr/bin/env python3
"""Generates the complete OpenGL 4.6 binding table for libSGL.

Source of truth: Khronos OpenGL registry gl.xml. The generated files are plain
C++ source and need no network access at build time.
"""

from __future__ import annotations

import argparse
import os
import re
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

REGISTRY_URL = "https://raw.githubusercontent.com/KhronosGroup/OpenGL-Registry/main/xml/gl.xml"
CORE_HEADER = Path("/usr/include/GL/glcorearb.h")

TYPE_MAP = {
    "GLDEBUGPROC": "DebugMessageFn",
    "GLboolean": "u8",
    "GLbitfield": "u32",
    "GLbyte": "i8",
    "GLchar": "char",
    "GLdouble": "f64",
    "GLenum": "u32",
    "GLfloat": "f32",
    "GLint": "i32",
    "GLint64": "i64",
    "GLintptr": "i64",
    "GLshort": "i16",
    "GLsizei": "i32",
    "GLsizeiptr": "i64",
    "GLsync": "void*",
    "GLubyte": "u8",
    "GLuint": "u32",
    "GLuint64": "u64",
    "GLushort": "u16",
    "GLvoid": "void",
}

TYPE_PATTERN = re.compile(r"\b(" + "|".join(sorted(TYPE_MAP, key=len, reverse=True)) + r")\b")


def load_registry(path: Path) -> ET.Element:
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        urllib.request.urlretrieve(REGISTRY_URL, path)
    return ET.parse(path).getroot()


def collect_commands(root: ET.Element) -> dict[str, ET.Element]:
    commands: dict[str, ET.Element] = {}
    for command in root.findall("commands/command"):
        proto = command.find("proto")
        name = command.get("name")
        if name is None and proto is not None:
            node = proto.find("name")
            name = node.text if node is not None else None
        if name:
            commands[name] = command
    return commands


def collect_version_46(root: ET.Element) -> list[str]:
    names: set[str] = set()
    for feature in root.findall("feature"):
        if feature.get("api") != "gl":
            continue
        label = feature.get("name", "")
        if not label.startswith("GL_VERSION_"):
            continue
        try:
            version = tuple(int(part) for part in label.replace("GL_VERSION_", "").replace("_", ".").split("."))
        except ValueError:
            continue
        if version > (4, 6):
            continue
        for require in feature.findall("require"):
            for command in require.findall("command"):
                command_name = command.get("name")
                if command_name:
                    names.add(command_name)
    return sorted(names)


def core_name_set() -> set[str]:
    text = CORE_HEADER.read_text(encoding="utf-8", errors="replace")
    return set(re.findall(r"APIENTRYP\s+PFN(GL[A-Za-z0-9]+)PROC\s*\)", text))


def map_type(text: str) -> str:
    return TYPE_PATTERN.sub(lambda match: TYPE_MAP[match.group(0)], text)


def command_signature(command: ET.Element, name: str) -> tuple[str, list[str]]:
    proto = command.find("proto")
    if proto is None:
        return name, []
    proto_text = " ".join("".join(proto.itertext()).split())
    return_type = re.sub(rf"\b{re.escape(name)}\b", "", proto_text).strip()
    params: list[str] = []
    for param in command.findall("param"):
        raw = " ".join("".join(param.itertext()).split())
        params.append(map_type(raw))
    return map_type(return_type), params


def doc_block(name: str, params: list[str], profile: str) -> str:
    lines = [
        "/**",
        f" * @brief OpenGL 4.6 {profile} entry point {name}.",
    ]
    for param in params:
        identifier = param.rstrip(";").split()[-1].strip("*[]")
        if identifier:
            lines.append(f" * @param {identifier} Parameter of {name}.")
    lines += [
        f" * @see https://docs.gl/gl4/{name}",
        " */",
    ]
    return "\n".join(lines)


def declaration(name: str, return_type: str, params: list[str]) -> str:
    joined = ", ".join(params) if params else ""
    return f"extern {return_type} (SGL_GLAPI *{name})({joined});"


def definition(name: str, return_type: str, params: list[str]) -> str:
    joined = ", ".join(params) if params else ""
    return f"{return_type} (SGL_GLAPI *{name})({joined}) = nullptr;"


def table_entry(name: str) -> str:
    return f'    {{"{name}", &{name}}}' 


def collect_constants(root: ET.Element) -> tuple[list[tuple[str, str]], list[str]]:
    values: dict[str, str] = {}
    skipped: list[str] = []
    for group in root.findall("enums"):
        for entry in group.findall("enum"):
            name = entry.get("name")
            value = entry.get("value")
            if not name or not name.startswith("GL_") or not value:
                continue
            if name in values and values[name] != value:
                skipped.append(name)
                continue
            values[name] = value
    return sorted(values.items()), skipped


def constant_literal(value: str) -> str:
    number = int(value, 0)
    if number < 0:
        return str(number)
    if number > 0xffffffff:
        return value.rstrip("uUlL") + "ull"
    return value.rstrip("uUlL") + "u"


def generate(registry: Path, include_dir: Path, source_dir: Path) -> tuple[int, int]:
    root = load_registry(registry)
    commands = collect_commands(root)
    names = collect_version_46(root)
    core_set = core_name_set()

    groups: dict[str, list[tuple[str, str, list[str]]]] = {"core": [], "compat": []}
    for name in names:
        command = commands.get(name)
        if command is None:
            continue
        return_type, params = command_signature(command, name)
        group = "core" if name.upper() in core_set else "compat"
        groups[group].append((name, return_type, params))

    core = groups["core"]
    compat = groups["compat"]
    constants, skipped = collect_constants(root)

    constant_header = [
        "//",
        "// Generated by tools/gen_gl_bindings.py from the Khronos OpenGL registry.",
        "// Do not edit manually: regenerate instead.",
        "//",
        "#pragma once",
        "",
        "#include <SGL/Types.hpp>",
        "",
        "namespace SGL::gl",
        "{",
        f"    // {len(constants)} OpenGL constants from the registry; {len(skipped)} conflicting names skipped.",
    ]
    for name, value in constants:
        constant_header.append(f"    inline constexpr auto {name} = {constant_literal(value)};")
    constant_header += ["}", ""]
    (include_dir / "GlConstants.hpp").write_text("\n".join(constant_header), encoding="utf-8")

    header = [
        "//",
        "// Generated by tools/gen_gl_bindings.py from the Khronos OpenGL 4.6 registry.",
        "// Do not edit manually: regenerate instead.",
        "//",
        "#pragma once",
        "",
        "#include <SGL/Types.hpp>",
        "#include <SGL/Gl.hpp>",
        "#include <SGL/GlConstants.hpp>",
        "",
        "#if defined(_WIN32)",
        "#  define SGL_GLAPI __stdcall",
        "#else",
        "#  define SGL_GLAPI",
        "#endif",
        "",
        "namespace SGL::gl",
        "{",
        "    using ProcResolver = void* (*)(const char* name);",
        "    using DebugMessageFn = void (SGL_GLAPI *)(u32 source, u32 type, u32 id, u32 severity,",
        "                                               i32 length, const char* message, const void* userParam);",
        "",
        f"    // {len(core)} core entry points of OpenGL 4.6.",
        f"    // {len(compat)} compatibility entry points live in GlCompatibility.hpp.",
        "",
        "    /** @brief Loads all core entry points and, for the compatible profile, the fixed-function ones. */",
        "    [[nodiscard]] bool Initialize(const GlContextConfig& config, ProcResolver resolver) noexcept;",
        "",
        "    /** @brief Resets every function pointer to nullptr. */",
        "    void Shutdown() noexcept;",
        "",
        "    /** @brief Reports whether an entry point was loaded. */",
        "    [[nodiscard]] bool IsLoaded(const char* name) noexcept;",
        "",
        "    /** @brief Returns the detected OpenGL version. */",
        "    [[nodiscard]] GlVersion Version() noexcept;",
        "",
        "    /** @brief Returns the active OpenGL profile. */",
        "    [[nodiscard]] GlProfile Profile() noexcept;",
        "",
    ]
    for name, return_type, params in core:
        header.append("    " + doc_block(name, params, "core").replace("\n", "\n    "))
        header.append("    " + declaration(name, return_type, params))
        header.append("")
    header += ["}", ""]
    (include_dir / "GlFunctions.hpp").write_text("\n".join(header), encoding="utf-8")

    compat_header = [
        "//",
        "// Generated by tools/gen_gl_bindings.py from the Khronos OpenGL 4.6 registry.",
        "// Compatibility entry points; they stay nullptr in a core profile.",
        "//",
        "#pragma once",
        "",
        "#include <SGL/GlFunctions.hpp>",
        "",
        "namespace SGL::gl",
        "{",
    ]
    for name, return_type, params in compat:
        compat_header.append("    " + doc_block(name, params, "compatibility").replace("\n", "\n    "))
        compat_header.append("    " + declaration(name, return_type, params))
        compat_header.append("")
    compat_header += ["}", ""]
    (include_dir / "GlCompatibility.hpp").write_text("\n".join(compat_header), encoding="utf-8")

    source = [
        "//",
        "// Generated by tools/gen_gl_bindings.py from the Khronos OpenGL 4.6 registry.",
        "// Do not edit manually: regenerate instead.",
        "//",
        "#include <SGL/GlFunctions.hpp>",
        "#include <SGL/GlCompatibility.hpp>",
        "#include <SGL/Log.hpp>",
        "",
        "#include <array>",
        "#include <string>",
        "#include <unordered_map>",
        "",
        "namespace SGL::gl",
        "{",
        "    namespace",
        "    {",
        "        struct Entry",
        "        {",
        "            const char* name;",
        "            void* target;",
        "        };",
        "",
        "        std::unordered_map<std::string, bool> g_loaded;",
        "        GlVersion g_version{0, 0};",
        "        GlProfile g_profile{GlProfile::Core};",
        "",
        "        void store(const Entry& entry, void* address)",
        "        {",
        "            g_loaded[entry.name] = address != nullptr;",
        "            if (address)",
        "            {",
        "                *static_cast<void**>(entry.target) = address;",
        "            }",
        "        }",
        "    }",
        "",
    ]
    for name, return_type, params in core:
        source.append(definition(name, return_type, params))
    source.append("")
    for name, return_type, params in compat:
        source.append(definition(name, return_type, params))
    source += ["", "    namespace", "    {", f"        constexpr std::array<Entry, {len(core)}> kCoreEntries{{{{"]
    for name, _, _ in core:
        source.append(" " * 12 + table_entry(name) + ",")
    source += ["        }};", "", f"        constexpr std::array<Entry, {len(compat)}> kCompatEntries{{{{"]
    for name, _, _ in compat:
        source.append(" " * 12 + table_entry(name) + ",")
    source += [
        "        }};",
        "    }",
        "",
        "    bool Initialize(const GlContextConfig& config, ProcResolver resolver) noexcept",
        "    {",
        "        if (!resolver)",
        "        {",
        '            SGL_LOG_ERROR("No OpenGL resolver supplied");',
        "            return false;",
        "        }",
        "        Shutdown();",
        "",
        "        i32 missing = 0;",
        "        for (const auto& entry : kCoreEntries)",
        "        {",
        "            void* address = resolver(entry.name);",
        "            store(entry, address);",
        "            if (!address && missing < 5)",
        "            {",
        '                SGL_LOG_WARNING("OpenGL entry point {} is unavailable", entry.name);',
        "            }",
        "            if (!address)",
        "            {",
        "                ++missing;",
        "            }",
        "        }",
        "        if (config.profile == GlProfile::Compatibility)",
        "        {",
        "            for (const auto& entry : kCompatEntries)",
        "            {",
        "                store(entry, resolver(entry.name));",
        "            }",
        "        }",
        "        g_profile = config.profile;",
        "        if (glGetIntegerv)",
        "        {",
        "            i32 major = 0;",
        "            i32 minor = 0;",
        "            glGetIntegerv(0x821b, &major);",
        "            glGetIntegerv(0x821c, &minor);",
        "            g_version = {major, minor};",
        "        }",
        '        SGL_LOG_INFO("OpenGL loader: {} core entries, {} unavailable, version {}.{}, profile {}",',
        "                     kCoreEntries.size(), missing, g_version.major, g_version.minor,",
        '                     g_profile == GlProfile::Core ? "Core" : "Compatibility");',
        "        return missing == 0;",
        "    }",
        "",
        "    void Shutdown() noexcept",
        "    {",
        "        for (const auto& entry : kCoreEntries)",
        "        {",
        "            *static_cast<void**>(entry.target) = nullptr;",
        "        }",
        "        for (const auto& entry : kCompatEntries)",
        "        {",
        "            *static_cast<void**>(entry.target) = nullptr;",
        "        }",
        "        g_loaded.clear();",
        "        g_version = {0, 0};",
        "    }",
        "",
        "    bool IsLoaded(const char* name) noexcept",
        "    {",
        "        if (!name)",
        "        {",
        "            return false;",
        "        }",
        "        const auto it = g_loaded.find(name);",
        "        return it != g_loaded.end() && it->second;",
        "    }",
        "",
        "    GlVersion Version() noexcept",
        "    {",
        "        return g_version;",
        "    }",
        "",
        "    GlProfile Profile() noexcept",
        "    {",
        "        return g_profile;",
        "    }",
        "}",
        "",
    ]
    (source_dir / "GlFunctions.cpp").write_text("\n".join(source), encoding="utf-8")
    return len(core), len(compat)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--registry", type=Path, default=Path("/home/ingsto/.hermes/cache/scratch/gl.xml"))
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    core, compat = generate(
        args.registry,
        args.root / "lib/core/include/SGL",
        args.root / "lib/core/src",
    )
    print(f"generated {core} core and {compat} compatibility OpenGL 4.6 entry points")


if __name__ == "__main__":
    main()
