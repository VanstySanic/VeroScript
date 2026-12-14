# Beispielverzeichnis

Die Beispieldateien validieren das Sprach- und Laufzeitverhalten und dienen als ausführbare Querverweise für die Dokumentation; sie sind keine API-Spezifikation. Für Signaturen, Fehlerbedingungen und Kompatibilitätsanforderungen konsultieren Sie die Sprach-, Standardbibliotheks- und Toolchain-Referenzen. Beispiele werden über Resources ausgeliefert oder sind im Quell-Repository verfügbar; ersetzen Sie die unten stehenden Dateinamen beim Ausführen durch ihre tatsächlichen Speicherorte.

Ein Beispiel ausführen:

```powershell
veroscript hello.vs
veroscript --check reflection.vs
```

## Ausführungs-Backend, Ressourcen und Berechtigungen

Bei einer installierten Modulumgebung erbt das Weglassen von `--jit-backend` deren JIT-Auswahl; eine nicht gesetzte Auswahl entspricht standardmäßig `auto`. Ohne nutzbares automatisch ausgewähltes Backend verwendet die Standardrichtlinie `mixed` die VM. So legen Sie eine kompatible Backend-Datei oder ein Verzeichnis manuell fest:

```powershell
veroscript --jit-backend="/absolute/path/to/backend" --backend=jit integer_aliases.vs
```

Ersetzen Sie den Pfad durch Ihre Backend-Installation. Verwenden Sie `--stdlib-path` für ein Standardbibliotheksverzeichnis außerhalb des Laufzeit-Ressourcenlayouts. Eingebettete Hosts stellen die Module oder virtuellen Quellressourcen bereit und erfassen die Ausgabe explizit.

Beginnen Sie die Embedded-/Mobile-Integration mit `portable_basics.vs`: Es importiert `numeric.vs`, prüft ein per Wert erfassendes Lambda und gibt `portable basics: 42` aus. Es benötigt ausschließlich Ausgabeberechtigung. `runtime_utilities.vs` benötigt Dateileseberechtigung für `std::filesystem::cwd()`, `script_tool.vs` benötigt Umgebungsvariablen-Leseberechtigung und `concurrent_demo.vs` benötigt Task-Spawn-Berechtigung sowie isolierte VM-Worker. Ein Task-Wait mit Zeitlimit null kann ein bereits vom Worker abgeschlossenes Ergebnis zurückgeben; konsumieren Sie es genau einmal. `path_helpers.vs` und `windows_path_text.vs` verarbeiten Text und greifen nicht auf Dateien zu. Führen Sie Skripte auf einem Worker-Thread der Anwendung innerhalb des vom Host konfigurierten Ausführungsbudgets aus.

Der C#-Mobile-Leitfaden enthält ein MAUI-Beispiel; der Python-Mobile-Leitfaden enthält ein Abnahmeskript für eingebettetes CPython. Mobile Kompilierung, Anwendungsintegration und Geräteabnahme bleiben von Desktop-Skripttests getrennt.

## Beispiele lesen

Wählen Sie ein Thema, lesen Sie den Dateikommentar und die verlinkte Referenz, ändern Sie anschließend die Eingaben und führen Sie das Beispiel erneut aus. `int main()` meldet einen Prozess-Exit-Code; `int main(string[] args)` empfängt zusätzlich Skriptargumente. `void main()` wird unterstützt, wenn kein Rückgabewert erforderlich ist.

## Erste Schritte und kombinierte Funktionen

| Beispiel | Hauptthema |
| --- | --- |
| `hello.vs` | Minimales Skript, `main` und Ausgabe. |
| `portable_basics.vs` | Expliziter Numeric-Import, Array, per Wert erfassendes Lambda und geprüfte Ausgabe mit reiner Ausgabeberechtigung. |
| `argv_echo.vs` | `int main(string[] args)` und Befehlszeilenargumente. |
| `object_basics.vs` | Struct-Methoden, eine mit ihrem Typ deklarierte Instanz und nullable Klassenreferenzen. |
| `language_features.vs` | Constraints, Boxing, Überladungen, Standardwerte und variadische Parameter. |
| `fib.vs` | Rekursive Funktionen und bedingter Kontrollfluss. |
| `goto_demo.vs` | `goto` und Marken. |
| `exceptions.vs` | Typisierte Ausnahmen, Catch-all-Handler, Rethrow und `finally`. |

## Werte, Arrays, Container und Referenzen

