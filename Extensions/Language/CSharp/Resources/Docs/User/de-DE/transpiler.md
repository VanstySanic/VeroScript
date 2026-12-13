# C#-Transpiler

`VeroScriptCSharpTranspiler` konvertiert eine strikte, statisch analysierbare C#-12-Teilmenge in VeroScript-Quellcode. Er nutzt semantische Roslyn-Informationen gemeinsam mit `VeroScriptCSharpFrontend` und führt keine textuelle Token-Ersetzung durch. Der Transpiler ist ein Quellkonvertierungswerkzeug, getrennt vom C#-Laufzeit-SDK, BindGen und dem VeroScript-nach-C#-AOT-Backend.

## Einzeldatei-Konvertierung

```powershell
veroscript-csharp-transpiler Program.cs -o Program.vs `
	--source-map Program.vs.map.json `
	--veroscript veroscript
```

`--veroscript` wählt die ausführbare VeroScript-Datei oder das SDK-Stammverzeichnis zur Validierung des generierten Quellcodes aus. Die Validierung ist standardmäßig aktiviert. Der Befehl schreibt die VeroScript-Datei und die Source-Map erst dann, wenn Parsen, Lowering, Validierung und Ausgabebereitstellung erfolgreich waren; eine fehlgeschlagene Konvertierung ersetzt keine vorhandene Ausgabe.

Die öffentliche Bibliotheks-API bietet `CSharpTranspiler.TranspileSource` und `CSharpTranspiler.TranspileFile`. Ergebnisse enthalten generierten Quellcode, Source-Map-JSON und `CSharpDiagnostic`-Werte. `CSharpTranspileOptions` steuert Validierung, Validator, generierten Pfad, Timeout und C#-Parse-Optionen.

## Projektkonvertierung

```powershell
veroscript-csharp-transpiler Models/User.cs Services/UserService.cs `
	--project-root . `
	--output-dir generated/veroscript `
	--veroscript veroscript
