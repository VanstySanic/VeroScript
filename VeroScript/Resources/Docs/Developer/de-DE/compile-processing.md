# Kompilierungsverarbeitung und Quellmetadaten

Der Kern stellt native Kompilierungsprozessoren über `VeroScriptCompileProcessing.h` bereit. Prozessoren transformieren Quelltext, generieren Typen und Member, ersetzen Deklarationen oder Rümpfe und fügen Annotationen sowie Kommentare an. Generierter Code durchläuft die gewöhnlichen Sichtbarkeits-, Generik- und Typprüfungen. Geschäftsregeln gehören in die Erweiterung.

## Registrierung und Lebensdauer

Registrieren Sie `FCompileProcessorDesc`-Einträge in `FCompileProcessorRegistry`, rufen Sie `Freeze()` auf und übergeben Sie das Register über `FCompileOptions::CompileProcessing.Registry`. Jeder Eintrag deklariert Identität, Version, Konfigurationsschlüssel, Reihenfolge, Phasen, Abonnements, erlaubte Operationen und eine Factory. Jede Kompilieraufgabe erzeugt eigene Prozessorinstanzen; eine Instanz bleibt über alle Phasen dieser Aufgabe bestehen. Callback-Kontexte und AST-Ansichten sind nur für die Dauer des Callbacks entliehen. Erfassen Sie in der Factory einen gemeinsamen Eigentümer, wenn nativer Code oder Konfiguration eine Lebensdauerbindung benötigen.

Passende Abonnements rufen jeden Prozessor einmal pro Ereignis auf. Prozessoren laufen in Reihenfolge von `Order`, danach `ProcessorId`. Die Reihenfolge macht widersprüchliche Operationen nicht zulässig. Unbekannte Annotationen bleiben gewöhnliche Metadaten. `FAnnotationProcessorRegistry` nutzt dieselbe Transaktionspipeline: Methoden werden in `Members` hinzugefügt, und Standardrümpfe werden in `Bodies` vervollständigt, nachdem Benutzerimplementierungen gebunden wurden.

## Phasen und Operationen

| Phase | Eingabe und Operationen |
| --- | --- |
| RawSource | Originaltext; `EditSource` darf benutzerdefinierte Syntax oder Importe übersetzen |
| ActiveSource | Vorverarbeiteter Text; `EditSource` bewahrt Importe und Präprozessorgrenzen |
| Types | Deklarationsumrisse; Typen, Schnittstellen, Enums und Aliase hinzufügen oder ersetzen |
| Members | Registrierte Typen; Member, Funktionen und Globals hinzufügen oder ersetzen |
| Bodies | Gebundene Implementierungen; `CompleteBody`, `ReplaceBody` und `SetMetadata` |

`Types` liegt vor der Alias- und Vererbungsbindung. `Members` liegt vor der dateiübergreifenden Implementierungsbindung und dem verzögerten Parsen von Rümpfen. `Bodies` kann weder Layout noch Signaturen ändern. Generierte Deklarationen und angehängte Metadaten lösen Prozessoren nicht rekursiv aus; nachfolgende Phasen können sie abfragen.

`AddDeclaration` verwendet `FCompileScope` mit Modul, Namensraum, optionaler Typ-`OwnerId` und dem aktuellen `Snapshot`; es besitzt keine `TargetId`. Ersetzungen identifizieren ein aktuelles Ziel und bewahren Deklarationsart, Name und generische Stelligkeit. `CompleteBody` füllt einen fehlenden Rumpf; rein virtuelle Methoden und gelöschte Deklarationen können keine Rümpfe erhalten – mit Ausnahme der bestehenden Sprachregel für rein virtuelle Destruktoren. Der Kern weist veraltete Ziele, widersprüchliche Bearbeitungen und inkompatible Eltern-/Kind-Operationen ab, bevor ein Batch angewendet wird.

`FCompileMetadata` unterscheidet ausgelassene Sammlungen von explizit leeren Sammlungen. Eine Ersetzung bewahrt unberührte Deklarationsdokumentation und entfernt veraltete Kind-Metadaten. `EditSource`-Bereiche verwenden UTF-8-Bytes; Zuordnungen bewahren Ursprünge, und nicht zugeordneter generierter Text verankert am Operationsursprung. `ActiveSource` darf keine Präprozessordirektiven einführen und die aufgelöste Importreihenfolge nicht verändern.

## Metadaten, Caching und Pakete

Serialisierte Quellmetadaten teilen wiederholte Pfade und Bezeichner über snapshotlokale Zeichenkettenreferenzen. Alle Werte, Identitäten, Positionen und Quellzuordnungen bleiben erhalten; das Limit für kodierte Bytes bleibt 64 MiB, mit einem separaten Limit von 512 MiB für expandierte Zeichenketten-Payloads. Der Leser akzeptiert auch die bisherige Literal-String-Metadatenform. Vorbereitungs-Fingerabdrücke, Bytecode und Pakete nutzen denselben Codec; bauen Sie passende Core- und native Backends neu, wenn sich die Implementierungsidentität ändert.

