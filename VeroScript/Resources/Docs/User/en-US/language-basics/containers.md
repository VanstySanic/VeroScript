# Containers

VeroScript container types use generic arguments to describe their element or key/value types. Except for fixed-size native arrays, containers are generally represented by shared handles; assigning a container to another variable can make both variables refer to the same container object.

## Common rules

Container types use angle brackets for type arguments, support both copy-list (`= {...}`) and direct braced initialization (`array<int> values{1, 2, 3};`, evaluated strictly left to right), and `len` returns their element or entry count:

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

Built-in `pair<A, B>` supports two-value construction and CTAD (`pair(1, "x")` / `pair{1, "x"}`), and unpacks cleanly with local structured bindings (`auto [k, v] = item;`). Inserted elements must match the declared element type; wrong index or map-key types (such as indexing `map<int, int>` with `string` or `int64`) are rejected at compile time. Value types such as structs are copied on insertion; classes and other handle types retain their handle semantics.

Most containers support range iteration. A value loop variable receives an element copy; a `T&` loop variable can modify the element in the container. Maps also support value, key, and key/value-entry iteration.

## `map` and `ordered_map`

`map<K, V>` associates keys with values and uses indexing to access a value:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

Common operations include:

| Operation | Description |
| --- | --- |
| `m[key]` | Read or write the value for a key |
| `key in m` | Test whether a key exists (membership operator; also works on sets) |
| `m.has(key)` | Test whether a key exists |
| `m.remove(key)` | Remove a key and return whether it was removed |
| `m.keys()` | Return the keys as `array<K>` |
| `m.values()` | Return the values as `array<V>` |
| `m.entries()` | Return the key/value entries as an array |
| `m.clear()` | Clear the map |
| `len(m)` | Return the number of keys |

`map` is unordered; the order returned by `keys()` is unspecified. `ordered_map` preserves the first-insertion order of distinct keys. Updating an existing key does not move it.

A script class can be used as a key in a map or as a member of a set, including ordered and multi variants. Containers hold these objects strongly and compare their identity. Two distinct instances remain separate even when their fields match. A null script reference has no key identity.

## Key eligibility, standard concepts, and script struct keys

