# Lokalisierung von Diagnosen

Diese Seite behandelt die Diagnosesprache und die Oberfläche der Host-Werkzeuge. Die geladenen Kataloge wählen den Anzeigetext aus, ohne die Skriptsemantik zu verändern. Anwendungstexte nutzen die separate [std::i18n-API](standard-library/i18n.md); das Ändern eines Anwendungskontexts ändert nicht die Prozess-Diagnosesprache.

Die Sprachauswahl gilt für Diagnosen, die in den geladenen Katalogen enthalten sind. Die CLI-Hilfe sowie einige Meldungen zur Argumentvalidierung bleiben derzeit auf Englisch; Meldungen, die in den Katalogen fehlen, behalten ihren Originaltext.

## Unterstützungsrichtlinie

Die Standardpakete enthalten die veröffentlichten Diagnosekataloge des Projekts. Welche Sprachen Ihrer Anwendung zur Verfügung stehen, hängt von den tatsächlich geladenen Katalogen ab; verwenden Sie `GetAvailableLanguageTags` (oder die entsprechende SDK-API), um sie abzufragen. Ein gültiges zusätzliches Kulturverzeichnis kann eine weitere Sprache bereitstellen. Liefern Sie dieses Verzeichnis mit Ihrer Anwendung aus oder laden Sie dessen Katalog-Stammverzeichnis explizit.

Anwendungen sollten kanonische BCP-47-Tags wie `en-US`, `zh-CN` und `zh-TW` verwenden. Die Laufzeit normalisiert auch gängige Betriebssystemformen wie `ja_JP.UTF-8`, Tags mit `@modifier` sowie `C`/`POSIX`; die aufgelöste Form verwendet Bindestriche, kleingeschriebene Sprache, Titel-Schreibweise für das Schriftsystem und großgeschriebene alphabetische Regions-Subtags.

Bei der Normalisierung werden umgebende Leerzeichen entfernt sowie Kodierungs- und Modifikator-Suffixe abgeschnitten, bevor `C`/`POSIX` zu `en-US` aufgelöst wird; dies umfasst auch `C.UTF-8` und `POSIX.UTF-8@modifier`.

## Zuordnung und Fallback

Die Sprachauflösung erfolgt in dieser Reihenfolge:

1. exakte Übereinstimmung mit einem bereits geladenen kanonischen Tag;
2. wiederholtes Entfernen des letzten Subtags und Prüfen der übergeordneten Tags;
3. Auswahl eines deterministischen Kandidaten derselben Primärsprache;
4. existiert kein Kandidat, meldet eine explizite Auswahl-API einen Fehler, während die Initialisierung auf `en-US` zurückfällt.

Chinesische Schriftsysteme bleiben erhalten: `zh-Hant-HK` kann zu `zh-TW` passen, und `zh-Hans` zu `zh-CN`. Ein expliziter Subtag `Hans` oder `Hant` hat Vorrang vor der Regionsableitung; Erweiterungs- und Private-Use-Subtags wählen das Schriftsystem nicht aus. Mit den Standardkatalogen passt `zh-Hans-TW` zu `zh-CN` und `zh-Hant-CN` zu `zh-TW`. Eine Anforderung für Vereinfachtes oder Traditionelles Chinesisch wird niemals stillschweigend dem jeweils anderen Schriftsystem zugeordnet. Fehlt eine übersetzte Datei oder ein Nachrichtenschlüssel, greift die Laufzeit auf den entsprechenden `en-US`-Text zurück, solange die englische Basis diesen Eintrag enthält.

Nach erfolgreichem `TrySetLanguageFromTag` ist die aktive Sprache das kanonische Tag, das tatsächlich zugeordnet wurde. Eine fehlgeschlagene Auswahl lässt die aktuelle Sprache unverändert. `GetAvailableLanguageTags` gibt die derzeit aus den Katalogen geladenen Sprachen zurück.

Eine Diagnose, die in der englischen Basis fehlt, behält ihren Originaltext. Das Laden eines übersetzten Katalogs übersetzt weder Skriptausgaben noch beliebige Anwendungszeichenketten.

## Sprache auswählen

Die CLI verwendet `--lang`; die Umgebungsvariable lautet `VERO_LANG`:

```powershell
veroscript --lang zh-CN --check script.vs
$env:VERO_LANG = "en-US"
veroscript --check script.vs
```

Die CLI initialisiert Umgebung und Kataloge vor dem Parsen der Befehlszeilenargumente, sodass `--lang` Vorrang vor `VERO_LANG` hat. `VERO_LANG` hat Vorrang vor der Betriebssystemsprache; lässt sich keiner der Werte auflösen, nutzt die Initialisierung `en-US`. Ein explizit nicht unterstütztes `--lang` wird als Argumentfehler gemeldet.

