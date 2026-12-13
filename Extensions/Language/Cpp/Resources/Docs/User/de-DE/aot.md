# C++ AOT

Das AOT-Backend übersetzt VeroScript in C++17-Quellcode für einen nativen Build. Es eignet sich für Bereitstellungen, die kein dynamisches Laden von Skripten zur Laufzeit benötigen und bei denen der Host-Compiler die endgültige ausführbare Datei oder Bibliothek erzeugen soll.

## Generierung über die Befehlszeile

```powershell
veroscript aot script.vs -o generated.cpp
```

Die Ausgabe ist eine C++-Übersetzungseinheit, keine gelinkte ausführbare Datei. Sie enthält den erforderlichen Kompatibilitäts-Unterstützungscode. Kompilieren und linken Sie sie mit einer kompatiblen C++17-Toolchain und den erforderlichen Systembibliotheken. Host-Bindungen erfordern zudem die entsprechenden Host-Implementierungen.

## Programmatische API

`VeroScriptCppAot` bietet zwei Generierungsebenen:

- `EmitCppFromSource` und `EmitCppFromFile` erzeugen einen einzelnen C++-Quellcode-String oder schreiben eine einzelne Ausgabedatei. Die Dateiausgabe ist transaktional, und Quell- sowie Ausgabepfad müssen sich unterscheiden.
- `EmitCppFromProgram` erzeugt Code aus einem bereits kompilierten `FProgram`.
- `EmitCppSourceBundleFromProgram` erzeugt ein `FCppAotSourceBundle` mit `Files` und `ManifestJson`.
- `BuildCppSourceBundle` rekonstruiert ein Bundle aus generiertem C++-Quellcode.
- `FCppCodegenBackend` stellt das Standard-Codegenerierungs-Backend mit dem Namen `cpp` und der Dateiendung `.cpp` bereit.

