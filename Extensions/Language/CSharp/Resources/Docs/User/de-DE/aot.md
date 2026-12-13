# C# AOT

`veroscript aot --target=csharp` konvertiert ein kompilierzeitgeprüftes VeroScript-Programm in C#-Quellcode. Die generierte Anwendung kann normal gebaut oder mit .NET NativeAOT veröffentlicht werden. Sie lädt zur Laufzeit kein `VeroScriptInterop` und ist vom verwalteten Einbettungs-SDK `VeroScriptCSharp` getrennt.

## Laufzeitgrenze

Das generierte Projekt zielt auf .NET 8 oder .NET 9. Der Host stellt das .NET-SDK bereit und wählt zur Build-Zeit zwischen frameworkabhängiger, eigenständiger oder NativeAOT-Veröffentlichung. VeroScript-Quellcode wird vor der Ausgabe von C#-Quellcode als ein einziger Modulgraph geprüft; der generierte Quellcode hängt nach der Generierung nicht mehr von einer VeroScript-Installation ab.

## Einzeldatei-Ausgabe

```powershell
veroscript aot --target=csharp app.vs -o Program.cs
```

Verwenden Sie `-I`/`--import-path` für Anwendungsmodule, die nicht neben der Einstiegsdatei liegen:

```powershell
veroscript aot --target=csharp -I modules app.vs -o Program.cs
```

Die Ausgabe ist eine C#-Quelldatei, keine ausführbare Datei. Fügen Sie sie einem SDK-Projekt hinzu, das auf `net8.0` oder `net9.0` zielt, und bauen oder veröffentlichen Sie sie anschließend mit `dotnet`. Die Ausgabedatei wird erst nach erfolgreicher Generierung ersetzt.

## Quellbündel

Für deterministische Mehrdatei-Ausgaben verwenden Sie `--output-dir` und `--bundle-name`:

```powershell
veroscript aot --target=csharp app.vs --output-dir generated --bundle-name App
dotnet publish generated/App.csproj -c Release -r win-x64 --self-contained true
```

Das Bündel enthält `App.runtime.g.cs`, `App.program.g.cs`, `App.entry.g.cs`, `App.csproj` und `App.manifest.json`. Das Manifest hält die Liste der generierten Dateien und die Reihenfolge der Kompilierungseinheiten fest. Die Dateien sind gewöhnliche Partial-Class-Einheiten; es sind weder textuelle Includes noch Laufzeitabhängigkeiten zur Generierungszeit erforderlich.

<a id="aot-project-inputs"></a>

### Host-Eingaben in generierten Projekten

Die generierte `.csproj`-Datei verwendet `EnableDefaultCompileItems=false`: Es werden ausschließlich ihre expliziten `Compile`-Elemente kompiliert. Fügen Sie die ursprünglichen verwalteten Host-Deklarationen und die generierte AOT-Brücke als zusätzliche Projekteingaben hinzu; das bloße Ablegen dieser Dateien neben dem Projekt bindet sie nicht automatisch ein. Die Partial-Class-Implementierung der Brücke muss zusammen mit dem generierten Programm in derselben Assembly kompiliert werden. Behalten Sie jede im Manifest aufgeführte generierte Kompilierungseinheit bei. Live-VM-Registrierungsquellcode ist ein separates SDK-Integrationsartefakt.

Das erneute Generieren des Bündels ersetzt die generierte Projektdatei. Fügen Sie Ihre zusätzlichen `Compile`-Elemente nach der Neugenerierung erneut hinzu oder binden Sie die generierten Einheiten und Host-Eingaben aus einem anwendungseigenen Projekt heraus ein. Siehe das [Bindungs-Tutorial](../../../../../../../Resources/Docs/Tutorials/de-DE/csharp/01-csharp-source-tools.md) für konkrete Pfade und die Build-Reihenfolge.

## Unterstützte Grenze und bewusste Ausschlüsse

