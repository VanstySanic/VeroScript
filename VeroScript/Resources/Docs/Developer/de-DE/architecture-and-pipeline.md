# Kernarchitektur und Kompilierungspipeline

[Austauschbare VM-Backends](vm-backends.md)

Der Bytecode verwendet die feste Kennung `VSBC` und ein unabhängig versioniertes Format. Erstellen Sie Artefakte aus früheren Entwicklungs-Builds mit passenden Werkzeugen neu.

Der Kern besitzt die Sprachimplementierung und ist die Abhängigkeitswurzel für die nativen Adapter. Seine öffentlichen Bereiche umfassen Lexer, Parser, AST, Präprozessor, Compiler, Bytecode, VM, Codegenerierung, JIT, Modulladen, Pakete, Debugging, Host-Binding, Reflexion, Serialisierung, Nebenläufigkeit, Mutation und Gebietsschema-Auswahl.

## Pipeline

Die Implementierung löst Quelldateien, Overlays, Importe und Paketeingaben auf; tokenisiert und verarbeitet vor unter Beibehaltung der Quellpositionen; parst den öffentlichen AST; führt semantische Analyse sowie Typ-, Generik- und Sichtbarkeitsprüfungen durch; erzeugt Bytecode und Debug-Metadaten; verknüpft Modul-/Paketinformationen; und führt anschließend über die VM oder eine gewählte JIT-Richtlinie aus.

Jede Phase liefert strukturierte Diagnosen zurück. Ein Konsument darf Erfolg weder aus einer Strommeldung noch aus einem teilweise befüllten Bytecode-Objekt ableiten.

`VeroScriptCompile::InspectFile` und `InspectSource` verwenden denselben Lader und dieselbe Vorbereitung wie die Kompilierung. Der Standardmodus `Declarations` stoppt nach Deklarationsbindung, Kompilierungsprozessoren und erforderlicher Konstantenauswertung. `GetDeclarations()` stellt die vorbereiteten Deklarationen bereit. `FullCompile` fährt mit der Funktionsrumpf-Validierung und Bytecode-Generierung auf demselben vorbereiteten Programm fort. Beide Modi liefern Diagnosen, geladene Modulpfade und Präprozessor-Zeilenzuordnungen zurück. `bTrackInputSnapshot` zeichnet gelesene physische Dateien und Importkandidaten auf. Vergleichen Sie Build-Plan und Kompilierungsoptionen, bevor Sie `InputSnapshot->AreInputsCurrent()` verwenden, um über die Wiederverwendung eines Ergebnisses zu entscheiden.

## Modulgraph und Ladereingaben

`VeroScriptModuleLoader` löst Hauptmodul, gewöhnliche Importe, implizite Importe, Standardbibliotheksmodule sowie Paket-/Template-Modulgraphen auf, bevor das Programm zusammengeführt wird. Importpfade und Standardbibliotheks-Wurzeln werden normalisiert und dedupliziert. Quell-Overlays ersetzen Festplattenlesezugriffe anhand normalisierter Pfade, sodass ein Editor oder Web-Host einen Graphen im Arbeitsspeicher kompilieren kann, ohne Dateien zu schreiben.

Präprozessor-`-D`-Definitionen und strukturierte vordefinierte Makros werden normalisiert, bevor sie in den Quell-Fingerabdruck einfließen. Host-Typnamen werden vor dem Parsen übergeben, damit Deklarationen wie `Counter c = Counter(1);` mithilfe des Host-Binding-Katalogs klassifiziert werden. Richtlinien für zirkuläre Importe und projektweiten Zugriff sind explizite Ladereinstellungen, kein verborgener globaler Compiler-Zustand.

Wenn eine Standardbibliotheks-Wurzel oder Modulressource eingebunden wird, kann der Lader einen benachbarten `localization/`-Baum zusammenführen. Das Zusammenführen von Gebietsschemata erfolgt anhand kanonischer Katalog-IDs und bewahrt den `en-US`-Fallback; ein Ressourcenpaket muss daher seine Standardbibliotheks- und Lokalisierungsverzeichnisse gemeinsam bereitstellen.

## Öffentliche/private Grenze

