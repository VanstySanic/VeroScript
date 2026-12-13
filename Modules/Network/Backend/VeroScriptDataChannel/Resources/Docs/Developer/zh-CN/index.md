# DataChannel 后端维护

`VeroScriptDataChannel` 负责 WebRTC 传输，以及实现 [P2P 契约](../../../../../../VeroScriptP2P/Resources/Docs/Developer/zh-CN/index.md)的 `datachannel` 提供者注册。提供者生命周期与对等端和通道分别管理。修改回调或关闭流程时保留活动通道、信令和接收队列的边界。提供者从每个对等端的选项读取 ICE 设置。

启用 `VEROSCRIPT_BUILD_DATACHANNEL` 构建原生共享库，同时构建 P2P 和 Network。构建使用固定修订的 libdatachannel 与 OpenSSL 3.0 或更高版本。libdatachannel 的媒体与 WebSocket 功能关闭。提供者包应保留源码清单、补丁和依赖许可证。组装脚本绑定时使用与 Core 构建匹配的 CMake `Bindings` 组件。

`VeroScriptP2PDirectTests` 与 `VeroScriptP2PTurnTests` 覆盖回环和本地中继。发行复核应保留 SDK 和已安装包的消费检查，以覆盖实际加载器和依赖布局。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
