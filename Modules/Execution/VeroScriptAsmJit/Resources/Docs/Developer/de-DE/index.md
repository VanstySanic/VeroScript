# Backend-Wartung

Siehe [Core-JIT-Dienste und Nebenläufigkeit](../../../../../../../VeroScript/Resources/Docs/Developer/de-DE/jit-and-concurrency.md#native-abi-version).

Core verantwortet den Ausführungsvertrag, die öffentlichen JIT-Verträge, Laufzeitdienste, Validierung, Planung sowie die Generationsabrechnung. Konkrete IR, Lowering, native Code-Emission, portable lineare Ausführung und die Speicherung ausführbarer Artefakte gehören zu `Modules/Execution/VeroScriptAsmJit`, nicht zu Core. `Private/JitSupport` implementiert den generischen Cache und Modullader. Fingerabdrücke öffentlicher Header sowie der Handshake zwischen Compiler, STL, Laufzeit und Plattform – nicht allein die Produktversion – bestimmen die binäre Backend-Kompatibilität. Der Bytecode-Interpreter gehört zum eigenständigen Modul `VeroScriptBytecodeVm`.

## Build und ABI

`VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` baut Core ohne das konkrete Backend. Setzen Sie die Option auf `ON`; `VEROSCRIPT_ENABLE_ASMJIT=ON` aktiviert die native Code-Emission, während `OFF` die portable lineare Ausführung beibehält. Quellcode-Hosts verlinken `VeroScriptAsmJit` und injizieren `CreateAsmJitBackendFactory()`. `VeroScriptAsmJitBackend` erstellt ein separates gemeinsam genutztes Modul ohne eigene Kopie von Core. Importierte Emitter-Targets benötigen bei Bedarf kompatibles PIC, und deren Eigentümer stellt gemeinsam genutzte Abhängigkeiten bereit. Dynamisches Laden unter Windows erfordert `/MD` oder `/MDd`.

```cmake
target_link_libraries(MyHost PRIVATE VeroScriptAsmJit)
```

## Laufzeitverträge

Halten Sie die Kompilierungszustände `Ready / Unsupported / Deferred / Failed` und die Aufrufzustände `NotEntered / Returned / ControlTransfer / Failed` strikt getrennt. Nur `NotEntered` erlaubt eine erneute Ausführung in der VM (VM-Replay). Core validiert Eigentümerschaft, Dienste und Budgets vor der Veröffentlichung. Ausführbare Artefakte behalten die Eigentümerschaft an Code und Modulen; Aufrufkontexte, Frames und Werte werden nur während ihrer Aktivität ausgeliehen. Beschaffen Sie Views nach verschachtelten Aufrufen erneut. Aktive Fehler-, Steuerungs- und Callback-Flags müssen bei jeder Fast-Path-Entscheidung neu ausgelesen werden.

Voraussetzungen für die Code-Wiederverwendung in Sessions, gesteuerte Ausführung, Aufbewahrungsgrenzen und Abrechnung werden unter [C++ Session](../../../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/de-DE/session.md#session-jit-cache) gepflegt.

## Release-Prüfungen

Der POD-Handshake `veroscript_jit_query` prüft API, Fingerabdruck öffentlicher Header, Compiler/STL, C++-Modus, Laufzeit und Plattform, bevor eine C++-Factory erzeugt wird. Bewahren Sie die Lebensdauer der Bibliothek über Factories, Worker und ausführbare Artefakte hinweg. Testen Sie Core ohne Backend, injizierte benutzerdefinierte Verträge, inkompatible Bibliotheken, explizite Datei-/Verzeichnisauswahl, Fallback ohne Replay, Ressourcenrückgewinnung sowie die Invalidierung des Session-Caches. Verpacken Sie mit `package-veroscript-jit.py`; eigenständige Backend-Versionen lockern die ABI-Übereinstimmung nicht. iOS-Geräte und -Simulatoren verbieten dynamisches Laden und native Code-Emission; statisch injizierte portable Backends erfordern eine eigene Validierung.

Der Gradle-Build der Android-AAR liest `businesses.Jit` aus [ReleaseVersions.json](../../../../../../../Resources/Tools/Packaging/ReleaseVersions.json). `-PveroscriptAsmJitVersion=<version>` wählt eine explizite AsmJit-Produktversion aus.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/de-DE/jit-and-concurrency.md)

## Kontingente für einbehaltene Bytes

Ein Wert von Null für `MaxNativeBytes` oder `MaxRetainedPayloadBytes` lässt keine einbehaltenen Bytes dieser Kategorie zu; diese Byte-Grenzen unterscheiden sich von den unbegrenzten Null-Budgets der Richtlinien.

Offizielle Backend-Archive werden unter `Release/Modules/Execution/Jit/<target>/<version>/archives/` veröffentlicht. Für Module gibt es keine neuen eigenständigen Installer. Die funktionale Nutzlast behält Laufzeitabhängigkeiten und rechtliche Hinweise bei und schließt Dokumentation, Beispiele, Tests, Benchmarks und Symbole aus. Pflegen Sie die Quelldokumentation in Resources/Docs und veröffentlichen Sie sie über die integrierte Dokumentationssammlung in Resources.

## Wartung eingebetteter Drittanbieter-Abhängigkeiten

AsmJit gehört zu diesem Modul. Behalten Sie den Quellcode unter `ThirdParty/asmjit`, bewahren Sie die ursprüngliche [Lizenz](../../../../ThirdParty/asmjit/LICENSE.md) auf und dokumentieren Sie die Upstream-Revision in [VERSION.txt](../../../../ThirdParty/asmjit/VERSION.txt). Verschieben Sie eingebetteten Drittanbieter-Quellcode nicht in Resources/Docs und kopieren Sie ihn nicht in Core. `VEROSCRIPT_ENABLE_ASMJIT=OFF` wählt die portable Implementierung eines gebauten Backends aus; `VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` lässt dieses Backend-Modul weg.

Ersetzen Sie beim Aktualisieren der Abhängigkeit die eingebettete Revision, behalten Sie die Hinweise sowie die Lizenzen der Codegenerierungs-Datenbanken bei, aktualisieren Sie VERSION.txt sowie die exakte Lizenzwiedergabe in [den Modulhinweisen](../../../Licenses/NOTICES.md), konfigurieren Sie anschließend neu und führen Sie JIT- und Paketierungstests aus. Bewahren Sie die Kompatibilität von Compiler, STL und Laufzeit und validieren Sie sowohl native Emission als auch portable Konfigurationen. Die Installationskomponente des Backends exportiert LICENSE.md und VERSION.txt nach `licenses/asmjit/`; überprüfen Sie deren Bytes anhand der zugehörigen Quelldateien. Der gemeinsame Hinweisindex liegt unter Resources/Licenses/README.md; Abhängigkeitshinweise gehören dem jeweils verwendenden Modul.

## Gesteuerte Skalarblöcke und partielle Schleifenabdeckung

Gesteuerte kurze Ganzzahlschleifen können einen nativen CFG mit primitiven Core-Operandenblöcken nutzen. Jede Bytecode-Anweisung prüft und belastet weiterhin Limits, Abbruch und Zeitüberschreitung; Zähler werden nicht vorab paketweise abgerechnet. EnableScalarBlocks lehnt benutzerdefinierte Host-Ausführungsprüfungen und Mutationsbeobachter vor dem Eintritt ab. Nicht unterstützte Skalardarstellungen setzen die regulären Dienste an der aktuellen Anweisung ohne doppelte Prüfungen/Zählungen oder Funktions-Replay fort. Komplexe Schleifen behalten die VM-Kostenauswahl bei.

Typkompatibles String-`+=` nimmt an der regulären CFG-Validierung teil. Eine nicht optimierte Textschleife verdeckt keine andere Schleife mit nativer Implementierung in derselben Funktion. Gesteuertes Mixed bleibt explizit Opt-in.

Kleine, geradlinige Ganzzahl-Empfängerausdrücke können den begrenzten Core-Aufrufplan gegenüber einer nativen Aufrufbrücke bevorzugen. Dies ist eine Kostenentscheidung nach regulärer Backend-Kompilierung und -Validierung; Fehler, Mutationsbeobachter und Ausführungssteuerung behalten ihre regulären VM-Pfade bei. Größere Funktionsrümpfe, Aufrufe und Schleifen bleiben für ihre eigenständigen Backend-Pläne qualifiziert.

`bPreferVmForNestedExecution` gilt nur für einen ungesteuerten Interpreter-Aufrufer; eigenständige Host-Aufrufe und native Aufrufer behalten ihren nativen Einstieg bei.

Siehe [Core-JIT-Dienste und Nebenläufigkeit — Validierung](../../../../../../../VeroScript/Resources/Docs/Developer/de-DE/jit-and-concurrency.md#construction-dispatch).

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
