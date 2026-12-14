# 컨테이너

VeroScript 컨테이너 유형은 일반 인수를 사용하여 해당 요소 또는 키/값 유형을 설명합니다. 고정 크기 기본 배열을 제외하고 컨테이너는 일반적으로 공유 핸들로 표시됩니다. 컨테이너를 다른 변수에 할당하면 두 변수가 모두 동일한 컨테이너 개체를 참조하게 될 수 있습니다.

## 공통 규칙

컨테이너 유형은 유형 인수에 꺾쇠 괄호를 사용하고 복사 목록(`= {...}`) 및 직접 중괄호 초기화(`array<int> values{1, 2, 3};`, 엄격히 왼쪽에서 오른쪽으로 평가)를 모두 지원하며, `len`은 해당 요소 또는 항목 수를 반환합니다.

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

내장 `pair<A, B>`는 두 값 생성과 CTAD(`pair(1, "x")` / `pair{1, "x"}`)를 지원하며 지역 구조적 바인딩(`auto [k, v] = item;`)으로 깔끔하게 분해됩니다. 삽입된 요소는 선언된 요소 유형과 일치해야 하며 잘못된 인덱스 또는 맵 키 타입(예: `map<int, int>`를 `string`이나 `int64`로 인덱싱)은 컴파일 타임에 거부됩니다. 구조체와 같은 값 유형은 삽입 시 복사됩니다. 클래스 및 기타 핸들 유형은 핸들 의미 체계를 유지합니다.

대부분의 컨테이너는 범위 반복을 지원합니다. 값 루프 변수는 요소 복사본을 받습니다. `T&` 루프 변수는 컨테이너의 요소를 수정할 수 있습니다. 맵은 값, 키, 키/값 입력 반복도 지원합니다.

## `map` 및 `ordered_map`

`map<K, V>`은 키를 값과 연결하고 인덱싱을 사용하여 값에 액세스합니다.

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

일반적인 작업은 다음과 같습니다.

| 운영 | 설명 |
| --- | --- |
| `m[key]` | 키 값 읽기 또는 쓰기 |
| `key in m` | 키가 존재하는지 테스트(소속 연산자, 집합에서도 동작) |
| `m.has(key)` | 키가 존재하는지 테스트 |
| `m.remove(key)` | 키를 제거하고 제거 여부를 반환 |
| `m.keys()` | 키를 `array<K>`로 반환 |
| `m.values()` | 값을 `array<V>`으로 반환 |
| `m.entries()` | 키/값 항목을 배열로 반환 |
| `m.clear()` | 지도 지우기 |
| `len(m)` | 키 수를 반환 |

`map`은 순서가 지정되지 않았습니다. `keys()`에서 반환된 주문이 지정되지 않았습니다. `ordered_map`는 고유 키의 첫 번째 삽입 순서를 유지합니다. 기존 키를 업데이트해도 이동되지는 않습니다.

스크립트 클래스는 맵의 키와 집합의 원소로 사용할 수 있습니다. 순서가 있는 컨테이너와 중복을 허용하는 컨테이너에도 적용됩니다. 컨테이너는 객체를 강한 참조로 보관하고 인스턴스의 동일성을 비교합니다. 필드 값이 같아도 서로 다른 인스턴스는 별개의 키입니다. 스크립트의 null 참조에는 키 동일성이 없습니다.

## 키 적격성, 표준 컨셉 및 스크립트 구조체 키

