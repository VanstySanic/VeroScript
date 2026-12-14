# 제네릭

제네릭을 사용하면 타입이나 함수가 선언에 타입 및 값 매개변수를 사용하고 사용 위치에서 구체적인 인수를 대입할 수 있습니다. VeroScript는 `where` 인터페이스 제약, 후행 `requires (...)` 컴파일 타임 제약, 재사용 가능한 `concept` 선언과 함께 제네릭 구조체, 클래스, 인터페이스 및 함수를 지원합니다.

## 일반 유형

유형 이름 뒤의 꺾쇠 괄호 안에 유형 매개변수를 선언하십시오.

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

후행 유형 매개변수는 기본 유형을 가질 수 있으며 기본값은 이전 유형 매개변수를 참조할 수 있습니다. 명시적 유형 인수는 접두사를 형성합니다. 이후의 인수는 컨텍스트 또는 호출 인수에서 추론될 수 있습니다. 제네릭 클래스, 구조체 및 내장 `pair`는 생성자 또는 집계 인수로부터의 **클래스 템플릿 인수 추론(CTAD)**도 지원합니다(예: `Duo("score", 10)`은 `Duo<string, int>`로 추론되고, `pair(1, "x")` / `pair{1, "x"}`는 `pair<int, string>`으로 추론됨).

## 일반 함수

함수 이름 뒤에 함수 유형 매개변수를 선언합니다.

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

인수가 충분한 정보를 제공하는 경우 형식 인수를 생략할 수 있습니다. 특정 유형을 선택해야 하는 경우 이를 명시적으로 제공하십시오.

`template<T>`은 읽을 수 있는 일반 선언의 또 다른 철자입니다. 유형 또는 함수 이름 뒤에 `<T>`이 오는 것과 동일한 일반 규칙을 따릅니다.

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## 유형 제약

유형 매개변수에서 인터페이스 계약을 요구하려면 `where`을 사용하십시오.

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

유형 매개변수에는 여러 인터페이스 제약조건이 있을 수 있습니다.

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

제약 조건은 컴파일 타임에 확인됩니다. 제네릭 함수를 호출하거나 제네릭 유형을 인스턴스화하는 데 사용되는 구체적인 유형은 선언된 모든 제약 조건을 충족해야 합니다.

인터페이스 형식 별칭이나 별칭 체인도 제약 조건으로 사용할 수 있습니다. `using Readable = IReadable;` 선언 후 `where T : Readable`을 쓸 수 있습니다. `IBox<int>` 같은 구체적인 제네릭 인터페이스의 별칭도 지원합니다. 별칭은 선언이 속한 모듈에서 해석되며, 구체적인 형식은 해석된 인터페이스를 구현해야 합니다.

## 컴파일 타임 제약 (`requires`), `concept` 및 `if constexpr`

VeroScript는 인터페이스 제약, 컴파일 타임 부울 제약, 재사용 가능한 구조적 컨셉, 그리고 본문 수준의 컴파일 타임 분기를 구분합니다.

| 구문 | 역할 | 예시 |
| --- | --- | --- |
| `template<...>` 또는 이름 뒤 `<...>` | 타입 및 값 템플릿 매개변수 선언 | `template<T, int N>` 또는 `readBlock<T, int N>` |
| `template<Concept T>` | 단일 매개변수 컨셉 제약 단축 구문 | `template<Addable T>` 또는 `combine<Addable T>` |
| `where` | 인터페이스 준수 요구 | `where T : IReader` |
| `requires (...)` | 컴파일 타임 `bool` 식으로 후보 필터링 | `requires (N > 0 && N <= 64)` |
| `concept` | 재사용 가능한 컴파일 타임 제약 또는 식 검사에 이름 부여 | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | 이미 선택된 본문 내부에서 컴파일 타임 분기 선택 | `if constexpr (std::Hashable<T>) { ... }` |

### 후행 `requires (...)` 절

