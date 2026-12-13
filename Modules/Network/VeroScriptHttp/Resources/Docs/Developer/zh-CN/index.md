# HTTP: 源码职责

Http 维护请求／响应、客户端／服务端门面契约、协议绑定和本模块包配置。`Internal/` 钩子连接 Curl 客户端与 Boost 服务端；公共传输契约归 Network。

公共上下文／操作所有权、目录组合、SDK 边界与构建选项统一维护在[Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/zh-CN/index.md)。

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [用户](../../User/zh-CN/index.md)

<!-- docs-navigation -->

---

[User](../../User/zh-CN/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
