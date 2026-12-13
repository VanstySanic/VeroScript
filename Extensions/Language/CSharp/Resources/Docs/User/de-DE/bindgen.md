# C# BindGen

`VeroScriptCSharpBindGen` konsumiert das semantische C#-Frontend-Modell und gibt Binding-Catalog-v1-Metadaten aus. Optionale Ausgaben sind reflexionsfreie Live-Registrierung für `VeroScriptCSharp`, eine API-Referenz und eine AOT-Brücke für generierte C#-Programme.

## Ausgaben auswählen

Die CLI erfordert `--catalog`. `--registration`, `--aot-bridge`, `--api-reference` und `--api-reference-dir` wählen zusätzliche Ausgaben aus; lassen Sie die Registrierungs- und Brückenoptionen weg, wenn nur Metadaten erzeugt werden sollen. Ein Katalog beschreibt den Bindungsvertrag und installiert keine ausführbaren Callbacks. Kompilieren Sie die Live-Registrierung mit `VeroScript.CSharp`. Kompilieren Sie die AOT-Brücke zusammen mit den ursprünglichen verwalteten Deklarationen und dem generierten C#-Programm; dieser Pfad nutzt direkte Aufrufe ohne Reflexion oder `VeroScriptInterop`.

Die Bibliothek hat andere Standardwerte: `CSharpBindGenOptions.EmitRegistrationSource` und `EmitApiReference` sind `true`, während `EmitAotBridgeSource` `false` ist. Um Metadaten ohne einen der beiden ausführbaren Adapter zu generieren, setzen Sie explizit sowohl `EmitRegistrationSource=false` als auch `EmitAotBridgeSource=false`. Eine Einschränkung eines optionalen Adapters macht die zugehörigen Katalogmetadaten nicht automatisch unzulässig.

## Gemeinsame Eingaberegeln

Öffentliche Klassen, Structs, Enums und öffentliche Member werden standardmäßig berücksichtigt. `--require-attribute` wählt Typen aus, die mit `[VeroScriptBinding]` markiert sind; `[VeroScriptIgnore]` schließt Deklarationen aus. Generische Host-Typen oder -Member, `async`, Zeiger, Nullable- oder Delegate-Typen, optionale oder `params`-Parameter, Operatoren, Referenzrückgaben, Referenzfelder, Indexer, `required`-Member und nicht darstellbare Überladungen werden abgelehnt. Konstruktoren abstrakter Klassen werden weggelassen. Zusätzliche ausgabespezifische Einschränkungen sind unten beschrieben.

### Container-Schlüssel

Map- und Ordered-Map-Schlüssel sowie Set-Elemente dürfen `sbyte`, `int`, `uint`, `long`, `ulong`, `string` oder ein deklariertes Enum sein. `sbyte` wird auf VeroScripts vorzeichenbehafteten 8-Bit-Typ `char` abgebildet; andere Schlüsselformen schlagen fehl, bevor ein Binding Catalog den Laufzeit-Importer erreicht.

## Grenzen der Live-Registrierung

Live-generierte Container sind einstufige Arrays/Listen, Maps, Sets, Queues oder Stacks mit skalaren, Zeichenketten- oder deklarierten Enum-Elementen. Map-Schlüssel und Set-Elemente müssen außerdem die obigen Schlüsselregeln erfüllen. Verschachtelte Container und Host-Objekt-Elemente werden von diesem Generator nicht unterstützt. Multi-Maps, Multi-Sets, Priority-Queues und Deques erfordern die SDK-Wert-API oder einen expliziten Host-Wrapper.

