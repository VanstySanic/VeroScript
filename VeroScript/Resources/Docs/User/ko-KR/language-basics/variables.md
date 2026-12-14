# 변수

변수는 런타임에 값을 저장하는 유형이 있는 명명된 선언입니다. 변수는 모듈 범위, 함수 또는 블록 내부, 구조체 또는 클래스 멤버로 선언될 수 있습니다.

## 선언

변수 선언에는 타입, 이름 및 초기값을 지정합니다.

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

모듈 수준 변수, `const` 변수, `auto` 변수 및 참조는 선언 시 명시적 초기값이 필요합니다. 명시적 타입의 가변 지역 변수는 초기값을 생략할 수 있으며(예: `int count;`), 첫 읽기 전에 모든 제어 흐름 경로에서 값이 대입되면 유효합니다. 컨테이너 지역 변수는 초기값 없이 선언하면 기본 생성됩니다. 구조체와 클래스의 필드는 초기값을 생략할 수 있으며, 이 경우 타입의 필드 기본값 규칙이 적용됩니다.

## 초기화

VeroScript는 생성자 호출 및 중괄호 초기화를 지원합니다.

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

사용자 정의 유형은 생성자를 호출하여 초기화할 수 있습니다.

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## 할당

선언 후 할당 표현식을 사용하여 변수를 수정할 수 있습니다.

```VeroScript
int value = 1;
value = 2;
value += 3;
```

할당의 양쪽은 언어의 변환 규칙을 충족해야 합니다. 할당은 변수의 정적 유형을 변경하지 않습니다.

## 지역 및 전역 변수

함수나 블록에 선언된 변수는 지역 변수입니다. 모듈 범위에서 선언된 변수는 전역 변수이며 동일한 모듈의 함수로 액세스할 수 있습니다.

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

모듈 전반에 걸쳐 전역에 대한 액세스에는 가져오기 및 내보내기 규칙이 적용됩니다. 범위는 이름이 유효한 위치를 설명합니다. 가시성은 모듈 경계 및 액세스 지정자에 의해서도 영향을 받습니다.

## `auto`, `decltype` 및 구조적 바인딩

`auto`는 이니셜라이저에서 타입을 추론하며 복사(`=`), 직접 괄호(`auto a(1)`), 단일 요소 직접 중괄호(`auto b{1}`) 초기화뿐 아니라 같은 형식의 선언 그룹(`auto x(1), y{2}, z = x + y;`)도 지원합니다.

```VeroScript
int main()
{
	auto a(1);
	auto b{2};
	auto c = a + b;
	auto first = 1, second = first + 1;
	assert(c == 3 && second == 2);
	return 0;
}
```

`auto` 변수는 반드시 초기화해야 합니다. 비어 있거나 여러 요소가 있는 중괄호 목록(`auto x{}`, `auto x{1, 2}`), 복사 목록 형식(`auto x = {1}`), 대상 타입 없는 단독 `null`/`nullptr`, 그리고 이기종 `auto` 그룹(`auto a = 1, b = 2.0;`)은 거부됩니다. 일단 추론되면 변수는 정적으로 타입이 지정된 상태로 유지됩니다.

### `decltype(expr)` 및 `decltype(auto)`

- **`decltype(expr)`**는 **`expr`을 평가하지 않고**(`++x`나 함수 호출 같은 부작용이 실행되지 않음) `expr`의 정적 타입을 구합니다. 일반 식별자나 필드 이름 `x`에 대해 `decltype(x)`는 선언된 타입을 반환하고, 괄호로 감싼 좌측값 식 `(x)`에 대해 `decltype((x))`는 참조 타입(`T&` 또는 `const T&`)을 반환합니다.
- **`decltype(auto)`**는 참조와 최상위 `const`를 제거하는 일반 `auto`와 달리 `decltype` 규칙에 따라 이니셜라이저의 정확한 타입(참조와 한정자 포함)을 추론합니다. 직접 초기화 괄호(`decltype(auto) v(a);`)는 식 괄호가 아니라 선언 구분 기호이므로 `v`는 값 복사로 추론되는 반면, `decltype(auto) r = (a);`는 `int&`로 추론됩니다.

