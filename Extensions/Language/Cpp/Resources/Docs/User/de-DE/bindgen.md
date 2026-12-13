# C++ BindGen

`VeroScriptCppBindGen` wandelt die unterstützte Teilmenge von C++-Deklarationen in einen VeroScript Binding Catalog um. Der Katalog besteht aus Metadaten für Compiler und Werkzeuge. Er ist keine Laufzeitimplementierung, und generierte Callback-Stubs sind sichere Katalog-Stubs statt nativer Aufruf-Thunks; der Host-Adapter registriert weiterhin die tatsächlichen C++-Funktionen.

## Eingaben und Ausgaben

Der Generator stellt `GenerateBindings` für einen AST sowie `GenerateBindingsFromSource`, `GenerateBindingsFromFile` und `GenerateBindingsFromFiles` für Quellcode-Eingaben bereit. `GenerateBindingProject` führt mehrere Dateien zusammen und gibt Folgendes zurück:

- ein maßgebliches `CatalogJson`;
- optionale `ApiReferences` pro Eingabe für menschenlesbare Dokumentation;
- ein deterministisches `ManifestJson`;
- Diagnosen sowie ein `Succeeded()`-Ergebnis.

`FBindGenOptions::bEmitApiReference` steuert die optionale API-Referenz. Katalog, Referenzen und Manifest werden als eine einzige Transaktion übernommen. Kollidierende Eingabe-Basisnamen erhalten deterministische Pfad-Hashes, sodass die Ausgabe nicht von der Scan-Reihenfolge abhängt.

`FBindGenProjectLayout` benennt den zusammengeführten Katalog, das Verzeichnis für API-Referenzen und das Projektmanifest. Behandeln Sie den zusammengeführten Katalog als maßgebliche Eingabe für Compiler und IDE; Referenzen pro Eingabe sind Dokumentationsansichten und ersetzen nicht den zusammengeführten Deklarationssatz.

Das Projektmanifest verwendet diese stabilen Felder:

```json
{
	"version": 1,
	"kind": "veroscript.cpp-binding-project",
	"catalogRole": "merged",
	"catalog": "bindings.json",
	"inputs": ["Include/Types.hpp"],
	"apiReferences": [
		{
			"input": "Include/Types.hpp",
			"path": "api/Types.vs.txt"
		}
	]
}
```

Der zusammengeführte Katalog wird einmalig ausgegeben. API-Referenzen sind optionale menschenlesbare Ansichten; ihre `input`- und `path`-Einträge beschreiben die generierte Zuordnung.

## Verwendung über die Befehlszeile

```powershell
VeroScriptCppBindGen Resources/Examples/BindingInput.hpp Resources/Examples/BindingExtras.hpp `
  --catalog build/BindingInput.bindings.json `
  --api-reference build/BindingInput.vs.txt
```

Für einen Katalog auf Projektebene und eine Referenzdatei pro Eingabe:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

Der zusammengeführte Katalog ist die maßgebliche Compiler-Eingabe. API-Referenzdateien sind für Menschen und Dokumentation bestimmt; kompilieren Sie sie nicht als Implementierung.

Die CLI-Optionen sind `--catalog <output.json>` (erforderlich), `--api-reference <output.vs.txt>` für eine einzelne Referenz, `--api-reference-dir <directory>` für eine Referenz pro Eingabe, `--manifest <output.json>` für das Projektmanifest, `--version` und `--help`. `--api-reference` und `--api-reference-dir` schließen sich gegenseitig aus.

## Bewahrte und abgelehnte Deklarationen

BindGen bewahrt qualifizierte Namen, Enum-Identität und zugrunde liegende Typen, Member-Arten, Konstruktoren, Operatoren, `const`-Methoden, `ref`/`const ref`-Parameter, gewöhnliche Typaliase sowie Typ-Parameter-Alias-Templates. Alias-Standardwerte werden abgelehnt, da sie im Katalogschema nicht darstellbar sind. Es akzeptiert Ganzzahl- und portable Einzelzeichen-Enum-Ausdrücke mit Gruppierung, früheren Enumeratoren, unären Operatoren, Arithmetik, Shifts, Bitoperationen, booleschen, logischen, Vergleichs- und Gleichheitsoperationen mit geprüfter Bereichsvalidierung.

C++-Attribute an Typen, Enums, Enumeratoren, Feldern, Funktionen und Parametern werden in strukturierte Annotationen übertragen. Unqualifizierte Attribute sowie die reservierten Namespaces `veroscript::`/`vero::` werden akzeptiert; fremde Hersteller-Namespaces müssen zugeordnet werden oder werden abgelehnt. Wertlose Attribute bleiben Flag-Argumente, und benannte Attributwerte bleiben im Katalog verlustfrei erhalten.

Abgelehnt werden rohe Zeiger, Rückgabereferenzen, Host-zu-Host-Vererbung, gelöschte Member, veränderbare statische Felder, Überladungen benannter Methoden, überladene freie Funktionen, Standardargumente, freie globale Variablen, Referenzfelder, freie Funktionen mit interner Bindung sowie Enum-Werte außerhalb des deklarierten zugrunde liegenden Wertebereichs. Der Katalog enthält ausschließlich Metadaten; der Host-Adapter muss weiterhin die tatsächlichen nativen Implementierungen registrieren.

Siehe [Host-Bindungen](bindings.md) für die vollständige Katalog-Feldreferenz und die Grenze der Laufzeitregistrierung.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/bindgen.md) · [de-DE](bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
