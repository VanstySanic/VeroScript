# 참조 및 참조 의미론

참조는 기존 저장 위치 또는 핸들 슬롯의 별칭을 지정합니다. 독립적인 개체를 생성하지 않으며 별칭을 지정한 개체를 소유하지 않습니다. VeroScript 참조는 매개변수, 로컬 별칭, 범위 반복, 요소 액세스, 참조 반환 및 람다 참조 캡처에 사용됩니다. 이는 범용 스크립트 포인터가 아니며 포인터 산술을 지원하지 않습니다.

## 참조 매개변수

참조 매개변수는 후행 `&`로 선언합니다. 호출자는 보통 접두사 없이 인수를 직접 전달하며, 선택된 매개변수가 참조일 때 컴파일러가 참조를 자동으로 바인딩합니다.

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
	print(value);
	return 0;
}
```

### 명시적 `&x` 중의성 해소

호출 지점에서 `&expression`을 작성하여 해당 인수가 반드시 참조 매개변수에 바인딩되어야 함을 명시할 수 있습니다.

- `&x`는 값 전달 매개변수와 저장 공간이 없는 임시 값을 거부합니다(또한 호출 인수에만 적용되며 연산자 식에는 적용되지 않습니다).
- 동일한 정확한 타입에 대해 값 전달 오버로드 `f(T)`와 참조 오버로드 `f(T&)`가 모두 있을 때 `f(x)`는 값 전달 `f(T)`를 우선하며(`x`를 수정하지 않음), `f(&x)`는 참조 오버로드 `f(T&)`를 모호함 없이 선택합니다.
- `f(x)`와 `f(&x)`가 같은 선언으로 해석되면 동일한 기본 슬롯에 바인딩되며 동일한 템플릿 인스턴스화를 선택합니다.

`increment(value)` 같은 일반 호출이 `int&`에 자동으로 바인딩되므로 호출자는 `T&`를 받는 함수가 호출자의 변수에 값을 다시 쓸 수 있음을 인지해야 합니다. 오버로드 집합에 `f(int&)`와 `f(double)`이 모두 있을 때 `int` 변수 `a`로 `f(a)`를 호출하면 `double`로의 숫자 변환보다 정확 일치인 `int&`가 우선됩니다. `a`를 수정하지 않고 값 전달 오버로드를 강제하려면 `f(cast<double>(a))`로 작성하세요.

## 읽기 전용 참조 및 2단계 `const`

스칼라나 구조체 같은 값 타입에서 `const T&`(및 `T const&`)는 읽기 전용 참조입니다. `const` 변수, 가변 변수, 또는 임시/변환된 값(호출 범위의 임시 슬롯 생성)에 바인딩할 수 있습니다.

```VeroScript
int read_value(const int& value)
{
	return value;
}

