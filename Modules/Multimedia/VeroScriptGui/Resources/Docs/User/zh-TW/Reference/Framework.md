# GUI 框架契約

## 範圍

原生 API 使用 VeroScript::Gui，指令碼使用 VS::Gui。框架提供元件樹、宣告私有 id 範圍、生命週期、型別化屬性、Attribute、事件、Context/Application、主題、展示動畫與 i18n 畫面更新快照。已提供基礎、集合和導覽控制項，以及模態對話框。選用編輯器配套由獨立指南說明。

本參考依目前的 Gui 原始碼編寫。使用已安裝的 SDK 時，請選擇符合該 SDK 的 GUI 服務契約與建置身分的提供者。

## 指令碼編譯與控制項

編譯前註冊 GUI 原生繫結並呼叫 `ConfigureGuiScriptEngine`；框架函式庫由設定隱含匯入。原生 API 使用 `VeroScript::Gui`，指令碼使用 `VS::Gui`。

支援 GUI 的 CLI 會在一般編譯或 `--check` 需要 GUI 功能時自動設定指令碼框架相依項，現有 GUI 程式不需新增開關。明確的 `gui-*` 工作和原生 `ConfigureGuiScriptEngine` 仍隱含匯入框架。

一般變數、欄位或參數僅命名為 `Gui` 不會匯入框架。命名空間參照、GUI 註解，以及巨集和無法檢查的匯入仍依既有規則處理。

```cpp
@GuiWidget(Mark="frame")
export class Frame : public VS::Gui::Widget
{
public:
	Frame()
	{
		part = VS::Gui::Widget::Create();
		AddInternalChild(part);
	}
	@GuiMethod(Mark="advance")
	void Advance()
	{
		SetAmount(GetAmount() + 1);
	}
private:
	void OnAmountChanged()
	{
		part.SetGap(GetAmount());
	}

	@GuiProperty(Style, Mark="amount")
	std::attribute<double> Amount = std::attribute<double>(2);
	VS::Gui::Widget part;
};

void main()
{
	Frame frame = Frame::Create().Amount(4)[{
		VS::Gui::Widget::Create().Id("content")
	}];
}
```

GUI 為註記名稱註冊 ASCII 不區分大小寫的規則，其編譯處理器識別參數名稱時也忽略 ASCII 大小寫。Core 預設仍區分註記名稱大小寫。反射的 `find_arguments(name)` 始終按儲存的參數拼寫精確查詢，GUI 註記也不例外。Mark／Id 的值、ML 標籤／屬性及 CSS 識別字仍區分大小寫；宣告原名與選用 Mark 都可使用。ML 的 `id` 與 `class` 保持小寫。

Builder 保存獨立設定並快照複製子陣列；隱含轉換時建立新控制項、套用範本、套用呼叫端設定，再進行首次同步。建構函式可建立內部子節點，Getter 求值與變更掛鉤延後至設定完成。外部內容只替換外部子節點。

每個宣告控制項型別有獨立的內部名稱作用域；`elements.Find`／`Require` 在該作用域查詢，不穿透巢狀元件。一般頁面擁有獨立的內部指令碼狀態，回傳標籤實際指定的根型別。`elements.Find("part")` 找不到元件時回傳 `nullptr`；`elements.Require("part")` 則斷言查詢成功。

`AddInternalChildren(values)` 依輸入順序批次追加元件的內部子元件，適合一次建立多個內部元件時使用。`AddInternalChild` 追加一個，`PrependInternalChild` 將一個元件放到其他內部子元件之前。`SetChildren` 替換外部內容時保留內部子元件。請在屬性 getter 之外變更樹狀結構。

## 編譯式 ML 與 CSS

`page.vswml` 可匯入上方的 `Frame` 型別：

```xml
<Widget Layout="Vertical">
    <import src="frame.vs" />
    <style src="page.vswcss" />
    <script><![CDATA[
    public:
        double Counter = 3;
        @GuiMethod(Mark="read-amount")
        double ReadAmount() const { return Counter; }
        @GuiMethod void Increment() { Counter++; }
    ]]></script>
    <frame id="card" class="card"
           bind:amount="read-amount"
           on:pointer-down="Increment">
        <Widget id="extra" Height="20px" />
    </frame>
</Widget>
```

`page.vswcss`：

```css
:root { padding: 12px; gap: 8px; }
.card { amount: 5; }
.card:hover { background-color: #335577; }
```

繫結優先於樣式中的 `amount` 值；標籤內的子元素仍是一般外部內容。事件修改頁面狀態，後續 GUI 更新重新求值。`bind:` 與 `on:` 為內建前綴，不需宣告 `xmlns`。一般屬性只接收固定字面值；`Attribute` 屬性另支援命名 Getter 或 `{ 運算式 }`。

命名處理方法使用 `GuiMethod`，自訂委派事件使用 `GuiEvent`。原生路由處理方法接受無參數、`Event`、相容的 sender，或 sender 加 `Event`；自訂事件維持宣告的回傳與參數型別。內嵌事件區塊使用 `{ 陳述式 }`，未知屬性及未支援的 CSS 會產生診斷。

## 屬性、更新與生命週期

屬性來源為型別預設、樣式、區域值／繫結，以及獨立的動畫展示層。`SetX` 替換區域繫結；`ClearX` 移除區域設定並回退至目前樣式／預設。無值的 optional Getter 回退至下層，例外使更新失敗。

Getter 在安全同步輪次按修訂快取；輪次外讀取繫結的已提交值。遞迴讀取同一屬性或在 Getter 中修改 GUI 會失敗。自訂變更掛鉤於成功完成後才提交快取。

初始化依子到父執行且每個實例成功一次；掛載依父到子，卸載依子到父。掛載掛鉤的狀態修改在配置前同步，配置掛鉤的修改於下次 `Update` 同步。配置通知失敗時，失敗及尚未執行的通知會於後續更新重試；配置未變時不重複已成功的通知。配置回呼可讀取完整的目前幾何，輸入及繪製則需要更新成功。

`Context.Update` 接收單調遞增的累計秒數。`Post` 具執行緒安全性，已接收回呼與清理在擁有者執行緒以穩定批次執行；回呼中新投遞的工作留待後續更新。求值／生命週期中的結構變更須透過 `Post`。

關閉開始後即使後端清理需重試亦拒絕新操作。最終參照在其他執行緒釋放時延遲回收，應在宿主結束前於建立執行緒呼叫 `Context`／`Application`／介接器的回收入口。

