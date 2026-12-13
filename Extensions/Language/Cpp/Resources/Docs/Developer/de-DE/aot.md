# C++-AOT-Emitter

`VeroScriptCppAot` erzeugt C++-Code aus einem kompilierfähigen, geprüften VeroScript-Programm. Die öffentliche API unterstützt Quellcode-Strings, Dateien, Programme, einen einzelnen generierten Quellcode-String sowie `FCppAotSourceBundle`-Ergebnisse mit relativen Dateien und einem JSON-Manifest.

## Bundle-Invariante

Das generierte Bundle verwendet bewusst eine einzelne C++-Übersetzungseinheit sowie generierte `.inl`-Fragmente. Das Aufteilen der Textausgabe in unabhängig gelinkte Module würde Template-Instanziierung, interne Bindung und globale Initialisierungsreihenfolge verändern. Das Bundle-Layout ist daher ein Ausgabevertrag und keine optionale Formatierungswahl.

## Zulässigkeit und Laufzeitunterstützung

Der Emitter validiert das Einstiegsmodul und akzeptiert nur die unterstützten `main`-Formen: `void main()`, `int main()` oder die entsprechenden Formen mit `string[] args`. Er gibt Kompatibilitätsunterstützung nur für tatsächlich vom Programm genutzte Funktionen aus, einschließlich Werten, Containern, Kanälen und Worker-Tasks. Globale Variablen und statische Felder in AOT-Workern sind pro nativem Thread isoliert; Kanäle bilden die explizite synchronisierte Freigabefähigkeit.

Über Strings benannte Task-Einstiegspunkte, kooperatives `std::concurrent::cancel_task()` / `std::concurrent::cancel_requested()` sowie die Dateisystemoperationen `std::filesystem::is_file()`, `std::filesystem::is_directory()` und `std::filesystem::remove_dir()` werden unterstützt. Callable-Task-Einstiegspunkte und ausführbare Reflection über `field_info<T>` / `method_info<T>` werden mit einer AOT-Diagnose abgelehnt.

Der Emitter muss ein Programm ablehnen, wenn das Absenken die Numerik-, Besitz-, Ausnahme-, Destruktions-, Modul- oder Nebenläufigkeitssemantik von VeroScript verändern würde. Nach einer fehlgeschlagenen Kompilierung, Zulässigkeitsprüfung, Absenkungsstufe oder Ausgabeschreiboperation darf kein unvollständiger Quellcode zurückgegeben werden.

Generiertes `array<bool>` verwendet pro Element einen adressierbaren Boolean-Slot, sodass Indexierung und Referenzargumente ein echtes `bool&` liefern können. Die Elementspeicherung ist nicht bitgepackt und benötigt bei gleicher Kapazität mehr Speicher als `std::vector<bool>`.

## Wartung

Der öffentliche Emitter-Header, die Emitter-Implementierung, Tests für generierten Quellcode, Bundle-Tests und der Validierungspfad für generierte Dateien sind maßgeblich. Jeder neue Laufzeithelfer darf nur hinzugefügt werden, wenn ein Test das entsprechende VeroScript-Verhalten nachweist und der Helfer im generierten Bundle eigenständig bleibt.

Siehe [C++ AOT — Benutzerdefinierte Pair-Templates](../../User/de-DE/aot.md#cleanup-container-operations).

Halten Sie die eigenständige Dezimalkonvertierung synchron mit `Shared/Private/VeroScriptFloatParsing.h`. `VeroScriptFloatParsingSource.h` des Emitters, `MakeRuntimeSupport` und das generierte `VsFloatParsingDetail` bilden den eigenständigen Ausgabepfad. Beim Verschieben der gemeinsamen Eingabedatei müssen der CMake-Lesepfad und die Konfigurationsabhängigkeit zusammen aktualisiert werden; generierte Konsumenten dürfen keinen privaten Header aus dem Quellcodebaum benötigen. Validieren Sie Rundung auf Zielbreite sowie Locale-/Bereichsverhalten eigenständig getrennt von der Core-AOT-Ausführung.

<a id="standalone-file-paths"></a>

Generiertes `VsPathFromUtf8` bleibt eigenständig. Unter Windows konstruieren sowohl der `char8_t`-Zweig als auch der C++17-`u8path`-Zweig einen Pfad, wandeln Trennzeichen in die native Form um und fügen ein Extended-Path-Präfix nur bei absoluten Pfaden mit mindestens 248 nativen UTF-16-Einheiten hinzu. Vollständige UNC-Pfade verwenden die erweiterte UNC-Form; ein bereits vorhandenes Extended-Präfix bleibt erhalten, und relative Pfade werden nicht in absolute Pfade umgewandelt. Behalten Sie die Ablehnung eingebetteter NUL-Zeichen vor der Konvertierung bei. Aktualisieren Sie die Datei-E/A-Generierung und Regressionstests gemeinsam für Unicode, lange absolute/UNC-Pfade, relative Pfade und beide Sprachstandard-Zweige; verlangen Sie keinen privaten Quellcode-Header in ausgegebenen Konsumenten.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/aot.md) · [de-DE](aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
