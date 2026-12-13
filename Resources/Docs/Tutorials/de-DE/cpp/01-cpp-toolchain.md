# 18: C++-Toolchain-Module auswählen und nutzen

Dieses Tutorial schließt einen nativen Integrationsworkflow ab. Sie entscheiden, ob Sie Einbettung, Bindungsgenerierung, C++-nach-VeroScript-Konvertierung oder AOT benötigen, und führen anschließend das kleinste Werkzeug aus, das die Aufgabe erfüllt.

Voraussetzungen: passende `veroscript`-, Cpp-BindGen- und Transpiler-Werkzeuge in Ihrem Suchpfad für ausführbare Dateien sowie ein beschreibbares Arbeitsverzeichnis. Die folgenden Pfade beschreiben Ihre Eingaben: Bereiten Sie unterstützte Deklarationen in `Include/Types.hpp` und `Include/Api.hpp`, Quelldefinitionen in `Source/Types.cpp` und `Source/Game.cpp` sowie eine gültige `script.vs` vor, oder ersetzen Sie jeden Pfad durch Ihre vorhandenen Dateien. Befehle werden aus diesem Arbeitsverzeichnis heraus ausgeführt. Erwartete Ergebnisse sind ein zusammengeführter `bindings.json` mit API-Referenzen und Manifest, generierte VeroScript-Module mit Source-Maps sowie `generated.cpp` für den AOT-Schritt; das Generieren dieser Dateien registriert keine Laufzeit-Host-Callbacks.

## Schritt 1: Die Grenze wählen

Nutzen Sie die [C++-SDK-Dokumentation](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/index.md) als Referenzübersicht:

- Verwenden Sie `VeroScriptCpp`, wenn eine C++-Anwendung eine Live-Session besitzt oder Skriptfunktionen aufruft;
- verwenden Sie `VeroScriptCppBindGen`, wenn C++-Deklarationen die Quelle für einen Bindungskatalog sind;
- verwenden Sie `VeroScriptCppTranspiler`, wenn eine unterstützte C++-Quellteilmenge in VeroScript-Module umgewandelt werden soll;
- verwenden Sie `VeroScriptCppAot` oder `veroscript aot`, wenn VeroScript in C++17-Quellcode für einen nativen Build übersetzt werden soll.

Diese Werkzeuge arbeiten in unterschiedliche Richtungen. BindGen beschreibt eine native API, der Transpiler konvertiert Quellverhalten, und AOT konvertiert VeroScript für die native Kompilierung. Verwenden Sie keines davon als Ersatz für ein anderes.

## Schritt 2: Einen Bindungskatalog generieren

Beginnen Sie mit den C++-Deklarationen, die Teil der Host-Schnittstelle sind:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

Öffnen Sie den Katalog und eine API-Referenz. Bereiten Sie `script.vs` so vor, dass eine im Katalog deklarierte Funktion aufgerufen wird, validieren Sie anschließend den Katalog und prüfen Sie das Skript. Der Host muss die passenden nativen Callbacks registrieren, bevor er das Skript ausführt.

```powershell
veroscript bindings validate build/bindings.json
veroscript --check --binding-catalog build/bindings.json script.vs
```

Meldet BindGen eine nicht unterstützte Deklaration, halten Sie die Grenze explizit: Passen Sie die C++-API an oder registrieren Sie einen bewussten Host-Wrapper. Schwächen Sie den Katalog nicht ab, um eine nicht unterstützte Zeiger- oder Eigentumsregel als gültig erscheinen zu lassen.

## Schritt 3: Eine unterstützte C++-Quellteilmenge konvertieren

Wenn der Quellcode selbst zu VeroScript werden soll, führen Sie den Transpiler aus und fordern Sie eine Source-Map an:

```powershell
VeroScriptCppTranspiler Source/Types.cpp `
  -o build/Types.vs `
  --source-map build/Types.vs.map.json
```

Für mehrere Dateien verwenden Sie den Projektmodus, sodass Deklarationen geparst und zusammengeführt werden, bevor die Ausgabe geschrieben wird:

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

