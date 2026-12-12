# VeroScriptGuiCEF

Independent GUI CEF off-screen browser extension module (`vs-gui-cef`).

- Depends on `VeroScript::Gui`, `VeroScript::CEF`, and `VeroScript::Graphics`.
- Exports `veroscript_gui_extension_query` (`PackageName = "vs-gui-cef"`) for dynamic loading via `FGuiExtensionRegistry`.
- Delivers BGRA8 off-screen paint frames into `FExternalTextureSurface` + clipped `FPaintContext::DrawTexture` with `RequestFrame()` wakeup, DPI/bounds sync, input/focus forwarding, hide/show, and multi-instance close isolation.

## Documentation

[Documentation index](Resources/Docs/README.md)

| Language | User | Developer |
| --- | --- | --- |
| en-US | [User guide](Resources/Docs/User/en-US/index.md) | [Developer guide](Resources/Docs/Developer/en-US/index.md) |
| fr-FR | [Guide utilisateur](Resources/Docs/User/fr-FR/index.md) | [Guide de développement](Resources/Docs/Developer/fr-FR/index.md) |
| ja-JP | [ユーザーガイド](Resources/Docs/User/ja-JP/index.md) | [開発者ガイド](Resources/Docs/Developer/ja-JP/index.md) |
| ko-KR | [사용자 안내](Resources/Docs/User/ko-KR/index.md) | [개발자 안내](Resources/Docs/Developer/ko-KR/index.md) |
| zh-CN | [用户文档](Resources/Docs/User/zh-CN/index.md) | [开发文档](Resources/Docs/Developer/zh-CN/index.md) |
| zh-TW | [使用者文件](Resources/Docs/User/zh-TW/index.md) | [開發文件](Resources/Docs/Developer/zh-TW/index.md) |

## License

[MIT license](../../../LICENSE) · [Third-party notices](../../../Resources/Licenses/README.md)
