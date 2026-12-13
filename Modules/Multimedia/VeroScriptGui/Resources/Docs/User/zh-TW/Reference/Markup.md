# VSWML 與 VSWCSS

> 本頁介紹 `FMarkupProgram` 原生載入 API。一般 VS 匯入、註解 Schema、Builder、自訂屬性／事件及型別化工廠請見[框架指南](Framework.md)。下文原生介接器的限制僅適用於該載入 API。

使用 `VeroScriptGuiMarkup.h` 中的公開 API，將標記載入為帶型別化屬性及路由事件的 `FWidget` 樹，再交給既有的 `FContext`。支援文字、字型、圖片、自訂繪製和基本控制項。原生載入器預設只登記 `Widget`；使用帶 Schema 的 VS 編譯路徑可取得內建控制項及其型別化屬性／事件，也可明確提供原生型別工廠。標記格式不要求特定的配置或圖形後端。

## 載入與相依

```cpp
#include "VeroScriptGuiMarkup.h"
#include <utility>

bool LoadMarkupUi(const std::string& Entry,
				  std::shared_ptr<VeroScript::Gui::FWidget>& OutRoot,
				  std::string& Error)
{
	using namespace VeroScript;
	Gui::FMarkupSource Source;
	Gui::FMarkupDiagnostic Diagnostic;
	if (!Gui::ReadMarkupFile({}, Entry, Source, Error))
	{
		return false;
	}
	Gui::FMarkupCompileOptions Options;
	Options.Read = Gui::ReadMarkupFile;
	auto Program = Gui::FMarkupProgram::Compile(Source, Options, Diagnostic);
	if (!Program)
	{
		Error = Diagnostic.Format();
		return false;
	}
	auto Root = Program->Create({}, Diagnostic);
	if (!Root)
	{
		Error = Diagnostic.Format();
		return false;
	}
	OutRoot = std::move(Root);
	Error.clear();
	return true;
}
```

用 `SetRoot` 將回傳的根節點掛接到既有 `FContext`，並在 `Update` 成功後繪製。載入函式本身不建立視窗、裝置或後端。

入口路徑由宿主提供；內部 `src` 相對參照以宣告檔案為基準，不受工作目錄影響；自訂 `FMarkupReader` 可改用不透明的模組／資源識別。`GetDependencies` 公開前端直接讀取來源的不可變快照，遞移 VS 匯入仍由 Core 管理。編譯不需視窗或 GPU；每次 `Create` 產生獨立的控制項與指令碼狀態，執行個體可在已編譯程式釋放後繼續存活。透過 `FMarkupProgram::Create` 重新載入與編譯須明確執行，不提供自動熱更新或狀態移轉；如需在不重編指令碼的情況下對外部 `.vswcss` 執行熱更新，請使用 `FContext::SwitchResourceSnapshotAtomic`。

以字串傳遞的檔案系統路徑為 UTF-8；當 MSVC 原始碼或產生巨集包含非 ASCII 路徑時，請以 `/utf-8` 編譯這些原始碼。

## 標記與元件

- UTF-8、單根、區分大小寫的 XML 風格語法，支援引號屬性、註解、CDATA、五種 XML 命名實體及數字實體。`bind:` 和 `on:` 內建，請勿宣告 `xmlns`。
- 任意已登記控制項皆可作為一般執行個體根。所有控制項皆可有複數子節點，成對與自閉合標籤等價。
- 根指令：可含多個 `import`／`style` 與至多一個 `script`。`.vswml` 匯入必須包含元件，`.vs` 匯入包含指令碼。`style` 接受 `src` 或內嵌內容。巢狀於控制項內的指令會被拒絕。
- 屬性原名與 Mark 都可用，例如 `Width`／`width`、`HitTest`／`hit-test`；同一屬性不可重複指定。ML 保留小寫 `id` 與 `class`，其值區分大小寫。
- 一般屬性為固定字面值。`bind:gap="ReadGap"` 或 `bind:gap="{ Count + 1 }"` 安裝 getter；`on:pointer-down="Increment"` 或 `on:pointer-down="{ Count = Count + 1; }"` 安裝處理器。大括號內為一般 VS 運算式／陳述式。

```xml
<Widget id="root">
    <import src="card.vswml" />
    <style src="page.vswcss" />
    <preview-card id="first"><Widget Height="20px" /></preview-card>
    <PreviewCard id="second" />
</Widget>
```