Für eine vom Editor verwaltete Sprachserver-Sitzung setzen Sie die BCP-47-Präferenz in `initialize.locale`, bevor Dokumente geöffnet werden. `workspace/didChangeConfiguration` kann Analyseeinstellungen ändern, die Sprachpräferenz sollte jedoch bei der nächsten Initialisierung angewendet werden, damit jedes geöffnete Dokument mit demselben Katalog startet. `veroscript-lsp` verwendet dieselben `tooling.json`- und Compiler-Kataloge wie die CLI; Clients sollten für Programmlogik Diagnose-IDs statt übersetzter Meldungen verwenden. Parser-Deklarationsdiagnosen, einschließlich der Einschränkungen von `static class` und `static struct`, nutzen dieselben stabilen IDs und denselben Katalogpfad. CLI und LSP wählen daher für denselben Quellfehler dieselbe lokalisierte Meldung aus.

## Verzeichnislayout

Ein Lokalisierungs-Stammverzeichnis muss eine vollständige `en-US`-Basis enthalten. Jedes weitere unmittelbare Unterverzeichnis ist ein Kulturverzeichnis, dessen Name ein qualifiziertes kanonisches BCP-47-Tag sein muss. VeroScript erfordert derzeit einen qualifizierten Kulturnamen mit Bindestrich, sodass ein bloßes `zh`, `ja` oder nicht-kanonisches `zh_cn` abgewiesen wird.

Das Standard-Kataloglayout lautet:

```text
localization/
  en-US/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
  <culture>/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
```

Der Baum darf weitere Kulturen hinzufügen oder JSON-Dateien unter Beibehaltung derselben Regeln in Unterverzeichnisse aufteilen:

```text
localization/
  en-US/
    runtime.json
    tooling/compiler.json
  <culture>/
    runtime.json
    tooling/compiler.json
```

Der Lader erkennt `.json`-Dateien rekursiv und führt sie anhand des relativen Pfads zusammen. Für jede übersetzte Kultur gilt:

- jede übersetzte Datei muss denselben Pfad unter `en-US` besitzen;
- eine übersetzte Datei darf keine MessageId hinzufügen, die in ihrem englischen Gegenstück fehlt;
- eine fehlende übersetzte Datei oder ein fehlender Schlüssel verwendet den englischen Text;
- Dateien innerhalb einer Kultur dürfen keine doppelten MessageIds definieren;
- ein Kulturverzeichnis darf nicht doppelt, leer, nicht-kanonisch oder unqualifiziert sein.

Jede JSON-Datei muss ein flaches UTF-8-Objekt sein, dessen Schlüssel und Werte Zeichenketten sind:

```json
{
	"diag.example": "Example message",
	"diag.with_argument": "Value: {0}"
}
```

Texte können `{0}` bis `{9}` verwenden, um Diagnoseargumente aufzunehmen. JSON muss ein vollständiges Objekt ohne doppelte Schlüssel, ungültige Escapes, ungültiges UTF-8, nachfolgenden Inhalt oder Nicht-String-Werte sein.

## Laden, Ersetzen und Zusammenführen

`VERO_LOCALIZATION_DIR` wählt ein vollständiges Lokalisierungs-Stammverzeichnis aus. Setzen Sie die Variable vor dem Start des Werkzeugs oder der Initialisierung des SDKs. Ohne gültigen expliziten Baum prüft die Laufzeit paketierte Ressourcen neben der ausführbaren Datei (`localization` und `../assets/localization`) vor den Ressourcen im Arbeitsverzeichnis. Um eigene Kataloge zuverlässig auszuwählen, setzen Sie die Umgebungsvariable oder rufen Sie `LoadCatalogDirectory` explizit auf. Die automatische Erkennung läuft nur, solange noch kein Katalogbaum geladen wurde.

`LoadCatalogDirectory` validiert und ersetzt den gesamten prozessweiten Katalogbaum; schlägt das Laden fehl, bleibt der zuvor geladene Baum aktiv. `MergeCatalogDirectory` verlangt ein vollständiges gültiges Katalogverzeichnis als Argument und führt anschließend jede Kultur in den aktiven Satz zusammen: Bestehende MessageIds bleiben standardmäßig erhalten und werden nur ersetzt, wenn Überschreiben explizit aktiviert ist. Beide Operationen nutzen den threadsicheren, prozessweiten Lokalisierungszustand des Kerns.

