# Dokumentationspflege

[Quellcode auf GitHub](https://github.com/VanstySanic/VeroScript)

<a id="documentation-ownership"></a>

## Kanonische Quellen und Zuständigkeit

| Inhalt | Gepflegtes Original |
| --- | --- |
| Repository-Einführung und Schnellstart | [Englische Repository-README](../../../../README.md) und die Übersetzungen in `Resources/Docs/Repository/` |
| Gemeinsame Editor-Integration | [Pflege der Editor-Integration](editors.md) |
| Gemeinsame Lesepfade, modulübergreifende Zusammenhänge, Tutorials sowie Projektentwicklungs- und Beitragsstandards | Stammverzeichnis `Resources/Docs` |
| Modulverhalten, öffentliche API, Standardwerte und Grenzen; Modularchitektur, Builds und Wartung | `Resources/Docs/User/<locale>` und `Developer/<locale>` des jeweiligen Moduls |
| Gemeinsame Anbieterpflege über Multimedia-Module hinweg | [Multimedia-Pflege](multimedia.md) |
| Exportierte All-/User-Bäume und ZIP-Archive | Generierte Ausgabe; das referenzierte Original bearbeiten und erneut veröffentlichen |

Pflegen Sie ein Original pro Thema und Sprache. Einstiegsseiten dürfen zusammenfassen und auf das zuständige Modul verweisen; vollständige Verträge, Verfahren und veränderliche Standardwerte gehören dorthin. Aktualisieren Sie parallele Originale in allen registrierten Sprachen. Gemeinsame modulübergreifende Verfahren gehören hierher; Protokoll- und SDK-Details gehören in das jeweilige Modul. Frühere Dokumentationsstände bleiben in der Versionskontrolle erhalten.

`documentation.json` registriert Modulmanifeste und unterstützende Ressourcen. Die `manifest.json` jedes Moduls ordnet seine User-Originale stabilen Veröffentlichungsrouten zu; Developer-Seiten bleiben bei diesem Modul. Eine Quelle darf in der Sammlung All einmal veröffentlicht werden. Das User-Paket projiziert daraus dieselben User-/Tutorials-Inhalte. Paketierte Kopien sind keine zusätzlichen Pflegequellen.

## Lokalisierung und Pfade

<a id="official-locale-registry"></a>

Registrieren Sie jede offizielle Sprache einmalig in [Resources/locales.json](../../../locales.json). Tragen Sie dort das kanonische Sprach-Tag, den nativen Anzeigenamen und die übersetzten Dokumentationsbezeichnungen ein. Fügen Sie die passenden Dokumentations- und Nachrichtenkataloge in ihren zuständigen Verzeichnissen hinzu. Halten Sie Dateinamen, Nachrichten-IDs und Formatargumente mit ihren Originalen synchron. Verwenden Sie das Original in Vereinfachtem Chinesisch für Projektstandards und `en-US` für Diagnose-Nachrichtenverträge.

Führen Sie vom Repository-Stammverzeichnis aus `python Resources/Tools/Packaging/veroscript_docs.py sync-navigation` aus, um die Sprachwähler in den Quellen zu aktualisieren. Prüfen Sie anschließend die Sammlung und die lokalisierten Ressourcenbestände vor der Veröffentlichung. Der Synchronisierer aktualisiert den Sprachwähler am Ende einer `<!-- docs-navigation -->`-Fußzeile. Für einen Sprachwähler an anderer Stelle setzen Sie `<!-- locale-navigation -->` unmittelbar vor seine Zeile.

Halten Sie Sprachwähler und Schnellstart-Schritte der Repository-README über alle lokalisierten Versionen hinweg synchron. `documentation.json` registriert diese Seiten als Quelleinstiegspunkte für die Linkprüfung. Sie werden im Repository gepflegt, außerhalb der Dokumentationspakete All und User.

Halten Sie Seitendateinamen und Semantik in allen registrierten Sprachen synchron, einschließlich Overview. Behalten Sie API-Namen, Diagnose-IDs, JSON-Schlüssel, Befehle und ausführbaren Code bei. Frühere Abnahmeergebnisse gelten nur für ihre jeweils protokollierten Quellen, Artefakte und Umgebungen.

Modulmanifeste ordnen User-Originale stabilen Veröffentlichungspfaden zu. Schreiben Sie Links auf enthaltene Seiten/Ressourcen als relative URLs um und bewahren Sie dabei Sprachen, Anker, kodierte Pfade, Abfragen, Bilder und Referenzlinks; lassen Sie Code und HTML-Kommentare unverändert. Verweise auf reine Quellcode-Dateien öffnen das Online-Repository. Historische Dokumentation wird über die Versionskontrolle wiederhergestellt, nicht in Veröffentlichungen kopiert.

Für das Quellformat gepflegter Dokumentations- und Lokalisierungsdateien befolgen Sie [die gemeinsamen Regeln für Dateizeilenumbrüche](../../Standards/de-DE/GENERAL.md). Diese Repository-Regeln lassen die Sprach- und Werkzeugunterstützung für CRLF-Eingaben unberührt. Die Veröffentlichung erzeugt normalisierte Kopien, ohne gepflegte Originale oder Binärressourcen umzuschreiben.

## Validierung und Veröffentlichung

Führen Sie die folgenden Befehle vom Repository-Stammverzeichnis aus aus. Jede Veröffentlichung baut aus den aktuellen Originalen neu auf; gewöhnliche Textänderungen fließen direkt in die nächste Veröffentlichung ein. Committen Sie ausschließlich gepflegte Originale. Die Sammlungszusammenstellung lehnt Quelländerungen während der Generierung ab und bereinigt ihr temporäres Verzeichnis bei Erfolg wie bei Fehlschlag. CI prüft Sprachparität, Dateibestände, exakte Veröffentlichungsbytes und Links. Markdown-/JSON-Veröffentlichungstext verwendet LF; originale Lizenzhinweise, Binär-Assets und Autorenoriginale behalten ihre Bytes bei.

```powershell
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
python Resources/Tools/Packaging/veroscript_docs.py publish --audience All --output .tmp/docs-preview
python Resources/Tools/Packaging/veroscript_docs.py verify-publication --audience All --output .tmp/docs-preview
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -OutRoot .tmp/docs-collection-package
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -Audience User -OutRoot .tmp/docs-user-package
```

`build` und `publish` erfordern ein dediziertes leeres Ausgabe-Unterverzeichnis innerhalb von `.tmp` oder `dist` im Repository. Direkte Ausgabe unter dem Quellverzeichnis `Release` oder in einer bestehenden verwalteten Sammlung wird abgelehnt; die Veröffentlichung nach Resources erfolgt über den transaktionalen Business-Publisher. Verwenden Sie für jeden Lauf ein neues Vorschauverzeichnis. Für wiederholte eigenständige ZIP-Exporte verwenden Sie `package-veroscript-docs.ps1`, das das neue Paket vor dem Ersetzen des vorherigen Artefakts bereitstellt und validiert.

<a id="integrated-publication-views"></a>

`package-veroscript-docs.ps1` verwendet standardmäßig All mit Overview, User, Developer, Standards, Tutorials, Versionshinweisen und verknüpften Ressourcen. `-Audience User` veröffentlicht Referenzen unter `docs/User/<locale>/...`, vollständige Tutorials unter `docs/Tutorials/<locale>/...` und Versionshinweise unter `docs/Releases/<locale>/...` samt ihren Abhängigkeiten. In beiden Ansichten funktionieren Links aus Versionshinweisen auf enthaltene User-Seiten, Tutorials und andere Versionshinweise offline. Developer-Seiten und reine Quellverweise öffnen das Repository. Keine der beiden Ansichten enthält History.

Dieses Skript exportiert eigenständige Dokumentation und veröffentlicht nicht in die verwaltete Produktsammlung. Die Standardausgabe ist `dist/docs/<Audience>/<version>/` oder `dist/docs/Custom/<version>/` bei `-SourceRoot`. Verwenden Sie `-OutRoot` für ein dediziertes alternatives Ausgabeverzeichnis. Vollständige Resources-Releases stellen die User-Ansicht über den Produkt-Publisher zusammen.

Vollständige Releases veröffentlichen die User-Ansicht über Resources unter `Release/Resources/any/<version>/Resources/Docs/`, neben `Resources/Scripts` und `Resources/Assets`. Aktuelle Runtime-, SDK- und Erweiterungsarchive sowie Installer lassen verfasste Dokumentation und Beispiele aus. Lesen Sie [release-layout.md](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/release-layout.md) im Installer-Entwicklerhandbuch zur Nutzdatenrichtlinie.

[Projektentwicklungs- und Beitragsstandards](../../Standards/de-DE/README.md) gelten nur für Arbeiten am VeroScript-Repository, nicht für die SDK-Nutzung, und fügen keine Bedingungen zur MIT-Lizenz hinzu. In `documentation.json` muss `standardsAudience` auf `Developer` gesetzt sein: Standards sind nur in `All` als Entwicklermaterial enthalten, nicht in `User`, nicht in der Benutzerdokumentation in Resources, nicht in Runtime-/SDK-/Erweiterungsarchiven und nicht in Installern. Urheberrechts- und Lizenzhinweise im Quellcode bleiben unverändert.

Projektentwicklungs- und Beitragsstandards werden in `Resources/Docs/Standards/<locale>` gepflegt: `zh-CN` definiert die Regeln und die übrigen Sprachen bleiben inhaltlich gleichwertig. Die Veröffentlichung liest diese Originale direkt. Dieses eigenständige Repository besitzt keinen IDE-Standardspiegel. `sync-standards` aktualisiert eine verwaltete Referenz nur, wenn ein ValenceStudio-Verbraucher über seinen Dokumentationskatalog erkannt wird; andernfalls wird kein Spiegel erstellt.

Python 3.11+ ist erforderlich. `check` validiert Quellen und eventuell erkannte Standards-Verbraucher; `check-collection` validiert eine temporäre vollständige Sammlung; `build/verify` prüfen die User-Extraktion; `publish/verify-publication` veröffentlichen und verifizieren All oder User aus aktuellen Originalen. Ein benutzerdefiniertes `-SourceRoot` exportiert den explizit angegebenen Baum und lässt sich nicht mit `-Audience` kombinieren. Fehlende oder ausbrechende Links, fehlende Anker, leere Bäume, Dateisystem-Links und Spezialeinträge werden abgelehnt; Quelle und Ausgabe dürfen sich nicht überschneiden. ZIP enthält versteckte Ressourcen und leere Verzeichnisse; ein fehlgeschlagener Austausch stellt das vorherige Artefakt wieder her und behält bei fehlgeschlagenem Rollback eine Wiederherstellungssicherung. Online-Quellverweise erfordern Netzwerkzugriff; HTML-Renderer müssen `.md`-Links umwandeln und Überschriften-IDs bewahren. Für Produkt-Builds, Nutzdatenprüfungen und Laufzeit-Abnahmeprotokolle befolgen Sie das [Verfahren zur Release-Validierung](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/release-validation.md).

## Modulmanifest

In der obersten Datei `Resources/Docs/documentation.json` bezeichnet das Präfix `$module/` das Stammverzeichnis des zugehörigen Quellmoduls. Behalten Sie Produktverzeichnisnamen wie `VeroScript` unverändert bei; Modulmanifeste verwenden weiterhin Pfade relativ zu ihrem eigenen Docs-Verzeichnis. Nach dem Verschieben oder Umbenennen des äußeren Verzeichnisses aktualisieren Sie wörtliche Befehle in der verfassten Dokumentation und tatsächliche Pfade in Repository-Workflows. PowerShell-Skripte für Windows PowerShell 5.1 müssen ein UTF-8-BOM beibehalten, wenn sie Nicht-ASCII-Text enthalten.

```json
{
  "schemaVersion": 1,
  "module": "VeroScriptCli",
  "user": [
    {
      "source": "User/{locale}/index.md",
      "output": "{locale}/toolchain/cli.md"
    },
    {
      "source": "User/{locale}/packages.md",
      "output": "{locale}/toolchain/packages.md"
    }
  ],
  "developer": true
}
```

## Dokumentzweck

User beschreibt Verbraucheraufgaben, Verhalten öffentlicher APIs, Konfiguration und Grenzen. Developer beschreibt Architektur, Implementierungszuständigkeiten, Builds, Tests und Veröffentlichung. Tutorials vermitteln eine Aufgabe über Voraussetzungen, Schritte und erwartete Ergebnisse. Standards enthalten ausschließlich vom Maintainer genehmigte Regeln für Entwicklung und Beiträge zu diesem Projekt. Frühere Pläne und Validierungsnachweise gehören in die Versionskontrolle oder in temporäre Ausgaben und zertifizieren niemals einen geänderten Arbeitsbereich.

Halten Sie Dokumenttexte, Titel und Dateinamen frei von Kalenderdaten und nicht wesentlichen persönlichen Kennungen. Allgemeine Erklärungen beschreiben Verhalten ohne Wiederholung der aktuellen Versionsnummer. Behalten Sie exakte Versionen dort bei, wo Kompatibilität, Werkzeuganforderungen, ABI- oder Formatverträge, ausführbare Beispiele, Artefaktauswahl oder originale Lizenzhinweise sie erfordern. Verlinken Sie auf gepflegte Metadaten statt veränderliche Kennungen zu kopieren. Legen Sie datierte Protokolle und Abnahme-Schnappschüsse in ignorierten temporären Ausgaben ab. User-Seiten wiederholen weder Testmethodik noch interne Implementierungsdetails.

## Links und Zielgruppengrenzen

Relative Links auf User-Seiten müssen innerhalb der User-Ansicht, der Tutorials oder registrierter unterstützender Ressourcen aufgelöst werden. Ein relativer Link von User nach Developer oder Standards verhindert sowohl die All- als auch die User-Veröffentlichung. Halten Sie Server-Implementierung, Wartungs- und Abnahmeverfahren auf Developer-Seiten und beschreiben Sie die beobachtbare Nutzung unter User. Developer-Seiten dürfen auf den zugehörigen User-Vertrag verlinken. Prüfen Sie nach Änderungen an modulübergreifenden Links die Quellsammlung und beide Zielgruppenpakete.

## Modulreferenzen

| Bereich | Referenzen |
| --- | --- |
| Sprache und Werkzeuge | [VeroScript](../../../../VeroScript/Resources/Docs/Developer/de-DE/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/de-DE/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/de-DE/index.md) |
| Host-SDKs | [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/de-DE/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/de-DE/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/de-DE/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/de-DE/index.md) · [Sprachadapter](source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/de-DE/index.md) |
| Ausführungs-Engines | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Developer/de-DE/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/de-DE/index.md) |
| Pakete und Anwendungen | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/Developer/de-DE/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/Developer/de-DE/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/Developer/de-DE/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/index.md) |
| Editoren | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/de-DE/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/de-DE/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/de-DE/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/de-DE/index.md) |
| Eingebettete Plattformen | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/Developer/de-DE/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/Developer/de-DE/index.md) |
| Daten und Netzwerk | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/Developer/de-DE/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/Developer/de-DE/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/Developer/de-DE/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/Developer/de-DE/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/Developer/de-DE/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/Developer/de-DE/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/Developer/de-DE/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/Developer/de-DE/index.md) |
| Multimedia und GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/de-DE/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/de-DE/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/de-DE/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/de-DE/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/de-DE/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/de-DE/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/de-DE/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/de-DE/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/de-DE/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/de-DE/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/de-DE/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/de-DE/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/de-DE/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/de-DE/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/de-DE/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/de-DE/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/de-DE/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/de-DE/index.md) |