```xml
<!-- card.vswml -->
<component type="Demo::PreviewCard" mark="preview-card" base="Widget">
	<template><Widget id="content" Height="40px" /></template>
	<style>:root { padding: 8px; } #content { background-color: #4080c0; }</style>
</component>
```

`type` 為完整限定 VS 型別名，其短名與選用 `mark` 都可作標籤。元件恰好有一個 `template`。`base` 可指向已匯入的 ML 元件或已登記的原生工廠；範本與樣式自基底向衍生展開，禁止遞迴範本／繼承。這是前端範本繼承，並非任意 VS／ML 類別間完整的匯出／繼承協定。

元件範本有私有的 ID、樣式與指令碼作用域；頁面僅可見元件根節點，不可見其內部。`FMarkupProgram::Find(componentRoot, "content")` 查詢元件作用域。使用處追加的子節點保留其宣告作用域。原生工廠既有的內部子樹同樣私有；建立後的任意原生 `AddChild` 不會自動加入 ML 作用域。重複 ID（包含原子 ID 變更）皆會失敗。

## 樣式與屬性

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

選擇器：原名／Mark、`*`、`.class`、`#id`、複合、後代、`>`、逗號列表；狀態：`:root`、`:hover`、`:active`、`:focus`、`:focus-within`、`:disabled`、`:checked`、`:read-only`。狀態於輸入派發後的 `Update` 更新。宿主須轉送規範化的 Platform 取消、焦點／生命週期與重設事件；輸入重設會清除 GUI 狀態。

優先序：預設 → 主題 → 範本樣式 → 使用處樣式 → 區域字面值／getter。同作用域內依 ID、class／狀態、型別特異度排序，其次依來源順序。作用域優先序先於跨作用域特異度。`FMarkupProgram::SetTheme` 設定／移除執行個體執行階段的主題；`SetClasses`／`SetId` 影響下次更新。CSS 僅接受允許樣式設定的屬性。基底屬性提供 getter 繫結；編譯器依據 `GuiProperty` 結構描述區分具體控制項的一般值與可繫結 `Attribute` 屬性。

| 屬性原名 | CSS Mark | 允許 CSS |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | 是 |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | 是 |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | 否，僅 ML／區域設定 |

長度接受數字、`px`／`dp`、百分比與 `auto`，依屬性驗證為準。Padding 接受一至四個非負像素長度。Background 接受十六進位 RGB／RGBA、`rgb`／`rgba` 與基本命名色，將 sRGB 轉為原生線性 RGBA。剖析不改變行程 locale。自訂屬性繼承父節點已計算值，支援具巢狀回退的 `var(--name, fallback)`；缺失變數、循環與無效結果型別會回報來源位置。變數繼承限於同一 ML 執行階段；字型與文字依下文規則繼承，其他一般屬性不採用 HTML 繼承規則。

不支援的選擇器、任意 RCSS、`!important`、`@` 規則及 `@keyframes` 關鍵影格 CSS 動畫會產生診斷（0.6.1 已支援宣告式 VSWCSS `transition`）。未知控制項／屬性／事件與原始文字節點皆為錯誤。`Set` 取代區域 getter；`Clear` 移除區域來源並顯示目前樣式／預設，不還原舊 getter。getter 錯誤會使更新失敗。

## 選用的 VS 指令碼

以 `-DVEROSCRIPT_GUI_SCRIPTING=ON` 建置並連結 `VeroScript::GuiScript`。它沿用宿主的 `VeroScriptCpp` 目標，或透過 `CMAKE_PREFIX_PATH` 尋找相符的 C++ Runtime SDK。靜態標記／樣式不需 Core 相依。如一般 VS 嵌入一樣設定 `FMarkupScriptOptions.Engine`，再將 `MakeMarkupScriptFactory(options)` 傳入 `Program->Create`。

```xml
<Widget>
    <script><![CDATA[
    public:
        int64 Count = 0;
        @GuiMethod(Mark = "increment")
        void Increment()
        {
            Count = Count + 1;
        }
    ]]></script>
    <Widget id="bar" Height="32px"
            bind:width="{ VS::Gui::Length::Percent(20 + cast&lt;double&gt;(Count % 8) * 10) }"
            on:pointer-down="increment" />
</Widget>
```

內嵌指令碼包含類別成員。頁面取得獨立狀態物件；元件狀態繼承 `VS::Gui::Widget` 並參照既有原生元件根節點。完整樹建立後建構指令碼狀態，再安裝 getter／事件。建構函式可查詢已初始化的 `elements`，但掛載與配置尚未完成。繫結依 Gui 一般快取／相依／唯讀規則於每次 `Update` 更新。