7개 연관 컨테이너(`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) 모두 하나의 통합된 키 적격성 검사를 공유합니다. `using`이나 `typedef`로 선언한 타입 별칭(예: `using Index = int;`)은 직접 선언(`map<Index, int>`, `set<Index>`)과 제네릭 인스턴스화 모두에서 투명하게 해석됩니다.

### 지원되는 키 범주

| 키 종류 | 동등성 및 저장 규칙 |
| --- | --- |
| 내장 스칼라 및 문자열 | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring`(및 그 별칭)은 값으로 비교합니다. |
| 열거형 | 범위 지정 열거형과 적격 호스트 열거형은 열거형 타입 정체성을 유지하며 값으로 비교합니다. |
| 스크립트 클래스, 호스트 클래스, `shared<T>` / `handle<T>` | 강한 참조로 보관되며 필드나 사용자 정의 `operator==`·`hash()`를 무시하고 **인스턴스 또는 래퍼 정체성**으로 비교합니다. 널이거나 유효하지 않은 핸들은 거부됩니다. |
| 호스트 구조체 | 호스트가 해당 타입의 복제, 동등성, 해시 콜백을 등록한 경우 복사본으로 저장합니다. |
| 스크립트 구조체 | 아래의 v1 값 키 계약을 충족하면 **독립된 값 스냅샷**으로 저장되며 값으로 비교합니다. |
| 거부되는 타입 | `bool`, `float`, `double`, `variant`, 인터페이스, `weak<T>`, 동적 컨테이너는 키로 사용할 수 없습니다. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash` 및 `std::key_equal`

`std` 네임스페이스는 두 개의 독립된 단일 매개변수 컨셉과 두 개의 키 프로토콜 함수를 제공합니다.

- `std::Equatable<T>`: `requires(const T a, const T b) { { a == b } -> bool; }`가 성립할 때 충족됩니다.
- `std::Hashable<K>`: `K`가 완전한 컨테이너 키 프로토콜을 갖출 때 충족됩니다. `operator==`가 삭제된 클래스는 `std::Equatable<K>`에는 실패하지만 (정체성 기준으로) `std::Hashable<K>`는 충족합니다. `operator==`만 있는 구조체는 `std::Equatable<T>`는 충족하지만 `std::Hashable<T>`는 충족하지 못합니다.
- `std::hash(k) -> uint64`와 `std::key_equal(a, b) -> bool`: 연관 컨테이너가 사용하는 것과 동일한 키 프로토콜을 호출합니다(자동 읽기 전용 차용 지원, 명시적 `std::hash<K>(k)` / `std::key_equal<K>(a, b)`도 지원).

### 스크립트 구조체 값 키 (v1 계약)

스크립트 `struct K`를 맵 키나 집합 원소로 사용하려면 다음 조건을 충족해야 합니다.

1. **필수 메서드**: `K`는 공개(public)이며 삭제되지 않은 비템플릿 `bool operator==(const K& other) const`(`= default` 가능)와 `uint64 hash() const`를 선언해야 합니다. 암묵적 멤버별 동등성만으로는 충분하지 않습니다.
2. **복사 가능한 값 필드**: `K`는 멤버별 복사 가능해야 합니다(암묵적 또는 `= default` 복사 생성자, 사용자 정의 일반 생성자는 허용되며 기본 생성자는 필수가 아님). 인스턴스 필드와 기반 필드는 정수, `char`, `bool`, `string`, 열거형 또는 중첩 복사 가능 스크립트 구조체일 수 있습니다. 참조 필드, `mutable` 필드, 부동소수점 필드(`float`/`double`), 클래스 핸들, 래퍼, 컨테이너, 사용자 정의 복사 생성자나 소멸자는 v1 구조체 키에서 거부됩니다.
3. **해시 일관성 의무**: `operator==`는 반사성·대칭성·추이성을 만족해야 하며 `std::key_equal(a, b)`가 참이면 `std::hash(a) == std::hash(b)`여야 합니다. 두 메서드 모두 안정적이어야 하며 관찰 가능한 부작용이 없어야 합니다. 해시 값은 프로세스, 아키텍처 또는 버전에 걸쳐 안정적으로 유지됨을 보장하지 않습니다.
4. **스냅샷, 변경 및 재진입**: 구조체 키를 삽입하면 독립된 스냅샷이 저장되므로 호출자의 변수나 `keys()` / `entries()`가 반환한 복사본을 변경해도 저장된 키는 바뀌지 않습니다. 직접 맵 항목 순회(`pair<K, V>&`)에서는 `.first` 변경이 금지됩니다. 키의 `hash()` 또는 `operator==` 실행 중 같은 컨테이너에 재진입하면 거부되며, 예외가 발생해도 컨테이너 상태는 변경되지 않고 유지됩니다.

```VeroScript
struct Key
{
	int id = 0;

	Key(int n)
	{
		id = n;
	}

	bool operator==(const Key& other) const = default;

	uint64 hash() const
	{
		return cast<uint64>(id & 1); // 1과 3에 대한 의도적 해시 충돌
	}
};

template<std::Hashable K>
bool containsKey(std::map<K, int> m, K k)
{
	return k in m;
}

int main()
{
	Key a = Key(1);
	Key b = Key(1);
	Key c = Key(3);
	print(std::hash(a) == std::hash(c)); // true (충돌)
	print(std::key_equal(a, c));         // false

	std::map<Key, int> m = std::map<Key, int>();
	m[a] = 10;
	m[c] = 30;
	m[b] = 11;
	a.id = 9;
	print(len(m));              // 2
	print(m[b]);                // 11
	print(m[c]);                // 30
	print(containsKey(m, a));   // false
	return 0;
}
```

## `multimap` 및 `ordered_multimap`

`multimap<K, V>`을 사용하면 하나의 키가 여러 값을 가질 수 있습니다. 값을 추가하려면 `add`을 사용하세요. 인덱싱은 키와 연결된 `array<V>`를 반환합니다.

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)`은 해당 키 아래에 저장된 모든 값을 제거합니다. `ordered_multimap`은 추가로 고유 키의 첫 번째 삽입 순서를 유지합니다.

## `set` 및 `multiset`

`set<T>`은 고유한 요소를 저장합니다. 기존 요소를 추가해도 두 번째 요소가 생성되지 않습니다.

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)`은 요소를 제거하고 `clear()`은 세트를 비웁니다. `multiset<T>`는 반복되는 값을 허용하고 `count(value)`을 제공합니다.

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

`multiset`의 경우 `remove(value)`은 하나의 항목을 제거합니다. `ordered_multiset`는 고유 값의 첫 번째 삽입 순서를 유지합니다.

## 큐, 스택, 우선순위 큐 및 데크

| 유형 | 의미론 | 일반적인 작업 |
| --- | --- | --- |
| `queue<T>` | 선입선출 | `push`, `pop`, `front` |
| `stack<T>` | 후입선출 | `push`, `pop`, `top` |
| `priority_queue<T>` | 우선순위에 따라 제거합니다. 현재 구현에서는 먼저 최대값을 반환합니다 | `push`, `pop`, `top` |
| `deque<T>` | 양쪽 끝의 삽입 및 제거와 정수 인덱싱 | `push_front`, `push_back`, `pop_front`, `pop_back` |

예를 들어 `queue<T>`은 뒤쪽에 추가하고 앞쪽에서 제거하는 반면, `stack<T>`은 위쪽에서 추가하고 제거합니다. 현재 요소 수를 얻으려면 `len`를 사용하십시오.

## 지도 반복

맵은 값이나 키/값 항목을 기준으로 반복될 수 있습니다.

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (int value : scores)
{
	print(value);
}

for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}
```

