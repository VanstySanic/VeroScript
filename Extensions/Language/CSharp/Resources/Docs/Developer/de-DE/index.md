# Technische Dokumentation zu VeroScript C#

Dieses Verzeichnis enthält die gemeinsame Entwicklerdokumentation der C#-Sprachgruppe. Sie ist an den C#-Quellcode, den Interop-Header, die CMake-Ziele und die verwalteten Tests gebunden. Sie ist weder ein Endbenutzer-Tutorial noch ein Duplikat der öffentlichen API-XML-Dokumentation.

## Modulzuständigkeit

Die Gruppe umfasst folgende Module:

- `VeroScriptCSharp` ist die NativeAOT-kompatible .NET-8/9-Laufzeitoberfläche. Sie stellt Sitzungen, Werte, Pakete, Callbacks, Host-Bindungen, Container, Reflexion und externe Serialisierung über `VeroScriptInterop` bereit. Zudem verantwortet sie optionale Android-/iOS-Importprofile, MAUI-Integration und mobile Prüfungen.
- `VeroScriptCSharpAot` stellt die C#-Quellcode- und NativeAOT-orientierte Emitter-Oberfläche bereit und hängt direkt vom Sprachkern ab.
- `VeroScriptCSharpBindGen` liest unterstützte C#-Deklarationen und erzeugt Binding-Catalog-Metadaten sowie registrierungsorientierten generierten Code.
- `VeroScriptCSharpFrontend` stellt das gemeinsame semantische Deklarationsmodell für C#-Build-Werkzeuge bereit.
- `VeroScriptCSharpTranspiler` übersetzt unterstützte C#-Semantik in VeroScript.

Der verwaltete Adapter muss die stabile C-ABI verwenden. Er darf keine privaten C++-Header einbinden und kein Compiler- oder Laufzeitverhalten in verwaltetem Code nachbilden.

## ABI- und Lebensdauerregeln

Interop-Handles sind opake Besitzobjekte. Jeder Lease, Puffer, jedes Paket, jedes Callable, jede Callback-Registrierung und jede Sitzungsoperation muss den Lebensdauerregeln folgen, die in `VeroScriptInterop.h` deklariert und von den verwalteten Wrappern gespiegelt werden. Geben Sie niemals einen Zeiger, eine entliehene Zeichenkette oder einen Callback-Kontext über dessen dokumentierte Lebensdauer hinaus weiter. Dispose-Operationen müssen deterministisch sein und auf dem Thread sicher laufen, den der zugrunde liegende Vertrag verlangt.

Die C#-Schicht ist für das Marshaling von UTF-8-/UTF-16-Werten, nativen Puffern, Statuscodes, Diagnosen und Callback-Ausnahmen verantwortlich, ohne deren Bedeutung zu verändern. Ein Wrapper darf die verwaltete Ergonomie verbessern, darf aber niemals einen ABI-Fehler in einen Erfolg umwandeln oder eine fehlgeschlagene Operation stillschweigend verwerfen.

## Grenze zwischen Frontend und Generator

Das Frontend parst Deklarationen, ohne Benutzercode auszuführen. BindGen konsumiert das Frontend-Modell und erzeugt Metadaten; es erstellt keine nativen Aufruf-Thunks. Nicht unterstützte Signaturen, Besitzmuster, Standardargumente und Vererbungsformen müssen mit Quelldiagnosen fehlschlagen, bevor generierte Ausgaben ersetzt werden.

Die AOT-Oberfläche ist ein eigener Lowering-Pfad. Ihr akzeptierter Sprach- und Ausgabevertrag muss anhand ihres Emitters und ihrer Tests dokumentiert werden und darf nicht aus dem Laufzeit-Wrapper abgeleitet werden.

## Kompatibilitätsregeln

Die öffentliche C#-Oberfläche wird durch den geprüften API-Vertrag und die Paketprüfungstests geregelt. Änderungen an öffentlichen Typen, Marshaling-Layouts, Enum-Werten, Callback-Aufrufkonventionen, Paketmetadaten oder Zielframeworks erfordern eine entsprechende Kompatibilitätsprüfung. Versionswerte, ABI-Bezeichner, JSON-Schlüssel, CLI-Optionen und C#-Bezeichner sind technische Token und werden niemals übersetzt.

## Details der verwalteten Laufzeit

`VeroScriptRuntime` ist das prozessweite Kompatibilitäts-Gate. Es stellt die gemeldete ABI-Version, die semantische Laufzeitversion, die Host-Plattform, Fähigkeitsbits, die aktuelle Sprache, JSON der verfügbaren Sprachen sowie Lade- und Zusammenführungsoperationen für Kataloge bereit. `EnsureCompatible()` muss ausgeführt werden, bevor eine Sitzung verwendet wird; die Paketversion und die ABI-Version sind unterschiedliche Verträge und dürfen nicht als ein einziger Wert verglichen werden.

