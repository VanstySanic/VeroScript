# Skript-Kompilierungserweiterungen

Kompilierungserweiterungen sind gewöhnliche VeroScript-Module, die `std::compiler` verwenden, um Annotationsdokumentation und Prozessoren zu registrieren. Der Kern lädt sie vor der Verarbeitung des Geschäftsquelltexts. Die Laufzeitausführung verwendet den erzeugten Geschäfts-Bytecode.

## Laden und Registrieren

Platzieren Sie einen literalen Erweiterungsimport am Anfang des Geschäftseinstiegs – nach optionalen Kommentaren, Leerzeichen, BOM oder früheren Compiler-Importen:

```vs
import compiler "builder.vs";
```

Ein gewöhnlicher `import` stellt Hilfscode bereit; `import compiler` führt die Registrierung aus und drückt Registrierungsabhängigkeiten aus. Zyklen werden abgewiesen. Spätere Geschäftsmodule dürfen nur Erweiterungen verwenden, die bereits durch den Einstieg oder die Host-Konfiguration geladen wurden. Erweiterungen können sich nicht auf ihre eigene unregistrierte Syntax stützen.

Hosts übergeben `FCompileOptions::ScriptCompileExtensions.Roots` (`Path` und optional `RegistrationEntry`). Lader, C++-Session und Codegen teilen diese Konfiguration. `bAllowSourceImports=false` deaktiviert die Quellaktivierung, behält jedoch konfigurierte Roots bei. Quell-Overlays, Importpfade und Standardbibliotheks-Stammverzeichnisse nutzen den bestehenden Lader.

Eine Erweiterung importiert `compiler.vs` und exportiert ihren Root-Registrierungseinstieg:

```vs
import "compiler.vs";
export void register_extension(std::compiler::registration reg) {}
```

Eine Prozessor-Factory nimmt keine Argumente entgegen und gibt `fn(std::compiler::context,std::compiler::output)->void` zurück. Jede Kompilieraufgabe erzeugt einen frischen VM-Zustand, registriert einmal und erzeugt ihre Factories einmal. Callbacks behalten ihren Aufgabenzustand über Phasen hinweg. Native und Skript-Prozessoren teilen sich Reihenfolge- und Konfliktprüfungen. Dokumentationsregistrierung allein besitzt kein ausführbares Verhalten.

## Dienste und Eigentümerschaft

Der Kontext stellt Phase, Ereignis, Modul, Deklarationen, Typen, Parameter, Standardwerte, Modifizierer, Generics, Annotationen, Kommentare und Quellbereiche bereit. Die Ausgabe unterstützt `add_declaration`, `edit_source`, `replace_declaration`, `complete_body`, `replace_body`, `set_metadata`, `report_diagnostic` und `submit_operation`. Die vollständige Operation trägt Kind-Metadaten und Ursprungszuordnungen. Sie durchläuft weiterhin Kern-Berechtigungs-, Snapshot-, Konflikt- und Semantikprüfungen.

Registrierung, Kontext-Dienstzugriff und Ausgabe sind nur während ihrer jeweiligen Aufrufe gültig. Besessene schreibgeschützte Werte dürfen zurückbehalten werden; abgelaufene Gültigkeitsbereiche können spätere Batches nicht bearbeiten. UTF-8-Bytebereiche dürfen keine Zeichen aufspalten. Generics werden einmal zur Deklarationszeit verarbeitet und danach normal substituiert. Benutzerimplementierungen, virtuelle Überschreibungen und Standardrümpfe folgen der gemeinsamen Pipeline.

Initialisierung, Registrierung, Factories und Callbacks teilen sich ein Gesamtbudget für Instruktionen/Zeit sowie eine Abbruchsteuerung. Kompilier-VMs verbieten Konsole, direkten Datei-/Umgebungszugriff, Tasks, Verzeichniswechsel, native Adressen und Uhren. Hosts stellen zusätzliche native Bindings explizit bereit; nicht deklarierter Nichtdeterminismus deaktiviert die Wiederverwendung vorbereiteter Ergebnisse. Dies ist keine vollständige Sandbox für nicht vertrauenswürdigen nativen Code.

Konfiguration und `read_dependency` liefern besessene schreibgeschützte Werte zurück. Ressourcenpfade sind relativ zum aktiven Erweiterungs-Stammverzeichnis. Quelltext, Paketbytes, Konfiguration, Dienstverträge sowie vorhandene oder fehlende Abhängigkeiten fließen in die Cache-Validierung ein.

## Pakete und Integration

`CompileScriptCompileExtensionSource` kompiliert eine Erweiterung, ohne die Registrierung auszuführen. Erstellen Sie ein Bibliothekspaket und kopieren Sie `CompileExtensionManifest` in die Paketoptionen. Beim Laden werden Einstieg, Version, Dienst-Fingerabdruck, Bindings und Abhängigkeiten vor der Initialisierung validiert. Offene generische Geschäftspakete spielen generierte Operationen erneut ab, ohne die erzeugende Erweiterung auszuführen.

C++-Hosts verwenden die Optionen `ScriptCompileExtensions`; C nutzt `vs_interop_session_set_script_compile_options`; C# verwendet `SetScriptCompileExtensions` und Python `set_script_compile_extensions`. Änderungen an der Session-Konfiguration erfordern eine inaktive Session auf ihrem Ersteller-Thread. Die CLI unterstützt `--compiler-extension`, `--compiler-config`, `--no-compiler-imports`, `--compiler-instructions`, `--compiler-timeout` und `compiler-package source.vs output.vslib`.

Werkzeuge und Quell-AOT teilen sich das vorbereitete Programm des Kerns; eigenständige Ausgaben behalten die Prozessor-VM nicht bei. JIT führt das Geschäftsprogramm aus, während Kompilierungserweiterungen stets die VM verwenden. Vorbereitete Caches revalidieren Verarbeitungskonfiguration und Abhängigkeiten ebenso wie den eigenen Quell-/Importschlüssel des Hosts.

Beim rein quellbasierten Bootstrap mit vollständigen Nachweisen über gelesene Quellen und aufgelöste Importe kann der Cache-Abgleich den Inhalt von Overlays ignorieren, die der Bootstrap nicht gelesen hat. Die Wiederverwendung prüft dennoch die tatsächlich gelesenen Quellen und löst die aufgezeichneten Importe erneut auf. Sind die Nachweise unvollständig oder besitzt der Bootstrap binäre Abhängigkeiten, müssen sämtliche Overlay-Inhalte übereinstimmen. Ein Treffer belastet das aktuelle Budget für Konstantenauswertung dennoch mit der Bootstrap-Arbeit.

Beispiele: [builder.vs](../../../Examples/ScriptCompileExtensions/builder.vs), [main.vs](../../../Examples/ScriptCompileExtensions/main.vs).

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/script-compile-extensions.md) · [de-DE](script-compile-extensions.md) · [es-ES](../es-ES/script-compile-extensions.md) · [fr-FR](../fr-FR/script-compile-extensions.md) · [it-IT](../it-IT/script-compile-extensions.md) · [ja-JP](../ja-JP/script-compile-extensions.md) · [ko-KR](../ko-KR/script-compile-extensions.md) · [pt-BR](../pt-BR/script-compile-extensions.md) · [ru-RU](../ru-RU/script-compile-extensions.md) · [zh-CN](../zh-CN/script-compile-extensions.md) · [zh-TW](../zh-TW/script-compile-extensions.md)