`VeroScriptSourceMetadata.h` besitzt unveränderliche Dokument-, Deklarations-, Kommentar- und Annotations-Snapshots. Annotationsargumente bewahren Flags, skalare Arten, verschachtelte Gruppen, Duplikate, Text und Bereiche. `RegisterAnnotation` kann Dokumentation ohne ausführbares Verhalten registrieren. Reflexions-Informationsobjekte stellen Annotationen, Kommentare, Dokumentation, Deklarationen und Quellmetadaten bereit; Metadatenzugriff gewährt keinen ausführbaren Reflexionszugriff.

`CommentRetention` wählt `Full`, `Documentation` oder `NoComments`. Annotations- und unabhängig registrierte Dokumentation überleben `NoComments`. `Unavailable` bedeutet, dass keine Quellinformationen vorliegen. Alte unveränderliche Snapshots bleiben nach einem Hot Reload lesbar.

`FCompileResult::PreparedProgram` bewahrt die vorbereiteten Deklarationen, Ursprünge, Operationen und Abhängigkeits-Fingerabdrücke. Revalidieren Sie mit `MatchesHost`, `MatchesProcessing` und `MatchesDependencies`; nehmen Sie außerdem Quelltext, Overlays, Makros, Importe und normale Kompilierungsoptionen in den Host-Cache-Schlüssel auf. Nicht cachebare Prozessoren dürfen vorbereitete Ergebnisse nicht aufgabenübergreifend wiederverwenden. Direkte AST-Vorbereitung kann Quelltransformationen nicht neu erzeugen und Prozessorzustand nicht klonen.

Offene generische Pakete speichern transformierte Templates, Operationen und Erzeuger-Metadaten. Konsumenten spielen `Types`, `Members` und `Bodies` erneut ab, ohne Erzeuger-Prozessoren zu laden. Geschlossener Code nutzt Paket-Bytecode; generische Substitution bleibt gewöhnliche Sprachsubstitution. Erzeugen Sie ältere Entwicklungsartefakte neu, wenn sich der Vertrag ändert.

Abbruch ist kooperativ. Prozessoren prüfen `CheckCancelled` bei längerer Arbeit; `ReadDependency` zeichnet vorhandene und fehlende Ressourcen auf. Der Kern begrenzt Ereignisse, Operationen, generierten Text und Metadaten. Blockierende native Callbacks erfordern Kooperation des Hosts. Interop, Werkzeuge und AOT müssen dasselbe vorbereitete Ergebnis konsumieren; JIT führt dessen kompilierten Geschäftscode aus.

Beispiele: [Native Prozessoren](../../../Examples/CompileProcessing/main.cpp), [Skripterweiterungen](script-compile-extensions.md).

## Abgleich von Annotationsnamen

Verwenden Sie `FAnnotationDefinition::CaseSensitive = false`, das letzte Argument von `FHostBindingRegistry::RegisterAnnotation` oder im Skript `annotation_definition.case_sensitive = false`, um dies pro Definition zu aktivieren. Binding-Katalog-JSON verwendet `caseSensitive`; C-Interop nutzt `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` in `name_flags`, C# verwendet `CaseSensitive` und Python `case_sensitive`. Deskriptoren nativer Erweiterungen tragen dieselbe Richtlinie. Namensfaltung ist ASCII-basiert und gebietsschemaunabhängig. Aktive Registrierungen, deren akzeptierte Namen sich überschneiden, werden abgewiesen – einschließlich unterschiedlicher Schreibweisen, sobald eine der Registrierungen Groß-/Kleinschreibung ignoriert. Definitionsidentität und alle Verarbeitungs-/Umgebungs-Fingerabdrücke enthalten die Richtlinie; Bytecode und Bibliotheken bewahren die Erzeugerdefinition einschließlich offener generischer Templates. Eine Konsumentenregistrierung ändert nicht die Richtlinie einer bereits kompilierten Annotation. Bauen Sie Entwicklungsartefakte nach einer Änderung des Metadatenvertrags neu.

## Integrationseigentümerschaft

`FCompileResult::PreparedProgram` ist das gemeinsame Vorbereitungsergebnis. Die C++-Session stellt `SetCompileProcessing` bereit; Codegenerierungs-Hosts übergeben `FCodegenOptions::CompileProcessing`; Tooling-Analyse- und Protokolloptionen tragen dieselbe Konfiguration. Native Interop-Hosts können über `CreateCompileProcessingService` in `VeroScriptInteropCompileProcessing.h` einen opaken Verarbeitungsdienst erzeugen. Dies sind bestehende Integrationspunkte, kein künftiger reiner Core-Plan.

