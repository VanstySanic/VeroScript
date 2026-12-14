# オーバーロードの解決

複数の関数、メソッド、または演算子が 1 つのスコープ内で名前を共有する場合、コンパイラーは呼び出しコンテキストから呼び出し可能な候補を 1 つ選択します。

## 候補関数

オーバーロード解決では、まず名前と呼び出し形式で候補を収集し、次に以下をチェックします。

- 引数の数が一致するかどうか。
- 引数の型がパラメータ変換規則を満たしているかどうか。
- 参照束縛規則（`T&`、`const T&`、および任意の明示的 `&x` マーカー）を満たしているかどうか。
- ジェネリック型／値引数を推論でき、すべての `where`、コンセプト略記、および後置 `requires` 制約が保持されるかどうか。
- デフォルトの引数が省略された末尾の位置を埋めることができるかどうか。

通常、戻り値の型だけでは、同じ名前のオーバーロードを区別するのに十分ではありません。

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

引数が指定されると、コンパイラはその型と利用可能な変換を使用して、最も一致する候補を選択します。一致する候補がない場合、または複数の候補が同等に一致する場合、コンパイルは診断を報告します。

候補の照合では、互換性のある数値変換や、単一の値を受け取る非 `explicit` 変換コンストラクターなどの暗黙的な変換も考慮されます。`explicit` コンストラクターは通常の代入や引数変換の候補にならないため、直接構築または `cast<T>` で要求します。コンパイラーは複数のユーザー定義変換を連鎖させません。

## 参照パラメータ

通常の呼び出しでは参照パラメータが自動的に束縛されます。明示的な `&x` 引数は参照パラメータを要求し、値渡しパラメータや一時値を拒否します。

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
update(number); // int& を選択（書き込み可能な左辺値は const T& より T& を優先）
```

複数の実行可能なオーバーロードはパレート優位で対比較されます。すべてのパラメータで劣らず、少なくとも 1 つで厳密に優れる候補が選択されます。

- **同一型の単一パラメータでは値渡しを優先**: 単一パラメータに対して `f(T)` と `f(T&)`（または `f(const T&)`）が同等に完全一致する場合、`f(x)` は値渡し `f(T)` を選択します（一時値も同様に `f(const T&)` より `f(T)` を優先します）。`f(T&)` を選択するには `f(&x)` と記述します。`f(T&)` と `f(const T&)` のみが実行可能な場合、変更可能な左辺値は `f(T&)` を、読み取り専用の左辺値は `f(const T&)` を優先します。いずれも暗黙の数値変換より優先されます（たとえば、`int` 変数 `a` に対して `f(int&)` が `f(double)` より優先されます。`f(double)` を選ぶには `f(cast<double>(a))` と記述します）。
- **複数パラメータでの真の曖昧さ**: パラメータごとに異なる候補が優位になる場合（たとえば `f(int, int&)` と `f(int&, int)` を `f(a, b)` として呼び出す場合）、すべてのパラメータにわたって優位となる候補が存在せず、呼び出しは真に曖昧として拒否されます。`f(a, &b)` または `f(&a, b)` で曖昧さを解消してください。
- **呼び出し箇所の `&x` は演算子に適用されない**: 明示的な `&x` は関数・メソッド・コンストラクターの呼び出し引数マーカー専用であり、演算子式（`a + b`、`a[i]`）では使用しません。

## 汎用オーバーロード

ジェネリック候補は、その型引数が決定でき、その制約が保持され、そのパラメーターが引数を受け入れることができる場合にのみ実行可能です。

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

推論があいまいな場合は、明示的な型引数を指定するか、パラメーターを調整します。

## 演算子のオーバーロード

演算子のオーバーロードは、呼び出し箇所の `&x` マーカーを除き、同じパレート候補一致ルール（単一オペランドでの値渡し優先、およびオペランドごとに異なる候補が優先される場合の真の曖昧さを含む）に従います。メンバー演算子には暗黙的な現在のオブジェクトが含まれますが、非メンバー演算子は明示的なオペランドを使用します。そのパラメータと戻り値の型は、演算子の実装規則を満たしている必要があります。宣言については、[演算子](../language-basics/operators.md) を参照してください。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
