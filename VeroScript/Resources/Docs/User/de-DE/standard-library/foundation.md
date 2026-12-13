# Grundlagen der Standardbibliothek

<a id="foundation-imports"></a>

Importieren Sie `core.vs` oder die einzelnen Module für Zeichenketten, E/A, Pfade, numerische Aggregate und Nebenläufigkeit. `std::io::read_*` erfordert `io.vs`; Umgebungs-, Uhr- und Konsolenfunktionen bleiben laufzeitseitig bereitgestellt. Qualifizierte Namen ersetzen keine Importe.

Das Parsing akzeptiert primitive Ganzzahlen fester Breite, `float`, `double` und `bool` einschließlich Aliase. Äußerer ASCII-Leerraum wird entfernt, und die gesamte Zeichenkette muss passen. Nur ein Vorzeichen ist zulässig; vorzeichenlose Typen lehnen ein Minus ab, einschließlich `-0`. Eine explizite Basis (nur Ganzzahlen, `2..36`) entfernt keine Präfixe. Dezimale Gleitkommazahlen lehnen `NaN`, `Infinity`, hexadezimalen Text und Werte außerhalb des gültigen Bereichs ab. `bool` akzeptiert nur `true`/`false`. Bei einem normalen Parsing-Fehler gibt `try_parse` `false` zurück, ohne den Ausgabeparameter zu verändern. Ungültige Argumente, Limits und Abbrüche sind Fehler.

Zeichenkettenpositionen bleiben UTF-8-Byte-Offsets. `replace` verwendet nicht überlappende Treffer; ein leeres Muster gibt die Eingabe zurück. `split` behält leere Teile bei. `trim` und Groß-/Kleinschreibung verwenden ASCII-Regeln. Die UTF-8-Validierung lehnt fehlerhafte Kodierungen ab; `encode`/`decode` bewahren NUL, BOM und Zeilenumbrüche und nehmen keine Ersetzungen vor. `region` steht unten für eine tatsächliche Überladung für `buffer`, `view` oder `readonly_view`.

<a id="io-contract"></a>

Nur ein normales EOF erzeugt ein leeres `optional`. Eine leere Zeile ist eine gefüllte leere Zeichenkette; eine nicht abgeschlossene letzte Zeile wird dennoch zurückgegeben. LF und ein abschließendes CR werden entfernt. `MaxTextBytes` zählt den verbleibenden Zeileninhalt; ein internes CR zählt mit. Token-Lesevorgänge belassen das abschließende Trennzeichen im Stream. Das ältere `read_line` gibt bei EOF eine leere Zeichenkette zurück; strikte Token-Lesevorgänge melden EOF als Fehler. `read_bytes` mit explizitem Maximum lehnt Überschreitungen ab, statt abzuschneiden; Null erlaubt nur eine leere Datei. Byte-E/A nutzt geprüfte Speicher-Leases. Dateischreibvorgänge können die Datei bereits verändert haben, wenn ein Fehler auftritt; `flush` ist keine Dauerhaftigkeitsgarantie.

Pfadabfragen sind rein lexikalisch und greifen nicht auf das Dateisystem zu. `native` verwendet die Host-Syntax; `posix`/`windows` wählen eine explizite, portable Syntax. `C:a` und `/a` sind keine absoluten Windows-Pfade; vollständige UNC-Pfade sind absolut. Die Windows-Ausgabe verwendet `/`. NUL, unvollständige UNC-Pfade sowie Geräte- und Verbatim-Präfixe werden abgelehnt. Normalisierung beweist keine Sandbox-Eingrenzung. `sum_as` konvertiert jedes Element vor der geprüften Addition nach `R`. `sum_as` lehnt leere Arrays ab; `accumulate_as` gibt seinen Anfangswert zurück. `R` muss ein expliziter, primitiver numerischer Typ außer `bool` sein. `clamp` leitet einen gemeinsamen Typ ab, lehnt gemischte implizite Typen sowie vertauschte oder `NaN`-Grenzen ab und bewahrt eine `NaN`-Eingabe.

Synchronisations-Fabriken erzeugen private Kanalrollen. Generisches Senden, Empfangen oder Ändern der Kapazität lehnt diese ab; Schließen und schreibgeschützte Abfragen bleiben verfügbar. Mutexe sind nicht rekursiv und gehören dem logischen Executor; fremdes Entsperren ist ein Fehler, eigenes `try`/`timed`-Sperren gibt `false` zurück, und beim Beenden des Eigentümers werden gehaltene Sperren geschlossen. Semaphore speichern eine Genehmigungsanzahl und lehnen überschüssige Freigaben ab. Synchronisiertes `load`/`store`/`exchange`/`fetch_add` nutzt vorbereitete Snapshots und Commits; fehlgeschlagene Arithmetik leert die Zelle nicht. Diese Operationen versprechen keine Hardware-Sperrfreiheit.