```

Der Projektmodus parst alle Eingaben als eine einzige C#-Kompilierung. Er löst dateiübergreifende Symbole auf, leitet explizite Importe ab, bewahrt Pfade relativ zu `--project-root` und schreibt pro Eingabe eine generierte Quelldatei sowie eine `.map.json`-Source-Map. Das Standardmanifest ist `transpile.manifest.json`; verwenden Sie `--manifest`, um einen anderen Pfad zu wählen. Die generierten Dateien und das Manifest werden als ein Ausgabesatz geschrieben und zurückgerollt, falls die Bereitstellung fehlschlägt.

Die Projekt-API ist `CSharpTranspiler.TranspileProject` mit `CSharpTranspileProjectOptions`. Ihr Ergebnis enthält Datensätze der generierten Dateien, das deterministische Manifest-JSON und Diagnosen. Jede Eingabe muss innerhalb des Projektstammverzeichnisses liegen und darf nur einmal vorkommen.

Falls zwei Eingaben denselben relativen Ausgabenamen erzeugen würden, erhält der spätere Name ein deterministisches Pfad-Hash-Suffix.

## Befehlszeilenoptionen

| Option | Geltungsbereich und Bedeutung |
| --- | --- |
| `-o`, `--output` | Ausgabepfad für Einzeldateien. Im Einzeldateimodus erforderlich und im Projektmodus nicht zulässig. |
| `-h`, `--help` | Gibt Nutzungshinweise aus und beendet das Programm. |
| `--version` | Gibt die Transpiler-Version aus und beendet das Programm. |
| `--source-map` | Pfad der Source-Map für Einzeldateien. Standard ist `<output>.map.json`; im Projektmodus nicht zulässig. |
| `--output-dir` | Aktiviert den Projektmodus und wählt das Verzeichnis für generierte Ausgaben. |
| `--manifest` | Pfad des Projektmanifests. Standard ist `transpile.manifest.json` im Ausgabeverzeichnis. |
| `--project-root` | Stammverzeichnis zur Berechnung projektrelativer Ausgabenamen. Jede Eingabe muss darin liegen. |
| `--reference` | Fügt eine Metadaten-Assembly hinzu; wiederholen Sie die Option für mehrere Assemblies. |
| `--language-version` | Wählt die zum Parsen verwendete C#-Sprachversion. |
| `--veroscript` | Wählt die ausführbare VeroScript-Validator-Datei oder das SDK-Stammverzeichnis. |
| `--timeout` | Legt das Validierungs-Timeout für generierten Quellcode in Sekunden fest; Standard ist 120. |
| `--no-validate` | Überspringt die Compiler-Validierung; nur verwenden, wenn eine andere explizite Stufe den generierten Quellcode validiert. |

Der Projektmodus wird gewählt, wenn mehr als eine Eingabe angegeben wird oder wenn `--output-dir` oder `--manifest` vorhanden ist. Er erfordert stets `--output-dir`.

## Ausgabemetadaten

Eine Source-Map erfasst den Quell- und Ausgabepfad sowie ein Array von Zuordnungen. Jede Zuordnung identifiziert eine generierte Zeile sowie den entsprechenden Quellpfad, die Zeile und die Spalte:

```json
{
	"version": 1,
	"source": "Program.cs",
	"generated": "Program.vs",
	"mappings": [
		{
			"generatedLine": 1,
			"sourcePath": "Program.cs",
			"sourceLine": 1,
			"sourceColumn": 1
		}
	]
}
```

Das Projektmanifest verwendet die folgenden stabilen Felder:

```json
{
	"version": 1,
	"kind": "veroscript.csharp-transpiled-project",
	"projectWideAccess": true,
	"files": [
		{
			"input": "Models/User.cs",
			"output": "Models/User.vs",
			"sourceMap": "Models/User.vs.map.json"
		}
	]
}
```

Die Pfade im Manifest sind projektrelativ und verwenden `/` als Trennzeichen. Halten Sie Manifest, generierte Quellen und Source-Maps aus demselben Transpilierungslauf zusammen.

## Unterstützte C#-Oberfläche

Die unterstützte Teilmenge umfasst:

- Namespaces, Enums, Klassen, Structs und statische Klassen als Deklarationen auf Namespace-Ebene;
- `public`-, `protected`- und `private`-Felder, symmetrische automatische Eigenschaften, Konstruktoren, statische Member, Instanzmember und Methoden;
- uneingeschränkte generische Typen und freie Funktionen, primitive Typen sowie die Standard-Container-Typen von VeroScript;
- lokale Typableitung, Aufrufe, Objekt- und Sammlungserstellung, Indizierung, Casts, Arithmetik, Zuweisungen, Bedingungen, Schleifen einschließlich `do`/`while` und klassischer `for`-Schleifen mit mehreren Deklarationen oder Iterationsausdrücken, `foreach` und `switch`;
- gewöhnlichen `throw`-, `try`-, `catch`- und `finally`-Kontrollfluss;
- Typaliase, konstante lokale Variablen, `params`, Delegate-/Funktionstypen sowie Ausdrucks- oder Block-Lambdas;
- referenzrückgebende Methoden, lokale Referenzen, Labels und `goto`, abgesenkt auf die entsprechenden VeroScript-Aliasing- und Kontrollflussformen.

Explizite generische Member-Aufrufe werden mit ihren konkreten Typargumenten beibehalten, wenn der Aufruf darstellbar ist; beispielsweise wird `Helpers.Pick<long>(1)` zu `Helpers::Pick<int64>(1)`. Verschachtelte Typdeklarationen werden mit einer Diagnose abgelehnt, anstatt als ungültiges oder mehrdeutiges VeroScript ausgegeben zu werden; verschieben Sie die Deklaration auf Namespace-Ebene, wenn sie transpiliert werden muss.

`Console.Write` und `Console.WriteLine` behalten ihr jeweiliges Zeilenumbruchverhalten bei. Das C#-Referenz-Closure-Verhalten bleibt ebenfalls erhalten, wo die unterstützten Lambda-Formen dies erfordern. Zeichenkettenliterale bewahren NUL und andere unterstützte Steuerzeichen. Ungepaarte UTF-16-Surrogate schlagen sicher fehl (fail closed), da VeroScript keine verlustfreie UTF-8-Darstellung dafür besitzt.

Generiertes VeroScript folgt den normalen VeroScript-Syntax- und Einrückungsregeln. Beispielsweise wird eine unterstützte C#-Methode als VeroScript-Funktion mit expliziten Typen ausgegeben:

```VeroScript
int Add(int left, int right)
{
	return left + right;
}
```

## Explizite Grenzen

Funktionen, deren Semantik nicht originalgetreu abgebildet werden kann, werden mit einer `VSCT2001`-Diagnose abgelehnt, statt stillschweigend angenähert zu werden. Die aktuelle Ablehnungsgrenze umfasst:

- `async`/`await`, Tasks, Iteratoren und LINQ-Abfragesyntax;
- Delegate-Deklarationen und Ereignisse;
- Nullable-Referenzsemantik, `unsafe`- oder Zeigercode, Reflexion und `dynamic`;
- generische Einschränkungen (Constraints) und Schnittstellen;
- Catch-Filter;
- asymmetrische oder berechnete Eigenschaften;
- Konstruktorverkettung; sowie
- partielle Typen, die über mehrere Dateien verteilt sind.

`--reference` kann für Metadaten-Assemblies wiederholt werden, und `--language-version` wählt die C#-Syntaxversion. Diese Optionen erweitern die unterstützte VeroScript-Semantik nicht. `--timeout` begrenzt die Validierung des generierten Quellcodes. Verwenden Sie `--no-validate` nur dann, wenn eine andere explizite Stufe die Compiler-Validierung durchführt; eine erfolgreiche Quellcode-Generierung allein belegt noch nicht, dass die Ausgabe ausführbar ist.

## Ganzzahl-Lowering und numerische Grenzen

Der Transpiler bewahrt standardmäßig ungeprüfte Ganzzahladdition, -subtraktion, -multiplikation, Negation, Inkremente, zusammengesetzte Zuweisungen und Ganzzahl-Casts durch Überlauf (Wrap-around) an der aufgelösten Breite. Shift-Zähler werden auf 31 oder 63 maskiert. Zusammengesetzte Zuweisungen werten das Ziel und seinen alten Wert einmal vor dem rechten Operanden aus; automatische Eigenschaften werden als Felder ausgegeben. Ganzzahldivision und -rest werfen fangbare Skriptausnahmen bei Nulldivisoren und bei Überlauf von vorzeichenbehaftetem Minimum durch -1. Ganzzahlige `double`-Konstanten behalten ihren Gleitkommatyp.

<a id="numeric-and-console-boundaries"></a>

Explizite `checked`/`unchecked`-Kontexte, nicht konstante Gleitkommadivision/-rest oder Gleitkomma-zu-Ganzzahl-Konvertierungen sowie nicht-endliche Gleitkommakonstanten schlagen mit `VSCT2001` fehl, auch wenn die Validierung deaktiviert ist. Endliche numerische Kompilierzeitkonstanten werden von Roslyn gefaltet. Die Analyse verwendet die standardmäßige ungeprüfte Kompilierungseinstellung und importiert keine Überlaufprüfungsoption eines konsumierenden Projekts.

Ganzzahlige Enum-Casts laufen über ihre deklarierte zugrunde liegende Breite um. Vorzeichenlose 64-Bit-Enums, arithmetische/bitweise Enum-Mutationen, nicht konstante Verengung von `double` nach `float` sowie nicht konstante Konvertierung von 64-Bit-Ganzzahlen nach `float` schlagen mit `VSCT2001` fehl. `Console` akzeptiert ein Zeichenketten-, Ganzzahl- oder Wahrheitswert-Argument sowie ein leeres `Console.WriteLine()`. `Console.Write` verwendet `std::console::write` ohne Zeilenumbruch; `Console.WriteLine` verwendet `std::print` mit Zeilenumbruch. Boolescher Text ist `True`/`False`, auch bei Zeichenkettenverkettung und `+=`. Die Qualifizierung von Standardfunktionen verhindert, dass gleichnamige Quellfunktionen die Ausgabe oder Ganzzahl-Textkonvertierung abfangen. Formatierte oder mehrargumentige `Console`-Überladungen sowie Gleitkomma-, Enum-, Objekt- oder Array-Formatierung schlagen sicher fehl, statt die CLR-Textsemantik zu verändern.

Der C#-Transpiler wendet Roslyn-Operandenpromotionen vor gemischten Ganzzahl- und Gleitkommavergeichen an und bewahrt so die C#-Float-Rundung vor dem Kernvergleich.

Numerische bedingte Verzweigungen wenden die von Roslyn gewählten impliziten Konvertierungen an und bewahren Ganzzahlbreiten sowie Float-Rundung; nur der ausgewählte Zweig wird ausgewertet. Nicht konstante Konvertierungen von 64-Bit-Ganzzahlen nach `float` werden auch innerhalb bedingter Verzweigungen abgelehnt.

## Verknüpfte Ausgabepfade

Unter Windows werden `\\?\`-, `\\.\`- und Volume-GUID-Pfadaliase anhand ihres endgültigen Dateisystemorts verglichen. Diese Aliase können dieselben Prüfungen nicht umgehen; eindeutige Ausgabepfade bleiben unterstützt.

Die BindGen- und Transpiler-CLIs lösen vorhandene Verzeichnis- und Dateilinks vor dem Bereitstellen der Ausgabe auf. Pfade über Symlinks oder Windows-Junctions können keine Eingabequelle überschreiben und dieselbe Ausgabe nicht zweimal benennen. Eindeutige Ausgaben innerhalb verknüpfter Verzeichnisse bleiben unterstützt.

`--timeout` und `ValidationTimeout` decken das Beenden des Validators und das Lesen beider Ausgabestreams für jeden Aufruf ab. Falls ein Launcher beendet wird, während ein Kindprozess eine umgeleitete Pipe offen hält, schlägt die Validierung bei Ablauf der Frist dennoch mit `VSCT2004` fehl. Eine fehlgeschlagene Validierung ersetzt keine CLI-Ausgabedateien.

Statische Felder und automatische Eigenschaften akzeptieren weggelassene oder zur Kompilierzeit konstante Initialisierer. Nicht konstante statische Initialisierer und statische Konstruktoren schlagen mit `VSCT2001` fehl, selbst wenn die Validierung deaktiviert ist, da die globale Initialisierung von VeroScript weder den Zeitpunkt der CLR-Typinitialisierung noch Nebenwirkungen oder Abhängigkeitsreihenfolgen bewahren kann. Initialisieren Sie dynamischen statischen Zustand explizit aus `Main` oder einer anderen anwendungsgesteuerten Methode heraus.

Zeichenketten-, Array- und abgebildete Sammlungsfelder sowie automatische Eigenschaften erfordern einen expliziten Nicht-Null-Initialisierer. Abgebildete Sammlungen umfassen `List<T>`, `Dictionary<TKey, TValue>`, `SortedDictionary<TKey, TValue>`, `HashSet<T>`, `Queue<T>` und `Stack<T>`. Weggelassene Initialisierung und die Zuweisung von `null` an diese Typen schlagen mit `VSCT2001` fehl, auch ohne Validierung, da das Ersetzen von CLR-Nullreferenzen durch leere Zeichenketten oder Container das Gleichheits- und Ausnahmeverhalten verändert. Gleichheits- und Ungleichheitsvergleiche unterstützter Nicht-Null-Arrays und abgebildeter Sammlungen mit `null` bleiben unterstützt; Zeichenkettenvergleiche mit `null` liegen außerhalb der Teilmenge.

## Ausgabenamen-Kollisionen

Ausgabenamen von Transpiler-Projekten werden auf jedem Host ohne Berücksichtigung der Groß-/Kleinschreibung und nach Unicode-NFC-Normalisierung verglichen. Eingaben werden in Pfadreihenfolge zugewiesen. Eine Kollision erhält ein deterministisches Pfad-Hash-Suffix; falls dieser Name bereits belegt ist, wird ein zusätzliches numerisches Suffix verwendet. Lesen Sie die zurückgegebenen Datensätze oder das Manifest für die tatsächlichen Dateinamen, statt sie selbst zu rekonstruieren.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/transpiler.md) · [de-DE](transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
