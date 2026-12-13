# VSWML과 VSWCSS

> 이 문서는 네이티브 `FMarkupProgram` 로딩 API를 설명합니다. VS import, 주석 Schema, Builder, 사용자 정의 속성/이벤트 및 형식화된 팩터리는 [프레임워크 가이드](Framework.md)를 참고하세요. 아래 제한은 해당 네이티브 API에 적용됩니다.

공개 API `VeroScriptGuiMarkup.h`로 마크업을 형식이 지정된 속성과 라우트 이벤트가 있는 `FWidget` 트리로 로드한 뒤 기존 컨텍스트에 연결합니다. 텍스트, 글꼴, 이미지, 사용자 그리기와 기본 컨트롤을 지원합니다. 네이티브 로더가 기본 등록하는 형식은 `Widget`뿐입니다. 내장 컨트롤과 형식이 지정된 속성·이벤트는 Schema를 지원하는 VS 컴파일 경로를 사용하거나 네이티브 형식 팩터리를 명시적으로 제공하세요. 마크업 형식은 특정 레이아웃 또는 그래픽 백엔드를 요구하지 않습니다.

## 로딩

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

반환된 루트를 `SetRoot`로 기존 `FContext`에 연결하고 `Update`가 성공한 뒤 렌더링하세요. 로딩 함수 자체는 창, 장치 또는 백엔드를 만들지 않습니다.

호스트가 진입 경로를 선택합니다. 내부 `src` 참조는 작업 디렉터리와 무관하게 선언 파일 기준으로 해석합니다. 사용자 `FMarkupReader`는 불투명한 모듈·리소스 ID를 사용할 수 있습니다. `GetDependencies`는 프런트엔드가 직접 읽은 소스의 불변 스냅샷을 공개하며 전이적 VS import는 Core가 관리합니다. 컴파일에 창이나 GPU가 필요하지 않습니다. `Create`마다 독립적인 위젯과 스크립트 상태가 생성되며 컴파일된 Program이 해제된 뒤에도 인스턴스는 유지됩니다. `FMarkupProgram::Create`를 통한 다시 로드와 다시 컴파일은 명시적이며 자동 핫 리로드나 상태 이전은 제공하지 않습니다. 스크립트 재컴파일 없이 외부 `.vswcss`를 핫 리로드하려면 `FContext::SwitchResourceSnapshotAtomic`을 사용하세요.

문자열로 전달하는 파일 시스템 경로는 UTF-8입니다. MSVC 소스나 생성된 매크로 정의에 비 ASCII 경로가 포함되면 `/utf-8`로 컴파일하세요.

## 마크업과 컴포넌트

- UTF-8, 단일 루트, 대소문자를 구분하는 XML 형식 문법으로 따옴표 속성, 주석, CDATA, 다섯 가지 XML 명명 엔터티 및 숫자 엔터티를 지원합니다. `bind:`와 `on:`은 내장되어 있으므로 `xmlns`를 선언하지 마세요.
- 등록된 모든 위젯은 일반 인스턴스 루트가 될 수 있습니다. 모든 위젯은 여러 자식을 가질 수 있으며 쌍 태그와 자체 닫힘 태그는 동일합니다.
- 루트 지시문: 여러 `import`/`style`, 최대 하나의 `script`. `.vswml` 가져오기는 컴포넌트를 포함해야 하며 `.vs` 가져오기는 스크립트를 포함합니다. `style`은 `src` 또는 인라인 내용을 허용합니다. 위젯 내부에 중첩된 지시문은 거부됩니다.
- 원래 속성 이름과 Mark를 모두 사용할 수 있습니다(예: `Width`/`width`, `HitTest`/`hit-test`). 동일 속성의 중복 표기는 거부됩니다. ML은 소문자 `id`와 `class`를 예약하며 값은 대소문자를 구분합니다.
- 일반 속성은 고정 리터럴입니다. `bind:gap="ReadGap"` 또는 `bind:gap="{ Count + 1 }"`은 getter를 설치합니다. `on:pointer-down="Increment"` 또는 `on:pointer-down="{ Count = Count + 1; }"`은 처리기를 설치합니다. 중괄호 안 코드는 일반 VS 식/문장을 사용합니다.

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

