# VeroScript ドキュメント

[GitHub のソースコード](https://github.com/VanstySanic/VeroScript)

VeroScript は組み込み向けのスクリプト言語です。作業を順に学ぶにはチュートリアルを、構文、公開 API、設定、制限を調べるにはリファレンスを選んでください。

クロスプラットフォーム展開では Windows、Linux、macOS 向けのデスクトップ Runtime とコア SDK、ホスト言語 SDK・アダプター（C++、C Interop、Python、C#、デスクトップ Java、JavaScript、TypeScript、Lua、Rust、Visual Basic）、実験段階の Android/iOS ネイティブおよび多言語モバイル組み込み、ブラウザーと WebAssembly ホスト向けの WebAssembly SDK を提供します。対象の OS と CPU アーキテクチャに合うパッケージを選び、依存関係と利用できるバックエンドは各モジュールのガイドで確認してください。

## 読み始める

[チュートリアル](../../Tutorials/ja-JP/index.md) · [はじめに](../../../../VeroScript/Resources/Docs/User/ja-JP/introduction.md) · [言語の基本](../../../../VeroScript/Resources/Docs/User/ja-JP/language-basics/index.md) · [標準ライブラリ](../../../../VeroScript/Resources/Docs/User/ja-JP/standard-library/index.md) · [言語リファレンス](../../../../VeroScript/Resources/Docs/User/ja-JP/language-reference/index.md) · [サンプル](../../../../VeroScript/Resources/Docs/User/ja-JP/examples.md) · [ツールチェーン](toolchain/index.md)

サンプル一覧のプログラムは完全なスクリプトです。短い説明用コードには周囲の宣言が必要な場合があります。必要なコンポーネント、バージョン、対応対象は選択したモジュールのガイドで確認してください。

## モジュールリファレンス

| 分野 | リファレンス |
| --- | --- |
| 言語とツール | [VeroScript](../../../../VeroScript/Resources/Docs/User/ja-JP/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/ja-JP/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/ja-JP/index.md) |
| ホスト SDK | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/ja-JP/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/ja-JP/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/ja-JP/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/ja-JP/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/ja-JP/index.md) · [言語アダプター](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ja-JP/index.md) |
| 実行エンジン | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ja-JP/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/ja-JP/index.md) |
| パッケージとアプリケーション | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/ja-JP/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/ja-JP/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/ja-JP/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/ja-JP/index.md) |
| エディタ | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/ja-JP/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/ja-JP/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/ja-JP/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ja-JP/index.md) |
| 組み込みプラットフォーム | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/ja-JP/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ja-JP/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/ja-JP/index.md) |
| データとネットワーク | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/ja-JP/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/ja-JP/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/ja-JP/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/ja-JP/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/ja-JP/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/ja-JP/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/ja-JP/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/ja-JP/index.md) |
| マルチメディアと GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/ja-JP/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/ja-JP/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/ja-JP/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/ja-JP/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/ja-JP/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/ja-JP/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/ja-JP/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/ja-JP/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/ja-JP/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/ja-JP/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/ja-JP/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ja-JP/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/ja-JP/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/ja-JP/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/ja-JP/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/ja-JP/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/ja-JP/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/ja-JP/index.md) |

[第三者の告知と原本ライセンス](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[ユーザー文書](index.md)

言語: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
