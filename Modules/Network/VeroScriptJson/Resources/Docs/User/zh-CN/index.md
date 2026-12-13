# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [JSON 参考](Reference/README.md)
- [C++ 类型映射](Reference/native-mapping.md)
- [脚本对象映射](Reference/script-mapping.md)
- [封闭多态映射](Reference/polymorphic-mapping.md)
- [Schema 注解报告](Reference/schema-annotations.md)
- [Schema 格式与方言](Reference/schema-formats.md)
- [诊断与本地化](Reference/diagnostics.md)

## 流式 Reader 契约与可选 Schema 构建选项（0.6.1）

- **流式 `JsonReader` 严格校验（`JSON-01`）**：公开流式 `FReader` 与脚本流接口支持 `Reject` 与 `ReportAll` 重复键策略，并在首个事件前显式拒绝 DOM 专属的 `KeepFirst`/`KeepLast`（DOM 解析保留 `Reject`/`KeepFirst`/`KeepLast`）。`TokenBytes` 预算校验同时覆盖数字首字节（`TokenBytes = 0` 拒绝数字 `"0"`）。
- **可选 Schema 校验构建（`JSON-02`）**：新增 `VEROSCRIPT_JSON_BUILD_SCHEMA` 构建选项，默认 `ON`（正式 `vs-json` 包与 SDK 继续包含完整 Schema 校验）。嵌入式源码构建可显式设为 `OFF`，移除 `compile_schema` 等校验 API 及仅用于校验的依赖，同时保留 JSON 值/解析/序列化/流、Pointer/Patch、C++ 与脚本映射以及 Schema 文档生成（`TryMappingSchema` 与 `converter<T>::schema()`）。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