`type`은 정규화된 VS 형식 이름이며 짧은 이름과 선택적 `mark`가 태그가 됩니다. 컴포넌트는 정확히 하나의 `template`을 가집니다. `base`는 가져온 ML 컴포넌트나 등록된 네이티브 팩터리를 참조할 수 있습니다. 템플릿과 스타일은 기반에서 파생으로 전개되며 재귀 템플릿/상속은 거부됩니다. 이는 프런트엔드 템플릿 상속이며 임의 VS/ML 클래스 내보내기/상속 프로토콜이 아닙니다.

컴포넌트 템플릿은 비공개 ID, 스타일, 스크립트 범위를 가집니다. 페이지는 컴포넌트 루트만 볼 수 있고 내부는 볼 수 없습니다. `FMarkupProgram::Find(componentRoot, "content")`로 컴포넌트 범위를 조회합니다. 사용 지점에 추가한 자식은 선언 범위를 유지합니다. 네이티브 팩터리의 기존 내부 자식도 비공개입니다. 생성 후 임의 네이티브 `AddChild` 호출은 자동으로 ML 범위 소속을 추가하지 않습니다. 중복 ID는 원자적 ID 변경을 포함해 실패합니다.

## 스타일과 속성

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

선택자: 원래 형식/Mark, `*`, `.class`, `#id`, 복합, 자손, `>`, 쉼표 목록. 상태: `:root`, `:hover`, `:active`, `:focus`, `:focus-within`, `:disabled`, `:checked`, `:read-only`. 상태는 입력 전달 후 `Update`에서 갱신됩니다. 정규화된 Platform 취소, 포커스/수명 주기, 초기화 이벤트를 전달하세요. 입력 초기화는 GUI 상태를 지웁니다.

우선순위: 기본값 → 테마 → 템플릿 스타일 → 사용 지점 스타일 → 로컬 리터럴/getter. 같은 범위에서는 ID, 클래스/상태, 형식 명시도를 비교한 뒤 소스 순서를 따릅니다. 범위 우선순위는 서로 다른 범위 사이의 명시도 비교보다 먼저 적용합니다. `FMarkupProgram::SetTheme`은 인스턴스 런타임의 테마를 설정하거나 제거합니다. `SetClasses`/`SetId`는 다음 업데이트에 반영됩니다. CSS에는 스타일을 허용한 속성만 사용할 수 있습니다. 기본 속성은 getter 바인딩을 제공하며 컴파일러는 구체적인 컨트롤에서 `GuiProperty` 스키마로 일반 값과 바인딩 가능한 `Attribute` 속성을 구분합니다.

| 원래 이름 | CSS Mark | CSS 허용 |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | 예 |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | 예 |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | 아니요(ML/로컬 구성 전용) |

길이는 숫자, `px`/`dp`, 백분율, `auto`를 허용하며 각 속성의 검증을 따릅니다. Padding은 음수가 아닌 1~4개 픽셀 길이를 받습니다. Background는 16진수 RGB/RGBA, `rgb`/`rgba`, 기본 색상 이름을 받으며 sRGB를 네이티브 선형 RGBA로 변환합니다. 파싱은 프로세스 로캘을 바꾸지 않습니다. 사용자 정의 속성은 부모의 계산된 값을 상속하며 중첩 대체를 포함한 `var(--name, fallback)`을 지원합니다. 누락된 변수, 순환, 잘못된 결과 형식은 소스 위치와 함께 보고됩니다. 변수 상속은 같은 ML 런타임 안에서만 이루어지며 타이포그래피는 아래 규칙대로 상속하고 다른 일반 속성에는 HTML 상속 규칙을 적용하지 않습니다.

미지원 선택자, 임의 RCSS, `!important`, `@` 규칙 및 `@keyframes` 기반 키프레임 CSS 애니메이션은 진단됩니다(0.6.1에서는 선언적 VSWCSS `transition`을 지원합니다). 알 수 없는 컨트롤/속성/이벤트와 원시 텍스트 노드는 오류입니다. `Set`은 로컬 getter를 교체하고 `Clear`는 로컬 소스를 제거해 이전 getter를 복원하지 않고 현재 스타일/기본값을 드러냅니다. getter 오류는 업데이트를 실패시킵니다.

