# Einführung in VeroScript

VeroScript ist eine plattformübergreifende Skriptsprache für den eingebetteten Einsatz. Sie nutzt eine vertraute C++-ähnliche Syntax, verfügt jedoch über ein eigenes Typsystem, ein eigenes Modulsystem und eine eigene Laufzeitumgebung. Quelldateien verwenden die Dateiendung `.vs`.

Die native Laufzeitumgebung und die SDKs unterstützen Windows, Linux und macOS. Browser- und JavaScript-Hosts verwenden das [WebAssembly-SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md); Android und iOS nutzen die [experimentellen Mobiladapter](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md). Welche Komponenten, Ausführungs-Backends und Pakete verfügbar sind, hängt von Zielplattform und Produktversion ab; siehe [Installation und Distribution](../../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) sowie den jeweiligen SDK-Leitfaden für Bereitstellungsanforderungen.

VeroScript eignet sich immer dann, wenn Teile der Anwendungslogik unabhängig vom Host-Programm entwickelt, geprüft, ausgeführt und neu geladen werden sollen. Typische Einsatzbereiche sind Spiellogik, Editor-Werkzeuge, Automatisierungsaufgaben und Anwendungserweiterungen.

VeroScript ist weder eine Teilmenge von C++ noch ein Interpreter, der beliebigen C++-Quelltext ausführen kann. Syntax und Objektmodell sind zwar von C++ inspiriert, die Sprache definiert jedoch eigene Typsemantik, ein eigenes Speichermodell und eigene Laufzeitfunktionen.

## Ausführungsmodell

Ein Skript durchläuft vom Quelltext bis zur Ausführung im Allgemeinen folgenden Weg:

```text
.vs source file
  -> preprocessing
  -> lexical and syntactic analysis
  -> semantic analysis and compilation
  -> bytecode
  -> execution by the VeroScript VM
```

Der Präprozessor unterstützt bedingte Kompilierung, objekt- und funktionsähnliche Makros, Stringifizierung, Token-Verkettung und das Einbinden von Dateien. Der Compiler führt Typprüfung, Überladungsauflösung, Generik-Instanziierung, Vererbungsprüfungen und weitere semantische Analysen durch. Module werden mit `import` und `export` organisiert; der Modullader löst Modulpfade, implizite Importe, Paketabhängigkeiten und Importzyklen auf.

Die reguläre Ausführung basiert auf der virtuellen Maschine und nutzt standardmäßig das Mixed-Backend. Auf unterstützten Plattformen kann ein schnelleres Ausführungs-Backend verwendet werden, wobei die VM als Fallback verfügbar bleibt. VeroScript kann außerdem Bytecode-Caches erzeugen, um den Kompilierungsaufwand bei späteren Starts zu verringern.

