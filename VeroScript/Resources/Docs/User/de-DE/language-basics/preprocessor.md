# Präprozessor

Der Präprozessor läuft vor der lexikalischen und semantischen Analyse. Er unterstützt bedingte Kompilierung, objektähnliche Makros, funktionsähnliche Makros, Stringifizierung, Token-Verkettung und Moduleinbindung.

## Objektähnliche Makros

Ein objektähnliches Makro ersetzt einen Namen durch eine vordefinierte Token-Folge:

```VeroScript
#define VERSION 2
#define MAX_COUNT 64

int version = VERSION;
int capacity = MAX_COUNT;
```

Die Makroexpansion erfolgt, bevor der Compiler die Typprüfung durchführt. Ein Makro besitzt keinen eigenen statischen VeroScript-Typ; der expandierte Ausdruck muss weiterhin den gewöhnlichen Syntax- und Typregeln genügen.

## Funktionsähnliche Makros

Ein funktionsähnliches Makro akzeptiert Argumente. Klammern Sie Argumente in zusammengesetzten Ausdrücken ein, damit die Expansion deren Vorrang nicht verändert:

```VeroScript
#define MAX(a, b) ((a) > (b) ? (a) : (b))

int value = MAX(3, 8);
```

Verwenden Sie Makros für einfache Token-Ersetzung. Bevorzugen Sie eine Funktion oder generische Funktion, wenn Typprüfung, Überladungen oder Debugging-Verhalten wichtig sind.

## Stringifizierung und Token-Verkettung

Innerhalb eines funktionsähnlichen Makros wandelt `#` ein Argument in Text um, und `##` verkettet benachbarte Tokens zu einem einzigen Token:

```VeroScript
#define STR(x) #x
#define CAT(a, b) a##b

int VALUE = 9;
string name = STR(hello);
int result = CAT(VAL, UE);
```

Stringifizierung und Token-Verkettung geschehen während der Makroexpansion. Das verkettete Ergebnis muss weiterhin ein gültiges VeroScript-Token sein.

## Variadische Makros

Ein funktionsähnliches Makro kann `...` verwenden, um zusätzliche Argumente entgegenzunehmen und über `__VA_ARGS__` zu expandieren:

```VeroScript
#define LOG(fmt, ...) print(fmt, ##__VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

Die aktuelle Implementierung unterstützt `##__VA_ARGS__`, um das überschüssige Komma zu entfernen, wenn keine variadischen Argumente angegeben werden. Außerdem wird `__VA_OPT__(tokens)` unterstützt: Die Tokens innerhalb der Klammern werden ausgegeben, wenn die variadischen Argumente nicht leer sind, und andernfalls weggelassen:

```VeroScript
#define LOG(fmt, ...) print(fmt __VA_OPT__(,) __VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

`__VA_OPT__` ist nur in der Ersetzungsliste eines variadischen Makros gültig und muss von einem ausgeglichenen Klammerpaar gefolgt werden.

## Dynamische eingebaute Makros

Der Compiler stellt außerdem zwei Makros bereit, die aus dem aktuellen Quellmodul-Kontext erzeugt werden:

| Makro | Expansion |
| --- | --- |
| `__FILE__` | Der normalisierte logische Pfad des aktuellen Moduls; `<memory>` für Quelltext ohne Pfad. |
| `__LINE__` | Die physische Quellzeile, die den Makroaufruf enthält, beginnend bei `1`. |

Sie werden im Präprozessor-Kontext jedes Moduls berechnet und sind keine gewöhnlichen globalen Makros:

```VeroScript
#define REPORT(name) print("{}:{} {}", __FILE__, __LINE__, name)

int main()
{
	REPORT("ready");
	return 0;
}
```

`__FILE__`, `__LINE__`, `__VA_ARGS__` und `__VA_OPT__` sind reservierte Namen. Weder ein Skript noch eine Kommandozeilen-Startdefinition, ein vordefiniertes Host-Makro oder ein Funktionsmakro-Parameter darf sie neu definieren.

## Bedingte Kompilierung

Verwenden Sie `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` und `#endif`, um auszuwählen, welcher Quellcode an der weiteren Kompilierung teilnimmt:

```VeroScript
#define VERSION 2

#if VERSION >= 2
int feature_level = 2;
#else
int feature_level = 1;
#endif
```

Der vollständige Satz an Quelldirektiven umfasst `#include`, `#define`, `#export define`, `#undef`, `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`, `#endif` und `#error`. In Bedingungen testen sowohl `defined(NAME)` als auch `defined NAME`, ob ein Makro existiert. Makros werden zuerst expandiert; jeder Bezeichner, der undefiniert bleibt, wird zu null ausgewertet.

`#if`-Ausdrücke verwenden 64-Bit-Ganzzahlkonstanten (dezimal, C-ähnlich mit führender Null oktal oder hexadezimal), Klammern, unäres `+ - ! ~`, arithmetisches `* / % + -`, Bitverschiebungen, Vergleiche, Gleichheit, bitweises `& ^ |`, kurzschließendes `&& ||` und `?:`. Sie verwenden nicht die Skript-Literalregeln für Binärpräfixe oder Zifferntrennzeichen. Division durch null und Überlauf in einem ausgewerteten Zweig sind Fehler; kurzgeschlossene Zweige werden nicht ausgewertet.

Ein aktives `#error message` bricht die Vorverarbeitung ab und behält die bereinigte Meldung in der Diagnose bei; ein inaktiver bedingter Zweig ignoriert es. Die Meldung wird nicht makroexpandiert. `#warning`, `#line` und `#pragma` (einschließlich `#pragma once`) werden nicht unterstützt und namentlich gemeldet.