## 선택적 VS 스크립트

`-DVEROSCRIPT_GUI_SCRIPTING=ON`으로 빌드하고 `VeroScript::GuiScript`를 링크합니다. 호스트의 `VeroScriptCpp` 대상을 재사용하거나 `CMAKE_PREFIX_PATH`에서 일치하는 C++ Runtime SDK를 찾습니다. 정적 마크업/스타일에는 Core 의존성이 필요하지 않습니다. 일반 VS 임베딩과 동일하게 `FMarkupScriptOptions.Engine`을 구성한 뒤 `MakeMarkupScriptFactory(options)`를 `Program->Create`에 전달하세요.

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

인라인 스크립트에는 클래스 멤버를 작성합니다. 페이지는 독립 상태 객체를 받고 컴포넌트 상태는 `VS::Gui::Widget`을 상속해 기존 네이티브 컴포넌트 루트를 참조합니다. 전체 트리를 만든 뒤 스크립트 상태를 생성하고 getter/이벤트를 설치합니다. 생성자에서 초기화된 `elements`를 조회할 수 있지만 마운트와 레이아웃은 아직 완료되지 않았습니다. 바인딩은 일반 캐시/의존성/읽기 전용 규칙에 따라 매 `Update`에서 갱신됩니다.

일반 페이지는 `<script src="logic.vs" type="App::Logic" />`을 사용할 수 있습니다. 생성된 `context`는 해당 클래스의 인스턴스이며 공개 멤버가 무수식으로 해석되고 지역 변수 가리기가 정상 적용되며 VS 접근 규칙이 유지됩니다. 상태가 없는 식은 스크립트 블록 없이 동작합니다. 호스트는 스크립트 블록 대신 `Create`의 세 번째 인수로 `IMarkupScriptContext`를 제공할 수 있으며 두 방식은 공존할 수 없습니다. 컴포넌트는 자체 컨텍스트를 사용합니다.

내장 이름은 `self`, `context`, `elements`이며 처리기는 `sender`, `event`, `arg0`/`arg1`도 받습니다. 인라인 `context`는 현재 상태이고 컴포넌트의 `this`는 기본 `GetX`/`SetX`/`ClearX` 메서드를 공개합니다. `elements.Find(id)`는 null을 반환할 수 있고 `Require(id)`는 없으면 실패합니다. 뷰는 위젯을 약하게 참조합니다. 이름 있는 getter/처리기는 `@GuiMethod`가 필요하며 원래 이름과 선택적 Mark 모두 동작합니다. GUI 주석 이름과 옵션 이름은 ASCII 대소문자를 구분하지 않지만 Core 주석 이름은 기본적으로 구분하며 `find_arguments(name)`은 저장된 정확한 표기와 일치해야 합니다. Mark 값도 대소문자를 구분합니다. 라우팅 처리기는 인수 없음, `Event`, `Widget` sender 또는 sender와 `Event`를 받으며 `void`를 반환합니다. 사용자 정의 `GuiEvent` 대리자는 컴파일러 경로에서 선언된 매개변수와 반환 형식을 유지합니다.

`Event`는 Target/CurrentTarget, X/Y/DeltaX/DeltaY/Pressure, Type/Key/ScanCode/Button/Modifiers/Buttons, PointerId/DeviceId/WindowId/TimestampNanoseconds, Text/SelectionStart/SelectionLength, Repeat/Synthetic을 노출합니다. 숫자는 Platform 계약을 따릅니다. `StopPropagation`, `StopImmediatePropagation`, `PreventDefault`는 동기 전달 중에만 유효합니다. 보관된 이벤트는 입력 데이터와 약한 위젯 참조만 유지합니다.

일반 표준 라이브러리 식이 동작합니다. `attribute.vs`를 가져온 뒤 `{ Value.get() }`으로 `std::attribute<double>`을 읽고 이벤트에서 `Value.set(...)`을 호출할 수 있습니다. 현지화와 서식 지정은 일반 VS 호출과 호스트 Core 서비스를 사용하며 암시적 ML 현지화 키 문법은 없습니다.

