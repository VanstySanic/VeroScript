# C++-Frontend

`VeroScriptCppFrontend` parst eine bewusst begrenzte C++17-Teilmenge in einen stabilen öffentlichen AST. Es bildet die gemeinsame Deklarationsschicht für [BindGen](bindgen.md) und den [Transpiler](transpiler.md). Nicht unterstützte Konstrukte erzeugen Diagnosen; das Frontend nähert sie niemals stillschweigend an.

## Öffentliche Operationen

Der öffentliche Header stellt Folgendes bereit:

- `ParseSource` und `ParseFile` für eine einzelne Übersetzungseinheit;
- `ParseFiles` und `MergeTranslationUnits` für einen Deklarationssatz auf Projektebene;
- `MapTypeToVeroScript` und `ResolveTypeAliases` für explizite Typzuordnung und Aliasauflösung;
- `EvaluateEnumValues` für geprüfte, portable Auswertung von Enum-Konstanten sowie `TryGetEnumValueRange` für den darstellbaren Wertebereich des zugrunde liegenden Typs;
- `GetFunctionIdentity`, `FormatDiagnostic` und `JoinTokens` für Konsumenten, die stabile Identitäts- und Darstellungshelfer benötigen.

`FParseOptions` steuert, ob Includes und `#pragma` akzeptiert werden, ob unbekannte Präprozessor-Direktiven abgelehnt werden und ob Funktionsrümpfe geparst werden dürfen. `FTypeMapOptions` steuert die expliziten Richtlinien für rohe Zeiger auf bekannte Host-Typen, Rvalue-Referenzen, bekannte Host- oder Enum-Typen, bekannte Typparameter sowie Aliase, die verwendet werden, wenn Deklarationen auf ignorierten Includes beruhen. Konsumenten sollten diese Richtlinien bewusst setzen, anstatt ein permissives Parsen als Nachweis dafür zu behandeln, dass eine Deklaration automatisch bindbar oder transpilierbar ist.

Der AST bewahrt Quellcodepositionen, Diagnosen, Namespaces, Zugriffsrechte, qualifizierte Namen, Konstruktoren, Felder, Funktionen, Enums, Basistypen, Referenzarten, `cv`-Qualifizierung von Zeigern und referenzierten Typen sowie Semantikmodifizierer wie `constexpr`, `consteval`, `constinit` und `noexcept`. Konsumenten können einen Modifizierer daher ablehnen oder bewahren, statt ihn beim Parsen zu verlieren.

## Akzeptierte C++-Oberfläche

Der aktuelle Provider akzeptiert Namespaces, `using Name = Type`- und gewöhnliche `typedef Type Name`-Aliase, Typ-Parameter-Klassen-/-Funktions-/-Alias-Templates mit abschließenden Standard-Typargumenten, Scoped und Unscoped Enums, Klassen und Structs, Zugriffsspezifizierer, Felder, Konstruktoren, Methoden, freie Funktionen, globale Variablen, Ganzzahlen mit fester Breite, Standard-Strings sowie Standard-Container mit VeroScript-Entsprechung. Gewöhnliche und `u8`-Raw-String-Literale werden mit ihren vollständigen Begrenzern gescannt und in UTF-8-escapte Literale normalisiert; Wide-Raw-Strings werden abgelehnt. Einfache Deklaratorlisten gleichen Typs wie `int A = 1, B = 2` werden expandiert, während gemischte Zeiger-/Referenz-Deklaratorlisten nicht unterstützt werden. Benannte Vorwärtsdeklarationen werden mit ihren Definitionen zusammengeführt.

Out-of-Class-Konstruktoren, Destruktoren, Methoden, Operatoren und traditionelle Definitionen statischer Datenmember können im Projektmodus mit Deklarationen abgeglichen und in einer anderen Eingabedatei bereitgestellt werden. Qualifizierte Funktions- und Variablendefinitionen in Namespaces bleiben Namespace-Deklarationen. C++17-Attribute an Records, Enums, Enumeratoren, Feldern, Funktionen und Parametern werden strukturell für nachgelagerte Tools beibehalten; sie erhalten nicht automatisch VeroScript-Semantik.

Enum-Initialisierer unterstützen Ganzzahl- und portable Einzelzeichenliterale, frühere Enumeratoren, Klammern, unäre Operatoren, Arithmetik, Shifts, Bitoperationen, boolesche Literale, logische Negation sowie Vergleichs- und Gleichheitsoperatoren. Die Auswertung bewahrt die Ganzzahlliteral-Breiten und Vorzeichenbehaftetheit der Ziel-ABI, wendet C++-Ganzzahl-Promotions an, wickelt vorzeichenlose Arithmetik um und lehnt vorzeichenbehafteten Überlauf sowie ungültige Shift-Werte ab. Ergebnisse müssen in die öffentliche `int64`-Darstellung und den zugeordneten zugrunde liegenden Enum-Typ passen. Shifts negativer vorzeichenbehafteter Werte sowie Kurzschlussausdrücke mit `&&`/`||` werden weiterhin nicht unterstützt.

