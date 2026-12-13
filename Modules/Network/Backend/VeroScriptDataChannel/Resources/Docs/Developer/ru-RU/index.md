# Сопровождение бэкенда DataChannel

`VeroScriptDataChannel` отвечает за транспорт WebRTC и регистрацию провайдера `datachannel` для [контракта P2P](../../../../../../VeroScriptP2P/Resources/Docs/Developer/ru-RU/index.md). Храните время жизни провайдера отдельно от времени жизни узла (peer) и канала. При изменении обратных вызовов или логики завершения сохраняйте ограничения на число активных каналов, сигналов и очередей приёма. Провайдер считывает настройки ICE из параметров каждого узла.

Включите `VEROSCRIPT_BUILD_DATACHANNEL` для сборки нативной разделяемой библиотеки. Это также собирает модули P2P и Network. В сборке используется зафиксированное дерево libdatachannel и OpenSSL 3.0 или выше, при этом поддержка медиа и WebSocket в libdatachannel отключена. Сохраняйте зафиксированный перечень исходников, патчи и лицензии зависимостей вместе с пакетом провайдера. При сборке привязок скриптов запрашивайте компонент CMake `Bindings` для соответствующей сборки Core.

Тесты `VeroScriptP2PDirectTests` и `VeroScriptP2PTurnTests` покрывают локальную петлю (loopback) и локальный ретранслятор. Сохраняйте проверки SDK и потребителей установленного пакета в релизной верификации, чтобы проверять реальный загрузчик и структуру зависимостей.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