一般頁面亦可改用 `<script src="logic.vs" type="App::Logic" />`。產生的 `context` 為該類別執行個體，未限定公開成員解析至此，區域變數正常遮蔽且保留 VS 存取規則。無狀態運算式不需 script 區塊。宿主可於 `Create` 第三引數傳入 `IMarkupScriptContext` 取代 script 區塊；兩者不能並存。元件使用自身上下文。

內建名稱為 `self`、`context`、`elements`；事件處理器另接收 `sender`、`event`、`arg0`／`arg1`。內嵌 `context` 為目前狀態；元件 `this` 公開基底 `GetX`／`SetX`／`ClearX` 方法。`elements.Find(id)` 可回傳 null，`Require(id)` 缺失時失敗；檢視以弱參照持有控制項。命名 getter／處理器需 `@GuiMethod`，原名與選用 Mark 皆可用。GUI 註解名與選項名忽略 ASCII 大小寫；Core 註解名預設區分大小寫，反射 `find_arguments(name)` 仍以儲存拼寫精確比對，Mark 值亦區分大小寫。路由處理器接受無參數、`Event`、`Widget` sender，或 sender 加 `Event`，回傳 `void`；自訂 `GuiEvent` 委派透過編譯路徑保留宣告的參數與回傳型別。

`Event` 公開 Target／CurrentTarget、X／Y／DeltaX／DeltaY／Pressure、Type／Key／ScanCode／Button／Modifiers／Buttons、PointerId／DeviceId／WindowId／TimestampNanoseconds、Text／SelectionStart／SelectionLength、Repeat／Synthetic，數值遵循 Platform 契約。`StopPropagation`、`StopImmediatePropagation` 與 `PreventDefault` 僅在同步派發期間有效；保留的事件僅存輸入快照與弱控制項參照。

一般標準函式庫運算式皆可用：匯入 `attribute.vs` 後 `{ Value.get() }` 讀取 `std::attribute<double>`，事件中可呼叫 `Value.set(...)` 於下次更新生效。本地化／格式化使用一般 VS 呼叫與宿主 Core 服務；不隱含將 ML 字串解讀為本地化鍵。

ML `import` 指令使用提供的 reader；`ReadMarkupFile` 僅解析檔案系統相對參照。欲於 ML 匯入標準函式庫，請提供可解析它的 reader，或在外部 VS 檔案內執行一般 Core import。

引擎設定保留一般嵌入生命週期約定。既有 `ModuleEnvironment` 目錄與 Gui 繫結合併而不原地修改已發布環境；衝突會報錯。編譯、建立、呼叫與銷毀皆於擁有者執行緒執行；若指令碼狀態最終於其他執行緒釋放，關閉宿主前請在建立執行緒呼叫 `CollectMarkupScripts`。

原生工廠必須在擁有者執行緒傳回新建控制項（含所有子節點）；已初始化或已歸屬 ML 的節點會被拒絕。繫結運算式／區塊保留 `self`、`context`、`elements`、`sender`、`event`、`arg0`、`arg1`，區域變數、lambda 參數、foreach／catch 變數與區域型別別名不可重新宣告。

## 支援範圍

GuiWidget／GuiProperty／GuiEvent 結構描述、Builder、烘焙產物、直接 ML 匯入與 CLI 預覽皆已提供。已提供基本、集合、導覽控制項及模態對話框；選用編輯器配套由獨立指南說明。啟用 GUI 的 CLI 登記 `gui-check`、`gui-compile` 與 `gui-preview`；命令與型別化工廠見[框架指南](Framework.md)。不支援的功能不會靜默降級為 HTML／RML。

可使用[計數器標記](../../../../Examples/Markup/counter.vswml)、[元件標記](../../../../Examples/Markup/card.vswml)與[共用樣式](../../../../Examples/Markup/layout.vswcss)作為輸入。這些範例隨 Resources 整合文件分發，不應假定功能 SDK 歸檔內含有範例目錄。

## 在 C++ 中驗證候選頁面或替換樣式表

<a id="native-gui-validation"></a>

