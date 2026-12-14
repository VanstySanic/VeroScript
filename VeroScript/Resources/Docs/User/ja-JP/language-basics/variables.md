# 変数

変数は、実行時に値を格納する型を持つ名前付き宣言です。変数は、モジュール スコープ、関数またはブロック内、構造体またはクラス メンバーとして宣言できます。

## 宣言

変数宣言では、型、名前、初期化子を指定します。

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

モジュール変数、`const` 変数、`auto` 変数、および参照には宣言時の明示的な初期化子が必要です。明示的な型を持つ可変ローカル変数は初期化子を省略でき（例: `int count;`）、最初の読み取り前にすべての制御フロー経路で値が代入されていれば有効です。コンテナ型のローカル変数は初期化子を省略すると既定構築されます。構造体やクラスのフィールドは初期化子を省略でき、その場合は型のフィールド既定値が使われます。

## 初期化

VeroScript はコンストラクター呼び出しと中括弧の初期化をサポートしています。

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

ユーザー定義型は、コンストラクターを呼び出すことで初期化できます。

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

## 割り当て

宣言後、変数は代入式を使用して変更できます。

```VeroScript
int value = 1;
value = 2;
value += 3;
```

代入の両側が言語の変換規則を満たしている必要があります。代入によって変数の静的型は変更されません。

## ローカル変数とグローバル変数

関数またはブロック内で宣言された変数はローカルです。モジュール スコープで宣言された変数はグローバルであり、同じモジュール内の関数からアクセスできます。

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

モジュール間のグローバルへのアクセスは、インポートおよびエクスポートのルールの対象となります。スコープは、名前が有効な場所を示します。可視性はモジュール境界とアクセス指定子にも影響されます。

## `auto`、`decltype`、および構造化束縛

`auto` は初期化子から型を推論し、コピー初期化（`=`）、括弧付き直接初期化（`auto a(1)`）、単一要素の中括弧付き直接初期化（`auto b{1}`）、さらに同型の宣言グループ（`auto x(1), y{2}, z = x + y;`）をサポートします。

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

`auto` 変数は必ず初期化する必要があります。空または複数要素の中括弧リスト（`auto x{}`、`auto x{1, 2}`）、コピーリスト形式（`auto x = {1}`）、ターゲット型のない裸の `null`/`nullptr`、および異型の `auto` グループ（`auto a = 1, b = 2.0;`）は拒否されます。一度推論されると、変数は静的型付けのまま維持されます。

### `decltype(expr)` と `decltype(auto)`

- **`decltype(expr)`** は **`expr` を評価せずに** `expr` の静的型を取得します（`++x` や関数呼び出しなどの副作用は実行されません）。単純な識別子またはフィールド名 `x` に対して `decltype(x)` はその宣言型を返し、括弧で囲んだ左辺値式 `(x)` に対して `decltype((x))` は参照型（`T&` または `const T&`）を返します。
- **`decltype(auto)`** は、参照とトップレベル `const` を除去する通常の `auto` とは異なり、`decltype` の規則に従って初期化子の正確な型（参照や修飾子を保持）を推論します。直接初期化の括弧（`decltype(auto) v(a);`）は式の括弧ではなく宣言の区切りであるため、`v` は値コピーとして推論される一方、`decltype(auto) r = (a);` は `int&` として推論されます。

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

### ローカル構造化束縛

単一階層の構造化束縛は、`pair<A, B>`、固定長配列、および条件を満たす集約構造体をローカル変数へ展開します（値コピーには `auto [a, b] = ...;`、参照には `auto& [c, d] = ...;` または `const auto& [c, d] = ...;` を使用します）。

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

展開元の式は 1 回だけ評価されます。入れ子の多段構造化束縛（`auto [a, [b, c]] = ...;` など）や可変長コンテナー（`array<T>`）はサポートされません。

## 確定代入・2 層 `const`・`null`

- **確定代入**: 明示的な型を持つ可変ローカル変数は初期化子なしで宣言でき、最初の読み取り前に代入できます。完全な制御フローグラフ（CFG）解析により、分岐、0 回実行され得るループ、オーバーロード演算子の例外送出エッジ、型付き `catch` の記述順、入れ子の `try`/`finally`、後方 `goto` チェーンを含め未代入経路での読み取りが拒否されます。遅延初期化した構造体ローカル変数への最初の完全代入はコンストラクションとして扱われ、以降の代入では代入演算子が呼ばれます。[examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs) を参照してください。
- **2 層 `const`（裸のハンドルとラッパー値型）**:
  - **裸のクラス／インターフェースハンドル**（`class C`、`interface I`）では、`const C` は対象オブジェクト不変（スロット再束縛可）、`C const` はスロット再束縛不可（対象可変）、`const C const` は両方不変を表します。
  - **ラッパー値型**（`shared<T>`、`handle<T>`、`weak<T>`、`optional<T>`）では、外側の `const` はラッパー値スロット自体を修飾し、内側の `const` はペイロードを修飾します。たとえば `const shared<C>` はラッパースロットの再束縛を防ぎ（対象 `C` は可変）、`shared<const C>` はそのラッパー経由での対象変更を防ぎ（スロットは再束縛可）、`const shared<const C>` は両方を防ぎます。
  - `readonly<T>` は削除されました。移行診断を出力する目的でのみ名前が予約されています。

```VeroScript
// 裸のクラスハンドル:
const Node view = Node();         // 対象は読み取り専用、スロットは再束縛可
Node const fixed = Node();        // スロット固定、対象は可変
const Node const locked = Node(); // スロット固定かつ対象読み取り専用

// ラッパー値型:
const shared<Node> fixed_wrapper = shared<Node>(Node());          // ラッパースロット固定、対象は可変
shared<const Node> readonly_payload = shared<const Node>(Node()); // 対象読み取り専用、スロットは再束縛可
```

- **予約語 `null`**: `null` は `nullptr` と等価な予約リテラルとなり、識別子としては使用できません。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
