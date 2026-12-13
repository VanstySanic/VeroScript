# Network: Quellcode-Verantwortlichkeit

Network besitzt opake Kontexte, Operationen, Kontingente sowie gemeinsame Stream- und Dateiverträge; Http und WebSocket besitzen Protokollfassaden und Bindings. Boost besitzt Asio/Beast, die OpenSSL-Integration und BoostRuntime; Curl besitzt den HTTP-Client und die curl-Quellen. Bewahren Sie Dienst-/Foundation-Identität, die Lebensdaueranker des erzeugenden Images und zurückgegebene Fassaden-Kontrollblöcke über das Entladen von Modulen hinweg.

Der Paketmanager veröffentlicht registrierte Provider und Projektdienst-Einstellungen in der Modulumgebung. Network, HTTP, WebSocket und P2P lösen Backends zur Laufzeit aus der aktiven Umgebung auf. Manuelle Hosts können ihre Provider auf dieselbe Weise veröffentlichen oder über `FBackendCatalog::Binding()` eine Überschreibung bereitstellen. Für eine Überschreibung registrieren Sie alle Provider und rufen anschließend `Update` auf. Das Binding steht ausschließlich Konsumenten zur Verfügung. Bauen Sie die beteiligten Images nach Änderungen an Verträgen, Foundation oder der zugehörigen Core-Identität neu.

`Public` · `Internal` (versionierte Provider-Hooks) · `Private` · `Resources/Docs` · `Resources/Examples` · `Resources/Localization` · `Resources/Tests` · `Resources/Tools/CMake`

`VeroScriptNetwork/Internal` → `VeroScript::NetworkProvider` (opake Kontext-/Operations-, Kontingent-, Stream- und Upgrade-Hooks).

`Modules/Network/Backend/VeroScriptBoost/Private/Runtime` → `VeroScriptBoostRuntime`; `Modules/Network/Backend/VeroScriptCurl/Private` → HTTP-Client. `VeroScriptNetwork/Resources/Tools/CMake` besitzt die gemeinsamen Frontend-/Provider-Build-Helfer. Network, Http und WebSocket besitzen jeweils ihre eigene Paketkonfigurationsvorlage unter ihrem eigenen `Resources/Tools/CMake`; Kategorie-Wurzeln koordinieren lediglich CMake-Targets.

Das SDK installiert Public-Header und explizit versionierte opake Hooks unter `include/VeroScript*/Backend`. Konkrete Operations- und Kontext-Layouts bleiben privat. Binden Sie niemals das `Private`-Verzeichnis eines anderen Moduls ein. Bauen Sie Provider und Bindings vor der Veröffentlichung gegen das passende Core neu; die Qualifikation richtet sich nach tatsächlichen Plattformergebnissen.

## Build und Registrierung nativer Module

Der Root-Build setzt die Frontends Network, Http und WebSocket über `VEROSCRIPT_BUILD_NETWORK`, `VEROSCRIPT_BUILD_HTTP` und `VEROSCRIPT_BUILD_WEBSOCKET` standardmäßig auf `OFF`. Boost ist standardmäßig `ON`, wenn eine Netzwerkoption ausgewählt ist; Curl folgt der HTTP-Auswahl. Wählen Sie Provider über `VEROSCRIPT_BUILD_BOOST` und `VEROSCRIPT_BUILD_CURL`. Das eigenständige `Modules/Network` hat abweichende Standardwerte: Boost, HTTP und WebSocket sind aktiviert. `VEROSCRIPT_NETWORK_BUILD_BINDINGS` ist nur dann standardmäßig `ON`, wenn das Core-Target bereits existiert; aktivieren Sie es andernfalls explizit mit einem exakt passenden installierten Core-SDK. Curl besitzt `VEROSCRIPT_CURL_USE_SYSTEM_LIBRARY` (standardmäßig `OFF`), erfordert in diesem Modus curl 8.13 oder neuer und baut seine gebündelte statische Bibliothek mit PIC. Die gebündelte Linux-Konfiguration benötigt OpenSSL-Entwicklungsdateien.

Registrieren Sie Network vor den Protokollmodulen und deklarieren Sie sichtbare Abhängigkeiten. Statische Hosts verwenden `QueryModule` / `GetImplementationIdentity` jedes Moduls; dynamische Loader verwenden `veroscript_extension_query`. Statisches `ContentIdentity` identifiziert die Implementierung. Linken Sie kein zweites Core in einen Provider. BoostRuntime und die Frontend-Foundation müssen zu den beteiligten Images passen; private Backend-Symbole und Build-Einstellungen bleiben außerhalb des Frontend-SDKs.

