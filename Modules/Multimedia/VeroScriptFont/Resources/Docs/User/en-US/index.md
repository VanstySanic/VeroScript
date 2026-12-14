# Font

## Use the service

`Font::IService` owns loaded font bytes through its faces; `IFace` provides metadata, metrics, shaping and rasterization. Shaped positions use signed 26.6 pixel units and clusters retain original UTF-8 byte offsets. `FShapeOptions` defaults to 16 pixels, automatic direction, kerning enabled and the whole byte range. Bitmaps contain A8 coverage or premultiplied sRGB RGBA8, which differs from Image output. Contract: `font` / `veroscript.font` / `0.1.2`.

Pass an explicit ITextLayoutService as the first argument to FTextLayout::Create(service, text, direction, error). Font owns the generic service/analysis interfaces; the separate FontBackend supplies CreateTextLayoutService() using SheenBidi 3.0.0 / Unicode 17.0.0. Its service contract is text-layout / veroscript.text-layout / 0.1.0. Preserve the service instance in layout cache identity; backend ID alone is insufficient.

`FTextLayout::Create(service, text, direction, error)` analyzes immutable logical text through the explicitly selected layout service. `GetVisualRuns` applies line-specific bidi ordering; a line must stay in one paragraph and begin/end at UTF-8 boundaries. `ShapeLine` retains surrounding context and returns visual clusters and caret stops. The caller still selects line breaks and owns atlases/GPU resources. `ShapeWithFallback` retains selected faces. The default Lato Latin font is registered as `Vero Sans`; additional scripts require suitable supplied fonts. Registered scripts use `VS::Font::Service::Create("font-backend").LoadDefault()`; script positions are pixels.

## SDK and integration

```cmake
find_package(VeroScriptFont 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Font)
```

The native SDK is usable without Core. Script bindings and native providers are optional and must match the actual Core build, public ABI and toolchain; a matching product version alone is insufficient. Install the native dependencies as well as any requested Bindings components.

- [Image](../../../../../VeroScriptImage/Resources/Docs/User/en-US/index.md) · [Font](index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

ShapeLine applies letter spacing once at the last glyph of each visible cluster; returned glyph metrics keep their original advances. A caret X is a logical pen endpoint, not a visual bounding-box edge. Negative spacing can place that endpoint inside a cluster’s visual envelope.

<a id="font-layout-boundaries"></a>

Automatic paragraph direction uses its first strong character; explicit left-to-right/right-to-left fixes the base direction. Line visual runs follow UAX #9 L1/L2 after wrapping. `FTextLine` exposes visual-order glyphs, logical byte-cluster ranges and caret stops; a direction boundary can have two caret positions selected by affinity. Invisible format-only clusters retain logical caret endpoints without glyphs or spacing. Keep clipboard text and offsets logical. While `VeroScriptFontGrapheme.h` provides O(1) UAX #29 grapheme boundary queries (`FONT-01`), precise ligature-internal carets, wrapping and alignment remain host responsibilities.

## Local O(1) grapheme boundaries & Unicode 17.0.0 notices (0.6.1)

- **O(1) local UAX #29 grapheme queries (`FONT-01`)**: `VeroScriptFontGrapheme.h` exposes `kGraphemeUnicodeVersion` (`"17.0.0"`), `FindGraphemeBoundaries`, `IsGraphemeBoundary`, `NextGraphemeBoundary`, `PrevGraphemeBoundary`, and `SnapToGraphemeBoundary` using local backward/forward context windows so single cursor/edit queries stay O(1) on large texts (up to 1 MiB). For repeated queries against a fixed UTF-8 snapshot, `FGraphemeBoundaryIndex` precomputes boundaries for O(log N) lookups.
- **Unicode 17.0.0 copyright & license notices (`REL-02`)**: Source archives and binary Font SDK archives containing the generated Unicode 17.0.0 grapheme tables include the full Unicode copyright and license notice.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
