# Gfx module: Color, Image and ImageIO

`lib/gfx` contains the in-memory image layer from the original SGL project, now in namespace `SGL`. It builds as the static library `sgl_gfx` (alias `SGL::gfx`) and depends on `sgl_core`.

## Public API

| Type / function | Purpose |
|---|---|
| `Color`, `FromHsv`, `FromHsl`, `FromHwb`, `FromCmyk`, `FromHex`, `FromGray`, `FromPackedRgba`, `FromLinear` | Color construction from common color spaces. |
| `ToHsv`, `ToHsl`, `ToHwb`, `ToCmyk`, `ToHex`, `ToPackedRgba`, `ToLinear` | Color conversion. |
| `Luminance`, `PerceivedLuminance`, `Mix`, `Lighten`, `Darken`, `Saturate`, `Desaturate`, `RotateHue`, `Invert`, `ToGrayscale`, `Premultiply`, `Unpremultiply` | Color operations. |
| `ImageFormat`, `ChannelCount`, `HasAlpha`, `Interpolation`, `ImageFileFormat`, `FileFormatFromPath` | Format descriptors. |
| `Image` | RAII pixel buffer (`std::vector<u8>`), deep copy, no GL objects. |
| `Image::fill`, `getPixel`, `setChannel`, `flipped*`, `rotated*`, `scaled*`, `cropped`, `converted` | Pixel access and transforms. |
| `GenImageGradientHorizontal/Vertical/Radial`, `GenImageWhiteNoise`, `GenImagePerlinNoise`, `GenImageCellular` | Procedural image generation. |
| `ImageIO::Load`, `LoadFromMemory`, `Save`, `Encode`, `SaveToMemory` | Throwing file/memory IO (PNG, JPEG, BMP, TGA). |
| `ImageIO::TryLoad`, `TryLoadFromMemory`, `TrySave`, `TryEncode`, `TrySaveToMemory` | `std::expected`-based IO without exceptions. |

## OpenGL resources

| Type | Purpose |
|---|---|
| `Shader` | Compiles vertex/fragment/etc. stages from a file or source string, resolves `#include`, links a program and caches uniform locations. |
| `Texture2d`, `CubeMap` | DSA-based 2D/cube textures created from `Image` or raw memory; filtering, wrap modes, mipmaps and bindless handles. |
| `Framebuffer` | Color/depth/stencil attachments, MSAA, MRT, `readPixels`, blit and resolve. |
| `Rectangle` | Axis-aligned rectangle helpers, rotated containment/overlap, intersections and unions. |
| `GpuTimer` | `GL_TIMESTAMP` query ring with delayed, non-blocking `resolve()`. |
| `Noise`, `NoiseConfig` | Compute-shader Perlin/Simplex noise (1D/2D/3D) with fBm, ridged and tileable variants, exported as `Image`. |

`SGL/Gl.hpp` defines the classic `GLuint`/`GLint` spellings for the generated `gl::` bindings. `GlProcAddress.hpp` resolves optional extension procedures per platform.

## Build

`sgl_gfx` compiles `lib/gfx/src/*.cpp` and uses the vendored `third_party/stb/stb_image.h` and `stb_image_write.h` as a private system include directory. Option `SGL_BUILD_GFX` defaults to ON and requires `SGL_BUILD_CORE`.

Example: `./build-final/examples/sgl_gfx_image` creates a horizontal gradient, writes a PNG and reloads it.

## Tests

`tests/test_image.cpp` covers creation/access, flip/rotate/scale/convert, PNG encode/reload, file IO, non-throwing `Try*` variants and all procedural generators: 77 assertions in 12 cases. `tests/test_geometry.cpp` adds 15 `Rectangle` assertions. `tests/test_gfx_gl.cpp` compiles a shader, uploads a texture, exercises framebuffer readback, starts a GPU timer and generates a noise texture with a real OpenGL context: 24 assertions in 5 device cases.
