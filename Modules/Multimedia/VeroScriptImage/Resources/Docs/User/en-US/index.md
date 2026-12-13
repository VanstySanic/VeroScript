# Image

## Use the service

`Image::IService::Decode` produces tightly packed straight-alpha sRGB RGBA8; failed decoding preserves the previous result. `Image::Validate` checks dimensions and buffer size. `FDecodeOptions` defaults to 16,384 per dimension, 16,777,216 pixels and 64 MiB of source bytes. The caller owns resource lookup, caching and GPU upload. Contract: `image` / `veroscript.image` / `0.1.0`.

A provider such as `stb` supplies the decoder. With Image Bindings registered, use `VS::Image::Service::Create("stb").Load("image.png")` or `Decode(bytes)`. Script sizes and indices are `int64`; the script adapter applies the default limits, including before copying an oversized source string. An injected reader resolves resources; without one, file paths use the process working directory.

## SDK and integration

```cmake
find_package(VeroScriptImage 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Image)
```

The native SDK is usable without Core. Script bindings and native providers are optional and must match the actual Core build, public ABI and toolchain; a matching product version alone is insufficient. Install the native dependencies as well as any requested Bindings components.

- [Image](index.md) · [Font](../../../../../VeroScriptFont/Resources/Docs/User/en-US/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Static SVG host decoding & bounded animated images (0.6.1)

- **Host static SVG RGBA8 decoding (`IMG-01`)**: Hosts may supply a custom `FImageDecoder` callback (used by GUI/RmlUi `DecodeImage` paths) to rasterize static SVG assets into straight-alpha sRGB RGBA8 within `FDecodeOptions` limits; returning `false` with an empty error delegates unrecognized formats to the default `IService` decoder.
- **Bounded multi-frame animated decoding (`IMG-02`)**: `IService::DecodeAnimated` decodes animated images into `FDecodedAnimatedImage` (`Width`, `Height`, `LoopCount`, `bAnimated`, `Frames` with RGBA8 + `DelayMilliseconds`), validated by `Image::ValidateAnimated` against `FAnimatedDecodeOptions` (`FrameOptions`, `MaxFrames = 1024`, `MaxTotalBytes = 128 MiB`). Failure preserves the output parameter; GUI plays decoded frames via `Gui::FAnimatedImagePlayer`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
