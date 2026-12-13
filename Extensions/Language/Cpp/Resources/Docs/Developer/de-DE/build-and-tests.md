# C++-Build- und Testvertrag

## Targets

Die C++-Gruppe wird über die Modul-Targets `VeroScriptCpp`, `VeroScriptCppAot`, `VeroScriptCppFrontend`, `VeroScriptCppBindGen` und `VeroScriptCppTranspiler` gebaut. Jedes Bibliotheks-Target schließt seine fokussierten Testquellen aus; Tests linken gegen das öffentliche Target, das sie prüfen.

## Testkategorien

Die Tests decken die Kompilierung öffentlicher Header, Engine-/Session-Integration, JIT-Integration, AOT-Quellcode- und Bundle-Ausgabe, Frontend-Parsing/-Merging/-Typzuordnung, BindGen-Katalog-/Referenzgenerierung sowie Transpiler-Quellcode-/Map-Generierung ab. Wenn eine Änderung ein öffentliches Ergebnis, ein generiertes Artefakt, eine Diagnose oder eine Regel der unterstützten Teilmenge verändert, muss die entsprechende Kategorie erweitert werden, statt sich auf einen einzelnen End-to-End-Test zu verlassen.

## Installationsgrenze

Öffentliche Header und generierte Bibliotheken sind Installationseingaben. README-Dateien und generierte API-Referenzen sind Dokumentationsartefakte, keine Implementierungsheader. Ein installierter Konsument darf keinen Pfad aus dem Build-Baum benötigen.

Das unabhängig verteilte C++-Paket stellt `VeroScriptCppConfig.cmake` unter seinem erforderlichen Modul `Runtime` bereit. Konsumenten fügen sowohl das passende Core-SDK-Wurzelverzeichnis als auch das `Runtime`-Verzeichnis des C++-Pakets zu `CMAKE_PREFIX_PATH` hinzu, rufen `find_package(VeroScriptCpp <version> EXACT CONFIG REQUIRED)` auf und linken `VeroScript::VeroScriptCpp`. Optionale `Tools`- und `Aot`-Komponenten stellen ihre importierten Targets nur bereit, wenn ihre zugehörigen Nachbarmodule installiert sind.

Das C++-Paket zeichnet die SHA-256-Identität der Core-Bibliothek aus demselben Release-Build auf. Die Konfiguration schlägt fehl, wenn ein Core-SDK derselben Version aus einem anderen Build damit kombiniert wird. Die Release-Pipeline muss `Extensions/Language/Cpp/VeroScriptCpp/Resources/Examples/CppMinimal` ausschließlich mit bereitgestellten Paketpfaden kompilieren und ausführen, bevor Archiv oder Installer erstellt werden; Include- oder Bibliothekspfade aus dem Repository sind nicht zulässig.

## Speicher-Integrations-Gate

`VeroScriptCppMemoryIntegrationTests` deckt konfigurierte Engine-Kontingente, aufeinanderfolgende Session-Aufrufe, native Speicherdienste, Hot-Reload-Identität und Kontingent-Rollback, Skriptbereinigung vor dem Schließen der Domain sowie die Lease-Freigabe nach Zerstörung der Session ab. `CppMinimal/memory.cpp` ist der installierte Runtime-Konsument. Führen Sie beide zusammen mit `VeroScriptMemoryTests`, Session-/Debug-/JIT-Tests und AOT-Ablehnungstests aus, wenn der Speichervertrag geändert wird. Das optionale Backend-Argument testet ein echtes JIT-Modul. Siehe [Host-Speicherregeln](../../User/de-DE/embedding.md).

## Bereinigungs- und AOT-Regressions-Gates

