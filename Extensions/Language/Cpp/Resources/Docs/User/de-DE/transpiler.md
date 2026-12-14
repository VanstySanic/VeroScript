# C++-Transpiler

`VeroScriptCppTranspiler` wandelt eine strenge, semantikerhaltende C++17-Teilmenge in VeroScript-Quellcode um. Er teilt sich den AST und die Typzuordnung mit dem [C++-Frontend](frontend.md), ist jedoch unabhängig von BindGen und von der sprachneutralen Interop-ABI.

## Einzeldatei-Konvertierung

```powershell
VeroScriptCppTranspiler Resources/Examples/Basic.cpp `
  -o build/Basic.vs `
  --source-map build/Basic.vs.map.json
```

Das Ergebnis enthält VeroScript-Quellcode und eine optionale Source Map auf Deklarationsebene. Generierter Quellcode wird standardmäßig vom VeroScript-Compiler validiert, und die Ausgabe wird erst geschrieben, nachdem Parsen, Absenken und Validierung erfolgreich waren.

`FTranspileOptions` steuert die Validierung des generierten Quellcodes, den für Source Maps und Diagnosen verwendeten Pfad des generierten Quellcodes, zusätzliche bekannte Host- und Enum-Typen, bekannte Typaliase sowie explizite Attributzuordnungen. Die entsprechenden Projektoptionen enthalten Validierung und Attributzuordnungen für die Projektausgabe. Ein erfolgreiches Ergebnis enthält `Source`, `SourceMapJson` und Diagnosen; der Projektmodus gibt die generierten Dateien samt Manifest zurück.

Die CLI akzeptiert außerdem wiederholbare Zuordnungen `--attribute-map cpp=vero`. Attribute in den Namespaces `veroscript::` und `vero::` werden direkt abgesenkt; andere Attribut-Namespaces erfordern eine explizite Zuordnung. Die Zuordnung ist wiederholbar, sodass mehrere C++-Hersteller-Namespaces auf VeroScript-Annotationsnamen abgebildet werden können. Generierter Quellcode wird standardmäßig validiert; verwenden Sie `--no-validate` nur dann, wenn eine separate Validierungsstufe für die Prüfung der generierten Dateien zuständig ist.

Die CLI-Optionen sind:

| Option | Bedeutung |
| --- | --- |
| `-o`, `--output` | VeroScript-Ausgabe für eine einzelne Datei; erfordert genau eine Eingabe. |
| `--source-map` | Optionale Source Map auf Deklarationsebene für eine einzelne Datei. |
| `--output-dir` | Aktiviert den Projektmodus und gibt pro Eingabe eine Quelldatei und eine Map aus. |
| `--manifest` | Pfad des Projektmanifests; standardmäßig `transpile.manifest.json` im Ausgabeverzeichnis. |
| `--attribute-map` | Wiederholbare exakte Zuordnung von C++-Attributen zu VeroScript-Annotationen. |
| `--no-validate` | Überspringt die Kompilierung des generierten Quellcodes; für kontrollierte Tooling-Tests reserviert. |
| `--version`, `--help` | Gibt Versions- oder Verwendungsinformationen aus. |

## Projekt-Konvertierung

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

Der Projektmodus parst und führt jede Eingabe zusammen, bevor etwas ausgegeben wird. Er erzeugt pro Eingabe eine `.vs`-Datei und eine Source Map sowie ein deterministisches Manifest. Das Manifest führt generierte Module als implizite Importe auf und aktiviert projektweiten Zugriff; übergeben Sie dieselben Richtlinien an Compiler, Laufzeit und IDE-Arbeitsbereich. Kollisionen bei Basisnamen erhalten deterministische Pfad-Hashes. Zueinander passende Funktionsdeklarationen und -definitionen sowie `extern`-Globale werden vor der Ausgabe zusammengeführt.

Das Projektmanifest verwendet diese stabilen Felder:

```json
{
	"version": 1,
	"kind": "veroscript.transpiled-project",
	"allowProjectWideAccess": true,
	"modulePaths": ["Types.vs"],
	"implicitImportPaths": ["Types.vs"],
	"files": [
		{
			"input": "Source/Types.cpp",
			"source": "Types.vs",
			"sourceMap": "Types.vs.map.json"
		}
	]
}
```

Manifest, generierte Quelldateien und Source Maps müssen aus demselben Transpilierungslauf stammen. Die Pfade in den Feldern der generierten Dateien sind projektrelativ.

## Unterstützte Teilmenge

Die unterstützte Teilmenge umfasst wertbasierten Code, Namespaces, Enums, Klassen und Structs, Konstruktoren, Methoden, globale Variablen, Container, `this->member`, skalares `static_cast`, `typedef`/`using`-Aliase, gewöhnliche und `u8`-Raw-Strings sowie typisiertes `throw`, `try`/`catch`, Catch-All-Handler und Rethrow. Alias-Templates werden in strukturierten Deklarationstypen expandiert. Klassen-, Struct- und freie Funktions-Templates ausschließlich mit `typename`/`class`-Parametern, einschließlich abschließender Standard-Typargumente, werden auf offene VeroScript-Generics abgesenkt. C++-Enum-Initialisierer verwenden denselben geprüften Auswerter wie das Frontend. `inline static`-Datenmember sowie nicht-`inline` statische Datenmember mit passender Definition werden unterstützt.

