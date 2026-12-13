# Android — 實驗性行動嵌入

實驗性 AAR 面向 `arm64-v8a`、`x86_64`、API 26+，使用 VM 與 NDK `c++_shared`。向應用程式新增 AAR 並保持原生相依項相容。包含 `assets/veroscript/stdlib`、C ABI Prefab 標頭和授權；應用腳本放在 `src/main/assets/scripts`。`scripts/helper.vs` 對應 `/veroscript/scripts/helper.vs`。在工作執行緒建立／執行／關閉，保留 engine 參考供 `requestCancel()` 使用。透過 `executeAsset` 讀取入口，或呼叫 `execute(source, absoluteLabel)`。每次執行使用新狀態，不支援並行執行。`close()` 等待並可重複呼叫，但不能在自身回呼中同步關閉。UTF-8 位元組陣列保留 NUL 和補充字元，須檢查 `outputTruncated`。

<a id="script-asset-labels"></a>

SDK 標準函式庫專用的虛擬標籤位於 `/veroscript/stdlib/` 下。請選擇獨立的應用程式資源根目錄，例如 `scripts`。`assets/veroscript/scripts/helper.vs` 映射為 `/veroscript/scripts/helper.vs`。如果不同資源路徑映射到同一標籤，或應用程式資源使用保留標籤，建構引擎時會擲出 `IOException`，並指出衝突標籤和資源路徑。應用程式根目錄與 SDK 資源樹重疊時，SDK 資源只會讀取一次。

匯入 SDK 的 [VeroScriptEngine](https://github.com/VanstySanic/VeroScript/blob/main/Extensions/Platform/Mobile/VeroScriptAndroid/src/main/java/com/vanstysanic/veroscript/android/VeroScriptEngine.java) 型別。以下方法本體片段應在工作執行緒中執行，並假定已有 Android `context`。

```java
try (VeroScriptEngine engine = new VeroScriptEngine(context.getAssets(), "scripts"))
{
	VeroScriptEngine.Result result = engine.executeAsset("scripts/main.vs");
	// Inspect result.success, output, diagnostics and outputTruncated.
}
```

[實驗性行動嵌入](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/zh-TW/index.md)

## 行動本地化的明確設定

[行動本地化的明確設定](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/zh-TW/index.md)

## 受管理位元組儲存限額

Android 透過完整 `VeroScriptEngine` 建構函式的最後兩個引數 `maxBufferBytes` / `maxRetainedBytes` 設定。Java `long` 攜帶 uint64 位元模式，一般預算使用正的位元組數。 預設 16 MiB / 32 MiB，0 表示無限。

## 受控原生執行與靜態 AOT

請參閱[實驗性行動嵌入 — 受控原生執行與靜態 AOT](../../../../../VeroScriptMobile/Resources/Docs/User/zh-TW/index.md#mobile-jit-selection)。

<a id="android-native-selection"></a>

Android 接受 `ExecutionBackend`、`jitBackendPath`、應用程式建立的 `AotPrograms` 目錄和 `aotProgramId`；產生應用程式使用 `executePackage`，原生引導使用 `VeroScriptAndroid.h`。目錄保留程式，產生入口程式碼須保持靜態連結，ID 不能攜帶函式位址。

## 可選 P2P、DataChannel 與行動端 GUI SDK

- **P2P 與 DataChannel（`MOBILE-01`）**：可選 Android P2P/DataChannel 行動 SDK 提供與基礎 Android SDK 及 Bytecode VM 相符的 2-ABI（`arm64-v8a` / `x86_64`）16 KiB 頁對齊原生切片。
- **行動端 GUI / RmlUi / SDL3 應用程式（`MOBILE-03`）**：Android GUI 應用程式將 RmlUi/SDL3 行動原生切片與 Android `SDLActivity` Java 宿主原始碼（`org.libsdl.app`）組合封裝為 16 KiB 頁對齊 APK。交叉建置、模擬器執行與真機執行證據分開登記（`MOBILE-02`）。

<!-- docs-navigation -->

---

[使用者文件](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
