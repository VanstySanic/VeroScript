# Wartung des Anwendungsdienstes

## Architektur und Grenzen

`VeroScriptApplication` liegt oberhalb von Core. Core kodiert kompilierte Images und `.vslib`-Bibliotheken; Application verwaltet Standard-ZIP-`.vsapp`-Container, Deskriptoren, Inventare, Vorbereitung und Inhaltslebensdauern. Halten Sie ZIP, native Krypto-Adapter und GUI-Integration außerhalb von Core. `VeroScriptApplicationPackages` bindet das HTTP-freie `VeroScriptPackageRuntime` an explizit eingefrorene Umgebungen an; das Öffnen einer Anwendung darf weder Pakete auflösen noch installieren.

`BuildApplication` gibt versiegelte Inhaltsdateien zurück; `WriteArchive` serialisiert das äußere ZIP. Dessen Überladung für Roh-Images muss gebackene Image-Bytes und Metadaten unverändert erhalten. `FApplication::Open` validiert gespeicherte Inhalte. `ReadEntryPackage` inspiziert kompilierte Metadaten, ohne Provider zu laden oder Umgebungsfabriken auszuführen. `Prepare` hält Umgebung und Byte-Eigentümer am Leben; `FPreparedApplication::CompileSource` wendet eigene portable Quell-Standardwerte an. Das Laden und Neuladen von Sitzungen muss diesen gemeinsamen Pfad verwenden.

## Integrität, Eigentümerschaft und Richtlinien

Halten Sie Inventarprüfungen, Pfadnormalisierung, lokale ZIP-Header, Dateimodi, Größen-/Expansionslimits und Inhaltshashes über Verzeichnis-, ZIP- und Einzeldateiformen hinweg konsistent. Lehnen Sie zusätzliche Dateien, Pfadtraversierungen, Groß-/Kleinschreibungskollisionen und Spezialdateien ab. Schreibbare Caches führen Eigentumsnachweise und kooperative Prozess-Leases; fremde Verzeichnisse schlagen fehl, und Verbraucher halten Leases für materialisierte native Inhalte. `Reload` bereitet Code und Umgebung gemeinsam vor und rollt im Fehlerfall beides zurück; geänderte native Kataloge erfordern eine neue Anwendungslebensdauer.

Schutzdienste authentifizieren gespeicherte Inhalte, bevor Core Klartext erhält. Die Signaturprüfung nutzt Verbrauchervertrauen und Schwellenwerte unabhängiger Schlüssel; fehlende erforderliche Dienste müssen ohne Klartext-Fallback fehlschlagen. Das Neuzusammensetzen signierter Inhalte erfordert eine explizite neue Signaturrichtlinie. Behalten Sie native Krypto-Moduleigentümer, serialisieren Sie niemals geheime Callbacks oder Schlüssel und trennen Sie Inhaltssignaturen von Plattformsignaturen. Quelleinstiege behalten Kompilierungsstandards ohne Import entwicklungsbezogener Dateisystempfade bei.

## Integration und Verifikation

Der Root-Build steuert das optionale Modul; `CMakeLists.txt` exportiert Application und seinen Paket-Adapter getrennt. Halten Sie passende Core-Identitäten, SDK-Exporte, Schemas in `Resources/Schemas`, Interop-/Sprachadapter, CLI- und Runtime-Delegation synchron. Die im Root aktivierten `VeroScriptApplicationTests` und optionalen `VeroScriptApplicationPackageServicesTests` decken Container/Vorbereitung und Umgebungsintegration ab. Prüfen Sie bei Änderungen an diesen Pfaden Beschädigungen, Vertrauensfehler, Eigentümerlebensdauern, Rollback, Quellkompilierung, Relokation sowie die Äquivalenz von Verzeichnis-, ZIP- und Einzeldateiformen. Plattform-Bootstrap/-Signierung und tatsächliche Geräteausführung erfordern eigene dokumentierte Validierungen; statische Dokumentprüfungen ersetzen diese Ergebnisse nicht.

`BuildApplication` akzeptiert auch ein bereits gebackenes Core-Anwendungs-Image und bewahrt dessen Bytes und Host-Metadaten. `FApplicationServices::PreparePackage` konfiguriert Host-Dienste für kompilierte Einstiege, nachdem die Umgebung bereit ist und bevor die Sitzung geladen wird; die Image-Inspektion ruft es nicht auf. Der optionale `ProvidersReady`-Callback in `ConfigurePackageApplicationServices` liefert registrierte Provider, ihre beibehaltene Umgebung und einen besitzenden Backend-Selektor an Einbettungsadapter. Der Selektor bewahrt die Rangfolge aus Host-Optionen, Anwendungsdiensten und Projektstandards, einschließlich gebündelter Bereitstellungsstandards und explizit deaktivierter Auswahlen. GUI nutzt diese Hooks, um den Standard-`.vsapp`-Container vorzubereiten, ohne Core mit GUI- oder ZIP-Abhängigkeiten zu belasten. `PreparePackage` bereitet ausschließlich Bindings und Ressourcen vor; es darf das Einstiegsprogramm nicht ausführen.

<!-- docs-navigation -->

---

[Benutzerhandbuch](../../User/de-DE/index.md) · [Entwicklerdokumentation](../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