`Application` 將提供者的清理例外轉換為錯誤，並保留未完成釋放的資源與事件泵使用權。顯式 `Close` 失敗後可重試；最終參照釋放時的清理失敗，透過所屬執行緒的 `CollectRetired` 重試。

## 主題、動畫與本地化

`Context.SetTheme` 接受型別化 CSS，`ClearTheme` 移除之。主題在每個宣告作用域內為最低樣式層，包含無局部樣式表的作用域。局部樣式與 Setter 值維持優先；無效樣式候選不會發布半輪結果。

原生 `Animate`／`StopAnimation`／`GetPresentation` 與指令碼 `AnimateX`／`StopXAnimation`／`GetPresentedX` 支援 `Width`、`Height`、`Padding`、`Gap`、`Opacity`、`Background`。長度端點須共用非 `auto` 單位。`AnimationOptions` 提供 `Duration`、`Delay`、`MaxStep`、`Easing`、`HoldEnd`。動畫自下次取樣開始，脫離上下文時暫停；完成後恢復目前基礎值，除非設定 `HoldEnd`。`GetX` 仍讀取基礎屬性。

`Context.SetLocalization` 連接 Core i18n context；`GetLocalizationSnapshot` 回傳畫面更新開始時固定的不可變快照。語言與提供者變更於下一幀生效。Core 訊息描述與型別化參數皆予保留，Gui 不解析 ICU 語法，也不將一般字串視為本地化鍵。

## 工廠與資源

先匯入 ML 資源，再載入其工廠：

```cpp
import "page.vswml";
using namespace VS::Gui;

void main()
{
	auto factory = VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml");
	VS::Gui::Widget page = factory.Create();
}
```

`LoadFactory` 於建構前驗證請求的根型別。頁面的無上下文、自動外部上下文、必須提供的上下文三種模式互斥；元件以自身為上下文。目前提供的上下文依準確靜態型別裝箱，傳入衍生控制項或物件前須先上轉型至宣告型別。

宿主可透過 `FGuiCompilationConfiguration` 宣告必須提供的業務上下文及值 codec。字面值／樣式解析器是可見的一般 VS 函式，接收 `string` 並回傳宣告的值型別；不可變組態參與編譯身分。

檔案系統參照相對於宣告的 ML／CSS／VS 模組。不透明的 Core 資源識別保留 provider／module／group／path 並使用 `ReadResource`，不會正規化為檔案路徑；缺失輸入亦納入 Core 相依帳本。

`BakeGuiApplication` 產生保留 GUI 中繼資料的內部 Core 應用映像；直接使用映像的原生主機採用 `ReadPackage`、`RegisterGuiArtifactBindings` 與 Session 的 `LoadPackage`。`gui-compile` 命令再透過 Application 服務將映像包裝為標準 ZIP `.vsapp` 容器，由 `FApplication`／Session 的 `LoadApplication` 載入。容器編譯與載入需要 Application 支援；原始碼檢查與預覽不依賴此容器服務。

`CompileGuiSource`／`CompileGuiFile` 使用完整編譯器，不執行使用者初始化器、不建立視窗或裝置。原生主機直接載入映像時，在 Session 的 `LoadPackage` 前呼叫 `RegisterGuiArtifactBindings`。資源清單保留移除原始碼／偵錯資訊後的呼叫者相對查詢；已烘焙的指令碼與樣式不需原始檔，外部資產仍需提供者。

舊有原生 `FMarkupProgram` API 仍可使用原生型別設定與選用的 `IMarkupScriptContext`。VS 型別匯出、Builder 生成及自訂屬性／事件 Schema 應使用完整編譯器路徑。

## 後端、輸入與座標

`Application` 分別接收 Platform、Graphics、Gui 工廠；已有視窗的宿主直接使用 `Context`，同一事件來源只有一個泵送者。`MakeRegisteredServiceFactories` 可從相符的 Core 原生提供者建立工廠；GUI 提供者回傳 `IBackendService`。

RmlUi 提供者在後端或延遲清理仍存在時保留 Core 擁有的服務租約。載入宿主擁有 Core，後端資源不會關閉借用的裝置或繪製目標。

`Visibility` 與 `HitTest` 分開管理。`Hidden` 保留配置並隱藏子樹，`Collapsed` 輸出空配置。輸入使用與繪製相同的已提交幾何與順序；路由固定祖先／監聽器快照，已中斷或釋放的監聽器會略過。事件控制方法只在派發期間有效，保留的事件保存輸入快照。

原生座標採用 GUI 單位；`SetWindowMetrics` 依 density／`DisplayScale` 轉換視窗輸入，繪製使用 `DisplayScale`。像素尺寸或顯示縮放變更後須更新度量，不可假設像素密度等於介面縮放。

Windows／Linux 驗證不保證 macOS、Android、iOS 或瀏覽器執行；各目標仍需各自的執行、繪製、字型／輸入與部署驗證。

## 命令與宿主接入

在已啟用 `vs-gui` 的專案中使用相符的 Runtime。可用的 GUI 命令為 `gui-check INPUT`、`gui-compile INPUT --output app.vsapp` 和 `gui-preview INPUT [--frames N] [--inspect] [-- SCRIPT_ARGS]`。檢查與編譯不執行初始化，也不建立 UI 服務。`--frames N` 僅限制自動產生的 ML 預覽迴圈；VS 入口自行控制執行期限。

模組參數 `--platform-backend`、`--graphics-backend`、`--gui-backend` 位於命令或指令碼前，亦適用於一般 VS 應用程式。指令碼明確設定優先於本次呼叫／環境設定；空值表示繼承，`auto` 由工廠選擇可用提供者，`none` 停用服務。停用視窗、GUI 或啟用繪製時所需的圖形服務會報錯。原生宿主未為該服務提供預設選擇時，仍以 sdl3／sdl3／rmlui 作為一般回退。執行後端 `--backend` 繼續用於 VM／JIT。

GUI 後端選項亦須位於會載入套件環境的選項之前；套件環境準備完成後，CLI 會拒絕後續的後端選擇。

嵌入宿主使用 `CreateCommandLineService`，於借用命令描述釋放前保留登記的 Owner。`SetEngineOptions`／`SetRuntimeServices` 傳入本次呼叫輸入，`RegisterBindings`／`ConfigureEngine` 準備一般執行，`UseArtifact` 安裝烘焙資源清單。避免將擁有此登記的環境反向保存至其自身狀態。

