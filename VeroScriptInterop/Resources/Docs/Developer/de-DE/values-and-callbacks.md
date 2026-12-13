# Interop-Werte, -Callbacks und -Pakete

## Werte und Container

Die ABI stellt skalare Werte fester Breite, Zeichenketten, Enums, Host-Objekte, Arrays, Maps, geordnete Maps, Sets, Queues, Stacks, Deques und Kanäle bereit. Container-Aufzählungs-Callbacks erhalten geliehene Werte. Ein Elementtyp oder Schlüssel-/Werttyp muss dem VeroScript-Typvertrag entsprechen. Die Validierung von Elementwerttypen liefert `TYPE_MISMATCH`; Ausführungsfehler können `ENGINE_ERROR` liefern. Es erfolgt keine implizite Konvertierung. Multiset-Zählungen summieren die Längen der Vorkommens-Arrays, ohne Elemente zu kopieren oder einen Durchlauf-Snapshot zu allokieren.

Objektslots akzeptieren skriptabgeleitete Objekte, die der deklarierten Basisklasse oder Schnittstelle zuweisbar sind, unter Verwendung der Modulmetadaten des Quellwerts. Beispielsweise kann ein `Child`, das `IRead` implementiert und von `Base` erbt, in `array<Base>` oder `queue<IRead>` eingefügt werden. Container-Deklarationen bleiben invariant; dies konvertiert `array<Child>` nicht in `array<Base>` und fügt keine numerischen Konvertierungen hinzu.

Schlüsseldeklarationen für Maps und Sets werden selbst bei leeren Containern validiert, einschließlich Multimap- und Multiset-Varianten. Nicht unterstützte eingebaute Typen (`bool`, `float`, `double`, vorzeichenlose 8-Bit- sowie 16-Bit-Ganzzahlen, Container, Callables und Referenzen) liefern `INVALID_ARGUMENT`, ohne den vorherigen Wert zu ersetzen. Primitive Schlüssel sind `char`, `int`, `unsigned int`, `int64`, `uint64`, `string` und `wstring` einschließlich Schreibweisenvarianten. Benannte Enum-/Host-Identitäten, einschließlich instanziierter Host-Typen, werden von der konsumierenden Session aufgelöst.

Skriptklassenschlüssel vergleichen nach Objektidentität. Der deklarierte Schlüsseltyp darf die Skript-Basisklasse des Objekts sein. Ein mit einem Wert übergebener Schnittstellenschlüssel liefert `TYPE_MISMATCH` und bewahrt das Ziel. Ein leerer in C erstellter Container mit Skriptobjektschlüsseln übernimmt bei der ersten Verwendung in einer Session, die den Schlüsseltyp zu einer Skriptklasse auflöst, deren Session-Eigentum. Ein Worker kann einen solchen Container nicht als besitzenden C-Wert exportieren. Für Container mit Skript-Struct-Schlüsseln unterstützt C Interop `count` und Aufzählung, während schlüsselbasierte Abfragen (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) und die C-seitige Erstellung (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) explizit `VS_INTEROP_STATUS_UNSUPPORTED` zurückgeben.

Die Kanalkapazität wird vor der ersten Verwendung konfiguriert. Senden, Empfangen, Try-, zeitbegrenzte Operationen, Anzahl, Kapazität, Geschlossen-Status und Schließen besitzen jeweils eigenes Statusverhalten. Das Schließen eines Kanals weckt blockierte Operationen auf; Fehlertext wird in einem besitzenden UTF-8-Puffer zurückgegeben, wenn die API einen solchen bereitstellt.

## Callback-Kontexte

Native Funktionen, generische Host-Typ-Fabriken, Instanzaufruf-Interzeptoren, Mutations-Callbacks sowie externe Serialisierer/Deserialisierer melden Fehler über ihre Kontext-Setter und Callback-Ergebniswerte. Callback-Ausnahmen müssen vor der Rückkehr über C konvertiert werden. Benutzerdaten, Host-Objekt-Payloads und verwaltete Roots müssen für jeden möglichen Callback-Eintritt am Leben bleiben.