<a id="network-execution-assembly"></a>

Core legt den Ausführungsvertrag offen; die offizielle Bytecode-VM ist ein separates Backend. Hosts, die Bytecode-Ausführung wählen, müssen eine passende Factory über `LoadVmBackend` / `SetVmBackendFactory` bereitstellen, einschließlich `FCompileOptions::ScriptCompileExtensions.VmBackendFactory`, wenn bei der Kompilierung Skripterweiterungen ausgeführt werden. Eigenständige Binding-Tests erfordern `-DVEROSCRIPT_TEST_VM_LIBRARY=<absolute VM library>`; ein vollständiges Core-SDK enthält die Plattformbibliothek unter `bin/Vm`. `BUILD_TESTING=OFF` baut Bindings ohne Testausführung; reine Daten-Builds benötigen keine VM.

Prüfen Sie backendfreie Frontend-SDKs, aktivierte/deaktivierte Fähigkeiten, fehlende/inkompatible Dienste, explizite Auswahl, dynamische/statische Leases, beibehaltene Ergebnisse, verlagerte SDKs und Paketabhängigkeits-Pins getrennt. Führen Sie native Protokoll-, Geräte- und Plattform-Gates aus, wenn die Ausführung autorisiert ist; statische Dokumentationsprüfungen ersetzen keine Laufzeitabnahme.

<a id="cross-image-results"></a>

Operationsergebnisse werden im erzeugenden Image durch `CreateTypedResult`/`OwnResult` ausgepackt, wodurch `FOwnedResult`, sein Kontext und die Nutzlast-Eigentümerschaft erhalten bleiben. `FOperation::Result<T>()` prüft den Typnamen, die Größe und die Ausrichtung des Erzeugers; es hängt nicht von imageübergreifender `std::any_cast`-RTTI-Adressidentität ab. Dies erfordert weiterhin passende C++-ABI-/Foundation-Builds und ist keine portable C-ABI. Bauen Sie nach Änderungen an Headern oder Ergebnisspeicher alle Konsumenten und Provider neu. Bewahren Sie die Callback-Extraktion per Swap, damit ein Endübergang jeden Callback genau einmal freigibt.

Atomare No-Replace-Ausgabe unter POSIX bevorzugt `renameat2(RENAME_NOREPLACE)`, sofern verfügbar, und fällt nur bei nicht unterstützten Syscall-/Dateisystemfällen auf Hardlinks zurück; bewahren Sie explizite Fehler und temporäre Bereinigung.

<a id="provider-facade-ownership"></a>

Das Wrapping von Provider-Fassaden erhält den besitzenden opaken Kontext und bewahrt den Lebensdaueranker seines Ersteller-Images. Das HTTP-Frontend liefert die typisierte Exchange-Factory, sodass `shared_from_this()` und die HTTP-Upgrade-Eigentümerschaft denselben Kontrollblock nutzen. Ein vom Provider allokierter Kontrollblock, der lediglich ein Kontext-Member speichert, reicht für sicheres Entladen nicht aus. Zurückgegebene Objekte und beibehaltene Ergebnisse müssen die gemeinsamen Factories und Eigentümerschafts-Helfer verwenden. Der Backend-Katalog cacht Factories schwach, sodass die Umgebungseigentümerschaft keinen Referenzzyklus bildet; halten Sie diesen Katalog nicht in Provider-Registrierungen fest.

## Lokalisierungs-Staging

Der Quell-Helfer `Resources/Tools/CMake/VeroScriptLocalization.cmake` wählt `network`, `http`, `websocket`, `network-all` sowie das unabhängige Profil `json` aus. Die Profile HTTP und WebSocket schließen Network ein; `network-all` kombiniert Network, HTTP und WebSocket. Das P2P-SDK und -Paket liefern ihre eigenen Lokalisierungsressourcen aus. Dies sind Build-/Deployment-Eingaben, keine Laufzeit-SDK-API. Das Staging ersetzt das Zielprofil und entfernt veraltete Einträge; wählen Sie vor dem Staging die vollständige Menge an Ressourcenwurzeln statt Profile nacheinander zu überlagern. Das Einbinden von Ressourcen durch Konsumenten ist in der Benutzer-Diagnosereferenz dokumentiert.

[P2P](../../../../../VeroScriptP2P/Resources/Docs/Developer/de-DE/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/de-DE/index.md)

<!-- docs-navigation -->

---

[Benutzer](../../User/de-DE/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
