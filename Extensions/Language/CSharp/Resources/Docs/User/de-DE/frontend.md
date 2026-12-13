# C#-Frontend

`VeroScriptCSharpFrontend` ist das semantische C#-Deklarations-Frontend, das vom C#-Bindungsgenerator verwendet wird. Es nutzt intern Roslyn, veröffentlicht jedoch ein von VeroScript verwaltetes Deklarationsmodell, sodass Konsumenten an ihrer öffentlichen Grenze nicht von Roslyn-Syntax- oder Semantikobjekt-Lebensdauern abhängen.

## Deklarationsmodell

Das Frontend akzeptiert mehrere Quelldateien und erfasst partielle Deklarationen, Namespaces, Klassen, Structs, Schnittstellen, Records, Enums, Delegates, Felder, Eigenschaften, Ereignisse, Konstruktoren, Methoden, Operatoren, Attribute, XML-Dokumentation, generische Typformen, Quellpositionen sowie `ref`/`in`/`out`-Parameter- und Rückgabemetadaten. Roslyn-Diagnose-IDs und Quellpositionen bleiben für nachgelagerte Werkzeuge erhalten.

Die Typabbildung deckt C#-Primitive, eindimensionale Arrays, `List<T>`, `Dictionary<TKey,TValue>`, `SortedDictionary<TKey,TValue>`, `HashSet<T>`, `Queue<T>`, `Stack<T>`, deklarierte Enums sowie explizit bekannte Host-Typen ab. Nullable-Typen, Zeiger, Delegates, `dynamic`, unaufgelöste Typen und offene Typparameter schlagen sicher fehl (fail closed), anstatt ihre Semantik zu verlieren.

Die Zugreifbarkeit von Eigenschaften und geschachtelten Typen wird unabhängig ausgewertet. Implizite CLR-Basistypen werden von benutzerdefinierter Vererbung unterschieden, sodass ein Bindungskonsument keine privaten Mutationen offenlegt und `System.ValueType` nicht mit einer Host-Basisklasse verwechselt.

## Beziehung zu BindGen und Transpiler

Dieses Modul ist eine semantische Build-Zeit-Bibliothek, nicht das verwaltete Laufzeit-SDK und keine VeroScript-Ausführungs-Engine. `VeroScriptCSharpBindGen` konsumiert sein Modell, um Binding Catalogs, Live-Registrierungsquellcode und AOT-Brückenquellcode zu erzeugen. `VeroScriptCSharpTranspiler` konsumiert dasselbe Modell für die strikte C#-nach-VeroScript-Quellkonvertierung und Source-Maps. Roslyn ist ausschließlich eine Build-/Werkzeugabhängigkeit des Frontends; das Laufzeit-SDK bleibt frei von Abhängigkeiten und NativeAOT-kompatibel.

Verwenden Sie das Frontend direkt, wenn ein Build-Werkzeug Deklarationsstrukturen oder Quelldiagnosen benötigt. Verwenden Sie die BindGen-CLI, wenn das Ergebnis von der VeroScript-Kompilierung oder der Host-Registrierung konsumiert werden soll.

## Generische Stelligkeit von Standardcontainern

<a id="container-mapping-arity"></a>

Die Abbildung von Standardcontainern erfordert die deklarierte generische Stelligkeit: ein Argument für `List<T>`, `HashSet<T>`, `Queue<T>` und `Stack<T>` sowie zwei für `Dictionary<TKey,TValue>` und `SortedDictionary<TKey,TValue>`. Ein gleichnamiger benutzerdefinierter Typ mit anderer Stelligkeit wird nicht in einen fehlerhaften integrierten Container umgewandelt; er benötigt eine explizite Known-Host-Zuordnung oder schlägt mit `VSCF2008` fehl.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/frontend.md) · [de-DE](frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
