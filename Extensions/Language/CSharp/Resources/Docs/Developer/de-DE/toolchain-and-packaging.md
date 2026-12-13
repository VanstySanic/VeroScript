# C#-Toolchain und Paketvertrag

## Strikte Werkzeuggrenzen

Wenn ein Einstiegspunkt vorhanden ist, senkt der C#-Transpiler genau den vom C#-Compiler ausgewählten Einstiegspunkt ab und keine Heuristik nach Klassennamen. Er akzeptiert ausschließlich ein parameterloses `static void Main()` oder `static int Main()`, das in einem statischen Typ deklariert ist; mehrdeutige, argumentnehmende oder in Instanzcontainern deklarierte Einstiegspunkte schlagen mit `VSCT2001` fehl. BindGen lehnt C#-Indexer ab, da Binding Catalog v1 kein Lowering für Host-Indexer kennt. Keines der Werkzeuge lässt einen nicht unterstützten Einstiegspunkt oder ein nicht unterstütztes Member stillschweigend weg, und die Generierung übernimmt ihre Ausgabe erst nach erfolgreicher Validierung.

## Frameworks und SDKs

`VeroScriptCSharp` zielt auf `net8.0` und `net9.0`, verwendet die C#-Sprachversion 12.0, erzeugt XML-Dokumentation und aktiviert die Paket-API-Validierung. Das Laufzeitpaket ist `VeroScript.CSharp`. CMake prüft vor dem Bauen das installierte .NET-SDK und führt verwaltete Tests für beide Zielframeworks aus.

Die Projekte für das C#-Frontend, den Transpiler und BindGen zielen ebenfalls auf `net8.0` und `net9.0`. Ihre Build-Werkzeuge erfordern ein .NET-SDK 9.0 oder neuer in der aktuellen CMake-Toolchain. Dies ist eine Voraussetzung für den Werkzeug-Build und darf nicht mit den unterstützten Zielframeworks des Laufzeitpakets verwechselt werden. Paketierte Befehlszeilenwerkzeuge verwenden `Major`-Laufzeit-Roll-Forward, wenn die angeforderte .NET-8- oder .NET-9-Laufzeit nicht installiert ist, sodass sie auf einer neueren unterstützten Hauptlaufzeit laufen können.

## Paketinhalt

Das Laufzeit-`.nupkg` enthält die verwalteten Assemblies für `net8.0`/`net9.0`, die XML-API-Dokumentation, `buildTransitive`-Integrations-Targets und die Lizenz. Debug-Symbole werden separat in `.snupkg` ausgeliefert. Die Quelldateien `README.md`, `API.md` und `MOBILE.md` werden nicht paketiert; beziehen Sie Benutzerhandbücher aus der separaten Resources-Dokumentation. Die native Interop-Laufzeit bleibt eine Host-Bereitstellungseingabe. CMake installiert die frameworkspezifischen verwalteten Ausgaben und generierten NuGet-Pakete in den SDK-Paketbereich.

## C#-AOT-Quellbündel

`VeroScriptCSharpAot` stellt sowohl eine einzelne generierte C#-Kompilierungseinheit als auch ein deterministisches `FCSharpAotSourceBundle` bereit. Ein Bündel enthält relative Quelldateien für Laufzeitunterstützung, das abgesenkte Programm und den Einstiegspunkt zusammen mit einem SDK-Projekt und maschinenlesbarem `ManifestJson`. `BuildCSharpSourceBundle` paketiert bereits ausgegebenes C#, ohne den generierten Quellcode neu zu schreiben.

Einstiegspunkte für Quellcode, Dateien und geprüfte Programme akzeptieren dieselben Loader-Steuerungen: Importpfade, implizite Importpfade, `Defines`, Richtlinie für zyklische Importe und Richtlinie für projektweiten Zugriff. Die optionsfähigen Überladungen tragen zusätzlich den Host-Katalog und Codegenerierungseinstellungen. Ein fehlgeschlagenes Laden, eine fehlgeschlagene semantische Prüfung, ein fehlgeschlagener Lowering-Schritt oder eine fehlgeschlagene Bündelerstellung muss einen Fehler zurückgeben, ohne ein teilweise baufertiges Bündel zu hinterlassen. Relative Pfade und Manifestfelder sind Teil des Ausgabevertrags, kein Darstellungstext, und dürfen niemals lokalisiert werden.

## Prüfungen der generierten Registrierung

Die BindGen-Paketierung umfasst Kataloggenerierung, Kompilierungs- und Laufzeittests für generierte Registrierungen, C++-Katalogimporttests und Paketprüfung. Eine Änderung am generierten C#-Quellcode oder an der Katalogform ist erst vollständig, wenn alle Konsumenten der generierten Registrierung weiterhin kompilieren und laufen.

## Quellcode-Transpilierung

`VeroScript.CSharpTranspiler` und `VeroScript.CSharpTranspiler.Tool` bieten eine strikte Konvertierung von C# nach VeroScript. Der Projektmodus löst alle Quelldateien als eine einzige Roslyn-Kompilierung auf, gibt semantische dateiübergreifende Importe, Source-Maps und ein deterministisches Manifest aus und schreibt den Ausgabesatz atomar. Generierte Quellen werden standardmäßig vom echten VeroScript-Validator kompiliert.

## Abhängigkeitshinweise der Werkzeuge

