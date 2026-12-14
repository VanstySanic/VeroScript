# 기능

함수는 매개변수 목록과 반환 유형이 있는 명명된 호출 가능 선언입니다. 함수는 모듈 범위에서 정의하거나 구조체, 클래스 또는 인터페이스의 멤버로 정의할 수 있습니다.

## 함수 선언

함수 선언에는 반환 유형, 이름, 매개변수 목록 및 본문이 포함됩니다.

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void`은 함수가 값을 반환하지 않음을 나타냅니다.

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## `main` 진입점

애플리케이션 진입점은 `int` 또는 `void`을 반환할 수 있으며 최대 하나의 `string[]` 매개 변수를 사용할 수 있습니다. `int` 반환 값은 프로세스 종료 코드가 됩니다. `void`는 `0`로 처리됩니다. 항목 매개변수는 참조, 가변 매개변수 또는 기본 매개변수일 수 없습니다.

```VeroScript
int main(string[] args)
{
	if (len(args) == 0)
	{
		return 2;
	}
	print(args[0]);
	return 0;
}
```

입력 모듈만 `main`을 제공할 수 있습니다. 라이브러리 모듈은 애플리케이션 진입점을 정의할 수 없습니다.

`int main`이 정상적으로 반환되거나 명시적인 반환 없이 닫는 중괄호에 도달하면 결과 코드는 반환된 값 또는 `0`입니다. `exit(n)`는 `main` 반환 값보다 우선하며 `exit(0)`는 여전히 스크립트가 명시적으로 종료를 요청했다고 기록합니다. 엔진 API의 경우 0이 아닌 `ExitCode` 자체가 엔진이 실패했다는 의미는 아닙니다. 호스트는 `bSuccess`, `ExitCode` 및 `bExitRequested`을 함께 검사해야 합니다.

함수 본문의 매개변수와 지역 변수는 일반 함수 및 블록 범위 규칙을 따릅니다.

## 매개변수 및 반환 값

인수는 선언 순서에 따라 매개변수와 일치됩니다. 해당 유형은 언어의 변환 규칙을 충족해야 합니다.

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

`return` 표현식의 유형은 함수의 반환 유형과 호환되어야 합니다. `void` 함수는 표현식 없이 `return`를 사용하여 실행을 조기에 종료할 수 있습니다.

## 기본 인수

매개변수는 기본값을 제공할 수 있습니다. 호출자가 해당 인수를 생략하면 선언된 기본 표현식이 사용됩니다.

```VeroScript
int clamp(int value, int minimum = 0, int maximum = 100)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

int main()
{
	print(clamp(120));
	print(clamp(-1, -10, 10));
}
```

기본 매개변수는 매개변수 목록에서 후행 시퀀스를 형성해야 합니다. 선택 매개변수 뒤에 필수 매개변수를 배치하지 마세요.

## 함수 오버로딩

동일한 이름을 가진 여러 함수는 매개변수 목록으로 구분될 때 하나의 범위에서 선언될 수 있습니다.

```VeroScript
int abs_value(int value)
{
	return value < 0 ? -value : value;
}

double abs_value(double value)
{
	return value < 0.0 ? -value : value;
}
```

함수가 호출되면 컴파일러는 이름, 인수 개수, 인수 유형 및 사용 가능한 변환을 사용하여 오버로드를 선택합니다. 여러 후보가 동일하게 일치하면 과부하 모호함으로 인해 컴파일이 실패합니다.

## 참조 매개변수

참조 매개변수를 사용하면 후행 `&`(`T&`, `const T&`)로 함수가 호출자가 소유한 객체를 수정할 수 있습니다. 호출자는 보통 인수를 그대로 전달하면 컴파일러가 참조를 자동으로 바인딩하며, 오버로드 중의성을 해소하기 위해 `&value`를 명시적으로 쓸 수도 있습니다.

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
}
```

VeroScript에는 범용 스크립트 포인터 타입이 없으며 참조는 포인터 연산을 지원하지 않습니다. 2단계 `const`, 명시적 `&x` 중의성 해소 및 오버로드 순위는 [참조](references.md)를 참조하세요.

## 반환 타입 추론 및 후행 반환 타입

자유 함수, 정적 메서드, 비가상 메서드 및 제네릭 함수는 `auto`, `auto&`, `const auto&` 또는 `decltype(auto)`로 반환 타입을 추론하거나 `auto name(...) -> ReturnType` 형식으로 명시적 후행 반환 타입을 선언할 수 있습니다.

```VeroScript
auto scale(int x) -> double
{
	return x * 1.5;
}

auto double_it(int x)
{
	return x * 2;
}

int GlobalCounter = 1;
decltype(auto) counter_ref()
{
	return (GlobalCounter);
}

int main()
{
	assert(double_it(3) == 6);
	assert(scale(2) == 3.0);
	counter_ref() = 9;
	assert(GlobalCounter == 9);
	return 0;
}
```

- 일반 `auto`는 참조와 최상위 `const`를 제거합니다. `decltype(auto)`는 참조 반환 수명 검사를 유지하면서 반환 식의 정확한 타입(참조 여부 포함)을 보존합니다.
- 도달 가능한 모든 `return` 문은 정확히 같은 타입으로 일치해야 하며, 본문이 비어 있거나 값 없는 `return`만 있는 경우 `void`로 추론됩니다.
- 단독 중괄호 목록(`return {3, 4};`), 단독 `null`/`nullptr`, `-> auto`, `auto main(...)`, 가상/인터페이스 메서드 및 네이티브 선언에서는 반환 타입 추론을 사용할 수 없습니다.

## 축약 제네릭 매개변수

일반 자유 함수와 비가상 메서드는 템플릿 매개변수의 축약 표기로 `auto`, `auto&` 또는 `const auto&` 매개변수를 사용할 수 있습니다.

```VeroScript
auto add_any(auto a, auto b)
{
	return a + b;
}

void bump_any(auto& value)
{
	value += 1;
}

int main()
{
	int n = 2;
	bump_any(n);
	assert(add_any(n, 4) == 7);
	assert(add_any(1, 2.5) == 3.5);
	return 0;
}
```

각 `auto` 매개변수는 독립적인 템플릿 매개변수를 도입합니다. `auto...`, `array<auto>` 같은 중첩 자리 표시자, 그리고 가상 메서드·`main`·생성자의 축약 `auto` 매개변수는 지원되지 않습니다.

## 타입 지정 가변 매개변수 대 매개변수 팩

함수는 `T... name`을 사용하여 하나의 요소 타입으로 구성된 동종 가변 인수 시퀀스를 선언할 수 있습니다.

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

함수 내에서 동종 타입 지정 가변 매개변수(`T... name`)는 `array<T>`로 작동합니다(따라서 이에 대한 `values...` 및 `sizeof...(values)`는 거부됩니다). 마지막 매개변수여야 하며 기본값을 가질 수 없고 참조가 될 수 없습니다(`T&...`는 템플릿 매개변수 팩 전용). 이기종 요소별 매개변수 팩(`template<typename... Ts> void f(Ts... args)`)과 폴드 식은 [제네릭](generics.md)을 참조하세요.

## 함수 값과 람다

함수는 값으로 전달될 수 있으며 람다는 익명 함수를 만들 수 있습니다. 함수 유형은 매개변수 목록과 반환 유형을 설명합니다.

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

int main()
{
	function(int) -> int increment = function(int value) -> int => value + 1;
	print(apply(increment, 41));
}
```

`fn`은 `function`의 약어 철자입니다. 함수 값과 람다, 일반 함수 및 멤버 함수에 대한 캡처 규칙은 전용 참조에서 다룹니다.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