제네릭 자유 함수, 메서드 템플릿, 제네릭 클래스, 구조체 및 인터페이스는 `where` 뒤(그리고 메서드 한정자나 상속 목록 뒤)에 선택적 후행 `requires` 절을 받을 수 있습니다.

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- 조건식은 컴파일 타임 `bool`로 평가되어야 합니다(정수는 암묵적으로 변환되지 않습니다). 표준 단락 평가(`&&`, `||`, `!`)가 적용되므로 `requires (N != 0 && 64 / N > 0)`는 `N == 0`일 때 안전하게 `false`로 평가됩니다.
- 조건 전체가 단일 컨셉 참조일 때는 바깥 괄호를 생략할 수 있습니다(`requires Readable<T>`).
- 제약은 `where` 먼저, 그다음 매개변수 목록의 컨셉 단축 구문을 왼쪽에서 오른쪽으로, 마지막으로 후행 `requires` 순서로 검사합니다. 제약이 `false`이면 본문을 인스턴스화하지 않고 후보에서 제외하므로 다른 유효한 오버로드가 선택될 수 있습니다.
- **v1 범위 경계**: 독립형 전위 `requires` 절, 별칭 템플릿 제약, 비템플릿 선언의 제약, 그리고 다른 `requires` 절로만 구분되는 동일한 시그니처의 두 오버로드 선언은 현재 지원되지 않습니다.

### `concept` 선언과 `requires(T x) { ... }` 검사

타입이나 값 매개변수에 대한 재사용 가능한 제약에 이름을 붙이려면 `concept`를 사용합니다. `requires(params) { ... }` 식은 식의 유효성을 검사하고 선택적으로 `{ expr } -> ExpectedType;`으로 정확한 결과 타입을 검사합니다.

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- `template<T> concept Name = ...;`와 `concept Name<T> = ...;` 모두 지원됩니다.
- `concept`와 `requires`는 문맥적 키워드입니다. 제약 위치 밖에서는 `concept`나 `requires`라는 이름의 일반 함수, 변수, 타입이 계속 유효합니다.
- 컨셉 프로브는 생성자, 메서드 또는 호스트 콜백을 실행하지 않고 식의 유효성과 접근성만 검사합니다.
- 내장 컨테이너 키 컨셉(`std::Equatable<T>` 및 `std::Hashable<K>`)은 [컨테이너](containers.md)를 참조하세요. 컴파일 타임 타입 조회 및 변환(`std::traits`)은 [컴파일 타임 타입 특성](../standard-library/traits.md)을 참조하세요.

## 가변 매개변수 팩 및 폴드 식

템플릿 선언은 타입(`typename... Ts`, `class... Ts`, `Concept... Ts` 또는 이름 뒤 `<Ts...>`), 컴파일 타임 값(`int... Ns`), 함수 매개변수(`Ts... args`, `Ts&... refs`)에 대한 후행 **매개변수 팩**을 지원합니다.

- **팩 크기 및 확장**: `sizeof...(Ts)`와 `sizeof...(args)`는 컴파일 타임 요소 개수로 평가됩니다. 뒤에 `...`가 붙은 패턴은 요소별로 확장됩니다(예: `forward(args...)`, `array<int>{args...}`, `Point{xs, ys}...`).
- **4가지 폴드 식 형식**(항상 괄호로 감싸야 함):
  - 단항 왼쪽 폴드: `(... op pack)` — 예: `10, 3, 2`에 대한 `(... - xs)`는 `((10 - 3) - 2) == 5`.
  - 단항 오른쪽 폴드: `(pack op ...)` — 예: `10, 3, 2`에 대한 `(xs - ...)`는 `(10 - (3 - 2)) == 9`.
  - 이항 왼쪽 폴드: `(init op ... op pack)` — 예: `(20 - ... - xs)`는 `(((20 - 10) - 3) - 2) == 5`.
  - 이항 오른쪽 폴드: `(pack op ... op init)` — 예: `(xs - ... - 20)`은 `(10 - (3 - (2 - 20))) == -11`.
- **빈 팩**: 단항 `&&`는 `true`로, 단항 `||`는 `false`로 폴드되며, 이항 폴드는 `init`을 한 번 평가합니다. 빈 단항 산술 폴드는 거부됩니다.
- **타입 지정 가변 매개변수와의 구분**: 동종 타입 지정 가변 매개변수 `int... xs`는 인수를 `array<int>`로 수집하며(`xs...`와 `sizeof...(xs)` 미지원), 템플릿 매개변수 팩 `Ts... xs`는 각 이기종 인수를 독립적으로 확장합니다.

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## 일반 멤버 및 인터페이스

제네릭 유형은 인터페이스 또는 제네릭 기본 유형을 상속할 수 있으며 인터페이스 자체에는 유형 매개변수가 있을 수 있습니다.

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

