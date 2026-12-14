# コンテナ

VeroScript コンテナ タイプは、汎用引数を使用して要素またはキー/値のタイプを記述します。固定サイズのネイティブ配列を除き、コンテナは通常、共有ハンドルによって表されます。コンテナを別の変数に割り当てると、両方の変数が同じコンテナ オブジェクトを参照するようになります。

## 共通ルール

コンテナ型は型引数に山括弧を使用し、コピーリスト初期化（`= {...}`）と中括弧付き直接初期化（`array<int> values{1, 2, 3};`、厳密に左から右へ評価）の両方をサポートします。`len` はその要素またはエントリ数を返します。

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

組み込みの `pair<A, B>` は 2 値構築と CTAD（`pair(1, "x")` / `pair{1, "x"}`）をサポートし、ローカル構造化束縛（`auto [k, v] = item;`）で簡潔に展開できます。挿入された要素は、宣言された要素タイプと一致する必要があります。不正なインデックス型やマップキー型（たとえば `map<int, int>` を `string` や `int64` でインデックス参照するなど）はコンパイル時に拒否されます。構造体などの値の型は挿入時にコピーされます。クラスとその他のハンドル タイプは、ハンドル セマンティクスを保持します。

ほとんどのコンテナは範囲の反復をサポートしています。値ループ変数は要素のコピーを受け取ります。 `T&` ループ変数はコンテナ内の要素を変更できます。マップは、値、キー、およびキー/値エントリの反復もサポートします。

## `map` および `ordered_map`

`map<K, V>` は、キーを値に関連付け、インデックスを使用して値にアクセスします。

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

一般的な操作は次のとおりです。

|操作 |説明 |
| --- | --- |
| `m[key]` |キーの値の読み取りまたは書き込み |
| `key in m` |キーが存在するかどうかをテストする（メンバーシップ演算子。セットでも利用可能） |
| `m.has(key)` |キーが存在するかどうかをテストする |
| `m.remove(key)` |キーを削除し、削除されたかどうかを返します。
| `m.keys()` |キーを `array<K>` | として返します。
| `m.values()` |値を `array<V>` | として返します。
| `m.entries()` |キー/値エントリを配列として返します。
| `m.clear()` |マップをクリアする |
| `len(m)` |キーの数を返す |

`map` は順序付けされていません。 `keys()` によって返される順序は指定されていません。 `ordered_map` は、個別のキーの最初の挿入順序を保持します。既存のキーを更新しても、キーは移動されません。

スクリプトのクラスは、マップのキーや集合の要素に使用できます。順序付きの型と重複を許す型でも同様です。コンテナーはオブジェクトを強参照で保持し、インスタンスの同一性で比較します。フィールドの値が同じでも、別々のインスタンスは異なるキーです。スクリプトの null 参照にはキーとしての同一性がありません。

## キー適格性、標準コンセプト、およびスクリプト構造体キー

7 つすべての連想コンテナ（`map`、`ordered_map`、`multimap`、`ordered_multimap`、`set`、`multiset`、`ordered_multiset`）は単一の統一されたキー適格性検査を共有します。`using` または `typedef` で宣言された型エイリアス（例：`using Index = int;`）は、直接宣言（`map<Index, int>`、`set<Index>`）とジェネリック実体化の双方で透過的に解決されます。

### サポートされるキーカテゴリ

| キーの種類 | 等価性および格納規則 |
| --- | --- |
| 組み込みスカラーと文字列 | `char`、`int`、`unsigned int`、`int64`、`uint64`、`string`、`wstring`（およびそれらのエイリアス）は値で比較されます。 |
| 列挙型 | スコープ付き列挙型および適格なホスト列挙型は列挙型の同一性を保持し、値で比較されます。 |
| スクリプトクラス、ホストクラス、`shared<T>` / `handle<T>` | 強参照で保持され、フィールドやユーザー定義の `operator==` / `hash()` を無視して**インスタンスまたはラッパーの同一性**で比較されます。null または無効なハンドルは拒否されます。 |
| ホスト構造体 | ホストがその型に対して clone・equals・hash コールバックを登録している場合、コピーで格納されます。 |
| スクリプト構造体 | 構造体が下記の v1 値キー契約を満たす場合、**独立した値スナップショット**として格納され、値で比較されます。 |
| 拒否される型 | `bool`、`float`、`double`、`variant`、インターフェース、`weak<T>`、動的コンテナはキーにできません。 |

### `std::Equatable<T>`、`std::Hashable<K>`、`std::hash`、および `std::key_equal`

`std` 名前空間は、2 つの独立した単一パラメータコンセプトと 2 つのキープロトコル関数を提供します。

- `std::Equatable<T>`: `requires(const T a, const T b) { { a == b } -> bool; }` が成り立つときに満たされます。
- `std::Hashable<K>`: `K` が完全なコンテナキープロトコルを持つときに満たされます。`operator==` が削除されたクラスでも（同一性により）`std::Hashable<K>` を満たしますが、`std::Equatable<K>` は満たしません。`operator==` のみを持つ構造体は `std::Equatable<T>` を満たしますが、`std::Hashable<T>` は満たしません。
- `std::hash(k) -> uint64` および `std::key_equal(a, b) -> bool`: 連想コンテナが使用するのとまったく同じキープロトコルを呼び出します（自動的な読み取り専用借用に対応し、明示的な `std::hash<K>(k)` / `std::key_equal<K>(a, b)` もサポートされます）。