Die Ausgaben von C#-Frontend, BindGen-CLI und Transpiler-CLI behalten die originalen Roslyn-Hinweise unter `licenses/` bei; das Frontend-NuGet-Paket und beide .NET-Tool-Pakete enthalten sie ebenfalls. Diese ergänzen den MIT-Hinweis des Projekts. Aktualisieren Sie bei einer Änderung der Roslyn-Version die [Hinweisquellen](../../../Licenses/README.md) und bewahren Sie die vollständigen Dateien `Roslyn-LICENSE.txt` und `Roslyn-ThirdPartyNotices.rtf`, einschließlich der RTF-Kodierung. Die Paketprüfung vergleicht sie mit den Quellhinweisen. Lokalisieren Sie niemals vorgelagerte Lizenztexte.

## Generische Stelligkeit von Standardcontainern

Siehe [C#-Frontend — Generische Stelligkeit von Standardcontainern](../../User/de-DE/frontend.md#container-mapping-arity).

## Ganzzahl-Lowering und numerische Grenzen

Der Transpiler bewahrt standardmäßig ungeprüfte Ganzzahladdition, -subtraktion, -multiplikation, Negation, Inkremente, zusammengesetzte Zuweisungen und Ganzzahl-Casts durch Überlauf (Wrap-around) an der aufgelösten Breite. Shift-Zähler werden auf 31 oder 63 maskiert. Zusammengesetzte Zuweisungen werten das Ziel und seinen alten Wert einmal vor dem rechten Operanden aus; automatische Eigenschaften werden als Felder ausgegeben. Ganzzahldivision und -rest werfen fangbare Skriptausnahmen bei Nulldivisoren und bei Überlauf von vorzeichenbehaftetem Minimum durch -1. Ganzzahlige `double`-Konstanten behalten ihren Gleitkommatyp. CLR-/VeroScript-Ausführungsparitätstests decken diese Grenzen ab.

Siehe [C#-Transpiler — Ganzzahl-Lowering und numerische Grenzen](../../User/de-DE/transpiler.md#numeric-and-console-boundaries).

Das Werkzeugpaket-Gate installiert den Transpiler und nutzt ihn, um Quellcode zu generieren, mit dem echten Compiler zu validieren und auszuführen. Es prüft vorzeichenlose Division/Rest, vorzeichenbehafteten Überlauf, Boolesche Text- und Zeilenumbruchbehandlung, fangbare Division durch Null sowie die Ablehnung nicht unterstützter geprüfter Zeichenkettenkonstanten, selbst wenn die Validierung deaktiviert ist.

C#-AOT-Konvertierungen von Gleitkomma- in Ganzzahlen schneiden gegen Null ab und prüfen den Binärwert vor dem Cast gegen den Zielbereich. Sie bewahren darstellbare 64-Bit-Ganzzahlwerte ohne Dezimalrundung. Vorzeichenlose Ziele lehnen negative Eingaben ab, einschließlich negativer Bruchteile; NaN, Unendlich und Werte außerhalb des Bereichs schlagen fehl. Regressionsprüfungen decken Ganzzahlgrenzen in verwalteter und NativeAOT-Ausführung ab.

Siehe [C# AOT — Wahl zwischen C# AOT und dem C#-SDK](../../User/de-DE/aot.md#aot-floating-conversions).

Der C#-Transpiler wendet Roslyn-Operandenpromotionen vor gemischten Ganzzahl- und Gleitkommavergeichen an und bewahrt so die C#-Float-Rundung vor dem Kernvergleich.

Numerische bedingte Verzweigungen wenden die von Roslyn gewählten impliziten Konvertierungen an und bewahren Ganzzahlbreiten sowie Float-Rundung; nur der ausgewählte Zweig wird ausgewertet. Nicht konstante Konvertierungen von 64-Bit-Ganzzahlen nach `float` werden auch innerhalb bedingter Verzweigungen abgelehnt.

Siehe [C#-Laufzeit und Interop-Adapter — Freigabe beibehaltener Callables](runtime-and-interop.md#managed-marshalling-maintenance).

[Android und iOS / MAUI](../../User/de-DE/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

Das Paketieren mit aktivierter mobiler Unterstützung verwendet dasselbe Projekt und dieselbe Paketidentität: `VeroScriptIncludeMobile=true` schließt Desktop-.NET-8/9 sowie beide .NET-10-Ziele für Android und iOS mit dem verifizierten nativen SDK ein.

Wenn ungenutzte über `core.vs` importierte Implementierungen entfernt werden, behalten aufgelöste Bytecode-Aufrufe ausführbare Abhängigkeiten bei, generische Rümpfe behalten ihre Abhängigkeiten von freien Symbolen bei, und Typabhängigkeiten werden aus bereichsgebundenen AST-Deklarationen und Ausdrücken gesammelt, wobei öffentliche Typnamen über die Core-Aliastabelle aufgelöst werden. Aufrufe wie `std::sqrt`, `std::algorithm::sort` und Typen wie `std::delegate` behalten ihre erforderlichen Implementierungen bei. Lokale Namen, Instanzmembernamen und gewöhnliche Zeichenketteninhalte werden nicht als globale Funktionsreferenzen behandelt.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](toolchain-and-packaging.md) · [es-ES](../es-ES/toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](../it-IT/toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](../pt-BR/toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