選用的 `VeroScriptGuiToolsModule` 只轉送至宿主 CLI 與型別化 GUI 工作服務，不重複連結另一份 Core；靜態查詢為 `veroscript_gui_tools_query`。內建 GUI 命令的 CLI 已擁有該登記。

Schema 區分直接委派與原生路由定義、階段及預設動作。`Style` 不賦予動畫支援：六種原生展示對應具插值識別，自訂屬性預設無隱含插值或展示對應。

後端選擇亦須位於載入套件環境的其他選項之前；宿主在發布環境前將其傳給套件提供者選擇。check／preview 亦接受已烘焙的 GUI `.vsapp` 與原始碼。遇到 `HasHostRegistration` 的介接器會沿用宿主命令登記。

共用原始碼範例：[main.vs](../../../../Examples/Framework/main.vs)、[page.vswml](../../../../Examples/Framework/page.vswml)、[page.vswcss](../../../../Examples/Framework/page.vswcss)。

## 文字、字型、圖片與繪製

文字使用 FreeType 2.13.3 與 HarfBuzz 10.4.0，內嵌未修改的 Lato Latin 字型，名稱為 `Vero Sans`。其他文字需由應用透過 Context.LoadFont 載入適合的字型及回退字型。六參數版本提供字重、斜體、回退和集合索引。

Text 是 UTF-8 字面文字，可使用字串 attribute 綁定；不解析為 RML，不支援 ML 正文或混合行內標記。字型、文字樣式、方向和語言預設繼承父級。Direction 指定段落基礎方向 auto/ltr/rtl；auto 使用每段首個強方向字元，沒有時使用 LTR。Language 只影響塑形，不覆蓋 auto。RmlUi 先解析 Unicode 雙向執行段，再塑形並逐顯示行重排；文字仍保存邏輯 UTF-8 順序，left/right 對齊仍表示實體方向。

<a id="image-resources"></a>

`Image` 載入內容影像。`BackgroundImage` 接受 `url(...)` 及線性、放射、圓錐漸層和重複漸層。相對影像從其 VS／ML／CSS 來源檔解析，延遲屬性 getter 亦保留此來源。原生主程式設定 `FResourceReader`，並可選擇設定 `FImageDecoder`；解碼像素使用非預乘 sRGB RGBA8。支援格式取決於所選 [Image 服務](../../../../../../VeroScriptImage/Resources/Docs/User/zh-TW/index.md)，`image/stb` 的格式請見 [Stb](../../../../../../Backend/VeroScriptStb/Resources/Docs/User/zh-TW/index.md)。SVG 與動畫需要適用的主程式解碼器／播放器。

預設內容配置依序放置內建圖片、文字及子控制項；修改屬性或重建控制項樹皆保持此順序。

Image、BackgroundImage、MaskImage 的 Getter 對直接值及綁定值統一回傳已解析的資源識別／URL，轉交其他模組時不會改變資源來源。

<a id="compositor-properties"></a>

