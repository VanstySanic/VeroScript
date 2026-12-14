# 과부하 해결

여러 함수, 메서드 또는 연산자가 하나의 범위에서 이름을 공유하는 경우 컴파일러는 호출 컨텍스트에서 호출 가능한 후보 하나를 선택합니다.

## 후보 함수

과부하 해결은 먼저 이름과 호출 형식으로 후보를 수집한 후 다음을 확인합니다.

- 인수 개수가 일치하는지 여부
- 인수 유형이 매개변수 변환 규칙을 만족하는지 여부
- 참조 바인딩 규칙(`T&`, `const T&`, 선택적 명시적 `&x` 표식)이 충족되는지 여부
- 제네릭 타입/값 인수를 추론할 수 있고 모든 `where`, 컨셉 단축 구문 및 후행 `requires` 제약 조건이 유지되는지 여부
- 기본 인수가 생략된 후행 위치를 채울 수 있는지 여부입니다.

반환 유형은 일반적으로 동일한 이름의 오버로드를 구별하는 데 충분하지 않습니다.

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

인수가 제공되면 컴파일러는 해당 유형과 사용 가능한 변환을 사용하여 가장 일치하는 후보를 선택합니다. 일치하는 후보가 없거나 여러 후보가 동일하게 일치하는 경우 컴파일에서는 진단을 보고합니다.

후보를 일치시킬 때 호환 가능한 숫자 변환과 단일 값을 받는 비-`explicit` 변환 생성자 같은 암시적 변환을 고려합니다. `explicit` 생성자는 일반 할당이나 인수 변환의 후보가 아니므로 직접 생성하거나 `cast<T>`로 요청해야 합니다. 컴파일러는 여러 사용자 정의 변환을 연결하지 않습니다.

## 참조 매개변수

일반 호출은 참조 매개변수를 자동으로 바인딩하며, 명시적 `&x` 인수는 참조 매개변수를 요구하고 값 전달 매개변수나 임시 값을 거부합니다.

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // int& 선택 (쓰기 가능한 좌측값은 const T&보다 T&를 선호)
```

여러 유효한 오버로드는 파레토 지배(Pareto dominance)로 쌍별 비교합니다. 모든 매개변수에서 더 나쁘지 않고 적어도 하나에서 엄격히 더 나은 후보가 선택됩니다.

- **동일 타입 단일 매개변수는 값 전달 우선**: 단일 매개변수에서 `f(T)`와 `f(T&)`(또는 `f(const T&)`)가 똑같이 정확히 일치할 때 `f(x)`는 값 전달 `f(T)`를 선택합니다(임시 값 역시 `f(const T&)`보다 `f(T)`를 우선함). `f(T&)`를 선택하려면 `f(&x)`로 작성하세요. `f(T&)`와 `f(const T&)`만 유효할 때는 가변 좌측값이 `f(T&)`를, 읽기 전용 좌측값이 `f(const T&)`를 우선합니다. 둘 다 암묵적 숫자 변환보다 우선합니다(예: `int` 변수 `a`에 대해 `f(int&)`가 `f(double)`을 이기며, `f(double)`을 선택하려면 `f(cast<double>(a))`로 작성하세요).
- **다중 매개변수 진정한 모호성**: 서로 다른 매개변수가 서로 다른 후보를 선호하는 경우(예: `f(int, int&)`와 `f(int&, int)`를 `f(a, b)`로 호출) 모든 매개변수에 걸쳐 지배하는 후보가 없으므로 호출이 진정한 모호성으로 거부됩니다. `f(a, &b)` 또는 `f(&a, b)`로 중의성을 해소하세요.
- **호출 지점 `&x`는 연산자에 미적용**: 명시적 `&x`는 함수, 메서드 및 생성자 호출 인수에만 사용하는 표식이며 연산자 식(`a + b`, `a[i]`)에는 사용하지 않습니다.

## 일반 오버로드

제네릭 후보는 해당 유형 인수를 결정할 수 있고 제약 조건이 유지되며 해당 매개변수가 인수를 허용할 수 있는 경우에만 실행 가능합니다.

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

추론이 모호할 경우 명시적인 유형 인수를 제공하거나 매개변수를 조정하십시오.

## 연산자 오버로드

연산자 오버로드는 호출 지점 `&x` 표식 없이 동일한 파레토 후보 일치 규칙(단일 피연산자 값 전달 우선 대 서로 다른 후보를 선호하는 다중 피연산자 진정한 모호성 포함)을 따릅니다. 멤버 연산자는 암시적 현재 개체를 포함하는 반면, 비멤버 연산자는 명시적 피연산자를 사용합니다. 해당 매개변수와 반환 유형은 연산자의 구현 규칙을 충족해야 합니다. 선언은 [연산자](../language-basics/operators.md)를 참조하세요.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