`Public/` enthält unterstützte Header. `Private/` enthält Compiler, Parser, VM, JIT und interne Datenstrukturen. Die Public-Header-Tests stellen sicher, dass installierte Header nicht von fehlenden privaten Dateien abhängen. Externes Tooling und Adapter nutzen öffentliche Verträge. Quellbaum-Ziele, die Compiler-AST oder Laufzeitinterna benötigen, müssen in CMake explizit einen privaten Include-Pfad erhalten und werden als geprüfte Friend-Abhängigkeiten behandelt, niemals als SDK-Konsumenten.

## Statische Deklarationen, Generics und Captures

Statische Felder werden als modul-eigene Globals registriert und über die Modulinitialisierung initialisiert. Ein statischer Zugriff darf einen Typempfänger oder einen ausgewerteten Objektempfänger verwenden; Letzterer wertet den Empfänger weiterhin auf Seiteneffekte aus, bevor das zugrunde liegende Global gelesen wird. Generische Typinstanziierungen substituieren den Feldtyp und registrieren ihren statischen Speicher unabhängig.

Der Compiler zeichnet Lambda-Captures und generische Schranken im AST auf und übernimmt deren Quellpositionen in Bytecode-Diagnosen. Einschränkungen statischer Typen, Capture-Gültigkeit, Typargument-Schranken und Vererbungsregeln sind Compiler-Semantik. Ein Frontend, AOT-Emitter oder Tooling-Konsument muss die aufgezeichnete Deklarationsidentität verwenden und darf diese Regeln nicht aus Anzeigenamen rekonstruieren.

## Bereichsbezogene Analysesteuerung und Abhängigkeitsmetadaten

`FAnalysisControlScope` besitzt Abbruch- und Profiling-Callbacks für synchrone Analysen auf dem aufrufenden Thread. Verschachtelte Scopes stellen die vorherige Steuerung wieder her; Callback-Captures müssen während des gesamten Scopes gültig bleiben, und jede `FAnalysisStage` muss vor ihrem Steuerungs-Scope enden. `CheckAnalysisCancellation()` wirft `FAnalysisCancelled`, wenn das Prädikat `true` zurückgibt. Dies ist von Syntaxdiagnosen getrennt und bricht keine VM-Ausführung ab. Ein abgebrochener Lexer kann erneut tokenisiert werden, ohne einen unvollständigen Strom zu behalten.

`FAnalysisStage` meldet verstrichene Millisekunden auf demselben Thread; ihr Name muss die Phase überleben. Ausnahmen von Beobachtern werden ignoriert, sodass sie Abbruch- oder Parser-Ausnahmen beim Unwinding nicht ersetzen können. Verschachtelte Phasenzeiten überlappen sich und dürfen nicht als unabhängige Arbeit summiert werden.

`VeroScriptModuleLoader::GetLoadedFileStamps()` liefert Änderungszeitpunkt und Größe, erfasst vor physischen Quell- oder Paketlesevorgängen. In-Memory-Eingaben und Overlays haben keinen Festplattenstempel. Die zurückgegebene Referenz ist bis zum nächsten Ladevorgang oder zur Zerstörung des Laders gültig. Cache-Konsumenten weisen `bValid == false` ab und prüfen Festplattenmetadaten erneut, bevor ein AST wiederverwendet wird – einschließlich Änderungen während des Parsens. Diese Stempel sind Metadatenprüfungen, keine Byte-Hashes; Dokumentversionen, Optionen und Overlays erfordern eine eigene Invalidierung.

## Längen und Indizes

Sammlungslängen und lineare Indizes verwenden `int64`. Nativer Speicher bleibt `size_t`; Konvertierungen prüfen sowohl den Skriptbereich als auch den Plattformbereich vor dem Verengen. C#-Container behalten CLR-Grenzwerte. Der Bytecode-Layout-Magic-Wert für diese Semantik ist `0x43425356` (`VSBC`). Früher zwischengespeicherter Bytecode mit 32-Bit-Längenergebnissen muss aus dem Quelltext neu kompiliert werden. Bauen Sie C++-Hosts und generierte AOT-Ausgaben gegen die aktualisierten Header und die Standardbibliothek neu.