| Beispiel | Hauptthema |
| --- | --- |
| `arrays.vs` | Native Arrays und Array-Zugriff. |
| `dynamic_array.vs` | Dynamische Arrays. |
| `brace_initialization.vs` | Initialisierung mit geschweiften Klammern. |
| `integer_aliases.vs` | Ganzzahlaliase und explizite Typen. |
| `numeric_primitives.vs` | Unterschiedliche Typen `float`/`double`, numerische Suffixe, Gleitkommaliterale mit führendem Dezimalpunkt und 8-/16-/32-/64-Bit-Ganzzahlen. |
| `numerics.vs` | `std::bigint` mit beliebiger Genauigkeit, exaktes `std::rational`, `std::numeric::pow`/`divmod` und sicheres Parsen. |
| `pair_map.vs` | `pair`, Map-Eintragsansichten, Destrukturierung sowie Erstschreibvorgänge für Struct- und Weak-Werte. |
| `multimap.vs` | Multimaps. |
| `multiset.vs` | Multisets und doppelte Elemente. |
| `priority_queue.vs` | Prioritätswarteschlangen. |
| `ref_foreach.vs` | Referenzvariablen und Bereichsiteration. |
| `reference_returns.vs` | Referenzaliase, Referenzrückgaben und Umbindung von Klassen-Handle-Slots. |

## Typen, Generics und aufrufbare Werte

| Beispiel | Hauptthema |
| --- | --- |
| `operators.vs` | Operator-Referenzargumente, schreibbare/`const`-Indexreferenzen, Zuweisungsreferenzen und Postfix-Snapshots. |
| `definite_assignment.vs` | Verzögerte lokale Initialisierung über Zweige hinweg, Ausblenden konstanter Bedingungen sowie Struct-Erstinitialisierung vs. Kopierzuweisung. |
| `generic_type_aliases.vs` | Generisches `template<T> using` und `template<T> typedef Type Alias;` mit Standardwerten und Deduktion. |
| `two_level_const.vs` | Zweistufige `const`-Handles, `null`, explizites `shared<T>`/`handle<T>`, `get()`, Weiterleitung, `weak<const C>::lock()` und `const_cast<T>`. |
| `parameter_annotations.vs` | Präfix-Annotationen an Enum-Membern und aufrufbaren Parametern mit Reflexion. |
| `static_members.vs` | Statische Member und Initialisierung. |
| `default_delete.vs` | Standardisierte (`default`) und gelöschte (`delete`) spezielle Member. |
| `default_special_members.vs` | Explizit standardisierter Konstruktor, Kopierkonstruktion, Kopierzuweisung und Opt-in-Gleichheit `==`/`!=`. |
| `nested_types.vs` | Verschachtelte Structs, generische verschachtelte Typen, verschachtelte Enums, Typaliase und private Member-Typen. |
| `local_types.vs` | Funktions- und blocklokale Typen, umschließende Typparameter, Verschattung und `type<T>().is_local()`. |
| `constructor_initializers.vs` | Konstruktor-Initialisierungslisten, `const`-Felder und Initialisierungsreihenfolge. |
| `friend_access.vs` | `friend`-Zugriffsregeln. |
| `handle_struct.vs` | Gemeinsame Struct-Identität mit `shared<T>` / `handle<T>`, Kopierkonstruktion und Ablauf von `weak`. |
| `pure_virtual_out_of_class.vs` | Definitionen außerhalb der Klasse und Syntax für rein virtuelle Methoden. |
| `template_prefix.vs` | Präfix-Syntax in Definitionen von Template-Membern. |
| `method_templates.vs` | Eigene Methodenparameter und aufrufbare Referenzen. |
| `value_template_parameters.vs` | Geprüfte Wertparameter, Enum-Richtlinien und feste Array-Größen. |
| `constexpr.vs` | Skalare Werte zur Kompilierzeit, reine Funktionen und Laufzeitaufrufe. |
| `template_methods_main.vs` (mit `template_methods_decl.vs`, `template_methods_impl.vs`) | Dateiübergreifende Deklarationen und Definitionen von Template-Methoden; die Begleitdateien dienen nur zum Import. |
| `generic_constraints.vs` | Generische Constraints und `where`. |
| `type_traits.vs` | [Compilezeit-Typmerkmale](standard-library/traits.md) (`std::traits`), variadische Packs und Fold-Ausdrücke, benannte Initialisierer, `decltype`, generische Lambdas, `if`-Initialisierer und strukturierte Bindungen. |
| `lambda.vs` | Lambdas, initialisierte Wert-/Referenz-Captures, gemeinsam genutzte veränderliche Zähler und lokale `static`-Variablen bei erstem Durchlauf. |
| `delegates.vs` | `std::delegate` / `std::multicast_delegate`, kleingeschriebene Member, Captures, Umbindung und Broadcast-Snapshots. |
| `delegate_functions.vs` | Delegates auf benannte Funktionen, null bis drei Argumente; VM sowie C++-/C#-/Python-AOT. |
| `reflection.vs` | Reflexion von Typen, Feldern, Methoden, Deklarationsmetadaten und `mutable`-Feldern. |
| `reflection_executable.vs` | Typisiertes Lesen/Schreiben von Feldern, Instanz-/statische/Standard-Schnittstellenaufrufe, Referenzargumente/-rückgaben und Wertargument-Isolation. |

## Module, Präprozessor und Pakete

