# Technische Dokumentation zu VeroScript Interop

`VeroScriptInterop` ist die stabile C11-Prozess-ABI für Nicht-C++-Hosts. Dieses Dokument richtet sich an Binding-Maintainer. Der ABI-Header, die Implementierung, die Tests und generierte Konsumenten-Bindings sind maßgeblich; dieses Dokument darf keine Abstraktion verwalteter Sprachen erfinden, die im C-Vertrag nicht existiert.

## ABI-Oberfläche

Der öffentliche Header definiert opake Kontexte für Sessions, Werte, Callables, Aufrufkontexte, Puffer, Pakete, Interception, generische Host-Typen und Serialisierung. Außerdem definiert er Zeichenketten- und Byte-Ansichten, Status- und Enum-Werte, Session-Optionen, Quell-Overlays, Laufzeitkonfiguration, JIT-Richtlinie/-Statistiken, native Signaturen, Host-Typbeschreibungen, Mutationsereignisse und Besucher-Callbacks. Die Session-JIT-Cache-Fähigkeit stellt einen Richtlinienschalter, Grenzen für beibehaltene Ressourcen sowie kumulative Cache-Kontext-Statistiken bereit. Übergeben Sie stets die vollständigen aktuellen Strukturen.

Die exportierten Funktionen umfassen Runtime-/Versions-/Fähigkeitsabfragen, Puffer, Locale-Kataloge, Session-Erstellung und -Zerstörung, Konfiguration, Quell-/Dateiladen, Ausführung, Werte, Aufrufe, Pakete, Host-Bindings, Interzeptoren, Mutation, Reflexion und Serialisierung. Exportierte Namen, Layouts, Aufrufkonvention, Enum-Werte und Statusbedeutungen sind ABI, keine bloße Prosa.

## Eigentum und Ansichten

Opake Handles unterliegen expliziten Regeln für Erstellung, Ausleihe, Beibehaltung und Zerstörung. Eine Ansicht ist kein Eigentümer. Eine zurückgegebene Zeichenketten- oder Byte-Ansicht darf das besitzende Objekt nicht überleben, und ein Puffer muss kopiert werden, bevor der Eigentümer freigegeben wird. Callback-Kontexte sind nur für den dokumentierten Callback-Aufruf gültig. Bindings müssen diese Einschränkungen sichtbar machen, statt sich auf einen Garbage Collector oder eine Referenzzählungsannahme zu verlassen, die die C-ABI nicht garantiert.

## Callbacks und Threads

Callback-Ergebnisse werden über den ABI-Callback-Statusvertrag zurückgegeben. Callback-Ausnahmen, fehlgeschlagene Konvertierungen und ungültige Benutzerdaten müssen gemeldet werden, ohne native Ressourcen zu lecken. Host-Callbacks können von Skript-Workern aus betreten werden; vom Host besessener Zustand benötigt daher eine eigene Synchronisation. Ersteller-Thread-Beschränkungen und Wiedereintrittsregeln für Callbacks müssen mit Core und jedem Sprachadapter abgestimmt bleiben.

## Versionierung

`vs_interop_get_abi_version()` meldet den ABI-Vertrag. Semantische Runtime-Version, Fähigkeitsbits, Paketmetadaten und ABI-Version sind getrennte Werte. Platzieren Sie keine numerische Vorabversions-Markierung in benutzerseitiger Versionsprosa und behandeln Sie eine ABI-Nummer nicht als Produktversion. Additive Felder und Funktionen erfordern eine Kompatibilitätsentscheidung; Layout- oder Enum-Änderungen erfordern eine ABI-Prüfung und Anpassungen bei Konsumenten.

Für ein aus dem aktuellen Quellstand gebautes Desktop-Interop-SDK prüft die Release-Prüfung beide CMake-Versionsexporte unter `lib/cmake/VeroScriptInterop/`. `VeroScriptInterop_VERSION` in `VeroScriptInteropConfig.cmake` und `PACKAGE_VERSION` in `VeroScriptInteropConfigVersion.cmake` müssen mit der für das Release gewählten Interop-Produktversion übereinstimmen.

## Lokalisierung

Locale-Funktionen wählen kanonische BCP-47-Katalogverzeichnisse aus und zählen sie auf. Die Locale-Erkennung darf keine feste Sprachanzahl annehmen. Katalogschlüssel, exportierte Funktionsnamen, Statuscodes, ABI-Werte, Diagnose-IDs und Versionszeichenketten werden niemals übersetzt.

## Details zu Session, Werten und Callbacks

Session-APIs unterscheiden zwischen Operationen auf dem Eigentümer-Thread, Operationen auf einer inaktiven Session und Operationen, die während eines Laufs zulässig sind. Laden, Löschen, Reflexion, Paketverwaltung, Konfiguration und Binding-Änderungen werden abgelehnt, wenn ihre Vorbedingungen nicht erfüllt sind. `vs_interop_session_copy_last_error()` ist der Fallback für Fehler auf Operationsebene; strukturierte Diagnosen werden über die APIs für Diagnoseanzahl, Diagnoseargumente und formatierte Diagnosen gelesen.

Die Wertoberfläche umfasst skalare Werte, Zeichenketten, Enums, Host-Objekte, Arrays, Maps, geordnete Maps, Sets, Queues, Stacks, Deques und Kanäle. Aufzählungs-Callbacks erhalten geliehene Ansichten. Die Kanalkapazität wird vor der ersten Verwendung konfiguriert; Schließen weckt blockierte Operationen auf, und Sende-/Empfangsfehler geben einen Status sowie einen optionalen besitzenden UTF-8-Fehlerpuffer zurück. Verschachtelte Fähigkeitsübertragungen und ungültige Typkonvertierungen sind Engine-Fehler und keine erfolgreichen Umwandlungen.

Hilfsfunktionen für Callback-Kontexte stellen den unterstützten Weg bereit, Fehler aus nativen Host-Funktionen, generischen Typ-Fabriken, Instanz-Interzeptoren und externen Serialisierungs-/Deserialisierungs-Callbacks zurückzugeben. Ein Callback darf seine besitzende Session nicht wiedereintretend zerstören oder leeren, sofern die Implementierung die Operation nicht ausdrücklich als Engine-Fehler meldet. Callback-Benutzerdaten, Host-Objekt-Payloads und verwaltete Roots müssen jeden möglichen Callback-Eintritt überleben.

## Detailseiten

- [Interop-ABI und Lebensdauer](abi-and-lifetime.md)
- [Interop-Werte, -Callbacks und -Pakete](values-and-callbacks.md)

## Maßgebliche Quellen

Verwenden Sie `Public/VeroScriptInterop.h`, die private Implementierung und Tests, die CMake-Paketkonfiguration sowie die C#- und Python-Adapter, die die ABI nutzen. Aktualisieren Sie dieses Dokument bei jeder Änderung an Eigentum, Layout, Callbacks, Threading, Status, Locale, Fähigkeiten oder Versionierung.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