`VeroScriptCppSessionDebugTests` prüft die Wiedereintrittssicherheit von Bereinigungs-Callbacks während Clear, Ersetzung, Deaktivierung von Hot Reload, Callable-Freigabe und Zerstörung, einschließlich der Ablehnung neuer vorgehaltener Wurzeln und der Wiederverwendung nach der Bereinigung. `VeroScriptCppJitContractTests` prüft die Cache-Invalidierung für strukturierte native Registrierung. Führen Sie `VeroScriptCppAotHelloTests` mit `VEROSCRIPT_AOT_REQUIRE_NATIVE=1` als Release-Gate aus: Es kompiliert und führt generiertes C++ aus, vergleicht VM-Ergebnisse und prüft Nebeneffekte von Inkrement/Dekrement, Lebensdauern, generische Skalarbreiten und Überlauffehler. `VeroScriptCppAotEmitTests` verifiziert außerdem die explizite Ablehnung nicht unterstützter Inkrement-/Dekrement-Operationen auf Benutzertypen, einschließlich generischer Spezialisierungen.

## Modul-Makro-Integrations-Gate

`VeroScriptCppEngineIntegrationTests` deckt Host-Makro-Seeds, Overlays, explizite/Re-Export-/implizite Sichtbarkeit, Quellcode- und Dateicaches, Abhängigkeitsinvalidierung, Hot Reload, Erhalt bei fehlgeschlagener Abhängigkeit, physische Import-Diagnosen sowie gestrippte Bibliotheks-Makroschnittstellen ab. `VeroScriptCppAotHelloTests` vergleicht generierten nativen Code mit der VM für öffentliche variadische Makros und Expansion am Aufrufort. `CppMinimal/main.cpp` konsumiert die exportierten Makro-Metadaten über bereitgestellte SDK-Header. Führen Sie diese Tests aus, wenn sich Modul-Vorverarbeitung oder Bytecode-Schnittstellen ändern.

## Annotationen-Integrations-Gate

`VeroScriptCppAnnotationTests` prüft Engine-Validierung/-Ausführung, Session-Quellcode-/Dateiladen und Hot Reload, nicht-fatale Diagnosen, Abhängigkeitscaches und nicht cachebare Prozessoren über VM/Mixed/echtes JIT hinweg. Außerdem werden die Ablehnung von Callback-Wiedereintritten beim Laden von Quellcode/Dateien, separater Kompilierung und Reload sowie Zustandserhalt und Wiederverwendung nach Abbruch geprüft. `VeroScriptCppAotEmitTests` stellt sicher, dass ein erhöhtes Generierungsbudget ohne eine zweite Standardvorbereitung erhalten bleibt. Native `VeroScriptCppAotHelloTests` vergleichen generierte virtuelle Rümpfe, getrennte generische Rümpfe und Deklarations-/Implementierungsbereiche. Der SDK-Konsument prüft installierte Header, Prozessorregistrierung sowie Session-/AOT-APIs.

## Projekt-Transpilierung und Dateitransaktionen

`VeroScriptCppTranspilerTests` prüft endgültige Modulgrenzen, Implementierungsbereiche, virtuellen Dispatch, Standardwerte und Diagnosen auf Basis der Originaldateien. `VeroScriptCppTranspilerNativeTests` kompiliert und führt die Projektpipeline C++ → VeroScript → C++ aus. `VeroScriptCppFrontendTests` deckt die explizite Ablehnung nicht unterstützter Syntax, normalisierte Pfade, Hardlink-Identitäten und Kollisionsschutz vor Schreibvorgängen ab. Batch-Parsing, CLI-Eingabeschutz und Ausgabetransaktionen teilen sich `FFilePathSet`; bei nicht verfügbaren physischen Identitäten bleiben die bisherigen Aliasprüfungen erhalten.

## Terminal-Host-Integrations-Gates

`VeroScriptCppConsoleTests` prüft Terminalfähigkeiten, exakte Textausgabe und `print`-Gruppierung, Berechtigungsverweigerung, Host-Callback-Fehler, Stil-/Cursor-Wiederherstellung nach Laufzeitfehlern und Instruktionserschöpfung, wiederholte Session-Aufrufe sowie einfache Ausgabestreams über VM, Mixed und ein echtes JIT-Backend. Native/VM-Vergleiche in `VeroScriptCppAotHelloTests` prüfen die Auswertungsreihenfolge von Farb- und Cursor-Argumenten, einschließlich Nebeneffekten vor Validierungsfehlern. `CppMinimal/main.cpp` des bereitgestellten SDKs verifiziert die öffentliche Host-Schnittstelle und die Wiederherstellung nach der Ausführung. Führen Sie diese Gates aus, wenn sich der Terminalvertrag ändert.