`scores.keys()`을 반복하고 `scores[key]`을 사용하여 각 값에 액세스할 수도 있습니다. 순서가 지정되지 않은 맵의 순서는 프로그램 논리로 사용되어서는 안 됩니다.

### 스냅샷과 항목 뷰

`m.entries()`는 값 스냅샷인 `array<pair<K, V>>`를 반환합니다. `m` 자체를 순회하여 얻은 `pair<K, V>&`는 맵 항목에 대한 쓰기 가능한 뷰입니다. `m.entries()`의 요소에 대한 참조를 맵 내부의 참조처럼 취급하지 마세요. 직접 항목 순회 또는 `m[key]`를 사용하여 맵을 수정하세요.

## `channel`

`channel<T>`은 동시 작업 간 통신에 사용되는 공유 핸들입니다. `concurrent.vs` 표준 라이브러리는 `channel_send`, `channel_recv` 및 `channel_close` 함수를 제공합니다.

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

채널은 일반적으로 `spawn`, `join` 및 작업 기능과 함께 사용됩니다. 차단 동작, 전송 가능한 유형 및 작업 수명은 일반 컨테이너 참조가 아닌 동시성 런타임 참조에 속합니다.

컨테이너 길이와 `multiset.count(value)` 등의 요소 수는 음수가 아닌 `int64`를 반환합니다. Deque 인덱스는 `int64`를 사용하고 map 키는 선언된 키 타입을 유지합니다. 길이 변환과 범위는 [내장 함수](../standard-library/builtins.md), 채널 개수와 용량은 [동시성](../standard-library/concurrent.md)을 참조하세요.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
