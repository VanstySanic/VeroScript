# Schema-Formate und -Dialekte

In Draft 2020-12 ist `format` standardmäßig rein annotierend. Setzen Sie `FSchemaOptions::bAssertFormats` oder `schema_options.set_assert_formats(true)`, um alle kompilierten Ressourcen zu prüfen; ein unbekanntes Format lässt die Kompilierung dann fehlschlagen. Assertions gelten nur für Zeichenketten. Eine Nichtübereinstimmung ist gewöhnliche Ungültigkeit; Abbruch, Allokation oder Limits bedeuten eine unvollständige Validierung. Es finden weder DNS-, Netzwerk-, Auslieferungs- noch Ressourcenzugriffe statt, und Zeichenketten werden nicht verändert.

Alle 19 Formate sind implementiert: `date-time`/`date`/`time` prüfen RFC-3339-Syntax, Offsets und nicht-leere Sekundenbruchteile einschließlich offset-bereinigter Schaltsekundenposition, ohne Bulletins abzufragen; `duration` prüft RFC 3339 Anhang A auf Wochen, Reihenfolge und Zwischenkomponenten. `email`/`idn-email` prüfen SMTP-Quoting, Escapes, Länge und IP-Literale, mit UTF-8-Lokalteil für die internationale Form. `hostname`/`idn-hostname` prüfen Labels, Länge, A-Label/Punycode/NFC/IDNA-Kontext/Bidi; die internationale Abbildung erfolgt nicht-transitiv nach UTS #46. Hostnamen lassen den abschließenden Wurzelpunkt weg. `ipv4`/`ipv6` verwenden strikte Syntax, IPv4 lehnt führende Nullen ab. `uri`/`uri-reference` folgen RFC 3986; `iri`/`iri-reference` nutzen RFC-3987-Unicode-Bereiche und schränken Private-Use-Positionen ein. `uuid` akzeptiert mit Bindestrichen getrennte Hexadezimalziffern unabhängig von Groß-/Kleinschreibung ohne URN-Wrapper; `uri-template` folgt RFC 6570; `json-pointer`/`relative-json-pointer` sind Zeichenkettenformen ohne Fragmentdekodierung; `regex` nutzt Unicode-ECMAScript.

IDNA nutzt in C++ kompilierte Daten aus Unicode 17 / `python-idna` 3.12; es wird keine Python-Laufzeit benötigt. Die Mapping-Eingabe ist auf 4096 Bytes, jedes abgebildete Label auf 256 Codepunkte und der Normalisierungspuffer auf 64 KiB begrenzt; das Überschreiten von Arbeitslimits meldet `Limit`. DNS-A-Label-Limits bleiben bei 63 Bytes pro Label und 253 Bytes insgesamt. Abbruch bleibt aktiv.

Ein benutzerdefiniertes Meta-Schema darf das Vokabular `format-assertion` deklarieren und über `$schema` ausgewählt werden. Ein bekanntes optionales Vokabular behält seine volle Semantik; unbekannte erforderliche Vokabulare schlagen fehl, unbekannte optionale Schlüsselwörter bleiben Annotationen. Es gilt nur das `$vocabulary` des direkt ausgewählten Meta-Schemas: `$ref` erbt es nicht, und ein eigenes `$vocabulary` eines Fach-Schemas wählt keinen Dialekt aus. Eingebettete Ressourcen erben, sofern ihr eigenes `$schema` es nicht ändert; separat abgerufene Dokumente ohne `$schema` verwenden den Draft-2020-12-Standard dieses Moduls. Selbstbezügliche oder zyklische Meta-Schemata unterliegen weiterhin der Validierung und den Budgets. `bAssertFormats` ist eine explizite Überschreibung. Die eingebaute Ressource `meta/format-assertion` ist enthalten. Unbekannte Formate bleiben im Standard-Annotationsmodus zulässig.

```VeroScript
VS::Json::schema_options options = VS::Json::schema_options();
options.set_assert_formats(true);
VS::Json::schema schema = VS::Json::compile_schema_with_options(
	VS::Json::parse("{\"format\":\"email\"}"), options, VS::Json::object());
bool valid = schema.is_valid(VS::Json::from_string("x@example.test"));
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/schema-formats.md) · [de-DE](schema-formats.md) · [es-ES](../../es-ES/Reference/schema-formats.md) · [fr-FR](../../fr-FR/Reference/schema-formats.md) · [it-IT](../../it-IT/Reference/schema-formats.md) · [ja-JP](../../ja-JP/Reference/schema-formats.md) · [ko-KR](../../ko-KR/Reference/schema-formats.md) · [pt-BR](../../pt-BR/Reference/schema-formats.md) · [ru-RU](../../ru-RU/Reference/schema-formats.md) · [zh-CN](../../zh-CN/Reference/schema-formats.md) · [zh-TW](../../zh-TW/Reference/schema-formats.md)