Siehe [Befehlszeilenwerkzeug — Backend-Auswahl](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md#cli-backend-policy).

Die Leistung hängt von Arbeitslast und Backend ab. Messen Sie einen repräsentativen Release-Lauf, halten Sie Eingaben und Backend konstant und ermöglichen Sie eine normale Aufwärmphase, bevor Sie Schlüsse ziehen. Kompilierungs-Caches verringern die Kompilierungskosten beim Start; sie verändern nicht die Kosten der eigentlichen Arbeit des Skripts.

## Sprachumfang

Die folgende Tabelle bietet einen schnellen Überblick über die Sprache. Detaillierte Syntax und Regeln finden sich in der jeweiligen Sprachreferenz.

| Bereich | Hauptfunktionen |
| --- | --- |
| Primitive Werte | Ganzzahlen, Gleitkommazahlen, Wahrheitswerte, Zeichenketten, Wide-Strings, Enums und `nullptr` |
| Datenstrukturen | Arrays, Maps, Sets, Queues, Stacks, Deques, Priority Queues und Kanäle |
| Typsystem | `struct`, `class`, `interface`, Namensräume, Typaliase und Zugriffskontrolle |
| Objektorientierung | Vererbung, Schnittstellen, virtuelle Methoden, Überschreibungen, statische Member, Konstruktoren und Destruktoren |
| Generics und Überladungen | Generische Typen und Funktionen, `where`-, `requires`- und `concept`-Constraints, Standard-Typ-/Wertparameter sowie Funktions-, Methoden- und Operatorüberladung |
| Funktionen | Standardargumente, variadische Argumente, Referenzparameter, Referenzrückgaben, Referenzaliase, Funktionswerte, Lambdas und Referenz-Captures |
| Kontrollfluss | Bedingungen, Schleifen, `foreach`, `switch`, Sprünge, Marken und `return`-Anweisungen |
| Standardbibliothek | Zeichenketten, Pfade, Mathematik, Formatierung, Dateien, Ein-/Ausgabe und Nebenläufigkeit |

Verwenden Sie `struct` für Daten mit Wertsemantik und `class` für Daten mit gemeinsamer Identität und Lebensdauer. Schnittstellen, Vererbung, virtueller Dispatch und Generics sind die wichtigsten Mechanismen für wiederverwendbare Abstraktionen in Skripten.

## Ein Skript ausführen

Verwenden Sie das Befehlszeilenwerkzeug, um ein Skript direkt auszuführen:

```powershell
veroscript hello.vs
```

Häufig genutzte Befehle sind:

```powershell
# Check without executing
veroscript --check hello.vs

# Start debugging mode
veroscript --debug hello.vs

# Package as a runnable application
veroscript --emit-package app.vsapp hello.vs
```

Ein Skript sollte einen `main`-Einstiegspunkt bereitstellen. Der Einstiegspunkt kann `int` oder `void` zurückgeben. `int main` wird empfohlen, da der Rückgabewert als Exit-Code des Prozesses dient; `void main` wird weiterhin unterstützt und als erfolgreicher Abschluss behandelt. Die beiden gebräuchlichen Formen sind:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

```VeroScript
int main(string[] args)
{
	print(len(args));
	return 0;
}
```

Befehlszeilenargumente stehen über `args` zur Verfügung; der Skriptpfad selbst ist nicht in `args` enthalten.

VeroScript verwendet drei gängige Dateiformate: `.vsapp` ist ein ausführbares Anwendungspaket, `.vslib` ist ein Bibliothekspaket, das von anderen Skripten importiert wird, und `.vsbc` ist eine Bytecode-Cache-Datei. Ein Bibliothekspaket kann nicht direkt als Anwendung ausgeführt werden.

## Einbetten in einen C++-Host

Einer der Haupteinsatzbereiche von VeroScript ist das Einbetten in eine C++-Anwendung. Der Host kann Skripte laden oder kompilieren, Skriptfunktionen, Methoden und Konstruktoren aufrufen sowie Host-Funktionalität für Skripte bereitstellen. Zu den verfügbaren Bindings gehören native Funktionen, Host-Typen, Felder, Methoden, Operatoren, generische Typen und Typaliase.

`VeroScriptEngine` bietet High-Level-Einstiegspunkte zum Prüfen und Ausführen von Skripten. `VeroScriptSession` ist für Integrationen gedacht, die feinere Kontrolle über Module, Bindings und Laufzeitzustand benötigen. Der Host kann zudem Diagnose-, Ausgabe- und Debugging-Callbacks empfangen sowie Skripttypen, Felder und globale Variablen inspizieren oder ändern.

Nicht-C++-Hosts können die C11/C++17-ABI `VeroScriptInterop` verwenden. Sie bietet sprachübergreifende Aufrufe, Host-Bindings, Pakete, Reflexions-JSON, Serialisierung und Callbacks über opake Session- und Wert-Handles, ohne C++-Objektlayouts vorauszusetzen. Browser- und WebAssembly-Integrationen nutzen das separate `VeroScriptWebAssembly`-SDK mit TypeScript-Wrapper, Sprachkatalog-Erkennung, Prüfung und Ausführung im Arbeitsspeicher sowie virtuellen importierten Dateien.

Hot Reload ist opt-in und standardmäßig deaktiviert. Kompatible globale Variablen, Objekte, Container und Closures können migriert werden – einschließlich erfasstem `this` –, sofern Funktionsidentität sowie Namen und Typen der Captures kompatibel bleiben. Aktive Kanäle, inkompatible Typänderungen und geänderte Capture-Layouts werden abgewiesen. Native Host-Seiteneffekte liegen außerhalb der Skriptzustands-Transaktion.

## Werkzeuge und AOT

Die Sprachwerkzeuge teilen sich die Präprozessor- und semantischen Analysegrundlagen des Compilers. Sie liefern Diagnosen, Dokumentgliederungen, semantische Tokens, Navigation, Hover-Informationen, Vervollständigung, Signaturhilfe, Referenzsuche, Umbenennung und Formatierung. Der Debugger verwendet DAP und läuft über den VM-Pfad.

Für Bereitstellungen, die kein dynamisches Laden benötigen, kann das AOT-Backend C++17-Quelltext generieren und das Ergebnis an einen nativen Compiler übergeben. AOT- und VM-Ausführung sind unterschiedliche Bereitstellungsoptionen; welche geeignet ist, hängt von den Build-, Distributions- und Debugging-Anforderungen der Host-Anwendung ab.

## Versionshinweise

Dieses Dokument beschreibt die aktuellen öffentlichen Funktionen von VeroScript. Skripte, Bytecode-Caches, Pakete und Host-Bindings sollten kompatible Versionen verwenden.

VeroScript wahrt bewusst eine eigene Laufzeitgrenze. Die aktuelle Version bietet keine Skriptzeiger-Semantik; nachgestellte `requires (...)`-Klauseln, `concept`-Deklarationen, `template<Concept T>`-Kurzformen (im dokumentierten v1-Umfang), `__VA_OPT__` für variadische Makros, Referenz-Captures, Referenzrückgaben und Laufzeitreflexion sind öffentliche Funktionen, die den eigenen Typ- und Lebensdauerregeln von VeroScript unterliegen. Grafische Benutzeroberflächen liegen außerhalb der Kernlaufzeit.

Beginnen Sie auf der [Startseite der Dokumentation](../../../../../Resources/Docs/User/de-DE/index.md). Siehe [Sprachgrundlagen](language-basics/index.md) für Syntax und Semantik, [Standardbibliotheksreferenz](standard-library/index.md) für Bibliotheks-APIs und [Toolchain](../../../../../Resources/Docs/User/de-DE/toolchain/index.md) für Befehlszeile, Debugging, AOT, Host-Integration, WebAssembly/WASM und Interop-SDKs.

<a id="backend-selection"></a>

## Auswahl von Dienst-Backends

Wenn ein Host oder die CLI eine installierte oder bereitgestellte Modulumgebung übergibt, erbt ein ausgelassenes Backend `services.<service>.backend` dieser Umgebung. Ohne konfigurierte Auswahl probiert `auto` aktivierte Kandidaten in aufsteigender Reihenfolge der Backend-IDs aus und wählt die erste kompatible Factory, die erzeugt werden kann. Explizite IDs, Factories sowie Datei-/Verzeichnisangaben haben Vorrang; bei einem Fehler wird keine andere ID ausgewählt. IDs bezeichnen Dienst-Backends wie `asmjit`; Installationsnamen bezeichnen Pakete wie `vs-asmjit`.

`auto` überschreibt eine Umgebungsvorgabe explizit. `none` deaktiviert einen Dienst; ein explizit gespeicherter leerer Backend-Wert bedeutet ebenfalls deaktiviert. Ein ausgelassener Wert unterscheidet sich von einem leer gespeicherten Wert. Die im Produkt zusammengestellte VM dient nur als Fallback, wenn die automatische Paketauswahl keinen nutzbaren Interpreter findet. Ein fehlendes optionales JIT belässt Mixed auf der VM; erzwungenes JIT erfordert ein verfügbares kompatibles Backend. Ein erforderlicher Dienst meldet einen Fehler, wenn kein Kandidat funktioniert.

Die Auswahl erfolgt während der Factory-Erzeugung und -Vorbereitung, niemals während laufender Geschäftsausführung. Sie wiederholt nach einem Laufzeitfehler keine Operationen. Interpreter-Domänen bleiben nach Beginn der Ausführung unverändert. Kontingente, Abbruch, begrenzte Bereinigung, Debugging und Hot Reload behalten ihre bestehenden Ausführungsregeln bei. Factories und Instanzen behalten ihre Modul-/Umgebungseigentümer.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/introduction.md) · [de-DE](introduction.md) · [es-ES](../es-ES/introduction.md) · [fr-FR](../fr-FR/introduction.md) · [it-IT](../it-IT/introduction.md) · [ja-JP](../ja-JP/introduction.md) · [ko-KR](../ko-KR/introduction.md) · [pt-BR](../pt-BR/introduction.md) · [ru-RU](../ru-RU/introduction.md) · [zh-CN](../zh-CN/introduction.md) · [zh-TW](../zh-TW/introduction.md)