### スクリプト構造体値キー（v1 契約）

スクリプトの `struct K` をマップのキーまたはセットの要素として使用するには、次の条件を満たす必要があります。

1. **必須メソッド**: `K` は公開、非削除、非テンプレートの `bool operator==(const K& other) const`（`= default` 可）と `uint64 hash() const` を宣言する必要があります。暗黙的なメンバーごとの等価性だけでは不十分です。
2. **コピー可能な値フィールド**: `K` はメンバーごとにコピー可能である必要があります（暗黙または `= default` のコピーコンストラクタ。通常のカスタムコンストラクタは許可され、既定コンストラクタは必須ではありません）。インスタンスフィールドおよび基底フィールドには、整数、`char`、`bool`、`string`、列挙型、またはネストされたコピー可能なスクリプト構造体を使用できます。参照フィールド、`mutable` フィールド、浮動小数点フィールド（`float`/`double`）、クラスハンドル、ラッパー、コンテナ、およびユーザー定義のコピーコンストラクタやデストラクタは v1 の構造体キーでは拒否されます。
3. **ハッシュ整合性義務**: `operator==` は反射律・対称律・推移律を満たす必要があり、`std::key_equal(a, b)` が成り立つならば `std::hash(a) == std::hash(b)` でなければなりません。両メソッドは安定しており、観測可能な副作用を持たない必要があります。ハッシュ値はプロセス、アーキテクチャ、バージョン間で安定していることは保証されません。
4. **スナップショット、変更、および再入**: 構造体キーを挿入すると独立したスナップショットが格納されるため、呼び出し元の変数や `keys()` / `entries()` が返したコピーを変更しても格納済みキーは変わりません。直接のマップエントリ反復（`pair<K, V>&`）では `.first` の変更が禁止されます。キーの `hash()` または `operator==` の実行中に同じコンテナへ再入する操作は拒否され、例外が発生してもコンテナの状態は変更されません。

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
		return cast<uint64>(id & 1); // 1 と 3 で意図的にハッシュ衝突させる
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
	print(std::hash(a) == std::hash(c)); // true（衝突）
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

## `multimap` および `ordered_multimap`

`multimap<K, V>` では、1 つのキーに複数の値を含めることができます。値を追加するには、`add` を使用します。インデックス作成により、キーに関連付けられた `array<V>` が返されます。

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` は、そのキーの下に保存されているすべての値を削除します。 `ordered_multimap` はさらに、個別のキーの最初の挿入順序を保持します。

## `set` および `multiset`

`set<T>` には固有の要素が格納されます。既存の要素を追加しても、2 番目の要素は作成されません。

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` は要素を削除し、`clear()` はセットを空にします。 `multiset<T>` は値の繰り返しを許可し、`count(value)` を提供します。

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

`multiset` の場合、`remove(value)` はオカレンスを 1 つ削除します。 `ordered_multiset` は、個別の値の最初の挿入順序を保持します。

## キュー、スタック、優先キュー、およびデキュー

|タイプ |セマンティクス |共通操作 |
| --- | --- | --- |
| `queue<T>` |先入れ先出し | `push`、`pop`、`front` |
| `stack<T>` |後入れ先出し | `push`、`pop`、`top` |
| `priority_queue<T>` |優先的に削除します。現在の実装では、最初に最大値が返されます。 `push`、`pop`、`top` |
| `deque<T>` |両端での挿入と削除、および整数インデックス | `push_front`、`push_back`、`pop_front`、`pop_back` |

たとえば、`queue<T>` は後ろに追加して前から削除しますが、`stack<T>` は先頭に追加して削除します。現在の要素数を取得するには、`len` を使用します。

## マップの反復

マップは、値またはキー/値のエントリによって反復できます。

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

`scores.keys()` を反復処理し、`scores[key]` を使用して各値にアクセスすることもできます。順序なしマップの順序をプログラム ロジックとして使用してはなりません。

### スナップショットとエントリ ビュー

`m.entries()` は、値としての `array<pair<K, V>>` スナップショットを返します。`m` 自体を反復して取得した `pair<K, V>&` は、マップ エントリへの書き込み可能なビューです。`m.entries()` の要素への参照をマップ内部への参照として扱わないでください。直接のエントリ反復または `m[key]` を使ってマップを変更します。

## `channel`

`channel<T>` は、同時タスク間の通信に使用される共有ハンドルです。 `concurrent.vs` 標準ライブラリは、`channel_send`、`channel_recv`、および `channel_close` 関数を提供します。

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

チャネルは通常、`spawn`、`join`、およびタスク関数で使用されます。ブロッキング動作、転送可能なタイプ、およびタスクの有効期間は、一般的なコンテナー参照ではなく、同時実行ランタイム参照に属します。

コンテナーの長さと `multiset.count(value)` などの要素数は非負の `int64` を返します。deque のインデックスには `int64` を使い、map のキーは宣言したキー型を保持します。長さの変換と範囲は[組み込み関数](../standard-library/builtins.md)、チャネルの個数と容量は[並行処理](../standard-library/concurrent.md)を参照してください。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
