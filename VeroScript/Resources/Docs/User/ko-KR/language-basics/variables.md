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

## `auto` 변수

`auto`은 이니셜라이저에서 유형을 유추합니다.

```VeroScript
auto answer = 42;
auto text = "hello";
```

`auto` 변수를 초기화해야 합니다. 일단 추론되면 정적으로 유형이 지정된 변수로 유지되며 나중에 다른 유형을 할당할 수 없습니다.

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