Das native Gate prüft zudem Einstiegspunkte mit und ohne Befehlszeilenargumente: Adapterfehler, Standard- und Nicht-Standard-Ausnahmen sowie fehlgeschlagene Diagnosestreams müssen einen Fehler zurückgeben und die Bereinigung abschließen.

Worker-Gates prüfen außerdem, dass Standard- und Nicht-Standard-Ausnahmen während der Konstruktion des Terminal-Guards den Task fehlschlagen lassen und dass die Terminal-Wiederherstellung abgeschlossen ist, bevor der Task-Abschluss gemeldet wird.

## AOT-Auswertungs- und Referenz-Gates

Native/VM-Vergleiche in `VeroScriptCppAotHelloTests` decken Argumentreihenfolge und Konvertierungen für gewöhnliche, generische, Erweiterungs- und Konstruktoraufrufe, Wert-Snapshots, `ref`-Parameter, Kurzschlussoperatoren, zusammengesetzte Zuweisungen und globale Callable-Initialisierung ab. Funktionswerte werden nach den Argumenten ausgewertet, entsprechend der VM; Instanzempfänger werden zuerst ausgewertet. Indexierte Referenzen müssen gültig bleiben, wenn spätere Argumente einen Container vergrößern oder neu binden, und eine ungültige Indexkonvertierung muss vor Nebeneffekten nachfolgender Argumente fehlschlagen. Reine Skalarausdrücke bleiben direkt; erfasste Wertargumente werden in Aufrufe verschoben, um eine zusätzliche Kopie zu vermeiden.

Zuweisungs-Regressionstests prüfen außerdem, dass das Ergebnis ein Wert bleibt, nachdem ein gespeicherter Empfänger zerstört wurde. Einfache indexierte Schreibvorgänge stellen den gespeicherten Container in seiner ursprünglichen Variable oder seinem Feld wieder her; verschachtelte lineare Indizes und qualifizierte globale Variablen lösen ihren aktuellen Speicherpfad auf. Eine Neuzuordnung der rechten Seite muss dieselben Aliase und dieselbe Objektidentität wie in der VM bewahren. Bereichsprüfungen für einfache indexierte Zuweisungen erfolgen nach Nebeneffekten der rechten Seite, während die Indexkonvertierung bei Referenzpfaden davor stattfindet. Skalare indexierte Schreibvorgänge ohne Konvertierung bleiben direkt, um das Kopieren eines nativen Arrays zu vermeiden.

Der `CppMinimal`-Konsument stellt bei jedem Build die Standardbibliothek und die Lokalisierungsressourcen des passenden Core-SDKs neben der ausführbaren Datei bereit, auch bei Builds ohne erneutes Linken. Die Bereitstellung muss fehlende Dateien reparieren und geänderte SDK-Assets sowohl unter Visual Studio als auch unter Ninja/Make-Generatoren aktualisieren.