Die Live-Registrierung lehnt statische Container-Felder, -Eigenschaften und -Methoden mit `VSCB3004` ab. Sie lehnt außerdem Structs mit öffentlichen Instanzfeldern, -Eigenschaften oder Nicht-Konstruktor-Methoden mit `VSCB3001` ab, einschließlich schreibgeschützter Instanzmember. Dies sind Einschränkungen des Live-Generators: Die reine Metadatengenerierung und die AOT-Brücke haben ihre eigenen Prüfungen. Die AOT-Brücke lehnt öffentliche Struct-Instanzmethoden, beschreibbare Instanzfelder und gewöhnliche öffentliche Setter mit `VSCB3006` ab, da sie das Zurückschreiben auf geboxte Empfänger nicht bewahren kann; siehe [C# AOT](aot.md).

## Einzeldatei-Befehl

```powershell
veroscript-csharp-bindgen HostApi.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference generated/Bindings.vs.txt
```

## Projektbefehl und Ausgaben

```powershell
veroscript-csharp-bindgen Models/A.cs Models/B.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference-dir generated/api `
  --manifest generated/bindings.manifest.json
```

Der Projektmodus führt partielle Deklarationen zusammen, weist Eingaben stabile Referenzen zu und bereitet alle ausgewählten Ausgaben vor dem Ersetzen vor. Ein Generierungsfehler lässt vorhandene Ausgaben unberührt; ein Schreibfehler löst eine bestmögliche Wiederherstellung aus. `--reference` ist wiederholbar. `--language-version` wählt die C#-Syntaxversion aus und hat den Standardwert `latest`. `--api-reference` und `--api-reference-dir` schließen einander aus. Um API-Referenzdateien mit `--manifest` zu kombinieren, verwenden Sie `--api-reference-dir`; `--manifest` allein erfordert keine API-Referenzausgabe.

## Ausführungsgrenzen

Live-Callbacks können nebenläufig auf VM-Workern laufen; synchronisieren Sie gemeinsamen Host-Zustand. Die AOT-Brücke ruft die verwalteten Deklarationen direkt auf. Halten Sie Katalog, Brücke, ursprüngliche Deklarationen und das generierte Programm aus derselben Generierung zusammen.

## Grenzen generierter Container

Binding-Catalog-Metadaten können geordnete Maps beschreiben. Die Live-Registrierung lehnt `SortedDictionary<TKey, TValue>` mit `VSCB3002` ab, und die generierte AOT-Brücke lehnt es mit `VSCB3003` ab; verwenden Sie für eine ausführbare Integration einen expliziten Host-Wrapper. Live-Container-Marshaling erzeugt verwaltete Schnappschüsse: Nur `ref`/`out`-Parameter werden nach einem erfolgreichen Callback zurückgeschrieben. Wertweise Container-Mutationen aktualisieren den Skript-Container nicht. AOT-Brücken übergeben unterstützte verwaltete Container direkt und bewahren ihre Objektidentität.

## Verknüpfte Ausgabepfade

Unter Windows werden `\\?\`-, `\\.\`- und Volume-GUID-Pfadaliase anhand ihres endgültigen Dateisystemorts verglichen. Diese Aliase können dieselben Prüfungen nicht umgehen; eindeutige Ausgabepfade bleiben unterstützt.

Die BindGen- und Transpiler-CLIs lösen vorhandene Verzeichnis- und Dateilinks vor dem Bereitstellen der Ausgabe auf. Pfade über Symlinks oder Windows-Junctions können keine Eingabequelle überschreiben und dieselbe Ausgabe nicht zweimal benennen. Eindeutige Ausgaben innerhalb verknüpfter Verzeichnisse bleiben unterstützt.

Abstrakte Host-Klassen behalten unterstützte Methoden und von Factories zurückgegebene Instanzen bei; ihre Konstruktoren werden aus Katalog, Live-Registrierung und AOT-Brücke weggelassen. Geschachtelte Typen, die von einem generischen äußeren Typ abhängen, werden mit `VSCB1001` abgelehnt, einschließlich attributselektierter Exporte.

AOT-`ref`-, `out`-, `in`- und `ref readonly`-Parameter bewahren gemeinsamen Speicher für direkt kompatible Skalare und unterstützte Container. Referenzparameter, die eine Darstellungskonvertierung für Zeichenketten, Zeichen, Enums oder Host-Objekte erfordern, schlagen mit `VSCB3007` fehl; generieren Sie den Katalog mit `EmitRegistrationSource=false` und `EmitAotBridgeSource=false`, um eine explizite partielle Brücke bereitzustellen.

## Ausgabenamen-Kollisionen

BindGen-API-Referenznamen werden auf jedem Host ohne Berücksichtigung der Groß-/Kleinschreibung verglichen. Eingaben mit demselben Dateinamenstamm erhalten stabile Pfad-Hashes; jede verbleibende Kollision erhält ein numerisches Suffix. Die Zuweisung folgt der Reihenfolge der Eingabepfade, sodass das Umsortieren der Eingabeliste diese Namen nicht verändert. Verwenden Sie die zurückgegebenen API-Referenzdatensätze oder das Manifest, um die generierten `.api.vs.txt`-Dateien aufzufinden.

<a id="binding-marker-attributes"></a>

Markierungsattribute gehören zu den Eingabedeklarationen; das SDK injiziert deren Definitionen nicht. Die Bibliotheksoptionen verwenden standardmäßig `BindingAttributeName="VeroScriptBindingAttribute"` und `IgnoreAttributeName="VeroScriptIgnoreAttribute"` und können äquivalente Namen auswählen. Die generierte Live-Registrierung verwendet standardmäßig `VeroScript.GeneratedBindings.VeroScriptCSharpBindings`; `RegistrationNamespace` und `RegistrationClassName` passen dies an. Diese Namen aktivieren keine Registrierung, wenn diese Ausgabe deaktiviert ist.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/bindgen.md) · [de-DE](bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