| Beispiel | Hauptthema |
| --- | --- |
| `include_alias.vs` | Include-/Import-Aliase. |
| `alias_exports.vs`, `alias_reexports.vs` (mit `alias_exports_module.vs`, `alias_exports_facade.vs`) | Dateiübergreifendes `export using` / `export typedef`, Namensraum-Lookup und Fassaden-Re-Export; die Begleitdateien (Modul/Fassade) dienen nur zum Import. |
| `macro_scope.vs` und `macro_scope_module.vs` | Führen Sie das Einstiegsskript aus, um die Isolation privater `#define`-Makros zu prüfen; letztere Datei dient nur zum Import. |
| `macro_exports.vs`, `macro_exports_module.vs`, `macro_exports_facade.vs` | Öffentliche Objekt-/Funktions-/variadische Makros, Fassaden-Re-Export und private Isolation; führen Sie `macro_exports.vs` aus. |
| `macro_implicit.vs` | Implizite öffentliche Makros ohne Import im Konsumenten; führen Sie `veroscript --implicit-import macro_exports_facade.vs macro_implicit.vs` aus. |
| `reexport_facade.vs` | Eine Modul-Re-Export-Fassade. |
| `reexport_main.vs` | Re-Export von Deklarationen aus einem Einstiegsmodul. |
| `preprocessor.vs` | Präprozessor-Bedingungen und Makros. |
| `package/package_library.vs` | Quelltext einer Paketbibliothek. |
| `package/package_app.vs` | Einstiegspunkt einer Paketanwendung. |
| Hinweise zu Paketbeispielen | Layout und Befehle für Paketbeispiele. |

## Standardbibliothek, Laufzeit und Werkzeuge

| Beispiel | Hauptthema |
| --- | --- |
| `memory_operations.vs` | Referenzidentität, Binärpuffer, Byte-Reihenfolge, gemeinsame Ansichten und unabhängige Kopien. |
| `formatting.vs` | `print`, `printf`, `format` und `formatf`. |
| `path_helpers.vs` | Pfad-Standardbibliothek. |
| `standard_library_algorithms.vs` | Generische Algorithmen, deterministische Zufallsbereiche und reproduzierbares Mischen. |
| `standard_namespace.vs` | Empfohlene `std::`-Schreibweisen, zweistufige `const`-Bindings und explizite Konvertierungen. |
| `windows_path_text.vs` | Pfadtext im Windows-Stil auf jeder Plattform; kein Dateisystemzugriff. |
| `runtime_utilities.vs` | `range`, aktuelles Verzeichnis und Zeit-Hilfsfunktionen. |
| `concurrent_demo.vs` | Kanäle, aufrufbare Tasks mit Funktionen, statischen Methoden und Lambdas sowie kooperatives Abbrechen. |
| `script_tool.vs` | Skriptwerkzeug-Argumente, Umgebungsvariablen, Zeichenketten, Zusicherungen und Exit-Status. |
| `attribute_demo.vs`, `attribute_functions.vs`, `attribute_methods.vs`, `attribute_weak.vs` | [Attribute und aufrufbare Methoden](standard-library/attribute.md): `std::attribute<T>`, Funktions-/Methodenbindungen und schwache Referenzen. |
| `console_demo.vs` | `std::console`-Terminalsteuerung. |
| `i18n_demo.vs` | [Anwendungs-Internationalisierung — std::i18n](standard-library/i18n.md) (mit Katalogen unter `VeroScript/Resources/Examples/I18n/`). |
| `standard_library_foundation.vs` | [Grundlagen der Standardbibliothek](standard-library/foundation.md): Kern-Laufzeithilfen und Konventionen. |
| `variant.vs` | [variant — Dynamische Wert-Box](standard-library/variant.md): dynamische Wertcontainer (`veroscript variant.vs`). |

## Konfigurationsbeispiele für Host und Bindings

| Datei | Hauptthema |
| --- | --- |
| `workspace.analysis.sample.json` | Analysekonfiguration des Sprachservers. |
| `bindings.sample.json` | Minimaler Host-Binding-Katalog. |

Übergeben Sie den Inhalt von `workspace.analysis.sample.json` als `initializationOptions.veroscript` oder `workspace/didChangeConfiguration.settings.veroscript`, oder übernehmen Sie die entsprechenden IDE-Einstellungen. Der Sprachserver lädt diese Datei nicht automatisch. Setzen Sie `bindingCatalogPaths` auf den tatsächlichen Speicherort des Katalogs; verwenden Sie absolute Pfade, wenn Sie Einstellungen direkt weiterleiten.

Nutzen Sie die [Hinweise zum Beispielverzeichnis](../../../Scripts/examples/README.md) für vollständige Beispielkonventionen. Verwenden Sie die [Sprachreferenz](language-reference/index.md) für Sprachregeln, die [Standardbibliotheksreferenz](standard-library/index.md) für Signaturen und die [CLI-Referenz](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) für Optionen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/examples.md) · [de-DE](examples.md) · [es-ES](../es-ES/examples.md) · [fr-FR](../fr-FR/examples.md) · [it-IT](../it-IT/examples.md) · [ja-JP](../ja-JP/examples.md) · [ko-KR](../ko-KR/examples.md) · [pt-BR](../pt-BR/examples.md) · [ru-RU](../ru-RU/examples.md) · [zh-CN](../zh-CN/examples.md) · [zh-TW](../zh-TW/examples.md)