請使用在 `VeroScriptGuiContext.h` 中宣告了 `ValidateCandidate` 與 `ReplaceStyleSheet` 的 GUI SDK。在 GUI 所屬執行緒閒置時，對目前的 `FContext` 呼叫 `ValidateCandidate`。在獨立內容中準備候選頁面，並呼叫該內容的 `Update` 檢查配置。回呼期間，目前掛載的樹及其訂閱維持唯讀。讀取掛載樹的屬性時，包括繼承屬性，會取得已提交的值。屬性沒有已提交的值時會傳回 `gui.binding_uninitialized`。回呼傳回假值即拒絕候選。驗證成功後，由宿主切換至候選內容。

若只要更新樣式，請沿用原本的來源識別碼，以 `FStyleSheet::Compile` 或 `CompileTyped` 編譯替換的樣式表。呼叫 `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` 時傳入樣式表所掛載的宣告範圍。對於標記範圍，可在其根控制項呼叫 `GetDeclarationScope()`。範圍與來源識別碼須唯一對應一份已掛載的樣式表。方法先檢查替換後的串接樣式，若驗證失敗則保留原表。成功後，在繪製前呼叫 `Update`。更新會沿用既有控制項，並按一般規則處理配置與焦點。

## 文字、字型、圖片與繪製

Text 是 UTF-8 字面文字，可使用字串 attribute 綁定；不解析為 RML，不支援 ML 正文或混合行內標記。字型、文字樣式、方向和語言預設繼承父級。Direction 指定段落基礎方向 auto/ltr/rtl；auto 使用首個強方向字元，沒有時使用 LTR。Language 只影響塑形。RmlUi 支援混合方向段落，仍保存邏輯 UTF-8 文字與碼點選區。ML 的 `Direction="auto" Language="ar"` 與 CSS 的 `direction: auto; language: ar;` 使用相同屬性；left/right 對齊仍表示實體方向。

請參閱[GUI 框架契約 — 文字、字型、圖片與繪製](Framework.md#image-resources)。

預設內容配置依序放置內建圖片、文字及子控制項；修改屬性或重建控制項樹皆保持此順序。

Image、BackgroundImage、MaskImage 的 Getter 對直接值及綁定值統一回傳已解析的資源識別／URL，轉交其他模組時不會改變資源來源。

請參閱[GUI 框架契約 — 文字、字型、圖片與繪製](Framework.md#compositor-properties)。

[Framework](Framework.md)

| 屬性 | CSS 名稱 | 可用於樣式 |
| --- | --- | --- |
| Text, Image | text, image | 否 |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | 是 |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | 是 |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | 是 |
| CornerRadius, ClipContent | border-radius, clip-content | 是 |
| BorderWidth, BorderColor | border-width, border-color | 是 |
| Cursor | cursor | 是 |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | 是 |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | 是 |

請參閱[GUI 框架契約 — 文字、字型、圖片與繪製](Framework.md#native-resource-services)。

Cursor：`VS::Gui::Cursor`；ML 使用 `Cursor="pointer"`，CSS 使用 `cursor: pointer`。此屬性可繼承並支援 Attribute 綁定。`Auto` 採用控制項預設行為，`None` 隱藏游標。指標服務與視窗邊界通知請參閱 [Framework](Framework.md)。

自訂屬性以 `--` 開頭，`var(--name, fallback)` 使用繼承值或可巢狀的後備值。以下 gap 為 8 pixels，移除 `--space` 後使用 4 pixels 的後備值：

```css
:root
{
	--space: 8px;
	gap: var(--space, 4px);
}
```

## 宣告式集合、轉場與外置 CSS 熱重載（0.6.1）

- **宣告式虛擬化集合**：`ListView`、`TableView` 與 `TreeView` 支援宣告式 ML 集合屬性 `bind:items`、`item-template`、`row-height` 與 `overscan`，以及多選屬性（`selection-mode`、`selected-keys`、`on:selected-keys-changed`）。
- **焦點、標籤與模態屬性**：控制項支援 `label-for`、局部 `tab-index`，以及模態 `initial-focus`、`default-action`、`cancel-action`。`Grid` 在 ML 與 VSWCSS 中支援 `column-tracks`、`row-tracks` 與 `breakpoints`。
- **宣告式 VSWCSS 轉場與外置 CSS 熱重載**：VSWCSS 支援針對可動畫呈現屬性（含 2D `transform`）的 `transition`（`FStyleTransition`）。由 `<style src="..." />` 引用的獨立外置 `.vswcss` 可透過 `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` 在單一或多個 Context 上原子熱重載，無須重新編譯腳本。

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](Markup.md)