Siehe [C++ AOT — Referenzrückgaben und Auswertungslebensdauer](../../User/de-DE/aot.md#reference-return-lifetime).

Persistente indexierte Aliase und indexierte Referenzrückgaben erfordern verwaltete Speicherpfade. Persistente Referenzen, die aus temporären Wertempfängern gewonnen werden, erfordern ebenfalls verwaltete Besitzer. Diese Fälle werden von AOT explizit abgelehnt; verwenden Sie das VM-Backend.

Implizite Struct-Felder erhalten ihre Skript-Feldstandardwerte, einschließlich generischer Feldtypen und fester Arrays. Die Speicherinitialisierung führt den Rumpf des Struct-Konstruktors nicht aus.

Das native Gate prüft vorgehaltene lokale Feldaliase, Lebensdauern von Empfängern ohne Argumente, einmalige Auswertung von Referenzzuweisungszielen sowie Überlauf und Verengung numerischer Referenzen. Emissionstests verlangen die explizite Ablehnung von Empfängern mit Bereinigungsbedarf und zurückgegebenen lokalen Aliasen. Member-, Destruktor-, statische Feld- und offene Template-Definitionen folgen vollständigen Typlayouts und globalen Accessor-Deklarationen; das native Gate deckt Vorwärtszugriffe auf globale Variablen sowie eingeschränkte Template-Member und statische Felder ab.

Das Gate prüft außerdem direkte und verschachtelte Feldaliase, Referenzen in `for`-Initialisierern, Member- und erfasste Empfänger, generische Felder sowie die Standardspeicherung von Struct-Feldern. Emissionstests lehnen persistenten indexierten Speicher und Aliase auf temporäre Wertempfänger ab. Rekursive Bereinigungsprüfungen erfassen Typnamen als Snapshot vor Nachschlagevorgängen, die generische Spezialisierungen registrieren könnten.

## Gemeinsamen C++-Host bauen, installieren und testen

<a id="shared-host-build"></a>

Der vollständige Desktop-Quellcode-Build kann `VeroScriptCppHost` unter Windows, Linux oder macOS optional aktivieren. `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY` ist standardmäßig `OFF` und erfordert das Target `VeroScriptBytecodeVm`. Bauen Sie vom Repository-Wurzelverzeichnis aus und verwenden Sie ein beschreibbares Installationspräfix.

```sh
cmake -S . -B build/cpp-host -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_VM_BACKEND=ON -DVEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON
cmake --build build/cpp-host --config Release --target VeroScriptCppHost
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptExecutionContract
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptCppHost
ctest --test-dir build/cpp-host -C Release -R '^VeroScriptCppHostInstalledTests$' --output-on-failure
```

`VeroScriptCppHostConfig.cmake` erfordert exakt dieselbe SDK-Version von `VeroScriptExecutionContract`. Die Factory prüft sowohl die native Erweiterungs-ABI als auch die C++-Host-Layout-ID, bevor sie auf den Host zugreift. Halten Sie Host-, Provider- und Bibliothekskomponenten aus demselben Build zusammen. In einem nativen Build mit aktiviertem `BUILD_TESTING` installiert `VeroScriptCppHostInstalledTests` beide Komponenten in sein Testpräfix und baut einen separaten Host sowie einen Header-only-Provider. Dabei werden ABI-Ablehnung, Registrierung, Skriptausführung und Provider-Lebensdauer nach Freigabe der Session geprüft.

Der Desktop-Packager stellt die Exporte des gemeinsamen Hosts und den passenden Ausführungsvertrag in der C++-Komponente `Runtime` bereit, wenn der Build die Option aktiviert. Das native Packaging verifiziert einen unabhängigen Konsumenten gegen dieses bereitgestellte Präfix. Der Cross-Assembler prüft das Ziel-Image und verschiebbare CMake-Importe, wobei die Laufzeitverifikation auf dem Zielsystem separat dokumentiert wird. Mobile C++-Pakete deaktivieren den gemeinsamen Host explizit und lassen dessen Header und Binärdateien weg.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/build-and-tests.md) · [de-DE](build-and-tests.md) · [es-ES](../es-ES/build-and-tests.md) · [fr-FR](../fr-FR/build-and-tests.md) · [it-IT](../it-IT/build-and-tests.md) · [ja-JP](../ja-JP/build-and-tests.md) · [ko-KR](../ko-KR/build-and-tests.md) · [pt-BR](../pt-BR/build-and-tests.md) · [ru-RU](../ru-RU/build-and-tests.md) · [zh-CN](../zh-CN/build-and-tests.md) · [zh-TW](../zh-TW/build-and-tests.md)