`CornerRadius`、`ClipContent`、`Transform`、`Filter`、`BackdropFilter`、`MaskImage` 和 `BoxShadow` 使用同一屬性、繫結及樣式路徑。支援的合成操作與資源限制由所選後端決定；RmlUi 提供者請見 [RmlUi 合成與資源](../../../../../../Backend/VeroScriptRmlUi/Resources/Docs/User/zh-TW/index.md#composition-resources)。

OnPaint(PaintContext canvas) 在背景之後、子控件之前，以內容區座標繪製。VS 提供 FillRect、DrawLine、DrawImage、PushClip/PopClip、GetWidth/GetHeight；原生 `FPaintContext` 另有網格與變換。裁剪座標固定，變換影響後續幾何。畫布限回調內有效，繪製時不可修改 GUI，裁剪須配對。

BakeGuiApplication 可使用 FGuiAssetOptions；gui-compile 的 --asset 可重複指定圖片／字型。清單以工作目錄解析，內部引用仍相對模組。SDK 包含第三方字型與解碼授權聲明。

```cpp
@GuiWidget
export class CanvasView : public VS::Gui::Widget
{
protected:
	void OnPaint(VS::Gui::PaintContext canvas) override
	{
		canvas.FillRect(8, 8, 80, 24, VS::Gui::Color(0, 0.4, 1, 1));
		canvas.DrawLine(8, 40, 88, 40, 2, VS::Gui::Color(1, 1, 1, 1));
	}
};
// String attribute getters may call std::i18n using the frame's localization snapshot.
VS::Gui::Widget title = VS::Gui::Widget::Create().Text("Hello, VeroScript!").FontSize(24);
```

```xml
<Widget>
    <style>
        .title { font-size: 24px; color: #ffffff; }
        .surface { border-radius: 12px; clip-content: true;
                   background-image: linear-gradient(90deg, #173b70, #438bd0); }
    </style>
    <Widget class="title" Text="Hello, VeroScript!" />
    <Widget class="surface" Width="240px" Height="80px" />
    <Widget Image="assets/logo.png" />
</Widget>
```

<a id="native-resource-services"></a>

VeroScriptImage 與 VeroScriptFont 定義通用資源介面。VeroScriptStb 提供 `image/stb`；VeroScriptFontBackend 提供 `font/font-backend` 及獨立的 `text-layout/font-backend` 服務。原生 GUI 主程式透過 `FBackendOptions.Images` / `Fonts` / `TextLayouts` 注入圖片與字型。請選用支援所選 Font 與文字版面契約的主程式和配套 SDK，並安裝所需服務、後端套件及授權文件。

`ApplicationOptions.FontBackend` 與 `TextLayoutBackend` 分別選擇服務。空值繼承宿主／CLI 的選擇（`--font-backend`、`--text-layout-backend`）；`auto` 由工廠選擇提供者，`none` 停用該選用服務。原生宿主未為該服務提供預設選擇時，以 `font-backend` 作為一般回退。 原生主機提供 `FApplicationFactories.Font`／`TextLayout` 或 `Fonts`／`TextLayouts` 實體。請選擇與已安裝 Gui 建置相符的提供者。本原始碼中的 Font 和 `text-layout` 服務契約分別為 `0.1.2` 和 `0.1.0`。上下文存續期間保留字型／版面服務，替換共用設定前關閉所有上下文。`FTextLayout::Create` 的首參傳入所選版面服務。

## 基礎控制項

ProgressBar、Slider 和 ScrollBar 在計算 GetNormalizedValue 前，先將 GetActualValue 限制到最新設定的邊界；範圍變更尚未同步時也遵循此規則。無效範圍仍於同步時拒絕。

`VS::Gui` 提供 Text、Image、Border、Spacer、Separator、Stack、Overlay、Button、CheckBox、ToggleSwitch、ProgressBar、Slider、ScrollBar、ScrollView、TextBox、TextArea。全部保留子控制項並共用 Builder、Attribute、事件和 ML／CSS。Border 使用 BorderWidth／BorderColor；編輯文字使用 Value。

Clicked、CheckedChanged、ValueChanged、Scrolled、TextChanged／Submitted 回報使用者操作。未繫結屬性接受變更；已繫結屬性保留 Getter，事件提供候選值。Setter 與一般重新整理不發送這些事件；IsXBound() 查詢繫結。繼承事件保留 CheckBox／TextBox 的 sender 型別。Minimum／Maximum／Step 歸一數值，Step=0 為連續；GetActualValue 讀取實際值。

支援滑鼠、觸控、Space／Enter、Tab／Shift+Tab、方向鍵、Home／End、PageUp／PageDown；PreventDefault 阻止預設行為。樣式增加 :checked／:read-only。ScrollView 支援滾輪、觸控及鍵盤；ScrollX/Y 為請求偏移，GetActualScrollX/Y、GetScrollWidth/Height 為最近布局結果。

編輯支援 Unicode 17.0.0 UAX #29 擴展字素簇（與 SheenBidi 3.0.0 對齊）導覽與編輯、邏輯碼點 `Select(start,end)` 選區、剪貼簿、撤銷／重做、唯讀、預留文字與 IME。Select 終點不含在選區；邏輯選區可對應多個視覺區段。箭頭、指標命中與 IME 光標共用顯示行布局，Backspace/Delete 保留邏輯刪除順序；復原、焦點切換及重建保留活動端點與雙向邊界光標歸屬。文字上限 1 MiB UTF-8，每個歷史最多 128 份／8 MiB。Application 接入平台，嵌入宿主提供 FTextInputServices；剪貼簿錯誤回復編輯。實體 IME、可存取性及其他平台仍須驗證或實作。範例：[ML](../../../../Examples/Controls/main.vs)、[頁面](../../../../Examples/Controls/page.vswml)、[樣式](../../../../Examples/Controls/page.vswcss)、[程式碼](../../../../Examples/Controls/code.vs)。

Checked、Value、範圍／步長、ReadOnly 及捲動偏移由程式碼或 ML 設定，樣式僅設定外觀與方向。TextBox 移除未繫結單行文字的換行／定位字元，GetActualValue 讀取實際文字。

步長無法整除區間時，最小值和最大值仍可到達。滑桿／捲軸的觸控拖曳優先於祖先捲動容器。Select 使用已提交文字的碼點索引；未聚焦時保留選取範圍，聚焦後還原，有效選取會結束預編輯。程式替換文字或切換編輯器種類會清空復原／重做記錄，重建控制項樹不改變這些規則。完整控制項程式庫增加原始碼編譯成本；發行可使用 gui-compile 烘焙，避免啟動時編譯原始碼。

ScrollWidth/Height 表示不含 Padding 的內容範圍，減去內容視口尺寸後與後端實際捲動範圍一致。宿主驅動腳本 GUI 時，每幀進入一次腳本工作階段，在該入口中呼叫 Context.Update 或 Application.Tick/Run。FScriptServices.Invoke 是逐一宿主回呼的後備介面，會增加工作階段進入成本。純原生 Context 不經過此腳本橋接。

捲動請求超出目前內容範圍時，滾輪、鍵盤和觸控操作從限制後的偏移開始計算；下一次配置前的連續事件仍會累積。移除正在拖選文字的滑鼠或觸控裝置會結束該拖選，移除其他裝置不會取消目前按壓。 內層容器無法繼續捲動時，滾輪交給可捲動的祖先；零增量不產生修改事件。移除裝置時，即使宿主文字輸入服務回報錯誤或擲出例外，也會釋放該裝置的捕獲並回報錯誤。

## 新增佈局、輸入與浮層

Grid 使用等寬列，Columns 為 int64（1–4096），Gap 控制行列間距；行高依最高子項，Collapsed 不佔格。子項寬度由 Grid 決定；除等寬列（`Columns`）外，0.6.1 亦支援響應式軌道與跨格（`FGridTrack`、`FGridBreakpoint`、`column-tracks`/`row-tracks`、`breakpoints`、`ColumnSpan`/`RowSpan`）。Wrap 預設橫向換行；縱向換列使用 Layout=Vertical 並限制 Height。Splitter 最多兩個普通子項（浮層不計），Value 為扣除 DividerSize 後第一區域比例。Minimum/Maximum 必須在 [0,1]，Step 預設 0.01，DividerSize 預設 6；Vertical 切換上下分割。拖曳與鍵盤發出 ValueChanged(Splitter,double)，ReadOnly 禁止修改。

RadioGroup.SelectedKey 管理最近組內非空且唯一的 RadioButton.Key；巢狀組獨立。未匹配時不選取。RadioButton 提供 IsChecked/Select/Focus 與 Selected(RadioButton)；組發出 SelectionChanged(RadioGroup,string)。方向鍵循環選擇，Space/Enter 與指標可啟用。綁定保留 Getter 並回報候選值，程式設定不發出使用者事件。

NumberBox 使用 double Value/Minimum/Maximum/Step（預設 0/0/100/1），提供 ReadOnly、Placeholder、Focus、Select、GetActualValue、ValueChanged/Submitted(NumberBox,double)。未完成文字保留到 Enter 或移轉焦點，再檢查有限十進位／指數、範圍與 Step；無效時恢復有效值。Up/Down 按 Step（0 時為 1），Escape 放棄草稿。使用不受地區影響的小數點；本地化展示另用核心格式化。PasswordBox 繼承 TextBox，保留選取、IME 與事件簽名，僅遮罩顯示，Getter 仍回傳實際文字。

Popup 為非模態浮層，錨定邏輯父項，脫離一般佈局與祖先裁剪並顯示於其上，保留邏輯事件路由。OffsetX/Y 調整，視口限制位置，必要時翻到上方；尺寸與外觀沿用樣式。Open 預設 false；Escape 或外部按下（DismissOnOutside=true）發出 OpenChanged(Popup,bool)，外部按下被消耗。綁定 Open 保留來源，焦點顯式設定；關閉可恢復先前可用焦點。IME 優先處理 Escape。ToolTip 整棵子樹不可互動；AutoOpen=true 時依父項懸停與 Delay（0.5 秒）開關，離開或重設滑鼠即隱藏；false 時使用 Open。IsActuallyOpen 讀最近狀態，Modal=true 啟用模態焦點限制，Dialog 預設使用此設定。

Columns、DividerSize、Vertical、OffsetX/Y、Delay 可寫入 CSS，其餘資料及綁定政策由程式／ML 設定。所有類型共用既有建構器、屬性與事件鏈路。實作這些控制項的後端應宣告 `bExtendedControls=true`。[入口](../../../../Examples/AdditionalControls/main.vs)、[ML](../../../../Examples/AdditionalControls/page.vswml)、[CSS](../../../../Examples/AdditionalControls/page.vswcss)。

Image／Text 自帶內容也依等寬格子排在子控件前。Splitter 預設高度為 120 個介面單位。

容器小於 DividerSize 時，分隔條限制在可用分割範圍內。RadioGroup 回呼能讀取完整同步的選取狀態；回呼改選其他項目時，不會發出原請求的過期 Selected 事件。NumberBox 在視窗失焦或輸入狀態重設時也會提交草稿。提交和宿主輸入清理同時失敗時，保留原始提交錯誤；宿主恢復後由後續 Update 重試清理。數值最多接受一個前導正負號。

更換 FTextInputServices 時，若停止舊服務失敗，會保留舊服務與邏輯焦點以供重試。數值提交回呼可能關閉上下文或移除目標，因此焦點切換會在回呼後重新檢查上下文及目標的有效性。

## 焦點可見性與回呼錯誤

完成佈局後，Tab／Shift+Tab 和 Focus() 會依最近佈局，以最小位移將目標捲入祖先 ScrollView 的可見區；巢狀容器由內向外處理，超大控制項不會在兩側反覆跳動。浮層不會捲動其邏輯祖先。僅在偏移需要變更時發送 Scrolled；繫結的捲動屬性保留 Getter，由業務透過事件接受候選偏移。幾何於下一次 Update 生效。滑鼠／觸控按下造成的焦點不會捲動容器，避免目標在指標下移走。

直接 Activate／Focus 與輸入派發使用相同的回呼例外處理：標準及其他例外皆轉為 gui.callback_exception 錯誤，不越過回傳錯誤的介面。回呼前已提交的數值與業務副作用不會回復；呼叫者應處理錯誤後再重試。

框架保存滑鼠最近的視窗座標，在佈局完成後重新命中；懸停樣式和自動 ToolTip 於後續 Update 刷新，不合成指標輸入事件。取消、裝置移除、輸入重設、失焦及關閉會清理對應記錄，避免滑鼠靜止時仍懸停於已移走的控制項。

## 滑鼠游標與擷取

Cursor 是可繼承、支援樣式的 VS::Gui::Cursor 屬性；鏈式建構與 SetCursor 接受值或 std::attribute<VS::Gui::Cursor>，ML 使用 Cursor="pointer"，CSS 使用 cursor: pointer。ClearCursor() 恢復繼承／樣式，顯式 Auto 恢復控制項的預設行為。

Auto 為按鈕、核取方塊、切換、單選、滑桿與捲軸使用手形，為文字／數值／密碼輸入使用文字游標，僅在 Splitter 分隔線使用對應方向的調整游標。普通區域與停用控制項預設為箭頭；可用 :disabled { cursor: not-allowed; } 覆寫。內容沿用互動祖先的自動行為，浮層不沿用錨點按鈕的自動游標。

值為 Auto、Default、Text、Wait、Crosshair、Progress、ResizeNWSE、ResizeNESW、ResizeEW、ResizeNS、Move、NotAllowed、Pointer、None；CSS 對應 auto、default、text、wait、crosshair、progress、nwse-resize、nesw-resize、ew-resize、ns-resize、move、not-allowed、pointer、none。None 隱藏游標，Showcase 圖表展示十字游標。

Application 依 Platform 能力連接系統游標與視窗滑鼠擷取。嵌入宿主使用 `FContext::SetPointerServices(FPointerServices, Error)`；回呼在所屬執行緒執行，不可修改 GUI。沒有可選服務仍能排版與路由。游標快取避免重複提交，收到滑鼠輸入才啟用；觸控不要求滑鼠擷取。

拖曳離開視窗仍維持游標與擷取；放開、取消、裝置移除、失焦、重設或關閉會清理狀態。排版與樣式變動會刷新靜止游標。MouseEntered／MouseLeft 是視窗通知，GUI 根事件為 mouse-entered／mouse-left；離開清除懸停與 ToolTip，不取消拖曳或鍵盤焦點，外部宿主也須轉送。

服務錯誤與例外轉成錯誤結果。取得擷取失敗會回復邏輯狀態；游標失敗可由 Update 重試，更換服務與 Close 保留未完成的清理。解除服務恢復可見預設游標並釋放所持擷取。

擷取同步先於游標求值執行，游標出錯不會阻止釋放系統滑鼠擷取。宿主只提供 SetMouseCapture 時，該服務不會額外求值 Cursor。公開指標操作會保持內容存活至宿主回呼返回，包括宿主在回呼中釋放其最後一個參考的情況。

原生視窗已經關閉時，Application 將停用文字輸入、釋放擷取及還原預設可見游標視為已完成的清理；啟用輸入或設定其他游標仍會傳回錯誤。

Application.Run 將 WaitMilliseconds 作為閒置影格的最長間隔（預設 16 毫秒），等待前扣除上一影格更新和繪製耗時；已有事件仍會提前喚醒。Tick 不增加等待，由宿主負責排程。未設定的原生屬性跳過指令碼輪詢，已設定的 attribute 仍依原有同步規則求值；直接賦值或 Clear 會解除對應綁定。

`Run(beforeUpdate)` 與 `Tick(beforeUpdate)` 會在 GUI 同步前呼叫回呼，通常位於輸入派發後。根控制項尚無配置時，輸入派發前的預先配置更新也會呼叫回呼，因此首次單步可能呼叫兩次。動畫或模型更新可使用 Run 多載並沿用事件等待預算；Tick 仍是不等待的單步更新。例外正常傳播，清理時仍會更新根檢視參考。

繫結 Getter（包括回傳空 optional 的讀取器）仍在每個必要同步輪次求值。直接 Setter 和 Clear 替換或移除區域繫結。變更通知僅在掛鉤成功後提交，失敗的掛鉤可在後續更新中重試；自訂值型別保留正常的語言複製行為。

GUI 繼承宿主執行設定。選擇執行後端時，將 `--backend=vm` 或 `--jit-backend="/path/to/Jit" --backend=jit` 放在 `gui-preview` 之前。C++ 宿主設定 FEngineConfig.ExecutionBackend 和 JitBackendFactory（LoadJitBackend 的結果）。沒有 JIT 工廠的 mixed、偵錯、保留狀態的初始化與有界清理使用 VM。持久工作階段的一般函式可依宿主設定使用 JIT。載入原始碼前應檢查 `VeroScriptSession::ApplyConfig` 的回傳值並傳遞拒絕原因。

發行套件為 `vs-gui` 和 `vs-rmlui`。請依目標平台的發行資訊清單選擇配套套件。Gui 依賴 Platform／Graphics／Image／Font，RmlUi 依賴 Gui；後端按需選擇。原生 SDK 使用 `find_package(VeroScriptGui)`；腳本 SDK 加上 `COMPONENTS Bindings`，並提供匹配的 Core／C++ Runtime SDK。保留 `VeroScriptGuiFramework` 相容入口。

## 指令碼與主程式契約

屬性與事件的已封閉值型別保留核心的型別及範本值參數，包括 bool、固定寬度整數與列舉。產生的原始碼保留整數的準確型別與範圍，轉換內建容器、參照及函式簽章中的巢狀型別，並保持固定長度陣列的維度順序。GuiWidget 要求在全域或命名空間中宣告非靜態的封閉類別，不接受區域或巢狀控制項類別。GuiMethod 與屬性變更鉤子也必須是非範本執行個體方法，包括不能宣告範本值參數。

CompileGuiSource/File 保留 FCompileOptions.ConstantEvaluationLimits，由核心執行 constexpr 求值。動態 attribute 繼續在正常的 GUI 同步輪次取樣。

Context.Post 在執行或捨棄前保留已投遞的回呼及其擷取值；擷取物件可能繼續存活至延遲清理完成。Context.SetFocus 同步傳送控制項通知。

TextArea 保留邏輯 CR、LF、CRLF、NEL（U+0085）、行分隔符（U+2028）及段落分隔符（U+2029）；每個序列只顯示一次硬換行，Backspace/Delete 將 CRLF 整體刪除。碼點選區與剪貼簿仍計算、保留原始序列。單行控制項過濾這些分隔符；Tab 保持既有過濾行為，預留文字空白僅在顯示時正規化，不改變文字值。

光標以 leading/trailing 歸屬區分方向邊界的視覺位置。水平導覽依 Unicode 17.0.0 UAX #29 擴展字素簇移動，並按段落基礎方向跨越軟折行、從相應視覺邊緣進入下一行，也適用整行只有反向執行段的情況；不保證與所有系統編輯器相同。連字內部精確光標仍為獨立能力。

宿主文字輸入服務回呼可以查詢 GUI 狀態；回呼返回前，Context 和已掛載控制項的修改、服務替換及 Close 會被拒絕。

核心公開 ABI 或位元組碼內部配置變更後，應使用相符的 Core／C++ Runtime SDK 重新建構 GuiScript 與原生提供者，並重新產生對應配置的位元組碼套件。請依所用 SDK 與提供者的實際建置核對二進位相容性。

## 通知式繫結與批次更新

`Observable<T>.Get()/Set()` 儲存可通知的資料。`Set` 使用 `==` 比較，相等時不通知；修改可變物件內部內容後可呼叫繼承的 `Notify()`。`ChangeSignal.Notify()` 也能代表其他服務維護的輸入。單一來源使用 `AsBinding()`；組合計算使用 `Binding<T>(getter, inputs)`，明確傳入 signal 陣列。一般指令碼欄位不會被自動追蹤。 重複呼叫 AsBinding 會透過弱快取重用仍存活的繫結，不形成來源與繫結的持有循環。

通知 Getter 必須唯讀並宣告所有會變動的輸入。結果依輸入修訂快取，包含 optional 無值結果；共用同一 Binding 的控制項共用計算結果。`Binding<T>::FromAttribute(attribute, inputs)` 明確採用通知契約。未知相依、時間和 weak 物件失效仍須適當通知；直接使用的 `std::attribute<T>` 保留輪詢與回退行為。

重複通知由原生髒佇列合併，每次發布只喚醒各受影響控制項一次。`BindingUpdates.Batch(work)` 支援巢狀，於下一次安全更新處理 GUI；資料本身立即改變，例外不回復既有賦值。批次內不能執行 Context.Update、Application.Tick 或 Application.Run。控制項建構保留原有初始化與父子生命週期順序。

佇列在所有影格服務擷取快照後發布，由既有控制項同步讀取相依屬性；結果相等時不執行變更掛鉤，也不額外標記原生屬性失效。影格快照必須在擷取後通知，不可觀察的逐影格資料繼續使用一般動態 attribute。程式更新不發出使用者輸入事件；SetX/ClearX 解除舊訂閱，IsXBound 保留 attribute 語義。Dispose 或最終釋放會解除訂閱，卸載保留設定。Getter 失敗保留已提交值並沿用生命週期重試。FromAttribute 擷取傳入設定；之後取代原 attribute 設定不會取代此 Binding。 FromAttribute 保留回退層輪詢，讓預設 attribute 與原生樣式可獨立變動；傳入 Getter 的結果仍依通知修訂快取。

VS、產生的 Builder 與 .vswml 的 VS 區塊共用 setter。既有 `bind:` 保留輪詢語義，.vswcss 維持樣式層。通知和佇列處理在 GUI 所屬執行緒執行。

```cpp
auto amount = VS::Gui::Observable<double>(0.25);
VS::Gui::ProgressBar bar = VS::Gui::ProgressBar::Create().Value(amount.AsBinding());

// Setters need a mutable value capture; read-only getters do not.
VS::Gui::BindingUpdates::Batch([amount]() mutable -> void
{
	amount.Set(0.4);
	amount.Set(0.6);
});
// The next Context.Update/Application.Tick commits 0.6 once.

array<VS::Gui::ChangeSignal> inputs = {amount};
VS::Gui::Binding<string> caption = VS::Gui::Binding<string>([amount]() -> string
{
	return to_string(amount.Get());
}, inputs);
VS::Gui::Text label = VS::Gui::Text::Create().Text(caption);
```

## 集合、導覽與對話框

ListView／ListItem、TreeView／TreeItem 使用字串 SelectedKey 單選，提供 GetActualSelectedKey、FindItem、Select、Activate 及 SelectionChanged／ItemActivated。Key 省略時依序使用 Id、順序編號；變動資料應明確指定穩定唯一的 Key。空或未匹配的模型不選取項目。Select 可請求既有項目，Activate 另要求可互動。方向鍵、Home／End 導覽，Enter／Space 啟用。樹支援 Left／Right、Expanded attribute、IsActuallyExpanded 與 ExpandedChanged；摺疊保留子元件和其 Visibility。

TableView 使用 TableColumn／TableRow；列有 Key、正像素寬 ColumnWidth、Sortable，每行單元格數與列數一致。SetColumns、SetRows、GetCellText／SetCellText、SortBy 供程式使用；排序為穩定 UTF-8 文字順序，保留行物件和選取，不推測數字或區域排序。AutoSort 預設 true；事件含 ColumnClicked、Sorted、SelectionChanged、ItemActivated。目前為單選元件表格，資料來源可選定高列虛擬化，不提供試算表編輯；手寫元件模式應批次 SetChildren／SetRows。

ComboBox 接收 ListItem，提供 SelectedKey、Open、Placeholder、DropDownHeight、SetItems、Select、GetList、RequestOpen 和對應事件；顯示 Text 由選項 Text／Placeholder 管理。TabView 接收帶 Key／Title 的 TabItem，未繫結時預選首個可用頁；Select／SelectionChanged 切換頁面。未啟用頁仍掛載，內容獨立抑制，不覆寫 Visibility。表頭支援 Left／Right／Home／End。

Menu／MenuItem 支援巢狀子選單、Command、Checkable／Checked、Invoked、OpenMenu／CloseMenu／Invoke。子選單在下方／右側定位；Escape 和方向鍵導覽，一次外部指標按下關閉完整活動選單鏈並消耗該次按下。作業系統原生選單／快捷鍵由宿主處理。

Popup 預設非模態，Placement=below／right／center，MatchAnchorWidth 可選，DismissOnEscape 控制 Escape。GetDismissReason 為 escape／outside／空字串。Dialog 預設 Modal=true、置中、DismissOnOutside=false；Show／Close(result) 和 Closed(Dialog,string) 使用現有迴圈。它攔截背景輸入、限制 Tab 焦點並恢復先前有效焦點，不建立巢狀迴圈；Open 繫結保留來源，後續同步恢復模型值。

Builder 用 OnXxx，實例用 AddXxx。組合元件的 SetChildren 指向使用者內容；GetChildren／父級查詢保留實際樹，GetContentChildren 讀取內容子項。結構變更在 getter／更新鉤子之外執行，或透過 Context.Post。Grid 預設以 `Columns` 提供等寬列，並在 0.6.1 支援響應式軌道與跨格（`FGridTrack`、`FGridBreakpoint`、`column-tracks`/`row-tracks`、`ColumnSpan`/`RowSpan`）；表格獨立列寬用 TableColumn。參見[範例](../../../../Examples/CompositeControls/main.vs)、[ML](../../../../Examples/CompositeControls/page.vswml)、[CSS](../../../../Examples/CompositeControls/page.vswcss)。

`MenuItem.IsActuallyChecked()` 讀取目前勾選候選狀態；連續請求依候選值切換，下次同步恢復已繫結的 Checked 模型。Dialog 的 Closed 使用 OpenChanged 回呼前的結果快照，回呼重新開啟也不覆寫該次關閉結果。

資料清單和表格支援自動定高虛擬化：`ListView.SetVirtualItems(labels,rowHeight=28,overscan=2)`、`TableView.SetVirtualRows(rows,rowHeight=28,overscan=2)` 只建立及重用可視區域附近的列。`SetVirtualItemText(index,text)`、`SetCellText(key,column,text)` 可修改離屏資料。自訂列使用 `SetVirtualSource(keys,rowHeight,factory,overscan=2)`；工廠接收 `(string key, CollectionItem recycled)`，回傳該列或尚未掛載的新列，表格要求 TableRow。重用時必須重設舊鍵對應的狀態。`RefreshVirtualItems()` 重新綁定可見列；`SetVirtualOrder(keys)` 以完整鍵序列調整順序。內建虛擬表格保留穩定文字排序；自訂來源自行回應 ColumnClicked 並提供順序。

`GetItemCount()` 計算邏輯列數；`GetItems()`、`GetRealizedItemCount()`、`FindItem()` 只反映已實例化的列。選取保留邏輯鍵，`ScrollToItem(key)` 可顯示離屏列；擁有焦點、按下狀態或指標捕獲的列暫不回收。實例化在 Context.Update 的安全延後階段執行，版面配置階段才發現的變更於下次更新處理。列採固定邊框盒高度並裁切內容，自訂內距須符合此高度。鍵須非空且唯一，overscan 為 0..256，總高度上限為 16,777,216 邏輯像素。工廠或 getter 中不可替換、排序來源。工廠錯誤向上傳播，後續更新可重試；視圖負責釋放回傳的列。原有手寫子元件、SetItems、SetRows 保留原生命週期；同時支援不定高虛擬列與 `TreeView` 虛擬化（`SetVirtualTree`）。

首次版面配置前呼叫 ScrollToItem，會在實際視口可用後校正定位；隨後明確設定的捲動位置優先。

## Context 後端預設值

使用標準應用工廠橋接的 `VS::Gui::Context("", width, height)` 時，建構參數中的明確後端優先，其次為本次呼叫選擇，再其次為應用／環境工廠預設值；兩層均未提供選擇時，GUI 後備為 `rmlui`。宿主後端查詢回呼傳回空字串表示該層未指定，並不停用服務；明確的 `auto` 或 `none` 不會被 `rmlui` 替換。環境設定中明確儲存的空後端值仍依公共規則正規化為 `none`。自訂宿主 Context 工廠自行負責後端名稱處理。

<a id="context-callback-reentrancy"></a>

## Context 回呼限制

取代主題、框架服務、指標服務或文字輸入服務時，不應在其觸發的回呼中修改 Context 設定；同一 Context 的遞迴設定會被拒絕。透過 `Post` 將後續工作安排到擁有者執行緒。

## 桌面互動、控制項體系、多視窗與擴充能力（0.6.1）

- **公開入口、資源快照與平台服務（`GUI-01..06`、`PLAT-01..12`）**：
  - **C++ 與宿主**：`FContext::SwitchResourceSnapshot` 與 `FContext::SwitchResourceSnapshotAtomic` 在提交前預驗證必需資源與樣式表取代，失敗時完整回復，支援零腳本重編的外置 `.vswcss` 熱重載（`GUI-27`）。`FContext::SetFileDialogServices` 依提供者代次、視窗 ID、對話方塊類型與 `RequestId` 路由非同步檔案對話方塊。`MakeRegisteredServiceFactories` 透傳 `ServiceConfiguration`/`ServiceResources` 並遵守 `ReadResource` 優先權。`FContext::RegisterCommand` 嚴格管理命令回呼生命週期，過期弱 `Scope` 不會退化為視窗全域作用域。
  - **腳本（`VS::Gui`）**：`Context::ShowFileDialog(FileDialogOptions, callback)` 交付 `FileDialogResult`；控制項接收多檔案 `DropFiles`。`Context` 亦公開 `RegisterCommand`、`UnregisterCommand`、`ExecuteCommand`、`OpenContextMenu`、`GetContextMenuTarget` 及桌面服務方法（`HasClipboardFormat`、`SetClipboardFiles`/`GetClipboardFiles`、`GetWindowState`、`MaximizeWindow`、`RestoreWindow`、`SetWindowFullscreen`、`GetDisplayScale`、`GetSystemTheme`、`IsReducedMotionEnabled`/`IsHighContrastEnabled`、`OpenLocalFile`、`RevealLocalFile`、`GetSupportedPrintFormats`、`PrintFile`、`ShowNotification`、`DismissNotification`、`StartFileDragOut`、`CaptureInspectorSnapshotJson`）。
- **已驗證多選、焦點、動畫與表單控制項（`GUI-07..12`）**：
  - `ListView`、`TableView` 與 `TreeView` 皆已接通並驗證基於 `FMultiSelectionModel` 的虛擬化多選（`SelectionMode`、`SelectedKeys`、`GetActualSelectedKeys()`、`SelectedKeysChanged`），同時維持單選 `SelectedKey` 相容。
  - 支援 `label-for`（`LabelFor`）、局部 `tab-index`（`TabIndex`）、模態 `initial-focus`/`default-action`/`cancel-action`、`ResolveDescription`、鍵盤焦點 `ToolTip`（`OpenOnFocus`）、三態 `CheckBox`（`ThreeState`、`Indeterminate`、`IndeterminateChanged`）、不確定態 `ProgressBar`、可搜尋 `ComboBox`（`Searchable`）、`FormField`，以及動畫 `OnComplete`（`Completed`/`Cancelled`/`Replaced`）。
- **表格、虛擬化、響應式網格、手勢與工作台（`GUI-13..21`）**：
  - `TableView` 新增欄寬調整/重排、儲存格行內編輯（`Editable`、`TableCellEditEvent`）、型別化排序、篩選（`SetFilterText`、`SetRowFilter`、`ClearFilter`、`GetFilteredRowCount`）、分組（`GroupBy`、`TableGroupHeader`）與固定欄（`Pinned`、`PinColumn`、`IsColumnPinned`、`GetPinnedColumns`）。
  - 支援不定高虛擬列、`TreeView` 虛擬化（`SetVirtualTree`、`VirtualTreeNode`、`VirtualTreeData`）、宣告式 ML 集合入口（`bind:items`、`item-template`、`row-height`、`overscan`）、響應式表單 `Grid`（`FGridTrack`、`FGridBreakpoint`、`ColumnSpan`/`RowSpan`）、具逆變換命中測試的 2D `FTransform2D` 動畫、`ImagePreview` 觸控捏合/雙指旋轉（`PinchGesture`）、宣告式 VSWCSS `transition`（`FStyleTransition`）、`DatePicker`/`TimePicker`/`ColorPicker`/`RichText`（`TextSpan`），以及 `ToolBar`/`StatusBar`/`DockPanel`/`DockWorkspace`（`SerializeLayout`/`RestoreLayout`）。
- **多視窗、拖放、無障礙、工具鏈、影像與擴充（`GUI-22..29`、`PLAT-03/05`、`IMG-01/02`）**：
  - 多視窗 `Gui::FApplication`（`CreateWindow`、`CloseWindow`、`GetContext(windowId)`、`GetWindowCount`、`CreateTrayIcon`）、視窗內指標/鍵盤拖放（`FInWindowDragDropSession`、`MoveItemByKey`）、跨視窗面板遷移（`FCrossWindowPanelMigrator`）、無障礙語意快照（`CaptureAccessibilitySnapshot`/`PerformAccessibilityAction`）與 Win64 COM UIA 橋接（`FWin32UiaBridge`，非 Windows 回傳 `gui.uia_unavailable`）、唯讀檢查器快照（`gui-preview --inspect`、`FInspectorSnapshot`）、確定性回歸錄製/重播（`FGuiRecorder`/`FGuiReplayer`）、動態 `vs-gui-*` 擴充橋接（`VeroScriptGuiExtensionBridge.h`）、共享外部紋理繪製（`FExternalTextureSurface`、`FPaintContext::DrawTexture`）、休眠迴圈喚醒（`FContext::SetWakeupCallback`）、宿主靜態 SVG 解碼（`IMG-01`）、動畫 GIF 播放時鐘（`FAnimatedImagePlayer`、`IMG-02`）及 Unicode 17.0.0 UAX #29 O(1) 字素簇編輯（`FONT-01`）。

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../../en-US/Reference/Framework.md) · [de-DE](../../de-DE/Reference/Framework.md) · [es-ES](../../es-ES/Reference/Framework.md) · [fr-FR](../../fr-FR/Reference/Framework.md) · [it-IT](../../it-IT/Reference/Framework.md) · [ja-JP](../../ja-JP/Reference/Framework.md) · [ko-KR](../../ko-KR/Reference/Framework.md) · [pt-BR](../../pt-BR/Reference/Framework.md) · [ru-RU](../../ru-RU/Reference/Framework.md) · [zh-CN](../../zh-CN/Reference/Framework.md) · [zh-TW](Framework.md)