Unscoped Enums ohne expliziten zugrunde liegenden Typ behalten Initialisierertypen für Verweise auf frühere Enumeratoren bei; feste Enums verwenden ihren zugrunde liegenden Typ mit Ganzzahl-Promotion. MSVC-Hosts müssen für nicht festgelegte Enums, die von dieser Unterscheidung abhängen, `/Zc:enumTypes` (VS 2022 17.4 oder neuer) verwenden oder diesen Enums einen expliziten zugrunde liegenden Typ geben. Die Option ist standardmäßig deaktiviert, auch bei `/permissive-`; das SDK ändert die Compiler-Flags des Hosts nicht.

Die Präprozessorgrenze ist bewusst klein gehalten: `#pragma once`, Includes, konventionelle Include-Guards für ganze Dateien sowie `extern "C"`-Deklarationsblöcke oder -Deklarationen werden akzeptiert. Allgemeine bedingte Vorverarbeitung und unbekannte Direktiven werden abgelehnt, anstatt so geparst zu werden, als wären alle Zweige aktiv.

## Projekt-Merging

Die Sammlung über mehrere Dateien führt kompatible externe Deklarationen und benannte Vorwärtsdeklarationen zusammen. Sie lehnt doppelte Definitionen, wiederholte Eingabepfade und Kollisionen bei interner Bindung ab. Anonyme Namespaces werden abgelehnt, da das Verflachen dateiprivater Entitäten deren Sichtbarkeit verändern würde.

Das Zusammenführen ist kein Linker. Es wählt keine Definition anhand der Eingabereihenfolge aus, benennt interne Entitäten nicht um und löst keine beliebigen C++-Besitz- oder Speichersemantiken auf.

## Bewusste Ausschlüsse

Nicht-Typ-Template-Parameter, Parameter-Packs, Spezialisierungen, SFINAE, Concepts, abhängige Compile-Zeit-Ausdrücke, Unions, C-Arrays, anonyme Namespaces und unbekannte Präprozessor-Direktiven werden abgelehnt. Typ-Parameter-Klassen-/-Funktions-/-Alias-Templates werden einschließlich abschließender Standard-Typargumente beibehalten; ein Parameter ohne Standardwert nach einem Parameter mit Standardwert wird abgelehnt. Friend-Typ-/-Funktions-/-Member-Deklarationen werden als Deklarationen auf Record-Ebene beibehalten, Inline-Friend-Definitionen jedoch abgelehnt. Eine Richtlinie für rohe Zeiger kann einen einzelnen veränderbaren Zeiger auf einen bekannten Host-Typ zulassen; skalare Zeiger, `cv`-qualifizierte Zeiger, Zeiger auf `const` und mehrstufige Zeiger werden weiterhin nicht unterstützt. Rvalue-Referenzen eignen sich nicht für eine automatische Quellcode-Übersetzung.

`std::shared_ptr<T>` wird nicht auf `T` reduziert; gemeinsamer Besitz erfordert einen expliziten Adapter. `std::size_t` und `std::ptrdiff_t` werden entsprechend der aktiven Ziel-ABI zugeordnet. Mit `default` deklarierte Funktionen sind auf unterstützte C++17-Spezialmember-Signaturen beschränkt, und die `cv`-Qualifizierung von Zeiger und Zieltyp bleibt Bestandteil der Überladungsidentität.

Die Typsuche durchsucht zuerst den Deklarationsbereich und unterstützt relative qualifizierte Namen sowie absolute `::`-Namen. Deklarierte Benutzertypen haben Vorrang vor Komfortzuordnungen wie `string` und `vector`; unaufgelöste qualifizierte Typen erzeugen Fehler.

Records, Enums und gebundene Template-Parameter haben Vorrang vor äußeren Aliasen. Für die manuelle Aliasauflösung verwenden Sie die Überladung von `ResolveTypeAliases` mit drei Argumenten und `KnownHostTypes`, `KnownEnumTypes` sowie `KnownTypeParameters` in den Suchoptionen.

Ein leeres `FType::DeclarationScope` bezeichnet den globalen Gültigkeitsbereich und bleibt bei der Aliassubstitution unverändert. `FBaseType::Type` bewahrt strukturierte Basistypen einschließlich ihrer Suchbereiche und Template-Argumente. `bQualifyNamedTypes` fordert absolute Benutzertypnamen für die Quellcodeausgabe an; der Standardwert behält kanonische Katalognamen bei.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/frontend.md) · [de-DE](frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