```VeroScript
int main()
{
	int a = 1;
	auto copy = a;
	decltype(auto) exact_val(a);
	decltype(auto) exact_ref = (a);
	exact_ref = 4;
	assert(copy == 1 && exact_val == 1 && a == 4);
	return 0;
}
```

### 지역 구조적 바인딩

단일 수준 구조적 바인딩은 `pair<A, B>`, 고정 크기 배열 및 조건을 충족하는 집계 구조체를 지역 변수로 분해합니다(값 복사에는 `auto [a, b] = ...;`, 참조에는 `auto& [c, d] = ...;` 또는 `const auto& [c, d] = ...;`).

```VeroScript
int main()
{
	auto p = pair(1, 2);
	auto [x, y] = p;
	x = 10;
	assert(p.first == 1 && x == 10 && y == 2);

	auto& [rx, ry] = p;
	rx = 7;
	assert(p.first == 7 && ry == 2);
	return 0;
}
```

원본 식은 한 번만 평가됩니다. 중첩 다단계 분해(예: `auto [a, [b, c]] = ...;`)와 가변 길이 컨테이너(`array<T>`)는 지원되지 않습니다.

## 확정 대입, 2단계 `const` 및 `null`

- **확정 대입**: 명시적 타입의 가변 지역 변수는 초기값 없이 선언하고 첫 읽기 전에 대입할 수 있습니다. 전체 제어 흐름 그래프(CFG) 분석은 분기, 0회 실행될 수 있는 반복문, 오버로드된 연산자의 예외 발생 간선, 타입 지정 `catch` 순서, 중첩된 `try`/`finally`, 역방향 `goto` 체인을 포함해 미할당 경로에서의 읽기를 거부합니다. 지연 초기화된 구조체 지역 변수에 대한 첫 완전 대입은 생성으로 처리되며, 이후 대입은 대입 연산자를 호출합니다. [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs)를 참고하세요.
- **2단계 `const`(일반 핸들 vs 래퍼 값 타입)**:
  - **일반 클래스/인터페이스 핸들**(`class C`, `interface I`): `const C`는 대상 객체를 불변으로 만들고(슬롯 재바인딩 가능), `C const`는 슬롯 재바인딩을 금지하며(대상 가변), `const C const`는 둘 다 불변으로 만듭니다.
  - **래퍼 값 타입**(`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`): 바깥쪽 `const`는 래퍼 슬롯 자체를 한정하고 안쪽 `const`는 페이로드를 한정합니다. 예를 들어 `const shared<C>`는 래퍼 슬롯 재바인딩을 막고(대상 `C`는 가변), `shared<const C>`는 해당 래퍼를 통한 대상 수정을 막으며(슬롯 재바인딩 가능), `const shared<const C>`는 둘 다 막습니다.
  - `readonly<T>`는 제거되었으며 마이그레이션 진단 출력을 위해서만 이름이 예약되어 있습니다.

```VeroScript
// 일반 클래스 핸들:
const Node view = Node();         // 대상 읽기 전용, 슬롯 재바인딩 가능
Node const fixed = Node();        // 슬롯 고정, 대상 가변
const Node const locked = Node(); // 슬롯 고정 및 대상 읽기 전용

// 래퍼 값 타입:
const shared<Node> fixed_wrapper = shared<Node>(Node());          // 래퍼 슬롯 고정, 대상 가변
shared<const Node> readonly_payload = shared<const Node>(Node()); // 대상 읽기 전용, 슬롯 재바인딩 가능
```

- **예약어 `null`**: `null`은 `nullptr`과 동일한 예약 리터럴이며 식별자로 사용할 수 없습니다.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
