# 컴파일 타임 타입 특성 — `std::traits`

모듈 파일: `traits.vs`

`std::traits`(및 루트 한정 `::std::traits`)는 21개의 컴파일 타임 타입 조회와 타입 변환을 제공합니다. `traits.vs`를 직접 가져오거나 `core.vs`를 가져오면 동일한 선언에 접근할 수 있습니다. 가시성은 일반 모듈 규칙을 따르므로, 의존 모듈이 비공개로 가져온 `traits.vs`는 호출자에게 재내보내지지 않으며 네임스페이스 한정만으로 `import`를 대신할 수 없습니다.

`std::traits`는 `std::i18n`과 완전히 독립적입니다. 두 네임스페이스는 서로의 상태나 이름 조회에 영향을 주지 않고 함께 가져와 사용할 수 있습니다.

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## 조회 및 변환 (21개 항목)

모든 불리언 조회는 인수가 없는 컴파일 타임 호출(`std::traits::query<...>()`)이며 생성자, 변환 또는 콜백을 실행하지 않고 `bool` 상수로 평가됩니다. 타입 변환은 `*_t<T>` 접미사를 사용합니다. `_v` 변수 템플릿, `::value` 래퍼 클래스 또는 사용자 특수화는 제공하지 않습니다.

| 항목 | 의미 |
| --- | --- |
| `is_same<A, B>()` | 별칭 확장 후 정규화된 타입을 비교하며 참조, 2단계 `const` 한정자, 열거형 정체성, 닫힌 제네릭 인수를 보존합니다. |
| `is_reference<T>()` | `T` 자체가 참조 타입일 때만 `true`입니다. |
| `is_integral<T>()` | Core의 부호 있는/없는 정수 타입(`char` 포함)에 대해 `true`입니다. `bool`, 열거형, 사용자 구조체는 제외됩니다. |
| `is_floating_point<T>()` | `float` 및 `double`에 대해 `true`입니다. |
| `is_arithmetic<T>()` | `is_integral<T>()`와 `is_floating_point<T>()`의 합집합입니다. |
| `is_class<T>()` | 스크립트 클래스 및 클래스로 등록된 호스트 타입(일반 클래스 핸들 포함)에 대해 `true`이며 인터페이스는 제외됩니다. |
| `is_struct<T>()` | 스크립트 구조체 및 구조체로 등록된 호스트 타입에 대해 `true`입니다. |
| `is_enum<T>()` | 스크립트 및 호스트 열거형에 대해 `true`입니다. |
| `is_interface<T>()` | 스크립트 및 호스트 인터페이스에 대해 `true`입니다. |
| `is_shared<T>()` | 표준 `std::shared<U>` / `std::handle<U>` 래퍼(`shared`와 `handle`은 같은 래퍼 타입)에 대해 `true`입니다. 일반 클래스 핸들, `weak<U>`, 같은 이름의 사용자 타입에는 일치하지 않습니다. `is_handle` 별칭은 없습니다. |
| `is_weak<T>()` | 표준 `std::weak<U>` 래퍼에 대해 `true`입니다. |
| `is_const<T>()` | 비참조 타입에서는 슬롯 `const`와 일치하며, 참조 타입에서는 항상 `false`입니다. |
| `is_slot_const<T>()` | 직접 저장소 슬롯이 `const`일 때 `true`입니다(참조 계층 1단계는 통과해 확인하며, 래퍼 페이로드 내부는 들여다보지 않습니다). |
| `is_object_const<T>()` | 클래스 또는 인터페이스 핸들이 `const` 객체를 가리킬 때 `true`입니다(참조 계층 1단계는 통과해 확인하며, 래퍼 페이로드 내부는 들여다보지 않고 비클래스·비인터페이스 타입에서는 `false`입니다). |
| `remove_reference_t<T>` | 참조 계층 1단계를 제거합니다(`T&` → `T`). |
| `remove_const_t<T>` | 비참조 타입의 바깥쪽 저장소 슬롯 `const`를 제거합니다(`const C const` → `const C`). 참조와 안쪽 객체/페이로드 `const`는 그대로 유지합니다. |
| `add_const_t<T>` | 비참조 타입에 바깥쪽 저장소 슬롯 `const`를 추가합니다(`C` → `C const`). 참조는 그대로 유지합니다. |
| `remove_cvref_t<T>` | 참조 계층 1단계를 제거한 뒤 바깥쪽 저장소 슬롯 `const`를 제거합니다(`const C const&` → `const C`). |
| `is_convertible<From, To>()` | `From`에서 `To`로의 일반 암시적 인수 변환 가능 여부를 검사합니다. `is_convertible<void, void>()`는 `true`이며 한쪽만 `void`인 경우 `false`입니다. |
| `is_constructible<T, Args...>()` | 직접 괄호 초기화 `T(args...)` 가능 여부를 검사합니다(`Args...`를 비워 `T()`를 검사할 수 있습니다). `void`는 생성할 수 없습니다. |
| `is_copy_constructible<T>()` | 같은 타입의 `const` 원본 슬롯에서 값 복사가 가능한지 검사합니다(클래스의 경우 핸들 복사, `void`는 `false`). |

숫자, 선언 종류, 래퍼 조회는 최상위 `const`를 무시하며 참조를 제거하거나 래퍼 페이로드를 벗기지 않습니다.

## `const` 한정 행렬

클래스 `C`에서 일반 핸들은 객체 `const`(`C`의 왼쪽)와 슬롯 `const`(`C`의 오른쪽)를 구분합니다.

| 조회 타입 | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

`const shared<C>` 같은 래퍼 타입에서는 바깥쪽 `const`가 래퍼 슬롯만 `const`로 만듭니다. `shared<const C>`에서 안쪽 객체의 `const` 여부를 확인하려면 페이로드 타입을 직접 조회해야 합니다. 일반 값 타입(스칼라와 구조체)에서는 접두 `const T`와 접미 `T const`가 동일합니다.

## 제한된 참조 피연산자 및 사용 규칙

- **참조 피연산자**: 이름 해석으로 `std::traits` 항목임이 확인된 경우에만 해당 타입 인수 위치에서 `int&`나 `decltype((x))` 같은 참조 타입을 허용합니다. 일반 템플릿, 컨테이너(`array<T>`), 필드 및 일반 별칭에는 기존 참조 제한이 그대로 적용됩니다.
- **중첩 특성**: 참조를 보존하는 변환 결과(예: `remove_const_t<const int&>`)는 바깥쪽 `std::traits` 조회에 직접 전달할 수 있지만(예: `std::traits::is_reference<std::traits::remove_const_t<const int&>>()`는 `true`), 참조가 금지된 위치(예: `array<std::traits::remove_const_t<const int&>>`)에서는 사용할 수 없습니다.
- **컴파일 타임 평가**: 조회는 `if constexpr`, `concept`, `requires`, `constexpr` 상수, 명시적 템플릿 람다 및 폴드 식에서 사용할 수 있습니다. `double`이나 `int&`를 조회하는 것은 타입만 검사할 뿐 런타임 값을 읽거나 `constexpr` 값 규칙을 완화하지 않습니다.
- **능력 검사**: `is_convertible`, `is_constructible`, `is_copy_constructible`은 비특권 호출자 기준으로 접근성을 평가합니다. 삭제되었거나 비공개이거나 모호하거나 제약 조건에 실패하는 후보는 생성자나 변환을 실행하지 않고 `false`를 반환합니다. `explicit` 단일 인수 생성자는 `is_constructible`은 만족하지만 `is_convertible`에서는 `false`를 반환합니다.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
