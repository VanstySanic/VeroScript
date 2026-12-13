# Diagnosen und Lokalisierung

Network, Http und WebSocket besitzen `network.json`, `http.json` und `websocket.json` unter `Resources/Localization/<locale>`. `FError::Id()` ist stabil und allokationsfrei, bei Erfolg leer und `network.unknown` bei einem unbekannten Enum-Wert. Protokolltransporte teilen diese Fehlerdomäne. `operation.message_id`/`error_code`/`error` legen ID, Code und Rohdetail offen; ausstehende Arbeit kann ebenfalls eine leere ID haben, prüfen Sie daher weiterhin Zustand und Erfolg. Diagnosen für Streams, SSE, Multipart, Versuche/History und Wiederverbindungen folgen derselben Regel.

Argument 0 ist das Rohdetail. Kategorien werden übersetzt, Backend-Details bleiben im Original; verzweigen Sie niemals auf Basis übersetzter oder Betriebssystem-Nachrichten. Synchrone Binding-Fehler nutzen `network.binding`/`http.binding`/`websocket.binding` über `FScriptError.MessageId`/`MessageArgs`. Bestehende Fehler und der erste Fehlschlag überleben einen Allokationsfehler bei Anzeigemetadaten. Unabhängige native SDKs haben keine Abhängigkeit von Core oder globalem Sprachzustand.

Binden Sie `share/VeroScript<Module>/Resources/Localization` jedes installierten Moduls in den Host-Ressourcen-Resolver ein. Http und WebSocket benötigen zusätzlich die `network.json` ihrer Network-Abhängigkeit; sie duplizieren diese nicht. Ein kombinierter Host kann diese Modulverzeichnisse getrennt einbinden oder eine zusammengeführte Katalogwurzel ausrollen, die alle erforderlichen Komponentendateien bewahrt.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
