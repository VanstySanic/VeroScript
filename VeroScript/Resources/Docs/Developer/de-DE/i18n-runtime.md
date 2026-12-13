# Laufzeitvertrag für Anwendungs-i18n

Der Kern besitzt Werte, atomare Kontext-Wurzeln, unveränderliche Provider-Snapshots und reguläre Native-Call-Diagnosen. Anwendungs-i18n verändert niemals das Diagnose-Gebietsschema. ICU, Ressourcendateiformate und GUI-Aktualisierung sind externe Verantwortlichkeiten.

## Öffentliche API

- [`VeroScriptI18n.h`](../../../../Public/VeroScriptI18n.h): `FI18nArgument`, `FI18nArguments`, `FI18nConfiguration`, `FI18nText`, `FI18nContext`, `FI18nSnapshot`, `FI18nVersion`.
- `CreateContext(config, services, out, error)`; `CaptureSnapshot()`; `TryLookup`, `TryResolve`, `TryFormat`; `ToScriptValue` / `FromScriptValue` validieren die Identität des Kern-Wrappers.
- `FI18nServices::Publish` veröffentlicht beide unveränderlichen Ansichten atomar. `PublishResources` / `PublishFormatter` bewahren die jeweils andere aktuelle Ansicht. `Acquire` liefert einen eigenen Snapshot zurück. Verwenden Sie eine frische Ansicht, wenn sich Ressourcen- oder Konfigurationsinhalte ändern. Das erneute Veröffentlichen derselben Ansicht ohne Eigentümerangabe bewahrt deren bestehende Modul-Fixierung; besitzende Alias-Null-Shared-Pointer sind gültige Fixierungen.
- `ConfigureAndSetServices` tauscht Konfiguration und Dienstreferenz atomar aus. Es verändert keinen Dienst transaktional, der von anderen Kontexten geteilt wird. `Set*`-Methoden führen gegen die jeweils neuesten anderen Felder zusammen.
- Resolver: genau eine normalisierte Sprache pro Aufruf, `Found` / `NotFound` / `Failed`. Leere gefundene Vorlagen sind gültig. Nur der Kern führt die explizite Fallback-Kette aus.
- Formatter: unveränderlich, nebenläufig aufrufbar, `SupportsFormat` und `Format`; die Anfrage trägt die ursprünglichen typisierten Argumente, angeforderte Sprache, gefundene Sprache, effektives Format-Gebietsschema und typisierte Optionen. `literal` / `vero.named` sind für den Kern reserviert.
- `FI18nWork`: entliehene Prüfung der laufenden Operation und Ausgabelimit (null = unbegrenzt). Prüfen Sie Abbruch während längerer Provider-Arbeit und setzen Sie das Ausgabebudget vor der Speicherzuweisung durch. Der Kern prüft vor und nach Callbacks, kann einen blockierenden nativen Aufruf jedoch nicht zwangsweise unterbrechen.
- Werte und Snapshots besitzen ihre Daten. Kein zurückbehaltener Callback-Kontext, keine VM, keine entliehenen Anfrageansichten und kein `FI18nWork`. Die Mutation eines einzelnen gewöhnlichen nativen Werts wird extern synchronisiert; Kontext-/Dienstmethoden sind threadsicher. Benutzerdefinierte Werte und Provider müssen unveränderlich und sicher für gleichzeitige Lesezugriffe sein.
- Provider- und benutzerdefinierte Moduleigentümer überleben Callbacks und virtuelle Destruktoren; übergeben Sie für dynamisch geladenen Code einen expliziten Eigentümer. Bilden Sie keine starken Zyklen Kontext/Dienst → Provider → Kontext/Dienst. Verwenden Sie schwache Referenzen.
- Rekursion von `Try*` auf demselben Kontext wird pro Thread abgewiesen. Konfigurationslese- und -aktualisierungszugriffe bleiben aus einem Provider heraus möglich; die laufende Operation fixiert ihren Start-Snapshot und Textwert, selbst wenn ein Callback die Wertvariablen des Aufrufers ersetzt oder zurücksetzt. Entliehene `string_view`-Eingaben müssen bis zur Rückkehr gültig bleiben; die Fehlerausgabe darf nicht Eigentümer der Eingabezeichenketten sein. Treten Sie niemals erneut in eine laufende VM ein.
- Versionsgleichheit umfasst Kontextidentität, Konfigurationsrevision, Ressourcenrevision und Formatter-Revision. Revisionserschöpfung schlägt fehl; es gibt keinen Überlauf und keine persistente oder prozessübergreifende Bedeutung.
- Strukturierter Fehler: `FI18nError::Status`, besessenes `Diagnostic`, Domäne/Schlüssel/Sprache/Name. Resolver-`NotFound` darf keinen Fehler enthalten; Fehler erfordern einen Status ungleich `Ok` und eine Diagnose. Erfolgreiche Callbacks dürfen keinen Fehler zurückgeben.
- `FNativeCallContext::DiagnosticOutput` ist eine entliehene Ausgabe für besessenes `FScriptError`; VM- und JIT-Brücken bewahren ID/Argumente und wenden die aktuelle Aufrufstelle an. `I18nServices` ist entliehener Dienstzugriff für den aktuellen Aufruf. Von Skripten erzeugte Kontexte erfassen die besitzende Dienstauswahl, nicht die VM.
- Konfigurieren Sie `VeroScriptVm::SetI18nServices` oder in C++ Engine/Session `FEngineConfig::I18nServices` / `I18nLimits`. Worker erben Auswahl und Budget und verwenden ihre eigenen Ausführungssteuerungen. Bestehende Kontexte behalten ihre Dienstreferenz nach einer Änderung der Host-Konfiguration.