All seven associative containers (`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) share one unified key-eligibility check. Type aliases declared with `using` or `typedef` (for example `using Index = int;`) resolve transparently in both direct declarations (`map<Index, int>`, `set<Index>`) and generic instantiations.

### Supported key categories

| Key kind | Equality & storage rule |
| --- | --- |
| Built-in scalars & strings | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring` (and their aliases) compare by value. |
| Enums | Scoped enums and eligible host enums preserve enum type identity and compare by value. |
| Script classes, host classes, `shared<T>` / `handle<T>` | Held strongly and compared by **instance or wrapper identity**, ignoring fields and any user-defined `operator==` or `hash()`. Null or invalid handles are rejected. |
| Host structs | Stored by copy when the host registers clone, equals, and hash callbacks for the type. |
| Script structs | Stored as **independent value snapshots** and compared by value when the struct satisfies the v1 value-key contract below. |
| Rejected types | `bool`, `float`, `double`, `variant`, interfaces, `weak<T>`, and dynamic containers cannot be keys. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash`, and `std::key_equal`

The `std` namespace provides two independent single-parameter concepts and two key-protocol functions:

- `std::Equatable<T>`: satisfied when `requires(const T a, const T b) { { a == b } -> bool; }` holds.
- `std::Hashable<K>`: satisfied when `K` has a complete container key protocol. A class with a deleted `operator==` still satisfies `std::Hashable<K>` (by identity) while failing `std::Equatable<K>`; a struct with only `operator==` satisfies `std::Equatable<T>` but not `std::Hashable<T>`.
- `std::hash(k) -> uint64` and `std::key_equal(a, b) -> bool`: invoke the exact key protocol used by associative containers (with automatic read-only borrowing; explicit `std::hash<K>(k)` / `std::key_equal<K>(a, b)` are also supported).

### Script struct value keys (v1 contract)

To use a script `struct K` as a map key or set element:

1. **Required methods**: `K` must declare a public, non-deleted, non-template `bool operator==(const K& other) const` (which may be `= default`) and `uint64 hash() const`. Implicit memberwise equality alone is not sufficient.
2. **Copyable value fields**: `K` must be memberwise copyable (implicit or `= default` copy constructor; custom normal constructors are allowed and a default constructor is not required). Instance fields and base fields may be integers, `char`, `bool`, `string`, enums, or nested copyable script structs. Reference fields, `mutable` fields, floating-point fields (`float`/`double`), class handles, wrappers, containers, and user-defined copy constructors or destructors are rejected for struct keys in v1.
3. **Hash consistency obligation**: `operator==` must be reflexive, symmetric, and transitive, and `std::key_equal(a, b)` must imply `std::hash(a) == std::hash(b)`. Both methods must be stable and free of observable side effects. Hash values are not guaranteed stable across processes, architectures, or versions.
4. **Snapshot, mutation, and reentrancy**: Inserting a struct key stores an independent snapshot; mutating the caller's variable or a copy returned by `keys()` / `entries()` does not alter stored keys. Direct map entry iteration (`pair<K, V>&`) forbids mutating `.first`. Reentering the same container while its key `hash()` or `operator==` is running is rejected, and exceptions leave the container state unchanged.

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
		return cast<uint64>(id & 1); // intentional hash collision for 1 and 3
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
	print(std::hash(a) == std::hash(c)); // true (collision)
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

## `multimap` and `ordered_multimap`

`multimap<K, V>` allows one key to have multiple values. Use `add` to append a value; indexing returns the `array<V>` associated with the key:

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` removes all values stored under that key. `ordered_multimap` additionally preserves the first-insertion order of distinct keys.

## `set` and `multiset`

`set<T>` stores unique elements. Adding an existing element does not create a second element:

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` removes an element, and `clear()` empties the set. `multiset<T>` permits repeated values and provides `count(value)`:

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

For a `multiset`, `remove(value)` removes one occurrence. `ordered_multiset` preserves the first-insertion order of distinct values.

## Queues, stacks, priority queues, and deques

| Type | Semantics | Common operations |
| --- | --- | --- |
| `queue<T>` | First in, first out | `push`, `pop`, `front` |
| `stack<T>` | Last in, first out | `push`, `pop`, `top` |
| `priority_queue<T>` | Removes by priority; the current implementation returns the maximum first | `push`, `pop`, `top` |
| `deque<T>` | Insertion and removal at both ends, plus integer indexing | `push_front`, `push_back`, `pop_front`, `pop_back` |

For example, `queue<T>` adds at the back and removes from the front, while `stack<T>` adds and removes at the top. Use `len` to obtain the current number of elements.

## Map iteration

A map can be iterated by value or by key/value entry:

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

You can also iterate over `scores.keys()` and access each value with `scores[key]`. The order of an unordered map must not be used as program logic.

### Snapshots and entry views

`m.entries()` returns an `array<pair<K, V>>` of value snapshots. A `pair<K, V>&` obtained by iterating `m` directly is a writable view of the map entry. Do not use a reference to an element of `m.entries()` as if it were a reference into the map; modify the map through direct entry iteration or `m[key]`.

## `channel`

`channel<T>` is a shared handle used to communicate between concurrent tasks. The `concurrent.vs` standard library provides `channel_send`, `channel_recv`, and `channel_close` functions:

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

Channels are normally used with `spawn`, `join`, and task functions. Blocking behavior, transferable types, and task lifetime belong in the concurrency runtime reference rather than the general container reference.

Container lengths and element counts, including `multiset.count(value)`, return nonnegative `int64`. Deque indices use `int64`, while map keys retain their declared key type. See [Built-in functions](../standard-library/builtins.md) for length conversion and range rules, and [Concurrency](../standard-library/concurrent.md) for channel counts and capacities.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