Öffnen Sie die generierte `.vs`-Datei, führen Sie `veroscript --check` aus und prüfen Sie die Source-Map, bevor Sie sie in einen Arbeitsbereich integrieren. Die Projektausgabe ist kein Linker; Kollisionen interner Bindung sowie nicht unterstützte Eigentums-, Zeiger-, Ausnahme-, Template- oder Speichersemantik bleiben Fehler.

## Schritt 4: Nativen Quellcode aus VeroScript generieren

Kopieren Sie das eigenständige Beispiel [hello.vs](../../../../../VeroScript/Resources/Scripts/examples/hello.vs) für diesen Schritt als `aot_input.vs` in das Arbeitsverzeichnis.

```powershell
veroscript aot aot_input.vs -o build/generated.cpp
```

Das Ergebnis ist C++17-Quellcode, keine ausführbare Datei. Kompilieren Sie ihn im Ziel-Hostprojekt und prüfen Sie Callback-Lebensdauer, Host-Synchronisation und Laufzeitverknüpfung. Für deterministische Mehrdatei-Quellartefakte verwenden Sie die programmatische `FCppAotSourceBundle`-API und halten deren Einstiegsquelle, generierte Fragmente und Manifest zusammen.

Generierte globale Top-Level-Variablen und statische Klassenfelder bleiben pro nativem Worker isoliert. AOT initialisiert die globalen Accessoren jedes Workers in Deklarationsreihenfolge vor `main`; verwenden Sie generierte globale Variablen nicht als impliziten Mechanismus zum threadübergreifenden Teilen. Nutzen Sie Kanäle oder synchronisierten Host-Zustand, wenn Worker Daten austauschen müssen.

Wenn ein Member-Lambda seinen Empfänger verwendet, bewahrt AOT die Semantik des Quelltyps: Ein Klassenempfänger bleibt ein lebendes beibehaltenes Objekt, während ein Struct-Empfänger ein Wert-Schnappschuss ist. Verschachtelte Lambdas bewahren den bereits erfassten Empfänger, und ein captureloses Lambda kann `this` nicht verwenden. C++-AOT lehnt zudem das Erfassen eines Klassenempfängers im Destruktorrumpf ab, da der Empfänger bereits in die Zerstörung eintritt.

## Übungen

1. Generieren Sie einen Katalog und vergleichen Sie einen Katalogeintrag mit der Host-Registrierung.
2. Transpilieren Sie zwei C++-Eingaben im Projektmodus und untersuchen Sie die im Manifest generierten Module und Source-Maps.
3. Generieren Sie AOT-Quellcode für ein Skript, das einen Kanal verwendet, und dokumentieren Sie anschließend, welcher Host-Zustand synchronisiert werden muss, wenn der generierte Code auf Workern läuft.

Kehren Sie als Nächstes zu [Host-Bindungen und Skriptintegration](../advanced/12-host-bindings.md) für den schrittweisen Session- und Katalog-Workflow zurück. Nutzen Sie die [C++-SDK-Referenz](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/index.md), wenn Sie die vollständige API-Grenze benötigen.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/cpp/01-cpp-toolchain.md) · [de-DE](01-cpp-toolchain.md) · [es-ES](../../es-ES/cpp/01-cpp-toolchain.md) · [fr-FR](../../fr-FR/cpp/01-cpp-toolchain.md) · [it-IT](../../it-IT/cpp/01-cpp-toolchain.md) · [ja-JP](../../ja-JP/cpp/01-cpp-toolchain.md) · [ko-KR](../../ko-KR/cpp/01-cpp-toolchain.md) · [pt-BR](../../pt-BR/cpp/01-cpp-toolchain.md) · [ru-RU](../../ru-RU/cpp/01-cpp-toolchain.md) · [zh-CN](../../zh-CN/cpp/01-cpp-toolchain.md) · [zh-TW](../../zh-TW/cpp/01-cpp-toolchain.md)
