# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [JSON 參考](Reference/README.md)
- [C++ 型別對映](Reference/native-mapping.md)
- [腳本物件對映](Reference/script-mapping.md)
- [封閉多型對映](Reference/polymorphic-mapping.md)
- [Schema 註解報告](Reference/schema-annotations.md)
- [Schema 格式與方言](Reference/schema-formats.md)
- [診斷與本地化](Reference/diagnostics.md)

## 串流 Reader 契約與可選 Schema 建置選項（0.6.1）

- **串流 `JsonReader` 嚴格驗證（`JSON-01`）**：公開串流 `FReader` 與腳本串流介面支援 `Reject` 與 `ReportAll` 重複鍵策略，並在首個事件前明確拒絕 DOM 專屬的 `KeepFirst`/`KeepLast`（DOM 解析保留 `Reject`/`KeepFirst`/`KeepLast`）。`TokenBytes` 預算驗證同時涵蓋數字首位元組（`TokenBytes = 0` 拒絕數字 `"0"`）。
- **可選 Schema 驗證建置（`JSON-02`）**：新增 `VEROSCRIPT_JSON_BUILD_SCHEMA` 建置選項，預設 `ON`（正式 `vs-json` 套件與 SDK 繼續包含完整 Schema 驗證）。嵌入式原始碼建置可明確設為 `OFF`，移除 `compile_schema` 等驗證 API 及僅用於驗證的相依項目，同時保留 JSON 值/解析/序列化/串流、Pointer/Patch、C++ 與腳本對應以及 Schema 文件產生（`TryMappingSchema` 與 `converter<T>::schema()`）。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
