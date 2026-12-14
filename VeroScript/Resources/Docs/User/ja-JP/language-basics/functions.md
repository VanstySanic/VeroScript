# 関数

関数は、パラメーター リストと戻り値の型を持つ名前付き呼び出し可能宣言です。関数は、モジュール スコープで定義することも、構造体、クラス、インターフェイスのメンバーとして定義することもできます。

## 関数の宣言

関数宣言には、戻り値の型、名前、パラメーター リスト、および本体が含まれます。

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` は、関数が値を返さないことを示します。

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## `main` エントリ ポイント

アプリケーション エントリ ポイントは、`int` または `void` を返し、最大 1 つの `string[]` パラメータを取ることができます。 `int` 戻り値はプロセスの終了コードになります。 `void` は `0` として扱われます。エントリ パラメータは、参照パラメータ、可変長パラメータ、またはデフォルトのパラメータにすることはできません。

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

`main` を提供できるのはエントリ モジュールのみです。ライブラリ モジュールはアプリケーション エントリ ポイントを定義できません。

`int main` が正常に戻る場合、または明示的に戻ることなく閉じ括弧に到達した場合、結果コードは戻り値または `0` になります。 `exit(n)` は `main` 戻り値よりも優先され、`exit(0)` にはスクリプトが明示的に終了を要求したことが記録されます。エンジン API の場合、ゼロ以外の `ExitCode` は、それ自体がエンジンの障害を意味するわけではありません。ホストは、`bSuccess`、`ExitCode`、および `bExitRequested` を一緒に検査する必要があります。

関数本体のパラメーターとローカル変数は、通常の関数とブロックスコープの規則に従います。

## パラメータと戻り値

引数は宣言順にパラメータと照合されます。それらの型は言語の変換規則を満たしている必要があります。

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

`return` 式の型は、関数の戻り値の型と互換性がある必要があります。 `void` 関数は、式なしで `return` を使用して、実行を早期に終了できます。

## デフォルトの引数

パラメータはデフォルト値を提供できます。呼び出し元がその引数を省略した場合、宣言されたデフォルトの式が使用されます。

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

デフォルトのパラメータは、パラメータ リストの末尾のシーケンスを形成する必要があります。必須パラメータをオプションのパラメータの後に配置しないでください。

## 関数のオーバーロード

同じ名前の複数の関数は、パラメーター リストで区別されている場合、1 つのスコープ内で宣言できます。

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

関数が呼び出されるとき、コンパイラは名前、引数の数、引数の型、および利用可能な変換を使用してオーバーロードを選択します。複数の候補が同等に一致する場合、オーバーロードの曖昧さによりコンパイルは失敗します。

## 参照パラメータ

参照パラメーターを使用すると、関数は末尾の `&`（`T&`、`const T&`）を用いて呼び出し元が所有するオブジェクトを変更できます。呼び出し元は通常、引数をそのまま渡します。コンパイラが自動的に参照を束縛し、オーバーロードの曖昧さを解消したい場合は明示的に `&value` と記述できます。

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

VeroScript には汎用のスクリプト ポインター タイプがなく、参照ではポインター演算がサポートされていません。2 段階 `const`、明示的な `&x` 曖昧性解消、およびオーバーロード順位付けについては、[参照](references.md)を参照してください。

## 戻り値型の推論と後置戻り値型

自由関数、静的メソッド、非仮想メソッド、およびジェネリック関数は、`auto`、`auto&`、`const auto&`、または `decltype(auto)` で戻り値型を推論するか、`auto name(...) -> ReturnType` で明示的な後置戻り値型を宣言できます。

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

- 通常の `auto` は参照とトップレベル `const` を除去します。`decltype(auto)` は参照返却の寿命検査を維持しつつ、返却式の正確な型（参照性を含む）を保持します。
- 到達可能なすべての `return` 文は完全に同一の型で一致する必要があります。空の本体、または値なしの `return` のみの本体は `void` と推論されます。
- 裸の中括弧リスト（`return {3, 4};`）、裸の `null`/`nullptr`、`-> auto`、`auto main(...)`、仮想／インターフェースメソッド、およびネイティブ宣言では戻り値型推論を使用できません。

## 省略ジェネリックパラメーター

通常の自由関数および非仮想メソッドでは、テンプレートパラメーターの略記として `auto`、`auto&`、または `const auto&` パラメーターを使用できます。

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

各 `auto` パラメーターは独立したテンプレートパラメーターを導入します。`auto...`、`array<auto>` のような入れ子プレースホルダー、および仮想メソッド・`main`・コンストラクターでの省略 `auto` パラメーターはサポートされません。

## 型付き可変長パラメーターとパラメーターパック

関数は `T... name` を使用して、単一の要素型を持つ同種の可変引数シーケンスを宣言できます。

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

関数内では、同種の型付き可変長パラメーター（`T... name`）は `array<T>` として動作します（そのため、`values...` や `sizeof...(values)` は拒否されます）。末尾のパラメーターである必要があり、既定値は持てず、参照にもできません（`T&...` はテンプレートパラメーターパック専用です）。異種の要素を個別に展開するパラメーターパック（`template<typename... Ts> void f(Ts... args)`）と畳み込み式については、[ジェネリクス](generics.md)を参照してください。

## 関数の値とラムダ

関数は値として渡すことができ、ラムダは匿名関数を作成できます。関数の型では、そのパラメーター リストと戻り値の型が説明されます。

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

`fn` は、`function` の短縮表記です。関数値とラムダのキャプチャ ルール、およびジェネリック関数とメンバー関数については、専用のリファレンスで説明されています。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