Das Backend unterstützt skalare Werte und Zeichenketten, veränderliche `pair`, `auto`, dynamische Arrays, Maps, geordnete Maps, Multi-Maps, geordnete Multi-Maps, Sets, Multi-Sets, geordnete Multi-Sets, Queues, Priority-Queues, Stacks, Deques, freie Funktionen, uneingeschränkte offene Generics, Standardwerte, Variadics, Überladungen, beschreibbare `ref`-Parameter, Erweiterungsaufruf-Syntax, Namespaces, `using namespace`, Enums, globale Variablen, Importe, strukturierten Kontrollfluss, `switch`, Labels und Sprünge, `throw` mit Skriptwerten, typisiertes/Referenz-/Catch-all-`try`/`catch`/`finally`, geprüfte Arithmetik, Quellzeilenabbildung sowie die Quellmodule für Algorithmen, Numerik und deterministischen Zufall. Funktionswerte und indirekte Aufrufe, Ausdrucks-/Block-Lambdas, Wert-/Referenz-/gemischte Captures, `ref`/`in`-Callable-Parameter, referenzrückgebende Delegates, Skriptklassen und Wert-Structs, Felder, Konstruktoren, Instanz-/statische/virtuelle Methoden, einfache Klassenvererbung, uneingeschränkte generische Objekttypen, Referenzrückgaben und lokale Referenzaliase werden ebenfalls unterstützt.

Dies umfasst vorzeichenbehaftete 8-Bit-`char`-Literale, lokale Deklarationsgruppen desselben Typs, `do`/`while` sowie klassische `for`-Initialisierer- oder Schrittausdruckslisten. Gewöhnliche und rohe Zeichenketten bewahren ihre exakte VeroScript-Bytesequenz, einschließlich isolierter Bytes durch `\xNN`; Unicode-Zeilenumbruch-Skalare werden als Escape-Sequenzen ausgegeben, sodass sie weder generierte C#-Literale noch Quellpositionskommentare ungültig machen können.

Generische Typparameter sowie lexikalisch überdeckende lokale Variablen, Felder, Schleifen-/Catch-Bindungen und Lambda-Parameter erhalten hygienische C#-Namen. Ein Initialisierer wird gegen die vorausgehende VeroScript-Umgebung ausgegeben, bevor seine neue Bindung sichtbar ist, selbst dort, wo C# sie sonst an sich selbst binden oder die Verschachtelung ablehnen würde.

In einer Konstruktor-Feldinitialisiererliste innerhalb eines offenen generischen Typs unterstützt das C#-Ziel die direkte `T`-zu-`T`-Initialisierung. Das Konstruieren eines uneingeschränkten Feldtypparameters mit null oder mehreren Argumenten wird während der AOT-Ausgabe abgelehnt; verwenden Sie einen konkreten Feldtyp oder konstruieren Sie den Wert vor der Übergabe als `T`.

Host-Klassen, Structs, Enums, Konstruktoren, Methoden, Felder/Eigenschaften, statische Konstanten, Skalar-/Zeichenketten-/Enum-/Host-Werte, `ref`/`in`/`out` und direkt kompatible primitive verwaltete Container aus Binding Catalog v1 können über `--binding-catalog` und die generierte AOT-Brücke abgesenkt werden. Die Brücke verwendet direkte verwaltete Aufrufe und benötigt keine Laufzeitreflexion. Veränderliche Struct-Instanzmember und ungültige beschreibbare `ref`-Ziele werden abgelehnt, statt mit verlustbehafteter Semantik ausgegeben zu werden.

Lambda-Parameter und Rückgabetypen können explizit angegeben oder aus einem `fn(...) -> T`-Ziel abgeleitet werden. Capture-Factories bewahren VeroScript-`[=]`-Schnappschüsse; `[&]` und explizite `&name`-Captures verwenden verwaltete Closure-Zellen. Wenn ein Lambda ein Instanzmember verwendet, behält ein erfasstes Klassen-`this` den Empfänger bei und sieht spätere Feldänderungen, während ein erfasstes Struct-`this` ein Wertschnappschuss ist. Verschachtelte Lambdas bewahren den bereits erfassten Empfänger. Ein captureloses Lambda kann `this` nicht verwenden. Nicht unterstützte Delegate-Formen erhalten generierte Delegate-Deklarationen, sofern sie weiterhin durch den AOT-Vertrag darstellbar sind.

Diese Einschränkungen sind beabsichtigt: Der Emitter meldet eine Diagnose, statt die Semantik stillschweigend zu verändern.

## Bewusste Ausschlüsse

