# VSWML と VSWCSS

> このページはネイティブの `FMarkupProgram` 読み込み API を説明します。VS の import、注釈 Schema、Builder、独自プロパティ／イベント、型付きファクトリは[フレームワークガイド](Framework.md)を参照してください。以下の制限は、このネイティブ API に適用されます。

公開 API `VeroScriptGuiMarkup.h` でマークアップを型付きプロパティとルーティングイベントを持つ `FWidget` ツリーへ読み込み、既存のコンテキストに接続します。テキスト、フォント、画像、カスタム描画、基本コントロールに対応します。ネイティブローダーが既定で登録する型は `Widget` のみです。組み込みコントロールと型付きプロパティ・イベントには Schema 対応の VS コンパイル経路を使うか、ネイティブ型ファクトリーを明示的に指定します。この形式は特定のレイアウト・描画バックエンドを必要としません。

## 読み込み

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

返されたルートを `SetRoot` で既存の `FContext` へ設定し、`Update` が成功してから描画してください。読み込み関数自体はウィンドウ、デバイス、バックエンドを作成しません。

ホストがエントリーパスを指定します。内部の `src` 参照は作業ディレクトリに依存せず宣言ファイル基準で解決します。カスタム `FMarkupReader` は不透明なモジュール・リソース ID を使用できます。`GetDependencies` はフロントエンドが直接読み込んだソースの不変スナップショットを公開し、推移的な VS import は Core が管理します。コンパイルにウィンドウや GPU は不要です。`Create` ごとに独立したウィジェットとスクリプト状態が生成され、コンパイル済み Program の破棄後もインスタンスは存続します。`FMarkupProgram::Create` による再読み込み・再コンパイルは明示的であり、自動ホットリロードや状態移行は提供されません。スクリプトを再コンパイルせずに外部 `.vswcss` をホットリロードするには `FContext::SwitchResourceSnapshotAtomic` を使用します。

文字列として渡すファイルパスは UTF-8 です。MSVC ソースや生成マクロに非 ASCII パスが含まれる場合は `/utf-8` でコンパイルしてください。

## マークアップとコンポーネント

- UTF-8、単一ルート、大小文字を区別する XML 形式構文で、引用符付き属性、コメント、CDATA、5 つの XML 名前付き実体および数値実体を使用できます。`bind:` と `on:` は組み込みであり、`xmlns` は宣言しないでください。
- 登録済みの任意のウィジェットを通常のインスタンスルートにできます。すべてのウィジェットは複数の子を持て、開始／終了タグと自己終了タグは等価です。
- ルートディレクティブ：複数の `import`/`style` と最大 1 つの `script`。`.vswml` のインポートはコンポーネントを含み、`.vs` はスクリプトを含みます。`style` は `src` またはインライン内容を受け付けます。ウィジェット内にネストされたディレクティブは拒否されます。
- 元のプロパティ名と Mark の両方を使用できます（例：`Width`/`width`、`HitTest`/`hit-test`）。同一プロパティに対する重複表記は拒否されます。ML では小文字の `id` と `class` が予約され、値は大小文字を区別します。
- 通常属性は固定リテラルです。`bind:gap="ReadGap"` または `bind:gap="{ Count + 1 }"` は getter を設定し、`on:pointer-down="Increment"` または `on:pointer-down="{ Count = Count + 1; }"` はハンドラーを設定します。波括弧内は通常の VS 式・文です。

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

`type` は修飾付き VS 型名で、その短縮名と任意の `mark` がタグになります。コンポーネントは `template` を 1 つだけ持ちます。`base` はインポート済み ML コンポーネントまたは登録済みネイティブファクトリーを指定できます。テンプレートとスタイルは基底から派生へ展開され、再帰的なテンプレート／継承は拒否されます。これはフロントエンドのテンプレート継承であり、任意の VS/ML クラスのエクスポート／継承プロトコルではありません。

コンポーネントテンプレートは非公開の ID・スタイル・スクリプトスコープを持ちます。ページから見えるのはコンポーネントルートのみです。`FMarkupProgram::Find(componentRoot, "content")` でコンポーネント内部を検索します。利用側で追加された子は宣言側スコープを保持します。ネイティブファクトリーの既存内部子も非公開です。生成後の任意のネイティブ `AddChild` は ML スコープへの自動登録を行いません。重複 ID はアトミックな ID 変更を含めて失敗します。