Verwenden Sie relative Links zwischen aktuellen Leitfäden desselben Repositorys. Online-Repository-URLs dürfen weder Zielgruppengrenzen umgehen noch enthaltene Dokumentation in eine Netzwerkabhängigkeit verwandeln; die Quell- und Veröffentlichungsprüfungen lehnen sie ab. Quellcodeverweise behalten ihr bestehendes Verhalten bei.

<a id="current-publication-policy"></a>

Sowohl All als auch User veröffentlichen ausschließlich aktuelle Dokumentation. History-Verzeichnisse, alte Pläne und Validierungs-Schnappschüsse sind keine Veröffentlichungseingaben; bewahren Sie frühere Stände in der Versionskontrolle und exakte Validierungsnachweise in ignorierten temporären Ausgaben auf. Eine Quelle oder ein benutzerdefiniertes SourceRoot mit einem History-Pfad wird einschließlich Groß-/Kleinschreibungsvarianten abgelehnt. Veröffentlichen Sie Overview, User, Developer, Standards, vollständige Tutorials und ihre Abhängigkeiten gemäß der gewählten Zielgruppe.

<a id="module-entrypoints"></a>

Eine Modulstamm-README stellt Zweck, verwandte Module sowie Dokumentations- und Lizenzlinks vor. Ihre `Resources/Docs/README` dient als Sprach- und Zielgruppenwähler für die Sammlungsveröffentlichung. Detaillierte Nutzung gehört nach User, Implementierung/Build/Verifikation nach Developer und schrittweise Lektionen nach Tutorials. Sprachwerkzeug-Untermodule verweisen auf die Leitfaden-Originale ihrer Gruppe. Halten Sie diese Einstiege prägnant und aktualisieren Sie ihre relativen Links beim Verschieben von Dateien; pflegen Sie kein zweites Handbuch und kein Abnahmeprotokoll in einer README.

[Pflege der Quellsprachadapter](source-adapters.md) · [Versions- und Vertragsregister](version-contracts.md)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