## Kompilierung und Ausführung

Parser und Compiler konsumieren den gemeinsamen `StandardLibrary::GetBindingCatalog`; kanonische Speichereinträge stehen vor i18n. Der bestehende kernrelative Opcode behält seinen internen Namen `CallMemory`, indiziert nun aber diesen gemeinsamen Katalog. Es wird kein neuer Opcode und keine neue `FValue`-Alternative eingeführt. `Memory::UsesRuntimeMemory` schließt i18n-Einträge aus. Das Laden von Bytecode und Paketen prüft denselben Katalog; lebende Kontext-/Provider-/benutzerdefinierte Payloads sind Laufzeitwerte und werden nicht in eine Bibliothek serialisiert.

AsmJit lehnt nicht unterstützte kernrelative Aufrufe vor dem Eintritt ab und ermöglicht so den etablierten VM-Fallback, ohne einen Callback erneut abzuspielen. Standardwerte nutzen gewöhnliche Host-Clone-/Gleichheitsprotokolle; allgemeine Wertgleichheit erfordert keinen Schlüssel-Hash. Map-/Set-Schlüsselgleichheit erfordert weiterhin ein gültiges Hash-Protokoll.

Gewöhnliche benannte Host-Methoden unterstützen Parametertyp-Überladungen. Skript-APIs behalten `text::message_key(domain,key)` / `text::message(domain,key,args)` sowie `format` / `format_with`; typisierte Formatierung ruft nicht implizit die rein stringbasierte positionale Implementierung `std::format` auf.

## Validierung

`VeroScriptI18nTests` deckt skalare Präzision, besessene/COW-Daten, Provider, Versionen, nebenläufige Veröffentlichung, Wiedereintritt, Abbruch-/Ausgabelimits, Skript-Generics/Container/Attribute, Worker-Vererbung, Bytecode-/Bibliotheks-Roundtrips, VM/Mixed/JIT und Diagnosebrücken ab. Der JIT-Teil läuft, wenn ein kompatibles Backend bereitgestellt wird. `VeroScriptI18nExample` linkt Core und ein passendes Bytecode-VM-SDK.

[I18n-SDK-Beispiel](../../../Examples/I18n/README.md) · [Benutzer-API](../../User/de-DE/standard-library/i18n.md).

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [en-US](../en-US/i18n-runtime.md) · [de-DE](i18n-runtime.md) · [es-ES](../es-ES/i18n-runtime.md) · [fr-FR](../fr-FR/i18n-runtime.md) · [it-IT](../it-IT/i18n-runtime.md) · [ja-JP](../ja-JP/i18n-runtime.md) · [ko-KR](../ko-KR/i18n-runtime.md) · [pt-BR](../pt-BR/i18n-runtime.md) · [ru-RU](../ru-RU/i18n-runtime.md) · [zh-CN](../zh-CN/i18n-runtime.md) · [zh-TW](../zh-TW/i18n-runtime.md)
