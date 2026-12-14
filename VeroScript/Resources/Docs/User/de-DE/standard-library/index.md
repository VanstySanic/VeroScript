# Referenz der Standardbibliothek

Die VeroScript-Standardbibliothek stellt Module für gängige Algorithmen, numerische Aggregation, deterministische Zufallszustände, Zeichenketten, Mathematik, Dateien, Pfade, Nebenläufigkeit und Ereignisse bereit. Ein Skript kann `core.vs` für die gebündelte Laufzeitbibliothek importieren oder gezielt nur die benötigten Module einbinden.

Verwenden Sie beim Aufruf modulzugehöriger Funktionen den vollständigen öffentlichen Namespace, beispielsweise `std::strings::join` oder `std::concurrent::spawn`. Unqualifizierte globale Schreibweisen werden abgelehnt. Kerntypen und direkte Funktionen wie `array<T>` und `print` akzeptieren weiterhin ihre kanonischen Namen. Namespace-Aliase ersetzen nicht den erforderlichen Modulimport. [std](../language-basics/standard-namespace.md).

## Modulübersicht

- [Integrierte Funktionen](builtins.md): Laufzeitausgabe, Konvertierungen, numerische und Umgebungsfunktionen; Eingabe-Wrapper erfordern `io.vs`.
- [Kern-Einstiegspunkt](core.md): Re-exportiert die in dieser Referenz aufgeführten Laufzeitmodule; `compiler.vs` erfordert einen expliziten Import.
- [Zeichenketten](string.md): Suchen, Zuschneiden (Slicing), Aufteilen, Verbinden, Trimmen, Groß-/Kleinschreibung, Ersetzen und Formatieren.
- [Mathematik](math.md): Trigonometrie, Quadratwurzeln, Runden und Begrenzen (Clamping).
- [Algorithmen](algorithm.md): Generisches Sortieren, Umkehren, Suchen, Zählen und binäre Suche für Arrays.
- [Numerik](numeric.md): Generische Akkumulation, Summen und Durchschnitte.
- [Zufall](random.md): Deterministische Pseudozufallsströme mit explizitem, unabhängigem Zustand.
- [E/A](io.md): Dateien, Verzeichnisse, Standardeingabe und das Arbeitsverzeichnis.
- [Pfade](path.md): Dateinamen, Verzeichnisnamen, Erweiterungen und Pfadverknüpfung.
- [Nebenläufigkeit](concurrent.md): Kanäle, isolierte Tasks, Warten auf Tasks und kooperative Abbruchsteuerung.
- [Ereignisse](events.md): Unicast- und Multicast-Delegaten.
- [Verwalteter Speicher](memory.md): `std::memory` Referenzidentität, Binärpuffer, Byte-Reihenfolge und gemeinsam genutzte Ansichten.
- [Attribute und Methoden-Callables](attribute.md): Beobachtbare Werte `std::attribute<T>` und Methoden-Callables `std::bind_method<F>`.
- [Anwendungs-Internationalisierung — std::i18n](i18n.md): `std::i18n` Gebietsschema-Kataloge, Nachrichtensuche und Formatierung.
- [Kompilierzeit-Typ-Traits — std::traits](traits.md): `std::traits` Kompilierzeit-Typabfragen und `*_t`-Transformationen (`traits.vs` / `core.vs`).
- [Grundlagen der Standardbibliothek](foundation.md): Grundlegende Laufzeit-Hilfsfunktionen, gemeinsame Helfer und Kernkonventionen.
- [variant — Dynamische Wertbox](variant.md): Dynamisch typisierte Wertcontainer und Typprüfung zur Laufzeit.
- [Kompiliererweiterungen](compiler.md): APIs für Erweiterungen zur Kompilierzeit (erfordert ein explizites `import "compiler.vs";`; wird nicht von `core.vs` re-exportiert).

## Importkonventionen

Die vollständige Bibliothek importieren:

```VeroScript
import "core.vs";
```

Oder einzelne Module importieren:

```VeroScript
import "string.vs";
import "path.vs";
```

Funktionen der Standardbibliothek sind normalerweise exportierte Deklarationen. Ihre Parameter- und Rückgabetypen werden durch die jeweilige Modulimplementierung festgelegt; Operationen mit Dateien, Threads oder der Host-Umgebung können zudem von Laufzeitberechtigungen und der Host-Konfiguration abhängen.

Importieren Sie `compiler.vs` explizit in einer Kompiliererweiterung. Es wird nicht von `core.vs` re-exportiert, und ein Import in gewöhnlichem Laufzeitcode verleiht keine Kompilierberechtigung.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/index.md) · [de-DE](index.md) · [es-ES](../../es-ES/standard-library/index.md) · [fr-FR](../../fr-FR/standard-library/index.md) · [it-IT](../../it-IT/standard-library/index.md) · [ja-JP](../../ja-JP/standard-library/index.md) · [ko-KR](../../ko-KR/standard-library/index.md) · [pt-BR](../../pt-BR/standard-library/index.md) · [ru-RU](../../ru-RU/standard-library/index.md) · [zh-CN](../../zh-CN/standard-library/index.md) · [zh-TW](../../zh-TW/standard-library/index.md)
