# 18：選擇和使用 C++ 工具鏈模組

本教學完成一個原生整合流程：依照任務選擇嵌入、繫結產生、C++ 到 VeroScript 的轉換或 AOT，並執行最小的正確流程。

前提：相符的 `veroscript`、Cpp BindGen 和 Transpiler 工具可從執行檔搜尋路徑呼叫，且工作目錄可寫。下文路徑表示你提供的輸入：準備含支援宣告的 `Include/Types.hpp`、`Include/Api.hpp`，原始碼定義 `Source/Types.cpp`、`Source/Game.cpp` 及有效的 `script.vs`，或將所有路徑替換為既有檔案。命令從該工作目錄執行。預期取得合併的 `bindings.json`、API 參考及清單，帶原始碼對映的 VeroScript 模組，以及 AOT 步驟的 `generated.cpp`；產生這些檔案不會註冊執行階段宿主回呼。

## 第一步：選擇邊界

先閱讀 [C++ SDK 文件](../../../../../Extensions/Language/Cpp/Resources/Docs/User/zh-TW/index.md)：長期工作階段和腳本呼叫使用 `VeroScriptCpp`；從 C++ 宣告產生繫結目錄使用 `VeroScriptCppBindGen`；將支援的 C++ 原始碼轉換為 VeroScript 模組使用 `VeroScriptCppTranspiler`；將 VeroScript 轉為原生建置所需的 C++17 原始碼使用 `VeroScriptCppAot` 或 `veroscript aot`。

BindGen 描述宿主 API，Transpiler 轉換原始碼行為，AOT 將 VeroScript 轉換為 C++；三者方向不同，不能互相取代。

## 第二步：產生並校驗繫結目錄

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

開啟繫結目錄和一份 API 參考。準備呼叫目錄中某個函式的 `script.vs`，再驗證目錄並靜態檢查指令碼。主機實際執行指令碼前，需要註冊對應的原生回呼。

```powershell
veroscript bindings validate build/bindings.json
veroscript --check --binding-catalog build/bindings.json script.vs
```

遇到不支援的宣告時，應撰寫明確的宿主包裝，而不是修改目錄來掩蓋指標或所有權問題。

## 第三步　轉換 C++ 原始碼

```powershell
VeroScriptCppTranspiler Source/Types.cpp `
  -o build/Types.vs `
  --source-map build/Types.vs.map.json
```

多個輸入應使用專案模式，在產生輸出前合併宣告：

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp --output-dir build/generated --manifest build/generated/transpile.manifest.json
```

將資訊清單和原始碼對映與產生的模組一併保存。整合前，先用 `veroscript --check` 檢查要使用的 `.vs` 檔案。

## 第四步　以 AOT 產生 C++ 原始碼

將可獨立執行的 [hello.vs](../../../../../VeroScript/Resources/Scripts/examples/hello.vs) 複製到工作目錄，命名為 `aot_input.vs`。

```powershell
veroscript aot aot_input.vs -o build/generated.cpp
```

AOT 輸出為 C++17 原始碼。請在目標專案中確認執行階段連結、回呼生命週期和主機狀態同步。

需要確定性的多檔案 C++ 產物時，使用 `FCppAotSourceBundle` API，並將入口原始碼、產生片段及清單一起保存。這些檔案是目標 C++ 專案的建置輸入，不是已建置的可執行檔。

產生的頂層全域變數和類別靜態欄位仍按原生工作執行緒隔離。AOT 會在 `main` 之前按宣告順序
初始化每個工作執行緒的全域存取器。不要把全域變數當作隱式的跨執行緒分享機制；需要分享時，
應使用通道或同步的宿主狀態。

當成員 Lambda 使用接收者時，AOT 會保留原始型別的語意：類別接收者仍然是存活的
保留物件，結構接收者則是值快照。巢狀 Lambda 會保留已經擷取的接收者，沒有擷取
的 Lambda 不能使用 `this`。C++ AOT 也會拒絕在解構函式本體中擷取類別接收者，
因為此時接收者已經進入解構流程。

## 練習

1. 將一個目錄項目與對應的 C++ 註冊程式碼對照。
2. 用專案模式轉換兩個 C++ 輸入並查看 manifest。
3. 為使用 channel 的腳本產生 AOT，並寫下需要同步的宿主狀態。

<!-- docs-navigation -->

---

[教學](../index.md)

語言: [en-US](../../en-US/cpp/01-cpp-toolchain.md) · [de-DE](../../de-DE/cpp/01-cpp-toolchain.md) · [es-ES](../../es-ES/cpp/01-cpp-toolchain.md) · [fr-FR](../../fr-FR/cpp/01-cpp-toolchain.md) · [it-IT](../../it-IT/cpp/01-cpp-toolchain.md) · [ja-JP](../../ja-JP/cpp/01-cpp-toolchain.md) · [ko-KR](../../ko-KR/cpp/01-cpp-toolchain.md) · [pt-BR](../../pt-BR/cpp/01-cpp-toolchain.md) · [ru-RU](../../ru-RU/cpp/01-cpp-toolchain.md) · [zh-CN](../../zh-CN/cpp/01-cpp-toolchain.md) · [zh-TW](01-cpp-toolchain.md)