`VeroScriptSession` besitzt das native Sitzungs-Handle sowie die damit verknüpften verwalteten Callback- und Host-Objekt-Wurzeln. Werte können besitzende Handles oder entliehene Ansichten sein. Entliehene Werte sind nur innerhalb ihres Leihbereichs gültig und dürfen nach dem Ende des Bereichs weder gespeichert noch freigegeben noch an eine Operation übergeben werden. Die Container-Aufzählung fängt Callback-Ausnahmen ab und meldet sie, nachdem die native Aufzählung zurückgekehrt ist; eine verwaltete Ausnahme darf die unverwaltete Callback-Grenze nicht ungeprüft überschreiten.

`VeroScriptCallable` zeichnet seinen Erstellungs-Thread auf, wenn der Owner-Thread-Modus verwendet wird. Die Freigabe während eines aktiven Aufrufs wird aufgeschoben, bis der Aufruf das native Handle freigibt. Dies ist eine Lebensdauergarantie, keine Erlaubnis, ein nur auf dem Erstellungs-Thread zulässiges Callable von einem anderen Thread aus aufzurufen. `VeroScriptPackage` besitzt ein natives Paket-Handle, stellt Metadaten und kanonische signierte Bytes bereit und verfolgt, ob sein kompiliertes Modul weiterhin für das Laden in eine Sitzung verfügbar ist.

## Details zu Bindungen und generiertem Code

Verwaltete Host-Bindungen bewahren Deklarationsdokumentation, Annotationen, Typparameter, Parametermetadaten, zugrunde liegende Enum-Typen, `const`/veränderliche Methoden-Flags, Operatoren, Klon-/Gleichheits-/Hash-Protokolle, Unterklassen-Factories sowie Callbacks für generische Host-Typen. Das generierte Registrierungsmodell besteht aus Metadaten plus Callbacks; es verwandelt einen Katalog nicht von selbst in eine native Funktionszeigertabelle.

## Detailseiten

- [C#-Laufzeit und Interop](runtime-and-interop.md)
- [C#-Bindungen, Pakete und Kompatibilität](bindings-and-packages.md)
- [C#-Toolchain und Paketvertrag](toolchain-and-packaging.md)

## Verwalteter Ausführungsvertrag

`VeroScriptConfiguration` trägt Quell-Overlays, Import- und Cache-Einstellungen, Aufruftiefe, `MaxInstructions`, `TimeoutMilliseconds`, Aktivierung der Ausführungssteuerung, Fähigkeitsrichtlinie, erlaubte Skriptfähigkeiten und `VeroScriptExecutionBackend`. Nullwerte für Instruktions- und Timeout-Limits bedeuten unbegrenzte Ausführung. `RequestCancellation` ist der Einstiegspunkt für kooperatives Abbrechen und die einzige Sitzungsoperation, die dafür ausgelegt ist, von einem Nicht-Eigentümer-Thread aus aufgerufen zu werden; die native Sitzung muss bis zu ihrer Rückkehr lebendig bleiben.

`VeroScriptJitPolicy` und `GetLastJitStats` stellen die adaptive Kompilierungsrichtlinie und den Schnappschuss des letzten Laufs bereit. Geeignete gewöhnliche Funktionsaufrufe verwenden standardmäßig kompilierten Code über frischen VM-Zustand hinweg wieder. `SetJitCacheLimits` und `GetJitCacheStats` stellen begrenzte beibehaltene Ressourcen und kumulierte Kontextstatistiken bereit, wenn `SessionJitCache` angekündigt wird. Nicht unterstützte JIT-Einstiege fallen auf die VM zurück. Ein angehängter Debugger erzwingt die VM-Ausführung. Beibehaltene Initialisierung verwendet ebenfalls die VM, während geeignete Aufrufe Code innerhalb derselben Generation wiederverwenden können.

Die verwaltete Oberfläche stellt außerdem Kanäle über `VeroScriptValue`, beibehaltene Callables, Abfangen von Instanzaufrufen, Mutations-Callbacks, generische Host-Typ-Factories, externe Serialisierer, Referenzaufzählung, Reflexions-JSON und Bindungs-JSON bereit. Diese Wrapper bewahren die Interop-Regeln zu Callback-Bereichen und Besitzverhältnissen; sie machen entliehene Werte oder nur auf dem Erstellungs-Thread zulässige Callables nicht sicher für das Aufbewahren oder Aufrufen auf beliebigen Threads.

## Maßgebliche Quellen

Verwenden Sie die Dateien unter `VeroScriptCSharp/`, die Frontend- und BindGen-Projekte, den öffentlichen Interop-Header, die CMake-Konfiguration und die verwalteten Tests als maßgebliche Quellen. Aktualisieren Sie diese Dokumentation im selben Schritt wie jede Änderung an ABI, Besitzmodell, Threading, generiertem Code oder Paketvertrag.

Das Paketieren mit aktivierter mobiler Unterstützung verwendet dasselbe Projekt und dieselbe Paketidentität: `VeroScriptIncludeMobile=true` schließt Desktop-.NET-8/9 sowie beide .NET-10-Ziele für Android und iOS mit dem verifizierten nativen SDK ein.

[CSharp unter Android und iOS](mobile.md)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
