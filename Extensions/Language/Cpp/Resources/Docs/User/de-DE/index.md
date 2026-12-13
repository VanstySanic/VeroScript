# C++ SDK

Das C++ SDK ist die native Integrationsschnittstelle für VeroScript. Es enthält die Laufzeit-Einbettungs-API sowie die auf C++ ausgerichteten Quellcode-Tools. Die C-ABI, die von Python, C#, Rust und anderen Adaptern genutzt wird, ist separat im [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md) dokumentiert.

## Modul auswählen

| Modul | Verwendungszweck |
| --- | --- |
| [Einbettung](embedding.md) | VeroScript aus einem C++-Host prüfen, laden, ausführen, aufrufen, neu laden und konfigurieren. |
| [Host-Bindungen](bindings.md) | Native Funktionen, Host-Typen, Member, Operatoren und generische Host-Typen beschreiben und registrieren. |
| [AOT](aot.md) | C++17-Quellcode aus VeroScript für einen nativen Build generieren. |
| [C++-Frontend](frontend.md) | Die unterstützte C++17-Teilmenge in den gemeinsamen öffentlichen AST parsen. |
| [BindGen](bindgen.md) | Einen Binding Catalog und menschenlesbare API-Referenzen aus C++-Deklarationen generieren. |
| [Transpiler](transpiler.md) | Die unterstützte C++17-Teilmenge in VeroScript-Quellcode und Source Maps umwandeln. |

Das Frontend wird gemeinsam von BindGen und Transpiler genutzt. Es akzeptiert bewusst eine begrenzte Deklarations-/Quellcode-Teilmenge und bricht mit Diagnosen ab, wenn ein Konstrukt seine Bedeutung nicht bewahren kann. BindGen beschreibt eine bestehende native Schnittstelle; der Transpiler konvertiert Quellcodesemantik; keines der beiden Tools ist ein allgemeiner C++-Compiler.

## Integrationsreihenfolge

Verwenden Sie für eine Host-Anwendung folgende Reihenfolge:

<a id="explicit-vm-selection"></a>

Wählen Sie vor der Ausführung explizit eine kompatible VM über `FEngineConfig::VmBackendFactory`/`VmBackendPath` oder die Auswahl-API der Session aus. Das alleinige Linken des C++ SDK wählt keinen Interpreter aus. Skript-Compile-Prozessoren benötigen ebenfalls eine VM. Folgen Sie [VeroScriptBytecodeVm](../../../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/de-DE/index.md) für die erforderlichen SDK-Targets und die Einrichtung.

1. Wählen Sie `VeroScriptEngine` für einmalige Aufgaben oder `VeroScriptSession` für ein langlebiges Modul mit Laufzeitzustand.
2. Registrieren Sie Host-Funktionen und -Typen vor dem Laden eines Moduls.
3. Führen Sie `CheckSource`/`CheckFile` vor `RunSource`/`RunFile` aus, wenn der Host Validierungsfehler separat melden kann.
4. Exportieren und validieren Sie den Binding Catalog, wenn die Host-Schnittstelle von einer IDE, einem LSP, einem Paket oder einem statischen Prüfer konsumiert wird.
5. Behandeln Sie Callbacks und Worker-Thread-Ausführung als nebenläufige Host-Einstiegspunkte; synchronisieren Sie den vom Host besessenen Zustand.

## Thread- und Ausgabegrenzen

Skript-Globale und statische Klassenfelder sind pro nativem Worker-Thread isoliert. Verwenden Sie `channel<T>`, wenn das Skript einen expliziten, synchronisierten Freigabemechanismus benötigt. Native Callbacks, Instanz-Interzeptoren, Mutationsbeobachter und AOT-Host-Symbole können nebenläufig ausgeführt werden, wenn sie aus Workern erreicht werden. Halten Sie deren erfassten Zustand und `UserData` für den gesamten Lauf am Leben und sorgen Sie für die erforderliche hostseitige Synchronisation.

Das AOT-Bundle wird bewusst als eine einzelne Übersetzungseinheit rekonstruiert. Seine Einstiegsquelldatei, Laufzeitfragmente, Programmfragmente und das Manifest bilden eine Quellcode-Distribution und keine unabhängig linkbaren Bibliotheken. Dadurch bleiben Templates, interne Bindung und die globale Initialisierungsreihenfolge erhalten.

## Verwalteter Speicher

Host-API: `VeroScriptSession::GetMemoryContext()` / `VeroScript::Memory`. Siehe die Referenz zu [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md) für Besitzverhältnisse, Kontingente, Ablauf von Ansichten und Leases.

## Diagnosesprache der Quellcode-Tools

Das C++-Frontend sowie die C++-Tools BindGen und Transpiler geben ihre eigene Hilfe, Argumentfehler und Deklarationsdiagnosen derzeit auf Englisch aus. Die BindGen-/Transpiler-CLIs akzeptieren `--lang` nicht; die Auswahl einer Laufzeit-Diagnosesprache übersetzt diese Tool-Meldungen nicht. Diagnosecodes und Quellcodepositionen bleiben für die programmatische Verarbeitung geeignet.

## Modulumgebung und Backends

Wenn eine bereitgestellte Modulumgebung über Ausführungs-Resolver verfügt, können Engine und Session deren automatische Backend-Auswahl übernehmen. Explizite Factories sowie Dateien/Verzeichnisse haben weiterhin Vorrang; die direkte `VeroScriptVm`-Zusammenstellung bleibt explizit. Siehe [Auswahl des Service-Backends](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