Schnittstellen und Schnittstellenimplementierungen, mehrfache konkrete Klassenbasen, nicht-öffentliche Vererbung oder Struct-Vererbung, deterministische Destruktoren, `friend`-/`using`-Member-Deklarationen, eingeschränkte oder mit Standardwerten versehene generische Typparameter, Member-Überladungen, die sich nur durch Methoden-`const` oder beschreibbare versus schreibgeschützte Referenzrichtung unterscheiden, vorkompilierte Rümpfe, Map-Destrukturierung, Referenz-`foreach`, native Arrays fester Größe, Host-Operatoren/-Indexer, generische Host-Member, Inkrement/Dekrement von Host-Eigenschaften sowie Host-Container, die eine Elementkonvertierung erfordern, werden abgelehnt. Postfix-Inkrement/-Dekrement ist auf lokale oder globale Variablen beschränkt. Zusammengesetzte L-Werte mit Nebenwirkungen und zusammengesetzte Zuweisungen an Host-Eigenschaften mit nicht-lokalen Empfängern werden abgelehnt. Doppelte abgeflachte Typnamen über Module hinweg müssen umbenannt werden.

`concurrent.vs`, rohe `channel<T>`, `task<T>` und `task_group<T>` werden von C# AOT nicht unterstützt. Verwenden Sie das [C#-SDK](index.md) mit der nativen VM, wenn das Programm die Nebenläufigkeits-Standardbibliothek benötigt.

## Wahl zwischen C# AOT und dem C#-SDK

Verwenden Sie C# AOT, wenn ein generiertes C#-Projekt oder eine NativeAOT-Ausführungsdatei das Lieferartefakt ist. Verwenden Sie das [C#-SDK](index.md), wenn der Host die native VM, Laufzeit-Nebenläufigkeit, dynamisches Laden, Host-Bindungen, Reflexion, Abfangen (Interception), Mutations-Callbacks, Pakete oder JIT-Diagnosen benötigt.

Verwenden Sie für C#-Deklarationen das [C#-Frontend](frontend.md) und [C# BindGen](bindgen.md), um den Katalog und bei Bedarf die reflexionsfreie AOT-Brücke zu erzeugen, die von diesem Backend konsumiert wird.

C#-AOT-Konvertierungen von Gleitkomma- in Ganzzahlen schneiden gegen Null ab und prüfen den Binärwert vor dem Cast gegen den Zielbereich. Sie bewahren darstellbare 64-Bit-Ganzzahlwerte ohne Dezimalrundung. Vorzeichenlose Ziele lehnen negative Eingaben ab, einschließlich negativer Bruchteile; NaN, Unendlich und Werte außerhalb des Bereichs schlagen fehl.

<a id="aot-floating-conversions"></a>

C# AOT bewahrt bei der Konvertierung von Ganzzahlen nach `float` die Core-Konvertierung über `double`, einschließlich gemischter Arithmetik und zusammengesetzter Zuweisungen. Gemischte Gleitkommavergeiche verwenden `double`-Operanden; Gleitkomma-Rest löst den Core-Fehler aus, dass Modulo nur für Ganzzahlen definiert ist.

## Laufzeit-Speicherunterstützung

Eigenständiges AOT unterstützt derzeit keine `std::memory`-Abfragen, Puffer, Ansichten oder deren Typen. Tatsächliche Aufrufe oder die Verwendung dieser Typen erzeugen einen expliziten Generierungsfehler; das Importieren ungenutzter `memory.vs` oder `core.vs` bleibt unterstützt.

[Laufzeit-SDK](index.md)

## Deklarationsvorbereitung und Capture-Grenzen

Die C#-Generierung nutzt die Core-Deklarationsvorbereitung, einschließlich Out-of-line-Definitionen und generierter Methoden. Native Hosts können Annotationsprozessoren über `FCodegenOptions.AnnotationProcessing` bereitstellen, wenn sie `FCSharpCodegenBackend` verwenden; Prozessorcode muss während der Generierung gültig bleiben.