## スタイルとプロパティ

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

セレクタ：元の型名／Mark、`*`、`.class`、`#id`、複合、子孫、`>`、カンマ列。状態：`:root`、`:hover`、`:active`、`:focus`、`:focus-within`、`:disabled`、`:checked`、`:read-only`。状態は入力配信後の `Update` で更新されます。正規化された Platform のキャンセル、フォーカス／ライフサイクル、リセットイベントを転送してください。入力リセットは GUI 状態をクリアします。

優先順位：既定 → テーマ → テンプレートスタイル → 利用側スタイル → ローカルリテラル／getter。同一スコープ内では ID、クラス／状態、型の詳細度を比較し、次にソース順を用います。スコープの優先順位は異なるスコープ間の詳細度比較より先に適用します。`FMarkupProgram::SetTheme` はインスタンスランタイムのテーマを設定／解除します。`SetClasses`/`SetId` は次の更新に反映されます。CSS ではスタイル有効プロパティのみ使用できます。基底プロパティは getter バインディングを公開し、具体的なコントロールでは `GuiProperty` スキーマが通常値とバインド可能な `Attribute` プロパティを区別します。

| 元の名前 | CSS Mark | CSS 許可 |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | はい |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | はい |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | いいえ（ML／ローカル設定のみ） |

長さは数値、`px`/`dp`、パーセント、`auto` を受け付けます（各プロパティの検証に従います）。Padding は 1〜4 個の非負ピクセル長です。Background は 16 進 RGB/RGBA、`rgb`/`rgba`、基本色名を受け付け、sRGB をネイティブ線形 RGBA に変換します。パースはプロセスロケールを変更しません。カスタムプロパティは親の計算済み値を継承し、入れ子フォールバック付きの `var(--name, fallback)` に対応します。未定義変数・循環・型不一致はソース位置付きで診断します。変数継承は同一 ML ランタイム内のみで、フォントとテキストは後述の規則に従って継承し、他の通常プロパティに HTML 継承は適用されません。

未対応セレクタ、任意 RCSS、`!important`、`@` 規則、`@keyframes` などのキーフレーム CSS アニメーションは診断されます（0.6.1 では宣言的な VSWCSS `transition` に対応しています）。不明なコントロール／プロパティ／イベントと生テキストノードはエラーです。`Set` はローカル getter を置換し、`Clear` はローカル設定を削除して現在のスタイル／既定値を表に出します（古い getter は復元しません）。getter エラーは更新を失敗させます。

## 任意の VS スクリプト

`-DVEROSCRIPT_GUI_SCRIPTING=ON` でビルドし、`VeroScript::GuiScript` をリンクします。ホストの `VeroScriptCpp` ターゲットを再利用するか、`CMAKE_PREFIX_PATH` から一致する C++ Runtime SDK を検索します。静的マークアップ／スタイルには Core 依存は不要です。通常の VS 埋め込みと同様に `FMarkupScriptOptions.Engine` を設定し、`MakeMarkupScriptFactory(options)` を `Program->Create` へ渡します。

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

インラインスクリプトにはクラスメンバーを記述します。ページは独立した状態オブジェクトを受け取り、コンポーネント状態は `VS::Gui::Widget` を継承して既存のネイティブコンポーネントルートを参照します。ツリー全体を構築した後にスクリプト状態を構築し、getter／イベントを設置します。コンストラクターは初期化済み `elements` を参照できますが、マウントとレイアウトは未完了です。バインディングは通常のキャッシュ・依存・読み取り専用規則に従って `Update` ごとに更新されます。

通常のページでは `<script src="logic.vs" type="App::Logic" />` も使えます。生成される `context` はそのクラスのインスタンスとなり、公開メンバーは無修飾で解決され、ローカル変数が通常どおり遮蔽し、VS のアクセス制御も維持されます。状態を持たない式はスクリプトブロックなしで動作します。ホストはスクリプトブロックの代わりに `Create` の第 3 引数として `IMarkupScriptContext` を渡せますが、併用はできません。コンポーネントは自身のコンテキストを使用します。