제네릭 선언의 멤버는 여전히 액세스 제어, 가상 메서드, 오버로드 및 정적 멤버에 대한 일반 규칙을 따릅니다. 일반 정적 멤버는 각 구체적인 유형에 대해 독립적인 저장소를 갖습니다. [정적 멤버](static-members.md)를 참조하세요.

## 유형 매개변수의 경계

형식 매개 변수는 컴파일러가 해당 선언에서 설정할 수 있는 작업에만 사용할 수 있습니다. 인터페이스 메서드를 호출하거나 제한된 멤버에 액세스하기 전에 `where` 제약 조건을 추가하세요. 선언되지 않은 암시적 멤버에 의존하지 마세요.

`T::member` 같은 정규화된 정적 접근은 구체 형식을 대입한 뒤 검사하며 해당 형식에 접근 가능한 정적 필드나 메서드가 있어야 합니다. 접근, 오버로드, const/참조 규칙도 적용됩니다. 자기 형식, 별칭, 필드 기본값 예제는 [정적 멤버](static-members.md)를 참고하세요.

중첩 형식, 지역 선언, 접근 규칙 및 단계별 제네릭 인수는 [형식 범위](scope.md)를 참조하세요.

## 메서드 템플릿과 값 매개변수

`T`, `typename T`, `class T`는 같은 형식 매개변수 선언입니다. 인스턴스 메서드, static 메서드, 본문이 있는 비가상 인터페이스 보조 메서드는 자체 매개변수를 가질 수 있습니다. 내부 매개변수는 외부 이름을 가릴 수 없으며 메서드 템플릿에 virtual, override, final을 지정할 수 없습니다.

값 매개변수는 bool, 고정 너비 정수, 스크립트 또는 등록된 호스트 열거형을 지원합니다. `template<typename T, T Value>`처럼 앞선 형식에 의존할 수 있습니다. 예: `template<typename T, int Count = 4> struct Buffer { T values[Count]; };`. 값은 변경할 수 없는 컴파일 시간 상수입니다. 순수 스칼라 식, 검사된 캐스트, 열거형 멤버, 평가 가능한 const 초기화만 사용하며 조건을 만족하는 [constexpr 함수](../language-reference/constexpr.md)를 평가할 수 있습니다. 다른 함수나 호스트 콜백은 실행하지 않습니다. 오버플로, 0 나누기, 범위 초과, 열거형 식별 불일치는 오류입니다. 고정 배열 길이는 구체화 후 검사합니다.

기본값 이후의 자체 매개변수는 모두 기본값이 필요합니다. 기본값은 선언 위치에서 바인딩되며 외부 및 앞선 매개변수를 참조할 수 있습니다. 호출은 명시적 접두 인수, 인수 형식 구조의 추론, 기본값 순서로 처리합니다. 실행 시간 수치로 값 매개변수를 추론하지 않습니다.

`box.echo<string>("x")`는 템플릿을 명시적으로 선택하고 `box.echo("x")`는 추론을 허용합니다. `f<>()`는 템플릿 후보만 고려합니다. 변환 품질을 먼저 비교하며 같으면 일반 후보가 우선합니다. 나머지는 증명 가능한 구조적 구체성만 비교하고 결정할 수 없으면 모호성 오류를 냅니다. 형식 조회는 자체 전체 매개변수 수의 정확한 일치를 기본값 보완보다 우선합니다.

`identity<int>`, `box.echo<string>`, static 메서드 참조는 callable을 만듭니다. 명시적 fn 대상 시그니처도 추론을 돕습니다. 동적 문자열 이름은 열린 메서드 템플릿을 자동 구체화하지 않습니다. 클래스 외부 정의는 각 owner와 메서드에 template 헤더를 사용하고 위치로 대응하며 기본값을 반복하지 않습니다.

[method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs), [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs)를 참조하세요. Core VM/Mixed/JIT 또는 Core AOT를 사용합니다. 독립 소스 내보내기는 지원하지 않는 템플릿을 출력 전에 진단합니다. 컴파일된 라이브러리는 원본 소스 없이 새로운 인수를 쓸 수 있도록 열린 선언을 보존합니다. 리플렉션 조회만으로 실행 본문을 만들지 않습니다.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-basics/generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
