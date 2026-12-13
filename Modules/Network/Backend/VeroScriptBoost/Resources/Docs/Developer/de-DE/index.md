# VeroScriptBoost

Boost verwaltet Asio/Beast, die OpenSSL-Integration und `Private/Runtime` (`VeroScriptBoostRuntime`). Halten Sie diese konkreten Implementierungen und Drittanbieter-Quellverzeichnisse in diesem Modul; das Frontend-SDK bleibt von diesen Typen unabhängig.

Gemeinsame Kontext-/Operations-Eigentümerschaft, Registry-Zusammensetzung, SDK-Grenzen und Build-Optionen werden in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/de-DE/index.md) gepflegt.

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Benutzer](../../User/de-DE/index.md)

<a id="provider-registration"></a>

Der Provider `boost` registriert `network` (`veroscript.network`) sowie `http-server` (`veroscript.http.server`) und `websocket-client` / `websocket-server` (`veroscript.websocket`), sofern diese Protokoll-Targets aktiviert sind. Diese Verträge verwenden die Version `0.1.1`. Factory-Payloads sind jeweils `Network::Backend::IService*`, `Http::Backend::IServerService*` und `WebSocket::Backend::IService*`. Factories sind zustandslos, die Registrierung startet keine E/A, und unbekannte Konfigurationen werden abgelehnt. Die dynamische Erkennung verwendet `veroscript_extension_query`; die statische Registrierung verwendet `veroscript_boost_query` / `Boost::QueryModule`. Nur Boost besitzt `VeroScriptBoostRuntime`; Frontends und Curl dürfen keine zweite Kopie installieren. Prüfen Sie Metadaten aktivierter/deaktivierter Protokolle, Leases und verlagerte Konsumenten gegen passende Foundation-/Core-Identitäten.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