int main()
{
	const int value = 42;
	print(read_value(value));
	print(read_value(10 + 5));
	return 0;
}
```

클래스 핸들(`class C`)에서는 `const`가 대상 객체와 핸들 슬롯에 독립적으로 적용됩니다.

| 매개변수 타입 | 객체 필드 수정 가능 여부 | 호출자 핸들 슬롯 재바인딩 가능 여부 |
| --- | --- | --- |
| `C&` | 예 | 예 |
| `C const&` | 예 | 아니오 |
| `const C&` | 아니오 | 예 |
| `const C const&` | 아니오 | 아니오 |

가변 핸들 `C`를 `const C const&`에 전달하면 컴파일러는 호출자의 가변 핸들 슬롯을 직접 차용하지 않고 호출 범위의 읽기 전용 임시 슬롯으로 한 번 변환합니다(지역 `const C const&` 초기화와 일관). 다른 가변 핸들을 통한 원본 객체의 변경은 계속 보이지만, 호출 중 호출자의 원래 `C` 변수를 재바인딩해도 매개변수의 대상은 바뀌지 않습니다. `const C` 변수를 전달하면 원래 슬롯을 직접 차용합니다.

변경 가능한 참조는 `const` 개체나 `const` 참조 반환에 바인딩할 수 없습니다. 함수가 객체만 검사하면 되는 경우 `const T&`(또는 `const C const&`)를 선호하세요.

### 0.6.1 `ref` 구문에서 마이그레이션

`ref` 키워드와 `ref x` 호출 표식은 0.7.1에서 제거되었습니다. 선언과 호출을 다음과 같이 변경하세요.

| 0.6.1 구문 | 0.7.1 대체 구문 | 비고 |
| --- | --- | --- |
| `ref T` (값 타입 또는 클래스) | `T&` | 가변 슬롯 참조. |
| `const ref T` (스칼라 / 구조체) | `const T&` | 읽기 전용 값 참조. |
| `const ref C` (클래스 핸들) | `C const&` | **주의:** 0.6.1에서 `const ref C`는 `C` 객체를 가변으로 유지하면서 핸들 슬롯만 고정했습니다. 객체와 슬롯 모두 읽기 전용으로 만들려는 경우에만 `const C const&`를 사용하세요. |
| `f(ref x)` | `f(x)` 또는 `f(&x)` | 자동 바인딩 `f(x)`가 기본이며, 명시적 중의성 해소가 필요할 때 `f(&x)`를 사용하세요. |
| `catch (ref E e)` | `catch (E& e)` | 참조 예외 바인딩. |

## 로컬 참조 별칭

지역 변수는 기존 객체에 대한 별칭으로 선언될 수 있습니다.

```VeroScript
int main()
{
	int value = 1;
	int& alias = value;
	const int& view = value;

	alias = 2;
	print(view);
	return 0;
}
```

`alias` 및 `view`은 모두 `value`의 스토리지를 참조합니다. 참조 변수는 독립 개체가 되지 않으며 해당 대상을 복사하지 않습니다.

## 범위 반복의 참조

일반 범위 변수는 요소 값을 받습니다. 구조체와 같은 값 유형의 경우 루프 변수를 수정해도 원래 컨테이너에 다시 쓰지 않습니다.

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

`T&`을 사용하여 루프 변수를 원래 요소의 별칭으로 만듭니다.

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

배열, 고정 크기 기본 배열, 데크 및 맵 값은 참조 범위 반복을 지원합니다. 읽기 전용 컬렉션에는 `const T&`을 사용합니다.

맵 반복에 키와 값이 모두 필요한 경우 `pair<K, V>&`을 사용하세요. 값만 필요한 경우 `V&`을 반복합니다.

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## 요소 참조

배열이나 맵 요소는 참조 인수로 직접 전달될 수 있습니다.

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

요소 참조는 요소를 복사하지 않으므로 이를 통해 변경된 내용은 호출 후에도 원래 컨테이너에 유지됩니다. 중첩된 필드와 요소 경로는 경로의 모든 개체가 유효한 한 참조를 생성할 수도 있습니다.

## 참조 반환

함수는 변경 가능하거나 읽기 전용 참조를 반환할 수 있습니다. 참조 반환 표현식은 할당 가능한 lvalue로 유지되며 증분되거나 다른 참조에 바인딩될 수 있습니다.

```VeroScript
int Counter = 1;
array<int> Values = array<int>();

int& counter_ref()
{
	return Counter;
}

int& first_value()
{
	return Values[0];
}

const int& read_counter()
{
	return Counter;
}

int main()
{
	Values.push(40);
	counter_ref() += 4;
	first_value() += 2;
	print(read_counter());
	return 0;
}
```

참조 반환은 유효한 상태로 유지되는 저장소를 가리켜야 합니다. 전역, 컨테이너 요소, 개체 필드 또는 기존 참조를 반환할 수 있습니다. 스택 저장이 함수로 끝나는 일반 함수 지역 변수를 반환할 수 없습니다. 가변 참조는 const 참조 반환에 바인딩할 수 없습니다.

클래스 핸들 변수는 참조 반환을 통해 리바운드될 수도 있습니다. 참조는 새 객체를 복사하는 대신 핸들 슬롯을 가리킵니다. 이는 클래스 자체의 공유 ID 동작과 다르며 API에 명시적으로 문서화되어야 합니다.

## 참조 및 함수 유형

참조 방향은 함수 유형의 일부입니다. 함수 값과 람다는 `int&` 또는 `const int&`를 사용할 수 있으며, 호출 시 참조 인수가 자동으로 바인딩됩니다(중의성 해소를 위해 명시적 `&value`도 허용).

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	function(int&) -> void mutate = add_one;
	int value = 3;
	mutate(value);
	print(value);
	return 0;
}
```

