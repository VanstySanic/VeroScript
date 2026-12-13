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

## `auto` 変数

`auto` はイニシャライザから型を推測します。

```VeroScript
auto answer = 42;
auto text = "hello";
```

`auto` 変数を初期化する必要があります。推論されると、静的に型指定された変数のままになり、後で別の型を割り当てることはできません。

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