Stellen Sie Register und native Eigentümer explizit bereit. Eine einfache CLI erkennt beliebige native Prozessor-Factories nicht automatisch; Skripterweiterungen und explizit ausgewählte native Module nutzen ihre konfigurierten Ladepfade. Konsumenten dürfen Prozessoren für ein bereits vorbereitetes Programm nicht erneut ausführen und Deklarationen nicht durch Parsen von Kommentaren neu erzeugen. JIT führt den resultierenden Geschäftscode aus. Plattform- und Anwendungsabnahme bleibt eine separate Verantwortung.


## Bereichsbezogene Deklarationen und Blockgenerierung

Deklarationsansichten enthalten `ScopeId`, `ParentScopeId`, `bLocal`, `bNested` und ihren semantischen Eigentümer. `FCompileProcessingContext::Blocks` ist eine entliehene, schreibgeschützte Block-/Anweisungsanker-Ansicht, die für die Dauer des Callbacks gültig ist. Fügen Sie lokale Typen oder Aliase in `Types` mit `FCompileScope::ScopeId` und `InsertionBeforeId` hinzu; verwenden Sie den Endanker des Blocks für einen leeren Block oder zum Anhängen. Modul- und Eigentümerfelder behalten ihre bestehende Bedeutung.

Skriptprozessoren verwenden `context.blocks()` und `context.block_scope(scope_id, before_id)`. Block- und Ankerdatensätze bieten Getter-Methoden (`scope_id()`, `statements()`, `id()`, `range()`); Quellbereiche behalten ihre normalen Wertfelder. Konstruieren Sie keine Scope-Datensätze oder beliebigen Offsets, um die Snapshot-Validierung zu umgehen.

Die Reihenfolge an einem gemeinsamen Anker ist deterministisch. Eine Deklaration ist ab ihrem Einfügepunkt sichtbar. Das Ersetzen eines umschließenden Rumpfs oder einer Deklaration steht im Konflikt mit Operationen auf dessen alten Ankern. Das Vervollständigen oder Ersetzen eines Rumpfs baut seinen lokalen Deklarationskatalog neu auf. Generierte Nachfahren durchlaufen normale Prüfungen ohne eine weitere Prozessorrunde; generische Instanziierung substituiert vorbereitete Deklarationen ohne erneute Prozessorausführung. Scope-Identitäten, generierte Operationen, Kind-Kataloge und Eigentümerschaft werden durch VSBC und Bibliotheken transportiert. Bauen Sie Entwicklungsartefakte neu, wenn sich die Layout-Identität ändert.

## Deklarations-Append-Batches und Eigentümerreferenzen

In `Private/Processing/VeroScriptDeclarationProcessing.cpp` erfordert der `DeclarationAppendsOnly`-Pfad der `Members`-Phase, dass jede Operation `AddDeclaration` mit leerer `TargetId` und leerer `ScopeId` ist. Er erlaubt Namensraum-Helfer ohne `OwnerId`, verschachtelt mit Membern von Klassen-, Struct- oder Schnittstelleneigentümern, die bereits im validierten Deklarations-Snapshot vorhanden sind. Dies lockert weder Phasen-, Snapshot-, Schreibmodul- noch Konfliktprüfungen und macht einen neu generierten Eigentümer nicht zu einem Ziel im alten Snapshot.

`ReuseOwners` leiht diesen Snapshot nur solange aus, wie die Speicheradressen von `P.Classes`, `P.Structs` und `P.Interfaces` unverändert bleiben. Ein generierter Helferrumpf kann lokale Typen anhängen und diese Container vergrößern; nach Speicheränderungen müssen Referenzen mit `Collect(P)` neu aufgebaut werden. Behalten Sie keine Deklarations- oder AST-Zeiger über ein solches Wachstum hinweg. Prüfen Sie gemischte Namensraum-Helfer und Member, generische Eigentümer, virtuelle/Schnittstellenaufrufe und lokale Deklarationen; `FInterleavedAppendGenerator` in `Private/Tests/VeroScriptCompileProcessingTests.cpp` liefert Quellszenarien. Deren Vorhandensein ist kein Testergebnis.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/compile-processing.md) · [de-DE](compile-processing.md) · [es-ES](../es-ES/compile-processing.md) · [fr-FR](../fr-FR/compile-processing.md) · [it-IT](../it-IT/compile-processing.md) · [ja-JP](../ja-JP/compile-processing.md) · [ko-KR](../ko-KR/compile-processing.md) · [pt-BR](../pt-BR/compile-processing.md) · [ru-RU](../ru-RU/compile-processing.md) · [zh-CN](../zh-CN/compile-processing.md) · [zh-TW](../zh-TW/compile-processing.md)