組み込み名は `self`、`context`、`elements` で、ハンドラーでは `sender`、`event`、`arg0`/`arg1` も使えます。インラインの `context` は現在の状態で、コンポーネントの `this` は基底の `GetX`/`SetX`/`ClearX` メソッドを公開します。`elements.Find(id)` は null を返すことがあり、`Require(id)` は欠落時に失敗します。ビューはウィジェットを弱参照で保持します。名前付き getter／ハンドラーには `@GuiMethod` が必要で、元の名前と任意の Mark の両方を使用できます。GUI 注釈名とオプション名は ASCII の大小文字を区別しませんが、Core 注釈名は既定で区別し、`find_arguments(name)` は保存された正確な表記で照合します。Mark 値も大小文字を区別します。ルーティングハンドラーは引数なし、`Event`、`Widget` sender、または sender と `Event` を受け取り、`void` を返します。独自 `GuiEvent` デリゲートはコンパイラ経路を通じて宣言された引数型・戻り値型を保持します。

`Event` は Target/CurrentTarget、X/Y/DeltaX/DeltaY/Pressure、Type/Key/ScanCode/Button/Modifiers/Buttons、PointerId/DeviceId/WindowId/TimestampNanoseconds、Text/SelectionStart/SelectionLength、Repeat/Synthetic を公開します。数値は Platform 契約に従います。`StopPropagation`、`StopImmediatePropagation`、`PreventDefault` は同期配信中のみ有効です。保持されたイベントは入力データと弱いウィジェット参照のみを保持します。

通常の標準ライブラリ式が使えます：`attribute.vs` をインポートすれば `{ Value.get() }` で `std::attribute<double>` を読み、イベントから `Value.set(...)` を呼べます。ローカライズと書式化は通常の VS 呼び出しとホストの Core サービスを使用します。ML 文字列を暗黙にローカライズキーとして解釈することはありません。

ML の `import` ディレクティブは指定されたリーダーを使用し、`ReadMarkupFile` はファイルシステム相対参照のみを解決します。ML から標準ライブラリをインポートするには対応するリーダーを提供するか、外部 VS ファイル内で通常の Core import を行ってください。

エンジン設定は通常の埋め込み寿命契約を維持します。既存の `ModuleEnvironment` カタログは公開済み環境を変更せずに Gui バインディングと合成されます。コンパイル、作成、呼び出し、破棄は所有スレッドの操作です。別スレッドで最終参照が解放された場合はホスト終了前に作成スレッドで `CollectMarkupScripts` を呼び出してください。

ネイティブファクトリーは子孫を含め所有スレッド上で新規作成したウィジェットを返す必要があります。初期化済みまたは既存 ML 所有のノードは拒否されます。バインディング式／ブロックでは `self`、`context`、`elements`、`sender`、`event`、`arg0`、`arg1` が予約されており、ローカル変数・lambda 引数・foreach／catch 変数・ローカル型エイリアスによる再宣言はできません。

## 対応範囲

GuiWidget/GuiProperty/GuiEvent スキーマ、Builder、焼き込み済み成果物、直接 ML インポート、CLI プレビューが利用可能です。基本・コレクション・ナビゲーションの各コントロールとモーダルダイアログを提供します。任意のエディター連携は別ガイドで説明します。GUI 有効の CLI は `gui-check`、`gui-compile`、`gui-preview` を登録します。コマンドと型付きファクトリーは[フレームワークガイド](Framework.md)を参照してください。未対応機能が暗黙に HTML/RML へフォールバックすることはありません。

入力例として[カウンター](../../../../Examples/Markup/counter.vswml)、[コンポーネント](../../../../Examples/Markup/card.vswml)、[共通スタイル](../../../../Examples/Markup/layout.vswcss)を使用できます。これらは統合 Resources 文書に含まれており、機能用 SDK アーカイブにサンプルディレクトリが含まれる前提にはしないでください。

## C++ から候補を検証するかスタイルシートを置き換える

<a id="native-gui-validation"></a>

`VeroScriptGuiContext.h` に `ValidateCandidate` と `ReplaceStyleSheet` が宣言されている GUI SDK を使います。GUI の所有スレッドが待機中に、使用中の `FContext` で `ValidateCandidate` を呼び出します。候補は別のコンテキストで準備し、そのコンテキストで `Update` を呼び出してレイアウトを検証します。コールバック中は使用中のツリーと購読は読み取り専用です。継承プロパティも含め、使用中のツリーの読み取りでは確定済みの値を取得します。未確定のプロパティは `gui.binding_uninitialized` を返します。偽を返すと候補は拒否されます。検証が成功した後、ホストがコンテキストを切り替えます。

