# VeroScriptGui

Typed GUI trees, markup/styles, controls and host/script integration. Layout, rendering and resource services are supplied through explicit backend contracts.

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

## C++ host configuration

Set the markup import policy through FGuiCompilationConfiguration on the engine or GUI tool options. Full is the default. BasicForSimplePages imports Runtime and Controls for literal built-in pages and uses the full framework for other markup. With None, provide the required declarations through your imports. The policy participates in compile identity.

On a reusable render target, enable idle reuse with FContext::SetIdleFrameReuseEnabled. After handling input, call Update when NeedsUpdate is true, then call Render when NeedsFrame is true. FApplication applies these checks once its context is opted in. Use RequestFrame when the target or an external resource changes. Use Post when an asynchronous completion must mutate the tree on its owner thread.

## License

[MIT license](../../../LICENSE) · [Third-party notices](../../../Resources/Licenses/README.md)
