# Modular library layout

`libSGL` is an aggregate `INTERFACE` target. The actual code lives in independent static libraries:

| Target | Sources | Public headers | Depends on |
|---|---|---|---|
| `sgl_core` | `lib/core/src` + one native backend | `lib/core/include` | platform libraries, GLM |
| `sgl_audio` | `lib/audio/src` + `third_party/audio/*.c` | `lib/audio/include` | `sgl_core`, threads, `m`, `dl` on Linux |
| `sgl_gfx` | `lib/gfx/src` + `third_party/stb/*.h` | `lib/gfx/include` | `sgl_core` |
| `libSGL` | none (interface) | — | `sgl_core`, `sgl_audio` |

Namespaced aliases are available: `SGL::core`, `SGL::audio`, `SGL::gfx`, `SGL::SGL`. The vendored codec C sources are compiled inside `sgl_audio`; there is no separate third-party library.

## Options

- `SGL_BUILD_CORE` (default ON)
- `SGL_BUILD_AUDIO` (default ON, requires core)
- `SGL_BUILD_GFX` (default ON, requires core)
- `SGL_BUILD_TESTS`, `SGL_BUILD_GL_TESTS`, `SGL_BUILD_EXAMPLES`

Core-only configuration:

```
cmake -S . -B build-coreonly -DSGL_BUILD_AUDIO=OFF
cmake --build build-coreonly
```

## Adding a module

1. Create `lib/<module>/include` and `lib/<module>/src`.
2. Call `add_sgl_module(<target> <folder>)` in the root `CMakeLists.txt`; it globs the sources, sets the include directory, C++23, strict warnings and a dependency on `sgl_core`.
3. Add extra platform sources as additional arguments, like the native backend for core.
4. Link the new target into `libSGL` with `target_link_libraries(libSGL INTERFACE <target>)`.

Tests and examples are automatically guarded by `if(TARGET sgl_audio)`, so a build without audio does not try to compile audio tests or examples.
