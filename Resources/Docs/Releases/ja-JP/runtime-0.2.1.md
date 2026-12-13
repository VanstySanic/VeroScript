# Runtime 0.2.1

- Windows では、ファイル名にシステムコードページ外の文字が含まれていても、CLI は UTF-8 パスの対応する拡張子を認識します。
- ホストが対応機能を通知する場合、デバッグアダプターで準備済み起動と準備済みプログラムへのアタッチを利用できます。対応ホストは中断中もデバッグ接続を維持しながら、コルーチンの状態変化を通知できます。[ホストが準備したプログラムのデバッグ](../../../../VeroScriptTooling/Resources/Docs/User/ja-JP/debugging.md#prepared-host-debugging)を参照してください。
- 言語サーバーは使用可能な位置でコルーチン構文を認識します。LSP の名前変更で単独の CR が報告された場合は、対象文書を LF または CRLF に変換して再試行してください。[名前変更と改行コード](../../../../VeroScriptTooling/Resources/Docs/User/ja-JP/lsp.md#rename-line-endings)を参照してください。

更新時は標準ライブラリと `Vm/` ディレクトリを含め、[対応する Runtime](../../../../VeroScriptInstaller/Resources/Docs/User/ja-JP/index.md) をインストールまたは展開してください。`veroscript --version` で使用する実行ファイルを確認し、古いバイトコードとアプリケーションを再構築してから配布します。ソース形式の `.vsapp` でも、マニフェストで Core のバージョンを厳密に指定します。[アプリケーションコンテナー](../../../../VeroScriptApplication/Resources/Docs/User/ja-JP/index.md)と [CLI リファレンス](../../../../VeroScriptCli/Resources/Docs/User/ja-JP/index.md)を参照してください。

---

[リリースノート](index.md) · [Core 0.2.1 リリースガイド](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · **日本語** · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
