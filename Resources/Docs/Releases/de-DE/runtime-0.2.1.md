# Runtime 0.2.1

- Unter Windows erkennt die CLI unterstützte Dateiendungen auf UTF-8-Pfaden nun auch dann, wenn der Dateiname Zeichen außerhalb der System-Codepage enthält.
- Der Debug-Adapter unterstützt vorbereiteten Start und vorbereitetes Programm-Anhängen, wenn der Host die entsprechende Fähigkeit meldet. Ein kompatibler Host kann Coroutine-Aktivität melden und dabei die Debug-Verbindung über Aussetzungen hinweg offen halten. Siehe [Debugging vorbereiteter Hosts](../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md#prepared-host-debugging).
- Der Sprachserver erkennt Coroutine-Syntax in den entsprechenden Kontexten. Meldet ein LSP-Umbenennen ein isoliertes Wagenrücklaufzeichen, konvertieren Sie die betroffenen Dokumente zu LF oder CRLF und versuchen Sie es erneut. Siehe [Zeilenumbrüche beim Umbenennen](../../../../VeroScriptTooling/Resources/Docs/User/de-DE/lsp.md#rename-line-endings).

Für ein Upgrade installieren oder entpacken Sie die [passende Runtime](../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) einschließlich ihrer Standardbibliothek und des Verzeichnisses `Vm/`. Prüfen Sie die ausgewählte Programmdatei mit `veroscript --version`. Erstellen Sie älteren Bytecode und ältere Anwendungen vor der Bereitstellung neu. Selbst eine quellbasierte `.vsapp` deklariert die exakte Core-Version in ihrem Anwendungsmanifest. Siehe [Anwendungscontainer](../../../../VeroScriptApplication/Resources/Docs/User/de-DE/index.md) und die [CLI-Referenz](../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md).

---

[Versionshinweise](index.md) · [Leitfaden zu Core 0.2.1](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · **Deutsch** · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