Task-Aliase teilen sich den Core-Zustand. `await` konsumiert genau ein Ergebnis nach Abschluss des Workers; ein Worker-Fehler sowie fehlende oder zusätzliche Ergebnisse sind Fehler, kein endloses Empfangen. `await_for` gibt nur bei Zeitüberschreitung ein leeres `optional` zurück und hält den Task aktiv. Ein Vorbereitungs- oder Limitfehler vor dem Konsumieren bewahrt das Ergebnis. Eine Gruppe validiert vorab Null-, ungültige und doppelte Capabilities. Zuvor konsumierte Tasks bleiben nach einem Teilfehler konsumiert; `size` meldet den verbleibenden Bereich, und ein fehlgeschlagenes terminales Element wird aus diesem Bereich entfernt. `when_all` lässt das Eingabe-Array unverändert, während es den Task-Zustand konsumiert. `cancel_all` fordert alle Abbrüche vor der Bereinigung an; Worker bleiben im Besitz, bis sie tatsächlich beendet sind. Ein Abbruch kann einen blockierten Host-Aufruf nicht zwangsweise stoppen.

Host-Limits gelten pro Operation: `MaxTextBytes`, `MaxReadBytes` und `MaxSplitParts` sind vom Typ `uint64`; Null fügt kein Limit hinzu. Plattform- und VM-Limits gelten weiterhin. Worker erben diese Konfiguration. Gestückelte native Arbeit nutzt das aktuelle Ausführungsbudget und den Abbruchzustand. `reverse`/`rotate`/`shuffle` bewahren bei Unterbrechung das Element-Multiset; Beobachterpfade bereiten eine private Neuordnung vor und veröffentlichen sie einmalig ohne Aufruf von `clone`. `shuffle` lehnt ein Array als eigene Zufalls-Engine ab und macht verbrauchte Zufallszahlen nicht rückgängig. Eigenständiges AOT lehnt Operationen, die diese Core-Dienste erfordern, explizit vor der Ausgabeerzeugung ab; ungenutzte Standardbibliotheksimporte bleiben zulässig.

Siehe [Zeichenkettenmodul — `format`-Felder](string.md#integer-formatting).

`setenv(name, "")` speichert einen vorhandenen leeren Wert. Verwenden Sie `unsetenv` zum Löschen; das Löschen einer nicht vorhandenen Variablen ist erfolgreich. `try_getenv` unterscheidet fehlende von leeren Werten. Namen müssen nicht-leer sein und dürfen kein `=` oder NUL enthalten; Werte dürfen kein NUL enthalten. Windows-Umgebungsnamen behalten die plattformübliche Groß-/Kleinschreibungs-Unabhängigkeit; POSIX-Namen bleiben groß-/kleinschreibungssensitiv.

## API

```text
// string.vs
T std::strings::parse<T>(string text);
T std::strings::parse<T>(string text, int base);
bool std::strings::try_parse<T>(string text, T& output);
bool std::strings::try_parse<T>(string text, T& output, int base);
std::memory::buffer std::strings::encode_utf8(string text);
string std::strings::decode_utf8(region bytes);
bool std::strings::is_valid_utf8(string text);
bool std::strings::is_valid_utf8(region bytes);
// io.vs
optional<string> std::io::try_read_line();
optional<string> std::io::try_read_token();
std::memory::buffer std::io::read_bytes(string path);
std::memory::buffer std::io::read_bytes(string path, int64 max_bytes);
void std::io::write_bytes(string path, region source);
void std::io::append_bytes(string path, region source);
// path.vs: each query has both one- and two-argument overloads
bool std::filesystem::is_absolute(string path);
bool std::filesystem::is_absolute(string path, std::filesystem::path_style style);
string std::filesystem::root_path(string path);
string std::filesystem::root_path(string path, std::filesystem::path_style style);
string std::filesystem::lexically_normal(string path);
string std::filesystem::lexically_normal(string path, std::filesystem::path_style style);
// path_style: native, posix, windows
// numeric.vs / math.vs: R explicit, T inferred
R std::numeric::accumulate_as<R, T>(array<T> values, R initial);
R std::numeric::sum_as<R, T>(array<T> values);
T std::clamp<T>(T value, T low, T high);
// runtime-provided
optional<string> std::environment::try_getenv(string name);
void std::environment::unsetenv(string name);
```

## SDK

```text
C++: FEngineConfig.StandardLibraryLimits;
     VeroScriptSession::SetStandardLibraryLimits(FStandardLibraryLimits);
     VeroScriptVm::SetStandardLibraryLimits(FStandardLibraryLimits);
C:   vs_interop_session_set_stdlib_limits(session, &limits);
     vs_interop_stdlib_limits { struct_size, reserved=0, max_text_bytes,
                                max_read_bytes, max_split_parts };
C#:  VeroScriptSession.SetStandardLibraryLimits(VeroScriptStandardLibraryLimits);
Python: Session.set_stdlib_limits(max_text_bytes=0, max_read_bytes=0, max_split_parts=0);
WebAssembly: runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts);
```

Siehe [Nebenläufigkeitsmodul — Abbruchanforderungen für Tasks](concurrent.md#concurrency-aot-boundary).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/foundation.md) · [de-DE](foundation.md) · [es-ES](../../es-ES/standard-library/foundation.md) · [fr-FR](../../fr-FR/standard-library/foundation.md) · [it-IT](../../it-IT/standard-library/foundation.md) · [ja-JP](../../ja-JP/standard-library/foundation.md) · [ko-KR](../../ko-KR/standard-library/foundation.md) · [pt-BR](../../pt-BR/standard-library/foundation.md) · [ru-RU](../../ru-RU/standard-library/foundation.md) · [zh-CN](../../zh-CN/standard-library/foundation.md) · [zh-TW](../../zh-TW/standard-library/foundation.md)
