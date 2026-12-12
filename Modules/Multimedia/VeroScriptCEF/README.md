# VeroScriptCEF

Independent off-screen Chromium Embedded Framework (CEF) browser service SDK (`VeroScript::CEF`, package `vs-cef`).

- Service ID: `cef`
- Contract ID: `veroscript.cef`
- Contract Version: `0.1.0`

Provides `FBrowserService` process lifecycle, external message loop pump (`DoMessageLoopWork` + `OnScheduleMessagePumpWork` idle scheduling), `VeroScriptCefHelper` subprocess executable, off-screen BGRA8 software render handler with owned pixel buffers and dirty rects, bidirectional JS <-> C++ messaging, input forwarding, DPI/resize, and clean teardown/diagnostics.
- Configure with `-DVEROSCRIPT_CEF_ROOT=<path>` to link against an isolated CEF binary distribution.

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

[MIT license](../../../LICENSE) · [Third-party notices](../../../Resources/Licenses/README.md) · [CEF notice](Resources/Licenses/NOTICE.txt)
