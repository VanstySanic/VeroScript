# C++-Frontend, BindGen und Transpiler

## Frontend-AST

`VeroScriptCppFrontend` parst eine begrenzte C++17-Teilmenge in ein stabiles Modell aus Tokens, Quellcodepositionen, Attributen, Typen, Parametern, Templates, Records, Enums, Variablen, Funktionen, gewöhnlichen `typedef`/`using`-Aliasen, Namespaces und Rümpfen. Es bewahrt qualifizierte Namen, C-Linkage, Speicher- und Semantikqualifizierer, Konstruktoren, Destruktoren, Friends sowie Out-of-Class-Definitionen innerhalb derselben Datei, sofern diese darstellbar sind.

`FParseOptions` steuert die Behandlung von Includes und Pragmas, unbekannten Präprozessor-Direktiven sowie das Parsen von Funktionsrümpfen. `FTypeMapOptions` steuert rohe Host-Zeiger, Rvalue-Referenzen, bekannte Host- und Enum-Typen, bekannte Typparameter und Projektaliase. Dies sind explizite Optionen und keine versteckten globalen Richtlinien.

Der Collector führt kompatible Deklarationen und Vorwärtsdeklarationen über Eingaben hinweg zusammen. Außerdem ordnet er eine konventionelle Out-of-Class-Memberdefinition aus einer Eingabe der vollständigen Record-Deklaration aus einer anderen Eingabe zu. Er lehnt doppelte Definitionen, wiederholte Eingabepfade, Kollisionen bei interner Bindung, anonyme Namespaces, nicht unterstützte Templates sowie Konstrukte ab, deren Besitz- oder Kontrollflussbedeutung nicht erhalten werden kann.

## Generierung des Binding Catalog

BindGen gibt maschinenlesbares Binding-Catalog-JSON aus. Optional können zudem pro Eingabe eine API-Referenz sowie ein Projektmanifest ausgegeben werden. Der maßgebliche Katalog ist zusammengeführt; API-Referenzen sind Prüfartefakte und dürfen nicht kompiliert werden. Strukturierte Attribute, Aliase, Enum-Identität, Überladungsinformationen, Member-Flags und Dokumentation werden nur beibehalten, wenn das Katalogschema sie darstellen kann.

Die Projektgenerierung löst zuerst alle übergebenen Deklarationen auf, vergibt bei kollidierenden Eingabe-Basisnamen deterministische Namen und ersetzt Katalog, Referenzen und Manifest als eine einzige Transaktion.

## Quellcode-Transpiler

Der Transpiler senkt nur Konstrukte mit direkter Entsprechung in VeroScript ab. Er gibt VeroScript-Quellcode und Source Maps auf Deklarationsebene aus; im Projektmodus werden pro Eingabe ein Modul und eine Map sowie ein Manifest erzeugt. Der generierte Quellcode wird standardmäßig vom echten VeroScript-Compiler kompiliert. Nicht unterstützte Besitzsemantik, RTTI, Zeigerzugriff, fortgeschrittene Templates, nicht unterstützte `std`-Komponenten und nicht darstellbare Attribute schlagen explizit fehl.

Member-`operator()` und `operator[]` behalten Überladungen und Referenzparameter bei. Die Quellcodekonvertierung verwendet `T&` / `const T&` für Referenzsignaturen einschließlich Referenzrückgaben; Operatorargumente binden Referenzen implizit gemäß den Kernregeln. BindGen bewahrt Operator- und Referenzparameter-Flags, lehnt jedoch native Referenzrückgaben ab, da der aktuelle Binding Catalog deren Speicherort und Lebensdauer nicht darstellen kann.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/frontend-and-tools.md) · [de-DE](frontend-and-tools.md) · [es-ES](../es-ES/frontend-and-tools.md) · [fr-FR](../fr-FR/frontend-and-tools.md) · [it-IT](../it-IT/frontend-and-tools.md) · [ja-JP](../ja-JP/frontend-and-tools.md) · [ko-KR](../ko-KR/frontend-and-tools.md) · [pt-BR](../pt-BR/frontend-and-tools.md) · [ru-RU](../ru-RU/frontend-and-tools.md) · [zh-CN](../zh-CN/frontend-and-tools.md) · [zh-TW](../zh-TW/frontend-and-tools.md)