Das Kommandozeilenwerkzeug kann mit `-D` oder `--define` ein einfaches objektähnliches Makro bereitstellen. Quelldateien können weiterhin die oben beschriebenen funktionsähnlichen und variadischen Makros definieren:

```powershell
veroscript -D ENABLE_LOGGING=1 script.vs
```

## Ein Modul einbinden

`#include` ist ein Alias für `export import`: Es macht öffentliche Deklarationen und öffentliche Makros verfügbar und re-exportiert sie, ohne textuelle Einbindung.

```VeroScript
#include "math.vs"

int main()
{
	print(std::clamp_int(15, 0, 10));
}
```

Verwenden Sie `import` und `export import`, um Modulabhängigkeiten und Re-Exporte auszudrücken. Behandeln Sie `#include` nicht als C++-ähnlichen Texteinbindungsmechanismus.

## Öffentliche Makros

<a id="exported-macro-contract"></a>

Verwenden Sie `#export define` mit derselben objektähnlichen, funktionsähnlichen und variadischen Syntax wie `#define`. Gewöhnliche Definitionen bleiben privat. Ein explizites `import` macht die finalen öffentlichen Makros des Ziels unmittelbar nach seiner Pfadzeichenkette verfügbar; `export import` re-exportiert sie zusätzlich. `#include` ist ein Alias für `export import` und schließt sowohl öffentliche Deklarationen als auch öffentliche Makros ein. Diese Regeln gelten ebenso für `.vslib`-Bibliotheken. Implizite Host-Importe stellen fertige öffentliche Makros ebenfalls ab Beginn des aufrufenden Quellcodes bereit, ohne sie zu re-exportieren. Anbieter und ihre expliziten Abhängigkeiten legen ihre Schnittstellen zuerst fest; Makroabhängigkeiten zwischen Anbietern erfordern reguläres `import`. Private Makros bleiben privat, und kollidierende Definitionen folgen den regulären Importregeln. Beispielsweise macht `veroscript --implicit-import settings.vs main.vs` die öffentlichen Makros in `settings.vs` ohne `import` in `main.vs` verfügbar.

```VeroScript
// settings.vs
#define PRIVATE_VALUE 7
#export define VALUE 21
#export define DOUBLE(x) ((x) * 2)
```

```VeroScript
// main.vs
import "settings.vs";
int main()
{
	print(DOUBLE(VALUE));
	return 0;
}
```

Ein Ersetzungsrumpf wird in der Makroumgebung des Aufrufers expandiert; private Hilfsmakros werden nicht mit erfasst. Exportieren Sie Hilfsmakros bei Bedarf explizit. `__FILE__` und `__LINE__` beschreiben die Aufrufstelle. Verschiedene Definitionen mit demselben Namen stehen im Konflikt, selbst bei identischem Rumpf. Verwenden Sie `#undef`, bevor Sie eine importierte Definition ersetzen. Wiederholte Importe derselben ursprünglichen Definition sind idempotent; ein erneuter Import nach `#undef` stellt sie wieder her. Eine Neudefinition mit gewöhnlichem `#define` macht die finale Definition privat; `#undef` entfernt sie aus der öffentlichen Schnittstelle.

Zyklen ohne öffentliche Makrodefinitionen bleiben unterstützt. Eine zyklische Quellcode-Hülle, die irgendein `#export define` enthält – einschließlich einer inaktiven Direktive –, wird abgelehnt, da ihre öffentliche Schnittstelle nicht bestimmt werden kann. Entfernen Sie den Quell-Importzyklus. Bibliotheken frieren bedingte Exporte zur Erstellungszeit ein; Anwendungspakete tragen keine öffentliche Makroschnittstelle.

> **Migrationshinweis (0.8.1)**: Die ältere Schreibweise `#define_export` wurde in 0.8.1 entfernt und wird zur Kompilierzeit abgelehnt (auch innerhalb inaktiver `#if 0`-Zweige). Ersetzen Sie alle Vorkommen durch `#export define`.

<a id="preprocess-resource-limits"></a>

## Ressourcenlimits der Vorverarbeitung

Standardmäßig begrenzt die Vorverarbeitung die expandierte Ausgabe jeder Datei – einschließlich zwischengeschalteter Ersetzungstexte – auf 32 MiB. Eine Kompilierung teilt sich ein Arbeitsbudget von 268.435.456 internen Einheiten über alle ihre Dateien hinweg. Das Überschreiten eines der beiden Limits meldet einen Vorverarbeitungsfehler und lehnt die Kompilierung ab. Arbeitseinheiten sind weder VM-Instruktionen noch eine Zeitgarantie. Native Einbettungsintegrationen können `FPreprocessContext::Budget` mit einem `FPreprocessBudget` angeben; null ist ein Null-Limit, keine unbegrenzte Einstellung. Diese Limits sind getrennt von den Ausführungsbudgets für Skript-Kompiliererweiterungen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/preprocessor.md) · [de-DE](preprocessor.md) · [es-ES](../../es-ES/language-basics/preprocessor.md) · [fr-FR](../../fr-FR/language-basics/preprocessor.md) · [it-IT](../../it-IT/language-basics/preprocessor.md) · [ja-JP](../../ja-JP/language-basics/preprocessor.md) · [ko-KR](../../ko-KR/language-basics/preprocessor.md) · [pt-BR](../../pt-BR/language-basics/preprocessor.md) · [ru-RU](../../ru-RU/language-basics/preprocessor.md) · [zh-CN](../../zh-CN/language-basics/preprocessor.md) · [zh-TW](../../zh-TW/language-basics/preprocessor.md)
