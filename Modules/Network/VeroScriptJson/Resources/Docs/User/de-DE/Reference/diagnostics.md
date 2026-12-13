# Diagnosen und Lokalisierung

Verwenden Sie `FError::Code`/`Id()` und im Skript `error.message_id()` für Programmlogik; roher Nachrichtentext ist kein stabiles Protokoll. Lokalisierte Diagnosen werden in `Resources/Localization/<locale>/json.json` bereitgestellt. Kategorien, Pfaddarstellung und Binding-Fehler werden übersetzt; Backend- und Benutzerkonverter-Details bleiben in ihrer ursprünglichen Form.

`FScriptError.MessageId`/`MessageArgs` können vom Host-Diagnosedienst gerendert werden. Gewöhnliche JSON-Fehler nehmen zwei Argumente entgegen: Rohdetail und Instanz-JSON-Pointer (an der Wurzel leer). `json.mapping.declaration` nimmt ein Detailargument entgegen. Fehlende Kataloge oder Sprachen fallen auf maßgebliches Englisch zurück, ohne Kategorie oder Pfad zu ändern. Schlägt die Allokation von Anzeigemetadaten fehl, bleibt der ursprüngliche Fehler erhalten.

Nicht-werfendes `VS::Json::error` stellt `message_id`, `message` und `instance_pointer` mit denselben Argumentregeln bereit. Das unabhängige C++-SDK linkt weder Core noch besitzt es globalen Sprachzustand. Binden Sie das installierte Verzeichnis `share/VeroScriptJson/Resources/Localization` in den Host-Ressourcen-Resolver ein; bewahren Sie `json.json`, wenn Sie es mit Katalogen anderer Module kombinieren.

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