Ein Standardbibliotheks-Stammverzeichnis, ein Bibliothekspaket-Stammverzeichnis oder das Geschwisterverzeichnis einer Moduldatei kann ein `localization/`-Verzeichnis enthalten. Der Modullader führt diese Bäume zusammen, ohne bestehende IDs zu überschreiben, sodass eine Bibliothek eigene Meldungen hinzufügen kann, ohne die Texte des Hosts unerwartet zu verändern. Quell-Overlays behalten ihren logischen Modulpfad bei, sodass Geschwisterkataloge weiterhin auffindbar bleiben.

## SDK-Grenzen

- Ein C++-Host verwendet die `VeroScript::Locale`-API direkt; Sprach- und Katalogzustand sind im Kern prozessweit.
- Interop stellt dieselbe Richtlinie über `vs_interop_locale_set_language`, `vs_interop_locale_get_language`, `vs_interop_locale_get_available_languages`, `vs_interop_locale_load_catalog_directory` und `vs_interop_locale_merge_catalog_directory` bereit.
- Ein WebAssembly/WASM-Build bettet den vollständigen `localization`-Baum zur Build-Zeit in sein virtuelles Dateisystem ein; `setLanguage` kann nur Kulturen auswählen, die in diesem Build enthalten sind, während `language` und `availableLanguages` die kanonische aktuelle Sprache und verfügbare Kataloge melden.

Siehe [Befehlszeilenwerkzeug](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) für CLI-Optionen und Umgebungsvariablen, [Host-Integration](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md) für C++-Hosts, [Interop-SDK](../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md) für die C-ABI und [WebAssembly/WASM-SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md) für die Web-Grenze.

Die eigenständigen Python-Werkzeuge Frontend, BindGen, Transpiler und AOT wählen `python_tools.*`-Meldungen unabhängig von der nativen Laufzeit aus. Ihre Option `--lang` hat Vorrang vor `VERO_LANG` und dem Systemgebietsschema. Sie normalisieren Betriebssystem-Tags, erhalten das chinesische Schriftsystem und lösen exakte, übergeordnete sowie deterministische Kataloge derselben Sprache mit englischem Fallback auf. Dies ändert nicht die prozessweite native SDK-Sprache. Siehe [Python-Frontend](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/frontend.md).


## Explizite mobile Lokalisierung

Die native Android-AAR- und die iOS-C-ABI-SDK liefern lokalisierte Kataloge mit und erfordern explizites Laden. Kopieren Sie den vollständigen Baum vor dem Ausführen von Skripten in ein echtes, der App gehörendes Verzeichnis; APK-Asset-Pfade sind keine Dateisystemverzeichnisse. Android-AAR-Ressourcen liegen unter `veroscript/localization`; iOS-SDK-Ressourcen unter `assets/localization`. Android stellt `VeroScriptEngine.loadCatalogDirectory(path)` und `setLanguage(tag)` bereit; beide geben einen booleschen Erfolgswert zurück. Die iOS-C-ABI stellt `vs_interop_locale_load_catalog_directory` und `vs_interop_locale_set_language` bereit; geben Sie Fehlerpuffer mit `vs_interop_buffer_destroy` frei. Prüfen Sie jeden Rückgabewert.

C#-Mobilanwendungen installieren Ressourcen zunächst mit `VeroScriptMobileResources.InstallAsync`, rufen dann `VeroScriptRuntime.LoadCatalogDirectory` auf und setzen `VeroScriptRuntime.CurrentLanguage`. Python lädt beim Import von `veroscript` den benachbarten Baum `veroscript/localization`; erhalten Sie diesen Baum im bereitgestellten Paket und rufen Sie anschließend `veroscript.set_language` auf. Siehe [C#-Mobilintegration](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/mobile.md) und [Python-Mobilintegration](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/mobile.md).

Die Sprachauswahl gilt prozessweit, nicht pro Engine. Eine fehlgeschlagene Auswahl bewahrt die aktuelle Sprache. Skriptausgaben bleiben unverändert. Meldungen, die in den Katalogen fehlen, behalten ihren Originaltext; auch bei Speicherzuweisungsfehlern kann englischer Text erhalten bleiben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/localization.md) · [de-DE](localization.md) · [es-ES](../es-ES/localization.md) · [fr-FR](../fr-FR/localization.md) · [it-IT](../it-IT/localization.md) · [ja-JP](../ja-JP/localization.md) · [ko-KR](../ko-KR/localization.md) · [pt-BR](../pt-BR/localization.md) · [ru-RU](../ru-RU/localization.md) · [zh-CN](../zh-CN/localization.md) · [zh-TW](../zh-TW/localization.md)