Bundle-Namen akzeptieren ASCII-Buchstaben, Ziffern, `_` und `-`. Windows-Gerätenamen (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`) werden plattformübergreifend unabhängig von Groß-/Kleinschreibung abgelehnt, damit alle generierten Dateien portabel bleiben. Namen wie `CON_model` und `COM10` bleiben gültig.

Die Quellcode-APIs akzeptieren Importpfade, Defines, bekannte Host-Typnamen, implizite Importpfade sowie die Richtlinien für zirkuläre Importe und projektweiten Zugriff. Die Programm-API ist geeignet, wenn der Host die Kompilierung bereits selbst steuert und das validierte Programm wiederverwenden möchte.

Eine Umgebung ohne Binding Catalog kann weiterhin explizite Host-Bindungen über `FCodegenOptions::Bindings` verwenden. Vorbereitung und Verifikation verwenden denselben Katalog; das Zielprojekt muss die generierten Deklarationen freier Funktionen implementieren. Eigenständiges AOT lehnt Programme weiterhin ab, die Laufzeitverträge für native Pakete erfordern.

## Quellcode-Bundles

Ein `FCppAotSourceBundle` ist eine deterministische Quellcode-Distribution. Seine Einstiegsdatei `.cpp` rekonstruiert eine einzelne Übersetzungseinheit aus Laufzeit- und Programm-Fragmenten `.generated.inl`; das Manifest deklariert den minimalen C++-Standard und die Anforderung an die Thread-Bibliothek. Kompilieren Sie die Fragmente nicht als separate Übersetzungseinheiten und behandeln Sie das Bundle nicht als Menge unabhängig linkbarer Module.

Das Layout mit einer einzelnen Übersetzungseinheit bewahrt Template-Instanziierung, interne Bindung und globale Initialisierungsreihenfolge. Ein Bundle ist nützlich für Build-Systeme, die generierte Dateien und Metadaten als ein einziges atomares Artefakt verarbeiten möchten.

Globale Skriptvariablen auf oberster Ebene und statische Klassenfelder behalten im generierten C++ die Worker-Isolation von VeroScript bei. Globaler Speicher wird hinter Accessoren mit funktionslokalem `thread_local`-Zustand ausgegeben. Der erste Zugriff auf einem Worker initialisiert globale Variablen in der Deklarationsreihenfolge des Skripts; der generierte Einstiegspunkt stellt diesen Zustand vor dem Aufruf von `main` her. Ein Worker, der eine globale Variable später erreicht, erhält seinen eigenen initialisierten Zustand, sodass Host-Code explizit geteilten Zustand weiterhin über die dokumentierten Nebenläufigkeits- und Bindungsgrenzen synchronisieren muss.

Wenn ein Lambda in einer Memberfunktion den Empfänger verwendet, bewahrt generiertes C++ die Sprachsemantik: Ein Klassenempfänger wird als gemeinsam genutztes Objekt beibehalten und beobachtet weiterhin Feldmutationen, während ein Struct-Empfänger als Wert-Snapshot erfasst wird. Verschachtelte Lambdas übernehmen den bereits erfassten Empfänger. Ein Lambda ohne Capture kann `this` nicht verwenden, und ein Lambda, das einen Klassenempfänger aus einem Destruktor heraus erfasst, wird abgelehnt, da der Empfänger bereits in die Zerstörung eintritt.

Der Emitter darf automatische Speicherdauer für eine lokale Klassenvariable verwenden, wenn die Analyse beweist, dass das Objekt seinen lexikalischen Gültigkeitsbereich nicht verlassen kann. Ein zurückgegebenes Objekt, eine Referenz auf ein Objektmember oder eine entkommende Closure behalten stattdessen gemeinsamen Besitz. Dies ist eine Optimierung der generierten Speicherung; sie ändert weder Klassenidentität noch Destruktorverhalten oder die Lebensdauerregeln der Sprache.

## Unterstützter Umfang und Grenzen

Das Backend deckt die öffentliche Sprachoberfläche ab, einschließlich Klassen, Structs, Schnittstellen, Vererbung, virtuellem Dispatch, generischen Funktionen und Typen, Schnittstellen-Constraints, Containern, Überladungen, Standard- und variadischen Parametern, Referenzparametern, Lambdas, Enums, Operatoren, `nullptr`, `switch`, `foreach`, Labels, Sprüngen sowie der dokumentierten String-, Mathematik-, Datei- und Pfadbibliotheken.

Skalares numerisches `++` und `--` werten ihr Ziel genau einmal aus, halten temporäre Besitzer während der Operation am Leben und bewahren VM-Promotion, geprüfte Verengung sowie Überlaufverhalten. Überladenes `++` und `--` auf Benutzertypen wird derzeit nicht unterstützt; verwenden Sie für solche Typen eine explizite Aktualisierungsmethode.

In einer Konstruktor-Feldinitialisiererliste innerhalb eines offenen generischen Typs unterstützt das C++-Ziel die direkte Initialisierung von `T` zu `T`. Das Konstruieren eines uneingeschränkten Feld-Typparameters mit null oder mehreren Argumenten wird bei der AOT-Emission abgelehnt; verwenden Sie einen konkreten Feldtyp oder konstruieren Sie den Wert, bevor Sie ihn als `T` übergeben.

VM und AOT teilen die Regeln der Quellsprache, aber nicht jede Ausführungsgrenze. Die VM ist besser geeignet für dynamisches Laden, Debugging und Hot Reload. AOT verwendet Host-Threads für generierte Nebenläufigkeit; validieren Sie Host-Bindungen, Callback-Lebensdauern, Synchronisation und bereitstellungsspezifische Laufzeitdienste im Zielprojekt.

## Aktuelle Syntaxabdeckung

C++ AOT gibt außerdem vorzeichenbehaftete 8-Bit-`char`-Literale, lokale Deklarationsgruppen gleichen Typs, `do`/`while` sowie klassische `for`-Initialisierer- oder Schrittausdruckslisten aus. Es bewahrt lexikalisches Shadowing: Jeder Deklarationsinitialisierer wird in der vorausgehenden VeroScript-Umgebung ausgewertet, bevor die neue Bindung sichtbar wird. Das generierte C++ kann Hygiene-Temporaries oder eindeutige lokale Namen verwenden, um diese Quellregel einzuhalten; diese Implementierungsnamen sind weder Teil der AOT-ABI noch eine Verhaltensänderung auf Quellcodeebene.

## Laufzeit-Speicherunterstützung

Eigenständiges AOT unterstützt derzeit keine `std::memory`-Abfragen, Puffer, Ansichten oder deren Typen. Tatsächliche Aufrufe oder Verwendungen dieser Typen erzeugen einen expliziten Generierungsfehler; der ungenutzte Import von `memory.vs` oder `core.vs` bleibt unterstützt.

[Runtime SDK](index.md)

## Referenzrückgaben und Auswertungslebensdauer

<a id="reference-return-lifetime"></a>

Wenn ein eine Referenz zurückgebender Aufruf als Wert gelesen wird, kopiert AOT diesen Wert, bevor der gespeicherte Empfänger freigegeben wird, einschließlich bei Aufrufen ohne Argumente. Referenzbindung bleibt von Wertkonvertierung und generischer Deduktion getrennt. Numerische Referenzen verwenden dieselbe Promotion, Verengungsprüfung und Überlaufprüfung wie gewöhnliche Werte. Eine Zuweisung über eine Referenz zurückgebende Methode wertet Empfänger und Argumente aus, ruft die Methode einmal auf und wertet dann die rechte Seite aus.

Ein lokaler Alias darf Empfängerspeicher für direkten Klassenfeldzugriff oder für eine aufgelöste, nicht überschreibbare Methode aufbewahren, die direkt ihr eigenes nicht-statisches Nicht-Referenzfeld zurückgibt. Der Empfänger, seine Basisklassen, Felder und bekannten abgeleiteten Typen dürfen keine Skriptbereinigung erfordern und keine opaken Ressourcen besitzen. Das erneute Binden des ursprünglichen Empfängers macht einen solchen Alias nicht ungültig. Referenzen auf gewöhnlichen globalen Speicher und direkte Struct-Empfänger bleiben unterstützt.

Das Aufbewahren von Feldspeicher in der VM verzögert die Skriptzerstörung nicht. AOT lehnt diese Klassenreferenzpfade daher explizit ab, wenn verwaltete Bereinigung erforderlich ist. Das Zurückgeben eines lokal aufbewahrten Alias, eines unbewiesenen Referenzursprungs oder einer Referenz, die vorgehaltenen Callable-Speicher verlässt, erfordert ebenfalls das VM-Backend; der Generator meldet den nicht unterstützten Fall.

Persistente indexierte Aliase und indexierte Referenzrückgaben erfordern verwaltete Speicherpfade. Persistente Referenzen, die aus temporären Wertempfängern gewonnen werden, erfordern ebenfalls verwaltete Besitzer. Diese Fälle werden von AOT explizit abgelehnt; verwenden Sie das VM-Backend.

Implizite Struct-Felder, einschließlich generischer Felder und Elemente standardinitialisierter fester Arrays, verwenden die reguläre Auswahl des Standardkonstruktors und führen den gewählten Konstruktorrumpf aus. Explizite Feldinitialisierer konstruieren ihre Werte direkt, ohne sie zuvor standardmäßig zu konstruieren.

## Compile-Verarbeitung und Quellcode-Metadaten

`FCodegenOptions::CompileProcessing` konfiguriert Quellcode- und Deklarationsprozessoren. Die Vorbereitung bewahrt jede Prozessorinstanz über Phasen hinweg, und vorbereitete Programme werden ausgegeben, ohne ihre Prozessoren erneut auszuführen. Quellcode-Metadaten zur Compile-Zeit und generierte Deklarationen können in C++ AOT einfließen. Laufzeitabfragen auf Quellcode-Metadaten (Annotationen, Kommentare, Deklarations-/Quellcodeknoten und Annotationsdefinitionen) erfordern die VM; die eigenständige C++-Emission meldet einen expliziten Fehler.

## Skript-Erweiterungen und Quellcode-Overlays

`FCppCodegenBackend` leitet `FCodegenOptions::ScriptCompileExtensions`, `SourceOverlays` und `StdlibSearchPaths` an den Core-Loader weiter. `EmitFromFile` verwendet dieselbe Einstiegs-Overlay-Auflösung wie Core/Session, einschließlich vollständig im Speicher bereitgestellter Einträge; ein leerer Pfad wird abgelehnt. `EmitFromSource` verwendet sein explizites Quellcode-Argument für den Einstieg und Overlays für Abhängigkeiten.

Compiler-Skripte werden nur während der Generierung ausgeführt. Das ausgegebene Geschäfts-C++ behält deren VM nicht bei und benötigt zur Laufzeit keine reinen Compiler-Bindungen. Geschäfts-Host-Bindungen benötigen weiterhin ihre Zielimplementierungen. Konfigurieren Sie reine Compiler-Bindungen, Steuerungen, Grenzwerte und Abhängigkeiten wie unter [Einbettung](embedding.md) beschrieben; Laufzeitabfragen auf Quellcode-Metadaten erfordern weiterhin die VM.

## Benutzerdefinierte Pair-Templates

Benutzerdefinierte `pair<T, U>`-Typen verwenden gewöhnliche generische Felder und Methoden. Wenn dieses Template mit zwei Parametern das Soft-Builtin ersetzt, lehnt eigenständiges AOT `entries()` auf Maps sowie die Iteration über Schlüssel-/Wertpaare ab; verwenden Sie für diese Operationen das VM-Backend. Das Iterieren über Map-Werte eines benutzerdefinierten Pair-Typs bleibt unterstützt.

<a id="cleanup-container-operations"></a>

Eigenständiges C++ AOT lehnt `array<T>.remove` / `remove_at` sowie indexierte Zuweisungen an `map<K,T>` / `ordered_map<K,T>` ab, wenn das Struct `T` eine Skriptbereinigung erfordert, einschließlich Bereinigung im Besitz seiner Felder oder Basistypen. Diese Einschränkungen gelten für die aufgeführten Operationen; VM, Mixed und JIT unterstützen sie vollständig.

Eigenständiges C++ AOT unterstützt das Aufbewahren oder Veröffentlichen von `this` einer Klasse während einer erfolgreichen Konstruktion. Schlägt die Konstruktion fehl, während eine andere Referenz den Empfänger noch hält, meldet das generierte Programm einen fatalen Fehler, statt über ein Skript-`catch` mit verzögerter Subobjekt-Bereinigung fortzufahren. Verwenden Sie das VM- oder Core-AOT-Backend, wenn dieser Fall eine verwaltete Wiederherstellung erfordert. Temporäre Referenzen, die beim Unwinding freigegeben werden, lösen diese Einschränkung nicht aus.

<a id="standalone-file-io"></a>

Unterstützte eigenständige C++-Dateioperationen akzeptieren UTF-8-Pfade und lehnen eingebettete NUL-Zeichen ab. Unter Windows erhalten lange absolute Pfade, einschließlich vollständiger UNC-Pfade, die native Langpfad-Behandlung; relative Pfade bleiben relativ und erhalten nicht automatisch ein Extended-Path-Präfix. Dateisystem-, Berechtigungs- und Betriebssystemgrenzen gelten weiterhin. Dies ist getrennt von den lexikalischen Pfadabfrageregeln in der [Grundlagen-Referenz](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/foundation.md).

Indexierte Referenzargumente erfordern ebenfalls Core-verwaltete Elementidentität. Eigenständiges C++-Quellcode-AOT lehnt sie ab, anstatt eine Referenz an Ersatzspeicher neu zu binden oder ein fehlendes Element nach der Ausführung späterer Argumente zu akzeptieren. Verwenden Sie für diese Aufrufe Core AOT, VM, Mixed oder JIT; gewöhnliche indexierte Lesevorgänge und Zuweisungen bleiben unterstützt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/aot.md) · [de-DE](aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