ML `import` 지시문은 제공된 리더를 사용하며 `ReadMarkupFile`은 파일 시스템 상대 참조만 해석합니다. ML에서 표준 라이브러리를 가져오려면 이를 해석하는 리더를 제공하거나 외부 VS 파일에서 일반 Core import를 수행하세요.

엔진 구성은 일반 임베딩 수명 요구 사항을 유지합니다. 기존 `ModuleEnvironment` 카탈로그는 게시된 환경을 변경하지 않고 Gui 바인딩과 합성됩니다. 컴파일, 생성, 호출, 소멸은 소유 스레드 작업입니다. 다른 스레드에서 마지막 참조가 해제되면 호스트 종료 전에 생성 스레드에서 `CollectMarkupScripts`를 호출하세요.

네이티브 팩터리는 하위 노드를 포함하여 소유 스레드에서 새로 만든 위젯을 반환해야 합니다. 이미 초기화되었거나 기존 ML 인스턴스에 속한 노드는 거부합니다. 바인딩 식/블록에서는 `self`, `context`, `elements`, `sender`, `event`, `arg0`, `arg1`이 예약 이름이며 지역 변수, lambda 매개변수, foreach/catch 변수, 지역 형식 별칭에서 재선언할 수 없습니다.

## 지원 범위

GuiWidget/GuiProperty/GuiEvent 스키마, 빌더, 구운 아티팩트, 직접 ML 가져오기, CLI 미리 보기를 사용할 수 있습니다. 기본, 컬렉션, 탐색 컨트롤과 모달 대화 상자를 제공합니다. 선택적 에디터 연동은 별도 가이드에서 설명합니다. GUI가 활성화된 CLI는 `gui-check`, `gui-compile`, `gui-preview`를 등록합니다. 명령과 형식화된 팩터리는 [프레임워크 가이드](Framework.md)를 참고하세요. 미지원 기능은 조용히 HTML/RML로 대체되지 않습니다.

입력 예제로 [카운터](../../../../Examples/Markup/counter.vswml), [컴포넌트](../../../../Examples/Markup/card.vswml), [공유 스타일](../../../../Examples/Markup/layout.vswcss)을 사용하세요. 이 예제들은 통합 Resources 문서에 포함되며 기능 SDK 아카이브에 예제 디렉터리가 있다고 가정하지 마세요.

## C++에서 후보를 검증하거나 스타일시트 교체

<a id="native-gui-validation"></a>

`VeroScriptGuiContext.h`에 `ValidateCandidate`와 `ReplaceStyleSheet`가 선언된 GUI SDK를 사용합니다. GUI 소유 스레드가 대기 중일 때 현재 `FContext`에 대해 `ValidateCandidate`를 호출합니다. 후보를 별도 컨텍스트에서 준비하고 그 컨텍스트의 `Update`를 호출해 레이아웃을 확인합니다. 콜백이 실행되는 동안 탑재된 트리와 구독은 읽기 전용입니다. 현재 트리의 속성은 상속된 속성을 포함해 확정된 값만 읽습니다. 확정된 값이 없으면 `gui.binding_uninitialized`가 반환됩니다. 거짓을 반환하면 후보가 거부됩니다. 검증이 끝나고 성공한 뒤 호스트가 새 컨텍스트로 전환합니다.

스타일만 갱신하려면 원래 소스 식별자를 사용해 `FStyleSheet::Compile` 또는 `CompileTyped`로 교체할 시트를 컴파일합니다. 시트가 연결된 선언 범위를 `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)`에 전달합니다. 마크업 범위는 루트에서 `GetDeclarationScope()`로 얻습니다. 범위와 식별자는 연결된 시트 하나를 가리켜야 합니다. 교체한 캐스케이드를 먼저 검증하므로 거부하면 기존 시트가 유지됩니다. 성공 후 렌더링 전에 `Update`를 호출합니다. 기존 위젯을 재사용하며 일반 레이아웃과 포커스 규칙이 적용됩니다.

