# VeroScriptWebViewBackend

Native platform WebView provider for `VeroScript::WebView` (package `vs-webview-backend`).

- Windows: Edge WebView2 (`webview2`, Win32 STA HWND host, configure with `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>`)
- macOS: `WKWebView` (`wkwebview`, Cocoa main-thread `NSView` host)
- Linux: `WebKitGTK` (`webkitgtk`, GTK3 `webkit2gtk-4.1` container host)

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

[MIT license](../../../../LICENSE) · [Third-party notices](../../../../Resources/Licenses/README.md) · [WebView2 notice](Resources/Licenses/NOTICE.WebView2.txt) · [WebKitGTK notice](Resources/Licenses/NOTICE.WebKitGTK.txt)
