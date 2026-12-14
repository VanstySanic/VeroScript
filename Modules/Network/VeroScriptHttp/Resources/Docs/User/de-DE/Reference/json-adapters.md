# JSON-Adapter

Die optionale C++-Komposition erfordert `VeroScriptHttp` mit `COMPONENTS Json` und `VeroScript::HttpJson`; binden Sie `VeroScriptHttpJson.h` ein. Die Basis-SDKs für HTTP, Network und WebSocket erfordern kein Json, und diese Hilfsfunktionen sind keine zusätzlichen Skriptmethoden.

`TrySetJsonBody` kodiert vollständig, bevor Body und `Content-Type` atomar ersetzt werden; bei Erfolg werden alte Upload-/Factory-/Multipart-/Framing-Einstellungen entfernt, bei Fehlschlag bleibt die Anfrage unverändert. `TryParseJsonBody` erfordert eine vollständige gepufferte Antwort, standardmäßig `application/json` oder `+json` (Groß-/Kleinschreibung und Parameter erlaubt), unabhängig vom HTTP-Status. `FJsonBodyError.Http` kennzeichnet Body-/Medientyp-Einschränkungen, `.Json` den JSON-Fehler. Bewahren Sie Ausgabe, Status, Kopf und Body im Fehlerfall auf; ein früher Stream-Kopf ist kein gepufferter Body. `TryParseJsonEvent` parst ausschließlich SSE-Daten und belässt Typ und ID im Ereignis. JSON-Genauigkeit, Unicode, Duplikatrichtlinien, Limits und Arbeitsprüfungen bleiben aktiv.

## Beispiele

```cmake
find_package(VeroScriptHttp 0.8.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::HttpJson)
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