Wert-erfasste Bindungen sind standardmäßig schreibgeschützt. Ein `mutable`-Lambda bewahrt Änderungen an seinen eigenen Captures zwischen Aufrufen; kopierte Funktionswerte teilen sich die Umgebung, während separate Auswertungen unabhängige Umgebungen erzeugen. Wert-Initialisierer-Captures werden einmalig von links nach rechts im umschließenden Gültigkeitsbereich ausgewertet. Das Erfassen einer `const`-Bindung über ihren gewöhnlichen Namen bewahrt ihren Schreibschutzstatus. Skalare lokale `static`-Variablen werden bei der ersten Verwendung initialisiert und teilen sich den Speicher pro Deklaration, auch über Closures aus demselben Lambda-Ausdruck hinweg; generische Instanziierungen und generierte Einstiegsaufrufe haben getrennten Zustand. Eine fehlgeschlagene Initialisierung kann erneut versucht werden, und rekursive Initialisierung schlägt fehl. Initialisierte Referenz-Captures, nicht-skalare lokale `static`-Variablen sowie der Zugriff auf eine lokale `static`-Variable einer umschließenden Funktion aus einem verschachtelten Lambda erfordern den Core-Laufzeitpfad und werden von der eigenständigen C#-Generierung abgelehnt.

Eigenständiges C# AOT unterstützt Abfragen von Konsolenfähigkeiten, Abmessungen, Farbe, Cursor und Löschoperationen. Umgeleitete Ausgaben melden keine Steuerungsmöglichkeiten und geben keine Escape-Sequenzen aus. Die Einstiegsgrenze stellt die ursprünglichen Windows-Konsolenattribute und den Cursorzustand wieder her; andere Terminals setzen den Stil zurück und blenden den Cursor nach Stil-/Sichtbarkeitsänderungen wieder ein, auch bei Skriptfehlern.

C# AOT teilt einen einzigen generierten Delegate-Typ für äquivalente primitive Aliase in Callable-Signaturen, einschließlich Referenzparametern/-rückgaben und verschachtelten Wertcontainern. `long`/`int64` und `unsigned long`/`uint64` bleiben äquivalent; Vorzeichenbehaftetheit, Breite, nominale Objektidentität sowie `ref`/`const ref`-Qualifizierer bleiben getrennt.

## Benutzerdefinierte Pair-Templates

Benutzerdefinierte `pair<T, U>`-Typen verwenden gewöhnliche generische Felder und Methoden. Wenn dieses zweiparametrige Template das Soft-Builtin ersetzt, lehnt eigenständiges AOT `entries()` auf Maps sowie die Schlüssel-/Wert-Paar-Iteration ab; verwenden Sie für diese Operationen das VM-Backend. Das Iterieren über Map-Werte eines benutzerdefinierten Pair-Typs bleibt unterstützt.

Optionsfähige Dateigenerierung (`FCSharpCodegenBackend.EmitFromFile` und `EmitCSharpSourceBundleFromFile`) lädt den Einstiegspunkt und Importe über den Core-Modullader. Unveränderliche Modulumgebungen und `SourceOverlays` gelten auch für virtuelle Einstiegspfade. Eigenständige Ausgabe lehnt native Paketverträge ab, die einen Ziellaufzeitadapter erfordern.

Die optionsfähige Überladung `EmitCSharpSourceBundleFromProgram` verwendet ebenfalls den veröffentlichten Bindungskatalog der Modulumgebung und lehnt widersprüchliche explizite Kataloge ab.

Der generierte Einstieg initialisiert statische Skriptdaten und globale Variablen in der vom Compiler aufgezeichneten Reihenfolge innerhalb der Ausführungsfehlergrenze vor `main`. Ausnahmen in Initialisierern und `exit` verwenden dieselbe Behandlung wie die Einstiegsausführung. Frühe Lesezugriffe oder Referenzen auf Nicht-`int`-Speicher vor der Initialisierung erfordern die Core-Laufzeit: dessen roher Nullwert lässt sich durch typisierte C#-Felder nicht originalgetreu darstellen. Die Startprüfung verfolgt statisch bekannte Aufrufe und direkte Callable-Bindungen. Unaufgelöste Start-Callable-Ziele, solange solcher Speicher uninitialisiert bleibt, werden abgelehnt; das bloße Erstellen eines verzögerten Callables bleibt unterstützt. Geradlinige Schreibzugriffe vor einem frühen Lesezugriff und gewöhnliche Null-Vorwärtslesezugriffe auf `int` bleiben unterstützt.

Nach erfolgreicher Core-Kompilierung werden übermäßig tiefe Start-Funktionsaufruf- und Typinitialisierer-Graphen mit einer Diagnose abgelehnt, die die Core-Laufzeit erfordert. Dies begrenzt den nativen Inspektionsstack des Generators; gewöhnliche Rekursion und sequenzielle Startaufrufe bleiben unterstützt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/aot.md) · [de-DE](aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
