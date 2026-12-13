# Technische Dokumentation zu VeroScript WebAssembly

Dieses Verzeichnis dokumentiert das UI-freie WebAssembly-SDK. Es ist an
`VeroScriptWebAssembly.h`, `VeroScriptWebAssemblyC.h`, die TypeScript-Bindungen, den Emscripten-Build
und Browser-Tests gebunden. Es dokumentiert keinen Editor, keine HTML-Anwendung, kein CSS-Framework
und kein Frontend-Produkt.

## Öffentliche Schnittstellen

Das WebAssembly-Modul verfügt über drei zusammengehörige Schnittstellen:

- Die C++-API `VeroScript::WebAssembly::FRuntime` ist der implementierungsnahe Wrapper.
- Die WebAssembly-C-ABI stellt opake Laufzeit-Handles, Ergebnisstrukturen, virtuelle Dateieingaben,
  Sprachauswahl, Erkennung verfügbarer Kataloge und Ausführungsoperationen bereit.
- Das generierte TypeScript-Modul und die Deklarationsdateien bilden die browserseitige
  SDK-Schnittstelle und müssen in Parität mit den C- und C++-Verträgen bleiben.

Die WebAssembly-Laufzeit hängt vom Sprach-Core, der C++-Host-API sowie gemeinsamen
Standardbibliotheks- und Lokalisierungs-Assets ab. Sie darf keinen zweiten Sprach- oder
Bytecode-Versionsvertrag einführen.

## Ausführungsrichtlinien

Siehe [WebAssembly-ABI, Artefakte und Release-Vertrag — Programm- und Eingabefähigkeiten](release-contract.md#web-execution-policy).

Die veröffentlichte Basislinie kündigt keine Worker-Threads auf Skriptebene an. Ein
unbegrenztes Skript wird gestoppt, indem sein besitzender Web Worker beendet wird. Interaktive
Eingabe hält die Laufzeit an, während der Provider auf Eingabe wartet; pro Wasm-Modul darf
nur eine interaktive Ausführung gleichzeitig aktiv sein.

## Artefakt- und Bindungsregeln

Die Standardbibliothek und Lokalisierungskataloge sind im generierten virtuellen Dateisystem
eingebettet. Der Release-Artefaktsatz, die generierten Deklarationen und die
Bindungsparitätsprüfungen bilden einen einzigen Vertrag. Jede Änderung an `VeroScriptWebAssemblyC.h`,
TypeScript-Bindungen, Ergebnisfeldern, Backend-Namen, Sprachkennungen oder generierten
Dateinamen erfordert die gleichzeitige Aktualisierung der Paritäts- und Browser-Tests.

Die Sprachauswahl verwendet kanonische BCP-47-Kennungen, die aus den eingebetteten Katalogen
ermittelt werden. Die Implementierung darf die Anzahl unterstützter Sprachen nicht hart kodieren.
Katalogschlüssel, API-Bezeichner, Backend-Namen, Diagnosen und Versionswerte werden niemals übersetzt.

## Details zur Laufzeit-API

`createVeroScriptRuntime()` erzeugt die Asyncify-fähige Laufzeit für interaktive
Eingabe, während `createFastVeroScriptRuntime()` die bevorzugte Factory mit geringer Latenz ist,
wenn alle Eingaben vorab bereitgestellt werden. `runSource` ist nach der Modulerstellung synchron;
`runSourceInteractive` gibt ein Promise zurück und hält den VM-/Skriptzustand angehalten,
während der Provider auf Eingabe wartet. Pro Wasm-Modul darf nur eine interaktive Ausführung
aktiv sein. Ausnahmen im Provider weisen das Promise zurück, nachdem die Laufzeit ihren
Eingabewartezustand sicher verlassen hat.

`runSource` akzeptiert einen Dateibezeichner, optionale Quell-Overlays, Standardeingabe,
Skriptargumente und ein ausgewähltes Backend. Die Einstiegspunkte `void main(string[] args)`
und `int main(string[] args)` werden unterstützt; ein ganzzahliges Ergebnis ungleich Null gilt
weiterhin als erfolgreicher Lauf und wird als `exitCode` zurückgegeben. Eingebettete NUL-Eingaben
werden abgelehnt. `spawn` gehört nicht zur veröffentlichten Browser-Basislinie, sodass ein
versuchter Skript-Worker die strukturierte Fehlerdiagnose meldet, anstatt das Wasm-Modul aufzuhängen.

Wenn das Artefakt `supportsCompiledPrograms` meldet, parst und kompiliert `compileSource`
einen Quellgraphen einmalig und gibt ein besessenes `VeroScriptProgram` zurück.
Wiederholte `run`-Aufrufe nutzen einen frischen Ausführungszustand und verwenden dabei das kompilierte
Programm wieder; `runInteractive` steht nur beim Asyncify-fähigen Artefakt zur Verfügung.
Programme müssen vor ihrer Laufzeit freigegeben werden, und die Freigabe der Laufzeit gibt
alle verbleibenden Programm-Handles frei. Die Unterstützung kompilierter Programme ist eine
Artefaktfähigkeit, keine neue Bytecode- oder Sprachversion.

## Detailseiten

- [WebAssembly-Laufzeit und -Bindungen](runtime-and-bindings.md)
- [WebAssembly-ABI, Artefakte und Release-Vertrag](release-contract.md)
- [WebAssembly-Build- und Artefaktvertrag](build-and-artifacts.md)

## C-ABI-Laufzeit- und Programm-Handles

Das C-ABI-Laufzeit-Handle wird jeweils von genau einem Aufrufer gesteuert. Der von einem
ergebnisproduzierenden Aufruf zurückgegebene Zeiger gehört der Laufzeit bis zur nächsten
Operation, die dieses Ergebnis ersetzt, oder bis zur Zerstörung der Laufzeit. Während eines
Asyncify-Eingabewartezustands sind zustandsbehaftete Getter und Textoperationen nicht verfügbar;
Hosts müssen nach Abschluss des interaktiven Aufrufs erneut anfragen.

`vero_web_supports_threads` meldet, ob das Artefakt mit pthread-gestützter Skript-Nebenläufigkeit
gebaut wurde. Das Standard-Browser-Artefakt verwendet stattdessen unabhängige Web Worker für
nebenläufige Programme. Diese Fähigkeit ist getrennt von den SDK-Flags
`supportsInteractiveInput` und `supportsCompiledPrograms`.

Die Kontext-Einstiegspunkte akzeptieren ausgeliehene Pfad-/Quellpaare virtueller Dateien. Der
Kompilierungs-Einstiegspunkt erzeugt ein von der Laufzeit besessenes Programm-Handle; `run_program`
und `run_program_interactive` verwenden dessen kompiliertes Modul mit frischem Ausführungszustand wieder.
`vero_web_destroy_program` gibt dieses Handle frei und muss aufgerufen werden, bevor eine
programmbesitzende Laufzeit verworfen wird, wenn deterministische Bereinigung erforderlich ist.

## Maßgebliche Quelle

Verwenden Sie die öffentlichen WebAssembly-Header, `Bindings/`, die native WebAssembly-Implementierung,
die Emscripten-Build-Skripte, das Artefakt-Audit, die Deklarationsparitätsprüfungen, Smoketests
und Browser-Tests als maßgebliche Quelle. Dieses Dokument muss bei jeder Änderung an
WebAssembly-ABI, generierten Artefakten, Ausführungsrichtlinien, Eingabe-Providern, Abbruch oder
Asset-Paketierung mit aktualisiert werden.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