Ungültige ApplyConfig-Deskriptoren werden vor der Anwendung abgelehnt. Ein Allokations- oder interner Fehler während der Core-Anwendung kann Einstellungen teilweise angewendet hinterlassen; versuchen Sie eine vollständige Konfiguration erneut, bevor Sie sich darauf verlassen. Das C-Abbruch-Handle folgt sowohl im Erfolgs- als auch im Fehlerfall der tatsächlich in der Session installierten Steuerung. Linux-Allokationsfehler-Regressionen decken Aktivieren/Deaktivieren der Steuerung, Abbruchkonsistenz und Wiederherstellung bei erneutem Versuch ab.

Externe Serialisierung kann Referenzen zudem über den ABI-Besuchervertrag aufzählen. Referenzart, Besuchsreihenfolge und Lebensdauer geliehener Werte sind maschinenorientierte Daten; ein Besucher darf einen geliehenen Wert nicht behalten oder die besitzende Session wiedereintretend verändern. Map-Eintrags- und Set-Element-Besucher folgen derselben Regel für geliehene Ansichten und müssen Callback-Fehler propagieren, ohne einen teilweisen Durchlauf als Erfolg zu melden.

Wiedereintretende Zerstörung oder Session-Löschung ist keine allgemeine Callback-Funktion. Lehnt die Implementierung sie ab, muss die ABI einen Engine-Fehler liefern und die besitzende Session bewahren, statt sie teilweise zu leeren.

## Pakete und Reflexion

Paket-APIs lesen und zerstören Paket-Handles, legen Art/Name/Version, Metadaten sowie kanonische signierte Bytes offen und bieten Lade-, Neulade- und Build-Operationen. Reflexion exportiert JSON-Metadaten für geladene Typen, Felder, Methoden, globale Variablen, Enums und Schnittstellen. JSON-Feldnamen und Typnamen sind Maschinenvertrag und werden nicht lokalisiert.

`vs_interop_session_build_package_file` meldet einen fehlgeschlagenen Build über eine strukturierte Diagnose mit `message_id` `diag.failed_to_build_package`. Ihr erstes Diagnoseargument ist der zugrundeliegende Build-Grund; Konsumenten sollten `vs_interop_session_format_diagnostic` für die gewählte Locale verwenden, statt `message` als Ersatz für den Diagnosevertrag zu behandeln.
## Kanäle

Kanalwerte werden mit `vs_interop_value_create_channel` oder `vs_interop_value_create_bounded_channel` erstellt. Eine begrenzte Kapazität von null bedeutet einen unbegrenzten Kanal. `vs_interop_value_channel_send` blockiert, bis der Wert angenommen wird, während `vs_interop_value_channel_try_send` nicht blockiert und `vs_interop_value_channel_send_for` ein Timeout anwendet. Die Empfangsfamilie bietet die entsprechenden blockierenden, nicht blockierenden und zeitbegrenzten Operationen. Anzahl, Kapazität, Geschlossen-Zustand und Schließen sind getrennte ABI-Aufrufe. Das Schließen eines Kanals weckt darauf wartende Operationen auf; Hosts müssen das Geschlossen-Ergebnis als terminal behandeln und dürfen einen geliehenen Wert nach Ende seines Callback-Gültigkeitsbereichs nicht wiederverwenden.

## Kontext generischer Host-Typen

`vs_interop_generic_type_context_*`-Funktionen stellen einer generischen Host-Typ-Fabrik die Anzahl der Template-Argumente und die Argumente selbst bereit. Die Fabrik liefert den resultierenden Typ, Member, Protokolldeklarationen und etwaige Fehler über denselben geliehenen Kontext. Kontext-Zugriffsfunktionen und Setter sind nur während des Fabrik-Callbacks gültig. Der Callback muss die Registrierung vor der Rückkehr abschließen; der Kontext ist kein beibehaltenes Builder-Objekt.

## Aufrufe und Interception

`vs_interop_intercept_context_*` stellt Empfänger, aufgelöstes Ziel, Argumente, `proceed` und den Callback-Fehlerkanal bereit. `proceed` ist die Fortsetzung des Interzeptors für den bereits aufgelösten Aufruf. Ein Host, der später einen eingehenden Aufruf ausführen möchte, kann die Session-Aufruf-API nutzen, die den Einstiegs-Interzeptor umgeht; verschachtelte Aufrufe aus dem Methodenrumpf bleiben abfangbar.

