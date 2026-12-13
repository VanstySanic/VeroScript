# C#-Pakete, Reflexion und Lokalisierung

## Paketbesitz und Vertrauen

Siehe [Interop-SDK — Pakete und Hot Reload](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#package-container-format).

`VeroScriptPackage` parst ein Anwendungs- oder Bibliothekspaket und stellt dessen Typ, Namen, Version, Metadaten und kanonische signierte Bytes bereit. `GetMetadata()` gibt eigene Metadatendatensätze zurück, `HasCompiledModule` meldet, ob das geparste Paket sein kompiliertes Modul noch übertragen kann, und `GetCanonicalSignedBytes()` gibt die von einer Herausgebersignatur abgedeckten Bytes zurück. Das Parsen validiert das Containerformat, nicht die Authentizität des Herausgebers:

```CSharp
using var package = VeroScriptPackage.Read(packageBytes);
Console.WriteLine(package.Name);
Console.WriteLine(package.GetCanonicalSignedBytes().Length);

var loaded = session.LoadPackage(package);
```

Ein erfolgreiches `LoadPackage` oder `ReloadPackage` überträgt das kompilierte Modul in die Sitzung. Paketmetadaten und kanonische Bytes bleiben lesbar, dieselbe Paketinstanz kann ihr kompiliertes Modul jedoch kein zweites Mal übertragen. Parsen Sie die ursprünglichen Bytes erneut, wenn eine weitere Übertragung erforderlich ist. Prüfen Sie die Herausgebersignatur über `GetCanonicalSignedBytes()`, bevor Sie ein nicht vertrauenswürdiges Paket laden.

`BuildPackageFile` gibt Paketbytes und ein `VeroScriptRunResult` zurück. Paketoptionen steuern Anwendungs-/Bibliothekstyp, Name, Version, Metadaten sowie das Entfernen von Debug-Informationen.

## Reflexions- und Bindungs-JSON

`ExportReflectionJson()` gibt Metadaten für geladene Skriptmodule zurück. `ExportBindingsJson()` gibt registrierte Host-Bindungsmetadaten zurück. Diese JSON-Dokumente sind für Werkzeuge und Inspektion gedacht; sie ersetzen nicht die typisierte verwaltete Registrierungs-API.

Reflexionsdaten können Informationen zu Modulen, Typen, Feldern, Methoden, Funktionen, globalen Variablen, Enums und Annotationen enthalten. Bindungsdeskriptoren verwenden rekursive Typargumente; leiten Sie Schlüssel-/Werttypen eines Containers nicht aus einem veralteten Anzeigenamen ab.

## Lokalisierung

`VeroScriptRuntime.CurrentLanguage` wählt die prozessweite Diagnosesprache aus. Verwenden Sie `GetAvailableLanguagesJson()`, um eine Sprachauswahl zu befüllen, und laden oder führen Sie Kataloge über `VeroScriptRuntime.LoadCatalogDirectory` oder `VeroScriptRuntime.MergeCatalogDirectory` zusammen. Ersteres ersetzt das Katalogstammverzeichnis; letzteres führt Anwendungskataloge zusammen und kann optional bestehende Einträge überschreiben. Laufzeitdiagnosen behalten stabile Nachrichten-IDs und Platzhalterargumente bei; `FormatDiagnostic` nutzt den ausgewählten Katalog zur Erzeugung von Anzeigetext.

```CSharp
using System.Text.Json;

foreach (var language in JsonSerializer.Deserialize<string[]>(
	VeroScriptRuntime.GetAvailableLanguagesJson()) ?? [])
	Console.WriteLine(language);
VeroScriptRuntime.CurrentLanguage = "fr-FR";
```

Das Ändern der Sprache ist in der nativen Laufzeit thread-sicher, aber ein Host sollte festlegen, wann ein prozessweiter Sprachwechsel zulässig ist, damit nebenläufige UI-Arbeit keine Sprachen mischt. SDK-Argument- oder Lebensdauerprüfungen können englische Ausnahmen auslösen; die Sprachauswahl gilt für Laufzeitdiagnosen.

## Fähigkeiten und Kompatibilität

Prüfen Sie `VeroScriptRuntime.Capabilities`, bevor Sie optionale Pakete, Hot Reload, Bindungen, Reflexion, Abfangen (Interception), Mutations-Callbacks, Containeraufzählung, beibehaltene Callables, generische Host-Typen, Serialisierung, Ausführungssteuerung oder JIT-Diagnosen verwenden. Die Ausführungssteuerung deckt kooperative Instruktions-/Zeitlimits, Abbruch sowie die Fähigkeitsrichtlinie der Standardbibliothek ab. `VeroScriptRuntime.AbiVersion` muss exakt mit der Adapter-ABI `0x00000102` (0.1.2) übereinstimmen. Stellen Sie das verwaltete Paket, die native Interop-Bibliothek und die Laufzeitkataloge aus zueinander passenden Releases bereit.

Siehe [C#-Werte und Besitzmodell — Entliehene Werte und Callables](values.md#managed-call-lifetime).

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/packages.md) · [de-DE](packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