スタイルだけを更新する場合は、元のソース識別子を指定して `FStyleSheet::Compile` または `CompileTyped` で置き換え用のシートをコンパイルします。`FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` には、スタイルシートが関連付けられている宣言スコープを指定します。マークアップのスコープはそのルートの `GetDeclarationScope()` で取得します。スコープと識別子は、関連付け済みのシート一つだけを指す必要があります。置き換え後のカスケードを事前に検証するため、拒否した場合は既存のシートが維持されます。成功後は描画前に `Update` を呼び出します。ウィジェットは再利用され、通常のレイアウトとフォーカス規則が適用されます。

## テキスト、フォント、画像と描画

Text は UTF-8 の文字列で、attribute バインドが可能です。RML として解釈せず、ML 本文や混在するインライン要素は未対応です。フォントと文字装飾、方向、言語は親から継承します。Direction は段落の基底方向 auto/ltr/rtl で、auto は最初の強い方向文字を使い、なければ LTR です。Language は成形言語のみを指定します。RmlUi は混在方向を配置し、UTF-8 値と選択位置は論理順序を保ちます。ML の `Direction="auto" Language="ar"` と CSS の `direction: auto; language: ar;` は同じ属性で、left/right は物理方向です。

[GUI フレームワークの契約 — テキスト、フォント、画像と描画](Framework.md#image-resources) を参照してください。

既定の内容レイアウトは画像、テキスト、子ウィジェットの順です。プロパティの変更やツリーの再構築後も、この順序を保ちます。

Image、BackgroundImage、MaskImage の getter は、直接値とバインド値のどちらも解決済みの識別子／URL を返すため、別モジュールに渡しても参照元が変わりません。

[GUI フレームワークの契約 — テキスト、フォント、画像と描画](Framework.md#compositor-properties) を参照してください。

[Framework](Framework.md)

| プロパティ | CSS 名 | スタイル指定 |
| --- | --- | --- |
| Text, Image | text, image | 不可 |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | 可 |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | 可 |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | 可 |
| CornerRadius, ClipContent | border-radius, clip-content | 可 |
| BorderWidth, BorderColor | border-width, border-color | 可 |
| Cursor | cursor | 可 |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | 可 |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | 可 |

[GUI フレームワークの契約 — テキスト、フォント、画像と描画](Framework.md#native-resource-services) を参照してください。

Cursor は `VS::Gui::Cursor` 型です。ML では `Cursor="pointer"`、CSS では `cursor: pointer` を指定します。継承と Attribute バインドに対応しています。`Auto` はコントロール既定の動作を選択し、`None` はカーソルを非表示にします。ポインターサービスとウィンドウ境界通知は [Framework](Framework.md) を参照してください。

カスタム property は `--` で始まります。`var(--name, fallback)` は継承値または入れ子にもできる fallback を使います。次の gap は 8 pixels で、`--space` を削除すると fallback の 4 pixels になります。

```css
:root
{
	--space: 8px;
	gap: var(--space, 4px);
}
```

## 宣言的コレクション・トランジション・外部 CSS ホットリロード（0.6.1）

- **宣言的仮想化コレクション**: `ListView`、`TableView`、`TreeView` は ML 属性 `bind:items`、`item-template`、`row-height`、`overscan` および複数選択属性（`selection-mode`, `selected-keys`, `on:selected-keys-changed`）に対応します。
- **フォーカス・ラベル・モーダル属性**: ウィジェットは `label-for`、局所 `tab-index`、モーダル `initial-focus` / `default-action` / `cancel-action` を受け付けます。`Grid` は ML と VSWCSS で `column-tracks`、`row-tracks`、`breakpoints` を指定できます。
- **宣言的 VSWCSS トランジションと外部 CSS ホットリロード**: VSWCSS はアニメーション可能なプレゼンテーションプロパティ（2D `transform` を含む）向けに `transition`（`FStyleTransition`）をサポートします。`<style src="..." />` で参照する外部 `.vswcss` は、`FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` によりスクリプト再コンパイルなしで単一または複数コンテキストへアトミック切替できます。

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