`vs_interop_call_context_*` stellt geliehene Argumente, veränderbare Argumente, `host_this`, die Programmgeneration und den Fehlerkanal bereit. Hilfsfunktionen für Funktions- und Callable-Aufrufe bewahren die Wiedereintritts- und Lebensdauerregeln der Session. Beibehaltene Callables nutzen `vs_interop_session_retain_callable`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid` und `vs_interop_callable_invoke`; die Optionen „nur Eigentümer-Thread“ und Weak-`this` sind Lebensdauerrichtlinien, kein threadübergreifender Synchronisationsmechanismus.

## Kontexte für externe Serialisierung

Serialisierer-Kontexte stellen den registrierten Typ, die Mutationsversion und geliehene Felder bereit. Serialisierer kopieren Ausgabebytes mit `vs_interop_external_serialize_context_set_bytes`; ein Fehler bewahrt die zuvor akzeptierte Payload. Deserialisierer lesen die Byte-Payload und die kodierte Version und fügen anschließend benannte Feldzuweisungen zu einer temporären Transaktion hinzu. Beide melden Fehler über ihre Fehler-Setter und Callback-Ergebnisse. Die Referenzaufzählung ist ein separater Callback-Durchlauf und verlängert die Lebensdauer ihrer geliehenen Werte nicht. Verwaltete und C++-Adapter müssen Bytes oder Zeichenketten kopieren, die den Callback überleben sollen.

## Namensrichtlinien für Annotationen

Mit `vs_interop_session_register_annotation` registriertes Annotationsvokabular verwendet standardmäßig exakte Namen. Setzen Sie `name_flags` auf `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE`, um ASCII-Buchstaben für diese Annotationsdefinition ohne Beachtung der Groß-/Kleinschreibung abzugleichen. Argumentnamen und Metadatenschlüssel bleiben exakt; die Quellschreibweise bleibt in der Reflexion erhalten. Überlappende exakte/gefaltete Registrierungen werden abgelehnt, ohne den Katalog zu verändern. Setzen Sie `struct_size` auf `sizeof(vs_interop_annotation_desc)`; unvollständige Deskriptoren und unbekannte Flags werden abgelehnt. Bauen Sie den Host gegen den passenden aktuellen Interop-Header und die zugehörige Runtime neu.

## variant

Siehe [Interop SDK — variant](../../User/de-DE/index.md#exported-value-lifetime).

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Ein bekanntes `variant`-Ziel verpackt einen konkreten Wert implizit. Das Lesen erfordert ein explizites `cast<T>` oder `try_cast<T>`; `variant_is<T>` prüft den exakt gespeicherten Typ und konvertiert nicht. `try_cast` erfordert `core.vs` für `optional<T>`. Das Entpacken eines leeren `variant` schlägt fehl; ein gewöhnlicher Konvertierungsfehler liefert ein leeres `optional`. Klonfehler, Abbruch und Limits bleiben Fehler.
## Session-Eigentum und Callback-Snapshots

Veränderbare Modulcontainer, die nach C exportiert werden, behalten ihre Ursprungs-Session selbst dann bei, wenn sie derzeit leer sind. Solange die Session offen bleibt, halten gemeinsame C-Aliase und Klone den zugrundeliegenden Graphen am Leben; das Freigeben eines Handles zerstört keine Objekte, die noch von einem anderen gehalten werden. Die Bereinigung wird am Safe Point der besitzenden Session fällig, nachdem die letzte haltende Referenz freigegeben wurde. Dies fügt unabhängigen Skalar-, Host- oder Enum-Werten keine Session-Beschränkungen hinzu.

In C erstellte veränderbare Container, die modulabhängige Graphen aufnehmen können, binden sich bei der ersten Übergabe an eine Session, selbst wenn sie leer sind. Worker dürfen nur unabhängige Werte in besitzende C-Handles exportieren; leere Container mit `variant`- oder Funktionsslots sind ausgeschlossen, und externer C-Speicher mit solchen Slots darf nicht zur Worker-Mutation weitergeleitet werden.

Modulabhängige Objekt- und Containergraphen behalten beim Kopieren ihre Ursprungs-Session. Aufrufe, Felder, globale Variablen, Hooks und Serialisierer lehnen den Graphen einer fremden Session vor Metadatenzugriff oder Mutation mit `ENGINE_ERROR` ab. Unabhängige Skalare und Host-Werte behalten ihre normale Übertragungssemantik. Geliehene native Aufruf- und Deserialisierungskontexte behalten während synchroner Arbeit in einer anderen Session ihre ursprüngliche Session; ihre Lebensdauer endet weiterhin mit dem ursprünglichen Callback.

Bis die Initialisierung eines Ersatzmoduls festgeschrieben ist, können modulabhängige Skriptergebnisse nicht in besitzenden C-Wert-Handles gehalten werden. Zuweisungs- und Klonversuche liefern `ENGINE_ERROR`; eine abgelehnte Zuweisung bewahrt den vorherigen Wert des besitzenden Ziels. Ein geliehener Callback-Rückgabeslot kann das Ergebnis an denselben Skriptaufruf zurückgeben, einschließlich `vs_interop_intercept_context_proceed(context, out_return)`. Temporäre Ergebnisse werden weiterhin an den Safe Points ihrer besitzenden Session bereinigt.

`vs_interop_value_reset` lehnt geliehene Callback-Argumente und Rückgabeslots mit `INVALID_ARGUMENT` ab. Das Zurücksetzen eines besitzenden Handles oder das Ersetzen seines Werts durch einen unabhängigen Skalar gibt seine vorherige Session-Identität für unabhängige Nutzung frei.

Map-/Set-Besucher dürfen das besitzende Quell-Handle zurücksetzen oder zerstören. Die Aufzählung hält den registrierten Graphen, bis alle Snapshot-Ansichten verschwunden sind; geliehene Eintragsansichten bleiben nur während ihres Besucheraufrufs gültig. Klonen Sie eine Ansicht, um sie zu behalten. Wiedereintritt in Session-Ausführung und Konfiguration bleibt eingeschränkt.

Das Anwenden einer vollständigen Konfiguration bewahrt numerische, Speicher- und Standardbibliotheks-Limits, die über die dedizierten Setter gesetzt wurden. Eine externe Speicherregistrierung übernimmt ihren Eigentümer erst, nachdem die Ausgabeveröffentlichung erfolgreich war; jeder Fehler belässt das Eigentum beim Aufrufer. Ausführungsausnahmen setzen gültige Ergebnisausgaben auf Fehler zurück, und Allokationsfehler behalten `OUT_OF_MEMORY`.

Die Bereinigung eines ausgemusterten Werts kann fehlschlagen, nachdem dessen Ersetzung oder Zurücksetzung festgeschrieben wurde. Die Operation behält diesen veröffentlichten Wert bei und meldet den Bereinigungsfehler über den Fehlerkanal der vorherigen Session; die Veröffentlichung wird dadurch nicht rückwirkend fehlgeschlagen.

C-Funktionswerte und beibehaltene Callables nutzen die Core-Closure-Semantik: Klone teilen eine gemeinsame veränderbare Capture-Umgebung, getrennte Closure-Auswertungen erzeugen unabhängige Umgebungen, und Referenz-Captures können ihren Quell-Frame überleben. Lokaler statischer Speicher gehört zu seiner Deklaration im ausführenden Programmzustand und wird über Aufrufe oder Closure-Instanzen innerhalb dieses Zustands hinweg geteilt. Verwenden Sie `vs_interop_session_set_hot_reload_enabled`, wenn Zustand über C-Aufrufe hinweg bestehen bleiben muss; gewöhnliche frische Ausführungen initialisieren und bereinigen ihren eigenen Zustand. Seine privaten Slots werden nicht als gewöhnliche reflektierte globale Variablen exportiert. Diese Sprachfunktionen nutzen die gewählte VM bzw. das JIT über die bestehende C-API.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/values-and-callbacks.md) · [de-DE](values-and-callbacks.md) · [es-ES](../es-ES/values-and-callbacks.md) · [fr-FR](../fr-FR/values-and-callbacks.md) · [it-IT](../it-IT/values-and-callbacks.md) · [ja-JP](../ja-JP/values-and-callbacks.md) · [ko-KR](../ko-KR/values-and-callbacks.md) · [pt-BR](../pt-BR/values-and-callbacks.md) · [ru-RU](../ru-RU/values-and-callbacks.md) · [zh-CN](../zh-CN/values-and-callbacks.md) · [zh-TW](../zh-TW/values-and-callbacks.md)