Deklarationsattribute werden auf VeroScript-Annotationen abgesenkt. Explizite Attribute verwenden `@Name`; C++-Parameterattribute werden vom C++-Transpiler abgelehnt, da er derzeit keine Abbildung auf VeroScript-Parameterannotationen unterstützt, obwohl BindGen sie im Katalog beibehält. Destruktoren und unterstützte `friend`-Deklarationen werden abgesenkt, sofern ihre Semantik darstellbar ist; Inline-Friend-Definitionen werden nicht akzeptiert. Der Projektmodus löst passende Deklarationen über Eingaben hinweg auf. Gewöhnliche Methodenrümpfe bleiben in ihrem definierenden Modul; Spezialmember und statische Daten behalten die Ein-Datei-Anforderungen des Kerns bei.

## Abgelehnte Semantik

Besitzoperationen, beliebiger Zeigerzugriff, RTTI, Coroutinen, fortgeschrittene C++-Template-Funktionen, nicht unterstützte Standardbibliotheks-Komponenten, gemeinsamer Besitz, unaufgelöste `extern`-Globale, Allokations- und Speicherkonstrukte, Referenzfelder oder globale Referenzen, nicht unterstütztes `constexpr`/`consteval`/`constinit`/`noexcept`, `goto` sowie nicht unterstützte Attribut- oder Friend-Formen werden abgelehnt. Der Transpiler entfernt niemals stillschweigend ein semantisches Merkmal, das er nicht darstellen kann.

Methodenlokale Template-Parameterlisten, explizite C++-Funktions-Template-Argumentaufrufe, Nicht-Typ-Parameter, Parameter-Packs, Spezialisierung, SFINAE, Concepts und abhängige Compile-Zeit-Ausdrücke bleiben außerhalb der semantikerhaltenden Teilmenge. Ein generischer Alias, der innerhalb eines opaken Funktionsrumpfs, einer Friend-Tokensequenz oder eines Initialisierers referenziert wird, wird abgelehnt, da eine textuelle Ersetzung die C++-Suchregeln nicht bewahren kann.

Projekt-Merging ist kein Linker. Qualifizierte Namespace-Definitionen bleiben Namespace-Deklarationen. Doppelte Funktionen oder Variablen mit interner Bindung erzeugen `cpp.merge.internal_linkage_collision`; das Tool benennt sie nicht um und wählt keine Definition anhand der Eingabereihenfolge aus. Mehrere Ausgaben werden gemeinsam übernommen, sodass eine Source Map nicht außer Synchronisation mit ihrem generierten Quellcode geraten kann.

Die Projektvalidierung kompiliert den endgültigen generierten Modulgraphen mit den Sichtbarkeitsrichtlinien des Manifests. Fehler werden auf die ursprünglichen C++-Dateien zurückabgebildet. Ein Merge, der den Suchbereich eines Konstruktors/Destruktors nicht bewahren kann, wird abgelehnt. Out-of-Class-Definitionen für Klassentemplates bleiben nicht unterstützt und erzeugen eine explizite Diagnose.

## Numerische Typen und Ganzzahlliterale

Lokale Variablen und `static_cast`-Ziele verwenden dieselbe Plattformzuordnung wie Deklarationssignaturen. Ganzzahlliterale wählen ihren Typ nach dem C++17-Datenmodell der Build-Plattform des Tools und verwenden anschließend Skript-Suffixe; Oktal-, Binär- und Zifferntrennzeichen behalten ihre Werte bei. Hexadezimale Gleitkommaliterale und `long double`-Literale werden explizit abgelehnt. Numerische Konvertierungen erfordern Werte innerhalb des Zielbereichs und melden andernfalls Skript-Bereichsfehler; Code, der sich auf C++-Verengungsabschneidung oder gemischte Vorzeichen-Promotion verlässt, muss explizit umgeschrieben werden.

`std::pair<T,U>` wird auf das Soft-Builtin `pair<T,U>` des Kerns abgebildet. Wenn ein sichtbares Benutzertemplate mit demselben Namen und derselben Stelligkeit diesen Typ abfangen würde, schlägt die Transpilierung mit `cpp.transpile.standard_pair_shadowed` fehl, einschließlich im Projektmodus und bei deaktivierter Validierung des generierten Quellcodes. Benennen Sie das Benutzertemplate um oder stellen Sie einen expliziten Adapter bereit. Templates mit anderer Stelligkeit oder in unabhängigen Namespaces können koexistieren.

VeroScript-Template-Parameter dürfen keinen globalen Typ oder gewöhnlichen Alias verdecken. Solche C++-Deklarationen werden vor der Ausgabe mit `cpp.transpile.template_parameter_shadow_unsupported` abgelehnt, einschließlich im Projektmodus und bei deaktivierter Validierung des generierten Quellcodes. Benennen Sie den C++-Template-Parameter vor dem Transpilieren um. Alias-Templates werden strukturell aufgelöst und behalten ihre eigenen Parameterbindungen bei.

Strukturierte Deklarationstypen verwenden absolute Benutzertypnamen einschließlich verschachtelter Template-Argumente, sodass das Verschieben von Deklarationen zwischen Ausgabe-Namespaces sie nicht neu binden kann. Basistypen behalten ihre ursprünglichen Suchbereiche bei. Die Ziel-Vererbungsgrammatik kann eine globale Basisklasse nicht ausdrücken, die durch einen lexikalischen Namensvetter verdeckt wird; dies schlägt vor der Ausgabe mit `cpp.transpile.global_base_shadowed` fehl, auch wenn die Validierung des generierten Quellcodes deaktiviert ist. Builtin-Container-Basistypen und abhängige Typparameter-Basistypen werden mit `cpp.transpile.base_type_unsupported` abgelehnt; Vererbung erfordert einen bekannten Record-Typ.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/transpiler.md) · [de-DE](transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
