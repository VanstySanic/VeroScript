# 19: Ein Skript in einer mobilen Anwendung ausführen

Verwenden Sie ein passendes mobilefähiges SDK in einer Android-/iOS-Anwendung. Die Anwendung muss bereits das Ziel-CPython hosten oder .NET 10 MAUI verwenden; Desktop-Pakete enthalten keine mobilen nativen Binärdateien. Diese Integrationen sind experimentell.

[Python](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/mobile.md) · [CSharp](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/mobile.md)

1. Folgen Sie dem Leitfaden der gewählten Bindung, um native Bibliotheken bereitzustellen sowie Standardbibliotheks- und Lokalisierungsressourcen zu installieren. Schließen Sie die Ressourceninstallation ab, bevor Sie eine Session erstellen.

2. Laden Sie auf einem Worker-Thread die Kataloge, wählen Sie die Sprache, erstellen und konfigurieren Sie eine VM-Session, laden Sie `import "core.vs"; void main() { print(42); }`, prüfen Sie sowohl Lade- als auch Ausführungsergebnis, erfassen Sie den Print-Callback und schließen Sie die Session. Geben Sie die erfasste `42` an den UI-Thread zurück.

3. Wiederholen Sie den Vorgang mit `void main() { int x = ; }` und einer nicht-englischen Sprache. Zeigen Sie die Diagnosen an und bestätigen Sie, dass die Benutzeroberfläche reaktionsfähig bleibt. Stellen Sie das gültige Skript wieder her, setzen Sie Ausführungsgrenzen durch und validieren Sie die endgültige signierte Anwendung auf jedem unterstützten Ziel.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/19-mobile-embedding.md) · [de-DE](19-mobile-embedding.md) · [es-ES](../../es-ES/toolchain/19-mobile-embedding.md) · [fr-FR](../../fr-FR/toolchain/19-mobile-embedding.md) · [it-IT](../../it-IT/toolchain/19-mobile-embedding.md) · [ja-JP](../../ja-JP/toolchain/19-mobile-embedding.md) · [ko-KR](../../ko-KR/toolchain/19-mobile-embedding.md) · [pt-BR](../../pt-BR/toolchain/19-mobile-embedding.md) · [ru-RU](../../ru-RU/toolchain/19-mobile-embedding.md) · [zh-CN](../../zh-CN/toolchain/19-mobile-embedding.md) · [zh-TW](../../zh-TW/toolchain/19-mobile-embedding.md)
