# VeroScriptCurl

Curl verwaltet den konkreten HTTP-Client in `Private/HttpClient.cpp`, die curl-Abhängigkeitskonfiguration und die Originalhinweise von curl. Sein Provider implementiert den Http-Vertrag; er besitzt weder Boost-Transport- noch WebSocket-Dienste.

Gemeinsame Kontext-/Operations-Eigentümerschaft, Registry-Zusammensetzung, SDK-Grenzen und Build-Optionen werden in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/de-DE/index.md) gepflegt.

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Benutzer](../../User/de-DE/index.md)

<a id="provider-registration"></a>

Der Provider `curl` registriert `http-client` / `veroscript.http.client` / `0.1.1` mit einem `Http::Backend::IClientService*`-Factory-Payload. Factories sind zustandslos; die Registrierung startet keine E/A und lehnt unbekannte Konfigurationen ab. Die dynamische Erkennung verwendet `veroscript_extension_query`; die statische Registrierung verwendet `veroscript_curl_query` / `Curl::QueryModule`. Curl nutzt opake, nicht-besitzende Socket-Readiness-/Timer-Hooks und hat keine Boost-Header- oder Bibliotheksabhängigkeit. Sein HTTPS-Backend folgt der eigenen TLS-Konfiguration von curl. Halten Sie gebündelte curl-Patches, das statische Abhängigkeits-Deployment und Anforderungen an Unix-Systembibliotheken in diesem Modul; prüfen Sie fehlende/inkompatible Dienste, Leases und verlagerte SDK-/Paketkonsumenten gegen den tatsächlichen Build.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