## Backend-Auswahl

<a id="core-vm-ownership"></a>

Der Kern besitzt Programme, Werte, logische Frames, Sprachoperationen, Ausführungssteuerung und Dispatch. Der vollständige Bytecode-Interpreter gehört zu `VeroScriptBytecodeVm` in `Modules/Execution/VeroScriptBytecodeVm`. Seine Backend-ID ist `vs-bytecode`; sein Paketname ist `vs-bytecode-vm`. Der reine Kern wählt weder eine VM noch ein JIT implizit aus. Die Runtime bindet explizit die offizielle dynamische Bibliothek unter `Vm/` ein; statische Produkte für Interop, Web und Mobilgeräte injizieren ihre VM explizit. JIT: `Modules/Execution/VeroScriptAsmJit`; Core: `Private/JitSupport`.

## Öffentliche Makros

Siehe [Präprozessor — Öffentliche Makros](../../User/de-DE/language-basics/preprocessor.md#exported-macro-contract).

`VSBC` hängt außerdem die validierte Tabelle öffentlicher Makros an. Quell-Caches und `.vslib`-Bibliotheken behalten sie bei; `.vsapp` schreibt eine leere Tabelle. Bauen Sie ältere Binärpakete sowie Bytecode-Caches neu. Die Modul-Vorverarbeitung pausiert an ausgegebenen Importpfaden und fährt fort, sobald die Zielschnittstelle bereit ist; die Modulvorbereitung nutzt einen begrenzten Heap-Stack.

## Annotationsverarbeitung zur Kompilierzeit

Ein eingefrorenes natives Prozessorregister wird über `FCompileOptions.AnnotationProcessing`, C++ Engine/Session, Tooling oder `FCodegenOptions` übergeben. Bloßes `@Name` entspricht `@Name()`; geordnete Flags, benannte skalare Argumente und verschachtelte Gruppen bleiben erhalten. Unbekannte Annotationen bleiben Metadaten. Eine Deklarationsstufe bindet Quelldefinitionen, bevor Methodenrümpfe und Hilfsmethoden hinzugefügt werden; anschließend gelten gewöhnliche Prüfung, virtueller Dispatch und generische Substitution. Dateiübergreifende Definitionen erfordern, dass sowohl das Deklarations- als auch das Implementierungsmodul geladen sind. Generierte Member und offene Templates überleben den Paketexport ohne den Erzeuger-Prozessor. Tooling stellt schreibgeschützte `GeneratedDocuments` bereit; einbettende Werkzeuge müssen diese virtuellen Dokumente anzeigen. Native Prozessoren werden vom Host registriert und nicht automatisch von eigenständigen Werkzeugen geladen. C# und Python hängen ein natives Dienst-Handle über Interop an. `VSBC` enthält strukturierte Annotationen und generierte Operationen; bauen Sie ältere Caches und Binärpakete neu. Das native Integrationsbeispiel liegt in `VeroScript/Resources/Examples/AnnotationProcessing`.

Die CLI-Regression deckt zwei Bibliotheken mit kompilierten Attribut-Spezialisierungen und bereinigter Anwendungsausgabe ab.

## Host-Überladungen

Siehe [Host-Bindings und Binding-Kataloge — Host-Überladungen](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md#host-overload-resolution).

## Gemeinsame Template-Dienste

`VeroScriptTemplate.h` besitzt das geordnete Typ-/Wertparameterschema, exakte typisierte Konstanten, begrenzte reine Auswertung, Argumentkodierung sowie Deklarations-/Instanz-Snapshots. Compiler-eigene Spezialisierungen lassen Eingabe-ASTs unverändert. Standardwerte binden in ihrem Deklarationskontext. Instanzschlüssel umfassen umschließende und eigene Argumente; VM, JIT und Core AOT führen den resultierenden konkreten Bytecode und die Layouts aus.

`ModuleMeta::EnumerateTemplateDeclarations` liefert besessene Snapshots offener Deklarationen, ohne Rümpfe auszuführen. Funktions- und Typ-Snapshots tragen `TemplateInstance` und trennen eigene von umschließenden Argumenten. Typargumente verwenden kanonische Typnamen; Wertargumente nutzen exakte `@value:`-Kodierungen, die nach Entfernen dieses Präfixes über `DecodeTemplateArgument` dekodiert werden. Werte laufen niemals über `double`. Snapshot-Zeichenketten und Schemata leben mit ihrem zurückgegebenen Eigentümer; Verarbeitungs-Callback-Ansichten bleiben nur während des Callbacks gültig.

Native Verarbeitungsansichten stellen `TemplateParameters` bereit; im Skript legt `declaration_info.template_parameters` dieselben geordneten Arten, Standardwerte und umschließenden Flags offen. Bibliotheken behalten offene Methoden sogar auf gewöhnlichen exportierten Eigentümern zusammen mit erforderlichen privaten Abhängigkeiten und Replay-Datensätzen. Das Laden geschlossener Anwendungen führt keine Prozessoren aus. Änderungen invalidieren die internen Layout-/Build-Identitäten. Bauen Sie Quell-/AST-Konsumenten gegen passende Core-Header und Bibliotheken neu. Eigenständige Quellexporter diagnostizieren nicht unterstützte Methoden-/Wert-Templates und Referenzen vor der Ausgabe; Core AOT nutzt die ausgewählten konkreten Instanzen.

`FTemplateCallTypeQuery` in `VeroScriptTemplateQuery.h` fragt Signaturen auf einem vorbereiteten unveränderlichen Programm mittels Core-Typableitung, Standardwerten und Überladungsauswahl ab. Es kompiliert keine Rümpfe und führt keine Prozessoren oder nativen Aufrufe aus. Aufrufer filtern Sichtbarkeit und Zugriff. Die zurückgegebene Typschreibweise dient dem Nachschlagen, nicht der Anzeige oder serialisierten Identität. Programm und Bindings müssen die Abfrage überleben; jede Abfrage gehört zu einem Analyse-Thread und leitet Abbrüche weiter.

## Grenzen von Laufzeitoptimierungen

Begrenzte Ganzzahl-Aufrufpläne erfordern Ausführung ohne Debugging, Hot Reload oder Steuerung und bewahren Aufruftiefengrenzen. Argumente und Wert-Captures müssen `int` sein. Fehlgeschlagene Ganzzahlfeld-Prüfungen committen keine Schreibvorgänge und kehren zur gewöhnlichen VM zurück, wobei Teilwirkungen bei Fehlern erhalten bleiben. Mutationsbeobachter deaktivieren Feldpläne. Pläne überschreiten keine Modul- oder Programmgenerationen; Caches entliehener Module werden an Ausführungsgrenzen geleert. BigInt-Hashes werden bei Bedarf atomar in unveränderlichen Payloads zwischengespeichert; numerische Kopien erzeugen weiterhin eigene Wrapper und behalten benutzerdefinierte Protokollpfade.

Host-Basen von `FScriptObject` nutzen `GetHostBase()`/`SetHostBase()`. Gewöhnliche Objekte allozieren keinen zusätzlichen Host-/Kopierkonstruktionsdatensatz, und kopierte Datensätze lösen sich vor einer Mutation ab. Bauen Sie C++-SDK-Konsumenten und JIT-Backends gegen passende Header und Core-Identität neu; die C-ABI bleibt unverändert.

Die Objekttypidentität nutzt `FScriptObject::GetTypeName()`/`SetTypeName()`. Namen teilen unveränderlichen Speicher über einen begrenzten Namens-Cache und bleiben nach Freigabe von VM/Modul gültig. Eine entliehene Namensreferenz läuft ab, wenn dieses Objekt seinen Typnamen ändert; das Ändern des Namens invalidiert seinen Laufzeit-Layout-Hinweis. Caches für aufrufbare Signaturen behalten unveränderliche Schemata über Wiedereintritte hinweg und validieren das aktive Modul, die Generation und die Signatur; Argument-, Referenz- und Rückgabeprüfungen bleiben maßgeblich.

## Feldstandardwerte und Vorbereitung statischer Abhängigkeiten

`RegisterStaticMethodDeclarations` veröffentlicht aufrufbare Signaturen vor gewöhnlichen Feldlayouts. Geschlossene generische Structs, Klassen und Schnittstellen registrieren statischen Speicher und veröffentlichen ihre Eigentümerdeskriptoren und Methodendeklarationen, bevor `CompileOwnFieldDefaults` instanzbezogene Standardwerte bindet. Bewahren Sie Namensraum, Zugriffskontext, Typ-/Wertsubstitutionen und Feldmetadaten; beschaffen Sie Deskriptoren nach Callbacks, die Tabellen vergrößern können, per Index neu. Die Selbsttyp-Suche des Parsers verwendet lexikalische Deklarationsidentitäten und bewahrt dabei explizite umschließende Argumente, Wurzelqualifikation und Wertbindungen.

`FStaticInitializationDeferral` verhindert, dass Modulinitialisierungscode in einen instanzbezogenen Feldpuffer gelangt. `bStaticFieldInitializationStarted` trennt frühes Layout von der Phase der statischen Initialisierung; `PendingGenericStaticFieldInits` hält Eigentümer zurück, bis sie benötigt werden. `FlushPendingGenericStaticFieldInitializers(RequiredType)` entfernt nur den angeforderten Eigentümer und bewahrt die übrige Reihenfolge. Initialisierercode wird einmal pro zugrunde liegendem Global ausgegeben, statt in jeden Instanzstandardwert eingebettet oder bei jedem statischen Lesezugriff zur Laufzeit erneut ausgegeben zu werden.

`Private/Compiler/VeroScriptStaticInitializationDependencies.cpp` bereitet Abhängigkeiten aus dem losgelösten, abgesenkten Initialisierer-Bytecode vor. `PrepareStaticInitializationDependencies` folgt ausgewählten Aufrufen/Konstruktoren, Feldstandardwerten, Kopien und lokaler Zerstörung; es verfolgt die Herkunft aufrufbarer Objekte, Captures und Referenzschreibzugriffe mit Zustandsrevisionen. Gespeicherte Closures, zurückbehaltene Allokationen, nullable Felder und leere Container dürfen keine Zerstörungs- oder Ausführungsabhängigkeiten allein aufgrund ihrer deklarierten Typen erwerben. Unbekannte Callback-Ziele sind kein erschöpfender Laufzeit-Aufrufgraph, und Seiteneffekte nativer Callbacks werden von dieser Analyse nicht ausgeführt.

Kompilieren Sie den Konsumentenausdruck in einen temporären Puffer, bereiten Sie seine Abhängigkeiten vor und hängen Sie ihn dann mit passenden Debug-Positionen und Global-Init-Bereichen an. Halten Sie erforderliche generische Initialisierung außerhalb von Kurzschlusszweigen und Feldpuffern. Die Analyse prüft Abbruch, erstellt vor rekursiver Vorbereitung Snapshots von Deskriptoren und nutzt Aktiv-/Revisionswächter, statt Geschäftscode auszuführen. Bewahren Sie die normale unabhängige Initialisierungsreihenfolge; beanspruchen Sie keine beliebige Auflösung zyklischer Abhängigkeiten.

Prüfen Sie Feldstandardwerte, die spätere statische Deklarationen aufrufen, verschachtelte Selbsttypen, Aliase, `const`-/Referenzzugriffe, ausgewählte Konstruktoren, Schreibzugriffe über aufrufbare Objekte/Referenzen, Kopier-/Destruktorlebensdauern und unverbundene Eigentümer. Validieren Sie Core-VM-, ausgewählte JIT- und Core-AOT-Pfade getrennt; eigenständiger Quellexport ist ein anderer Vertrag. Die Quellszenarien liegen in `Private/Tests/VeroScriptStaticMemberTests.cpp`, der Backend-Differenzialsuite und der C++-Core-AOT-Suite. Ihr Vorhandensein begründet kein Testergebnis.

## Implementierung der Dezimalkonvertierung

`Shared/Private/VeroScriptFloatParsing.h` teilt `FromCharsDecimal` zwischen Parser und skalaren Textdiensten. Erkennen Sie Gleitkomma-Unterstützung für `std::from_chars`; der Fallback konvertiert direkt auf die Zielbreite, begrenzt das signifikante Präfix mit einer Sticky-Ziffer, verwendet ein C-Zahlengebietsschema sowie Runden auf den nächsten Wert und stellt den Aufruferzustand wieder her. Von null verschiedene subnormale Werte sind gültig; von null verschiedene Eingaben, die auf null runden, melden einen Bereichsfehler ohne Ausgabezuweisung. `ParserDetail::ParseFloatLiteral` behält separat die darstellbare `double`-Unterlaufausnahme für `f`-Literale bei. Halten Sie Mittelpunkt-, Negativ-Null-, Langmantissen-, Gebietsschema- und Fehlerbewahrungsfälle getrennt; das Vorhandensein von Quelltests ist keine Plattformabnahme.

Core-Binding-Katalog-JSON und Tooling-LSP-/DAP-JSON nutzen diese Konvertierung ebenfalls. `vs_use_shared_private_headers` stellt private Include-Pfade bereit; der gemeinsame Header ist keine öffentliche SDK-API.

`Shared/Private/VeroScriptJsonString.h` liefert JSON-String-Escaping für Binding-Kataloge, Interop und native Sprachwerkzeuge ohne Core-Laufzeitabhängigkeit. Die Append-Operation schreibt Zeichenketteninhalte ohne äußere Anführungszeichen oder UTF-8-Validierung; Aufrufer behalten ihren bestehenden Escaping-Stil für Steuerzeichen und übergeben nicht-aliased Eingaben. Diese private Build-Eingabe muss Quelldistributionen begleiten und in den Implementierungs-Fingerabdruck jedes Konsumenten einfließen.

<a id="floating-formatting-support"></a>

`Shared/Private/VeroScriptFloatFormatting.h` stellt `ToCharsDecimal` und `ToCharsGeneral` für Paket-Makroserialisierung, Anwendungs-i18n, Tooling-JSON, Json und numerische GUI-Steuerelemente bereit. Verwenden Sie die Gleitkomma-Überladung von `std::to_chars`, sofern verfügbar; der Kompatibilitätspfad nutzt ein C-Zahlengebietsschema, bewahrt die ursprüngliche `float`/`double`-Breite für die Roundtrip-Auswahl und stellt `errno` sowie Rundungszustand des Aufrufers wieder her. Dies ist private Implementierungsunterstützung, keine öffentliche SDK-API. Nehmen Sie sie in Core-/Ziel-AOT-, Json-Binding- und GUI-Kompilierungs-Fingerabdrücke sowie Quelldistributionen auf; validieren Sie den Fallback getrennt von `charconv` der Standardbibliothek.

## CFG für definite Zuweisung und zweistufiges `const`

`Private/Compiler/VeroScriptLocalDefiniteAssignment.cpp` führt eine vollständige Kontrollflussgraphen-Analyse (CFG) für explizit typisierte verzögerte veränderliche lokale Variablen durch. Der CFG modelliert Wurfkanten überladener Operatoren, in Deklarationsreihenfolge typisierte `catch`-Handler, verschachtelte `try`/`finally`-Initialisierungspfade und rückwärts gerichtete `goto`-Ketten. Die erste vollständige Zuweisung an eine verzögerte lokale Struct-Variable wird als Konstruktion abgesenkt; nachfolgende Zuweisungen nutzen Zuweisungsoperatoren. Regressionen liegen in `Private/Tests/VeroScriptLocalDefiniteAssignmentTests.cpp`.

`Private/Compiler/VeroScriptCompilerTypeSystem.cpp` trennt Ziel- vs. Slot-`const` bei bloßen Klassen-/Schnittstellen-Handles (`const C`, `C const`, `const C const`) von Wrapper-Werttypen (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`), bei denen äußeres `const` den Wrapper-Slot sperrt und inneres `const` die Payload qualifiziert. `readonly<T>` verbleibt in `Private/VeroScriptParser.cpp` ausschließlich, um eine Migrationsdiagnose auszugeben.

## Inkrementelle Wiederverwendung, parallele Kompilierung und Festplatten-Cache `VSIC v3`

- **Dreiphasen-Nachweis und Abhängigkeitsgraph auf Memberebene (`CORE-03..10`)**: `FCompileReuseSession` verfolgt `Types`, `Members` und `Bodies` (`CompileInputProofVersion = 3`) zusammen mit `FSymbolProofIndex` (mit den In-Memory-Schlüsseln `vs-prep-v2`, `vs-pqs-v3` und der Symbol-Nachweisdomäne `proof:v3`), der layoutrelevante Member von unreferenzierten nicht-virtuellen Methoden trennt, modulübergreifende Überladungen, Standardargumente und Reflexionsannotationen verfolgt und relokierbare Modulgrenzen-Funktionen über `BytecodeRemap::RemapCode` erneut abspielt.
- **Reine Anhangsfelder am Ende von `FCompileOptions`**: `MaxParallelCompileThreads`, `IncrementalCacheDirectory` und `IncrementalCacheMaxBytes` (Standard 64 MiB) werden strikt am Ende von `FCompileOptions` mit Standardwerten angehängt und bewahren so Aggregatinitialisierung und die C-Interop-ABI `0x102`.
- **Kontrollierte parallele Kompilierung (`CORE-09`)**: `FCompileThreadArena` und `ResolveEffectiveCompileThreads` (`0` wählt die automatische Obergrenze `<= min(75% cores, 8)`; `1` wählt explizit den Single-Thread-Modus; WebAssembly ist stets Single-Threaded) parallelisieren unabhängiges Lexing/Parsen mehrerer Dateien, Nachweis-Vorberechnung und funktionsweise Bytecode-Optimierung bei 100 % deterministischer Bytecode- und Diagnosereihenfolge.
- **Persistenter Festplatten-Cache (`CORE-11`)**: Modulbezogene Shards `mod_<sha256_24>.vsic` (`Magic="VSIC"`, `FormatVersion=3`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, SHA-256-Payload-Digest, zeigerfreier `FRelocatableFunctionRecord` mit `ProofFormatVersion`, `ProgramSurfaceDigest` und `ParameterScopeDigest`, atomares Temp-Rename-Schreiben, mtime-Verdrängung) invalidieren ältere `VSIC v1`/`v2`-Shards und fallen bei Vertrags-/Versionsabweichung, Beschädigung, `Cacheable=false`-Prozessoren, Warnungen oder nicht beschreibbaren Verzeichnissen stillschweigend auf In-Memory-Kompilierung zurück. Er verändert weder eingefrorenen `VSBC`-Bytecode noch `.vsapp`/`.vslib` oder die C-Interop-ABI `0x102`.
- **Verzögerte Rümpfe im `Declarations`-Modus (`CORE-12`)**: `EDeclarationInspectionMode::Declarations` überspringt die Ausgabe nicht wesentlicher Funktionsrümpfe, ohne statische oder Definite-Assignment-Diagnosen von `FullCompile` zu verringern.

## AsmJit-Hot-Path-Grenzen (`JIT-01`)

Gilt nur für Ziele, die mit `Modules/Execution/VeroScriptAsmJit` gebaut wurden. Erweitert Fast Paths für dynamischen polymorphen Dispatch mit skalaren Argumenten (`int`/`uint`/`int64`/`uint64`/`float`/`double`), führt laufzeittyp-indiziertes `FDirectI32TransformMethodCache` ein und eliminiert redundante Bereichs-/Typprüfungen sowie Modulo-Reduktionen bei wiederholten indirekten Array-Zugriffen mit demselben Index, unter vollständiger Wahrung der Allokations-, Ausnahme-, Steuerungs- und Hot-Reload-Semantik.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/architecture-and-pipeline.md) · [de-DE](architecture-and-pipeline.md) · [es-ES](../es-ES/architecture-and-pipeline.md) · [fr-FR](../fr-FR/architecture-and-pipeline.md) · [it-IT](../it-IT/architecture-and-pipeline.md) · [ja-JP](../ja-JP/architecture-and-pipeline.md) · [ko-KR](../ko-KR/architecture-and-pipeline.md) · [pt-BR](../pt-BR/architecture-and-pipeline.md) · [ru-RU](../ru-RU/architecture-and-pipeline.md) · [zh-CN](../zh-CN/architecture-and-pipeline.md) · [zh-TW](../zh-TW/architecture-and-pipeline.md)