## 참조를 포함한 오버로드 순위

여러 오버로드가 유효할 때 컴파일러는 파레토 지배(Pareto dominance)를 사용해 인수를 쌍별로 비교합니다. 모든 매개변수에서 더 나쁘지 않고 적어도 하나의 매개변수에서 엄격히 더 나은 후보가 선택됩니다.

- **동일 타입 단일 매개변수**: 단일 인수 `x`에 대해 `f(T)`와 `f(T&)`(또는 `f(const T&)`)가 똑같이 정확한 타입 일치를 이룰 때 `f(x)`는 값 전달 `f(T)`를 우선합니다(임시 값 역시 `f(const T&)`보다 `f(T)`를 우선함). `f(T&)`를 선택하여 `x`에 값을 다시 쓰려면 `f(&x)`를 전달하세요. `f(T&)`와 `f(const T&)`만 존재할 때는 가변 좌측값이 `f(T&)`를, 읽기 전용 좌측값이 `f(const T&)`를 우선합니다. 정확한 `T&` 일치는 여전히 암묵적 숫자 변환보다 우선합니다(예: `int` 변수에 대해 `f(int&)`가 `f(double)`을 이김).
- **다중 매개변수 진정한 모호성**: 서로 다른 매개변수가 서로 다른 후보를 선호하는 경우(예: `f(int, int&)`와 `f(int&, int)`를 `f(a, b)`로 호출) 어느 후보도 지배하지 못하므로 호출은 진정한 모호성으로 거부됩니다. 의도한 오버로드를 선택하려면 `f(a, &b)` 또는 `f(&a, b)`를 사용하세요.
- **연산자 식**: 명시적 `&x`는 호출 인수 전용 표식이며 연산자 식(`a + b`, `a[i]`)에서는 절대 사용하지 않습니다.

```VeroScript
int pick(int value) { return 1; }
int pick(int& value) { value = 8; return 2; }

int main()
{
	int x = 3;
	assert(pick(x) == 1 && x == 3);
	assert(pick(&x) == 2 && x == 8);
	return 0;
}
```

## 제한 사항 및 수명

- 쓰기 가능한 참조 매개변수에는 기본값을 지정할 수 없습니다. 읽기 전용 참조에는 지원되는 리터럴 기본값을 지정할 수 있으며 호출자가 보관하는 임시 값에 바인딩됩니다. 참조 매개변수는 가변 인수가 될 수 없습니다.
- 참조는 객체를 소유하지 않으며 포인터 산술을 지원하거나 일반 객체의 수명을 자동으로 연장하지 않습니다.
- `T&`, `T const&`, `const T&` 및 `const T const&`는 함수 타입, 오버로드 및 바인딩 검사에 영향을 줍니다.
- 읽기 전용 참조에 바인딩된 임시 값은 둘러싼 전체 호출 동안 유지되며, 임시 값에 대한 참조를 반환하거나 캡처하는 것은 거부됩니다.
- 일반 참조는 대상 저장소가 유효한 동안 사용해야 합니다.
- Lambda 참조 캡처는 관리되는 공유 참조 셀을 사용하므로 클로저는 이를 생성한 함수보다 안전하게 오래 지속될 수 있습니다. [람다 및 함수 값](lambdas.md)을 참조하세요.

실행 가능한 참조 예제는 [예제 색인](../examples.md)에 나열되어 있습니다.

컨테이너 요소 참조는 원래 컨테이너와 항목을 빌립니다. 컨테이너 변수를 다시 대입해도 참조 대상은 바뀌지 않습니다. 같은 항목에 대입하거나 끝에 추가하거나 다른 키를 삽입하면 대상이 유지됩니다. 항목이 만료되거나 원래 위치를 다른 요소가 차지하면 잘못된 참조 진단을 반환합니다. 관리되는 참조 반환과 Lambda 캡처의 수명 규칙은 유지됩니다.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