## 텍스트, 글꼴, 이미지 및 그리기

Text는 UTF-8 문자열이며 attribute 바인딩을 지원합니다. RML로 해석하지 않고 ML 본문이나 혼합 인라인 태그는 지원하지 않습니다. 글꼴·텍스트 스타일·방향·언어는 부모를 상속합니다. Direction은 문단 기본 방향 auto/ltr/rtl이며 auto는 첫 강한 방향 문자를 사용하고 없으면 LTR입니다. Language는 성형 언어만 정합니다. RmlUi는 혼합 방향을 배치하며 UTF-8 값과 선택 인덱스는 논리 순서를 유지합니다. ML의 `Direction="auto" Language="ar"`와 CSS의 `direction: auto; language: ar;`는 같은 속성이며 left/right는 물리 방향입니다.

[GUI 프레임워크 계약 — 텍스트, 글꼴, 이미지 및 그리기](Framework.md#image-resources)을 참조하세요.

기본 콘텐츠 레이아웃은 이미지, 텍스트, 자식 위젯 순서이며 속성을 변경하거나 트리를 재구성해도 이 순서를 유지합니다.

Image, BackgroundImage, MaskImage getter는 직접 값과 바인딩 값 모두 해석된 식별자/URL을 반환하므로 다른 모듈로 전달해도 리소스 기준이 바뀌지 않습니다.

[GUI 프레임워크 계약 — 텍스트, 글꼴, 이미지 및 그리기](Framework.md#compositor-properties)을 참조하세요.

[Framework](Framework.md)

| 속성 | CSS 이름 | 스타일 지정 |
| --- | --- | --- |
| Text, Image | text, image | 불가 |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | 가능 |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | 가능 |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | 가능 |
| CornerRadius, ClipContent | border-radius, clip-content | 가능 |
| BorderWidth, BorderColor | border-width, border-color | 예 |
| Cursor | cursor | 예 |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | 가능 |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | 가능 |

[GUI 프레임워크 계약 — 텍스트, 글꼴, 이미지 및 그리기](Framework.md#native-resource-services)을 참조하세요.

Cursor의 형식은 `VS::Gui::Cursor`입니다. ML에서는 `Cursor="pointer"`, CSS에서는 `cursor: pointer`를 사용합니다. 상속과 Attribute 바인딩을 지원합니다. `Auto`는 컨트롤의 기본 동작을 선택하고 `None`은 커서를 숨깁니다. 포인터 서비스와 창 경계 알림은 [Framework](Framework.md)을 참조하세요.

사용자 속성은 `--`로 시작합니다. `var(--name, fallback)`은 상속 값이나 중첩 가능한 fallback을 사용합니다. 다음 gap은 8 pixels이며 `--space`를 제거하면 fallback인 4 pixels를 사용합니다.

```css
:root
{
	--space: 8px;
	gap: var(--space, 4px);
}
```

## 선언적 컬렉션, 트랜지션 및 외부 CSS 핫 리로드 (0.6.1)

- **선언적 가상화 컬렉션**: `ListView`, `TableView`, `TreeView`는 ML 속성 `bind:items`, `item-template`, `row-height`, `overscan` 및 다중 선택 속성(`selection-mode`, `selected-keys`, `on:selected-keys-changed`)을 지원합니다.
- **포커스, 레이블 및 모달 속성**: 위젯은 `label-for`, 로컬 `tab-index`, 모달 `initial-focus` / `default-action` / `cancel-action`을 지원합니다. `Grid`는 ML과 VSWCSS에서 `column-tracks`, `row-tracks`, `breakpoints`를 지원합니다.
- **선언적 VSWCSS 트랜지션 및 외부 CSS 핫 리로드**: VSWCSS는 애니메이션 가능한 프레젠테이션 속성(2D `transform` 포함)에 대해 `transition`(`FStyleTransition`)을 지원합니다. `<style src="..." />`로 참조된 외부 `.vswcss` 파일은 `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic`을 통해 스크립트 재컴파일 없이 하나 이상의 컨텍스트에 원자적으로 교체할 수 있습니다.

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
