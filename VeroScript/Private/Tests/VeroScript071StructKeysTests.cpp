// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestEngine.h"
#include "VeroScriptTestVm.h"
#include "VeroScriptTestTemporaryDirectory.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptLocale.h"
#include "VeroScriptPackage.h"
#include "VeroScriptSession.h"
#include "VeroScriptVersion.h"
#include "VeroScriptVm.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace VeroScript;

namespace
{
	int GFailures = 0;

	bool Expect(const bool Cond, const char* Label, const std::string& Detail = {})
	{
		if (!Cond)
		{
			std::cerr << "FAIL [" << Label << "]";
			if (!Detail.empty()) std::cerr << ": " << Detail;
			std::cerr << '\n';
			++GFailures;
			return false;
		}
		return true;
	}

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const FRunResult Res =
		    Test::FEngine::RunSource(Source, "<071-struct-keys>", Out, Err, ERunMode::Script);
		if (!Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: compile/run failed:\n" << Err.str() << '\n';
			++GFailures;
			return false;
		}
		if (Out.str() != Expected)
		{
			std::cerr << "FAIL [" << Label << "]: expected:\n" << Expected << "got:\n" << Out.str() << '\n';
			++GFailures;
			return false;
		}
		return true;
	}

	bool CompileOrRunMustFail(const std::string& Source, const char* Label, const char* ExpectedNeedle = nullptr)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const FRunResult Res =
		    Test::FEngine::RunSource(Source, "<071-struct-keys-neg>", Out, Err, ERunMode::Script);
		if (Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly succeeded! Output:\n" << Out.str() << '\n';
			++GFailures;
			return false;
		}
		if (ExpectedNeedle && Err.str().find(ExpectedNeedle) == std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: expected needle '" << ExpectedNeedle
			          << "', got:\n" << Err.str() << '\n';
			++GFailures;
			return false;
		}
		return true;
	}

	void WriteTextFile(const std::filesystem::path& Path, const std::string& Content)
	{
		std::filesystem::create_directories(Path.parent_path());
		std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
		Out << Content;
	}

	std::vector<std::uint8_t> ReadBinaryFile(const std::filesystem::path& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return {};
		return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(In), {});
	}

	// =========================================================================
	// 1. Unified Key Eligibility & Alias Resolution across all 7 containers
	// =========================================================================
	void TestAliasesAndSevenContainers()
	{
		// Explicit declarations + empty ctors + template deduction for int, using Index, typedef Index
		RunExpectOutput(R"VS(
using UsingIdx = int;
typedef int TypedefIdx;

template<typename K>
int probeMap(K k)
{
    map<K, int> m = map<K, int>();
    m[k] = 4;
    return m[k];
}

void main()
{
    map<UsingIdx, int> m1 = map<UsingIdx, int>();
    ordered_map<UsingIdx, int> om1 = ordered_map<UsingIdx, int>();
    multimap<UsingIdx, int> mm1 = multimap<UsingIdx, int>();
    ordered_multimap<UsingIdx, int> omm1 = ordered_multimap<UsingIdx, int>();
    set<UsingIdx> s1 = set<UsingIdx>();
    multiset<UsingIdx> ms1 = multiset<UsingIdx>();
    ordered_multiset<UsingIdx> oms1 = ordered_multiset<UsingIdx>();

    m1[1] = 10; om1[1] = 20; mm1.add(1, 30); omm1.add(1, 40);
    s1.add(1); ms1.add(1); oms1.add(1);

    map<TypedefIdx, int> m2 = map<TypedefIdx, int>();
    ordered_map<TypedefIdx, int> om2 = ordered_map<TypedefIdx, int>();
    multimap<TypedefIdx, int> mm2 = multimap<TypedefIdx, int>();
    ordered_multimap<TypedefIdx, int> omm2 = ordered_multimap<TypedefIdx, int>();
    set<TypedefIdx> s2 = set<TypedefIdx>();
    multiset<TypedefIdx> ms2 = multiset<TypedefIdx>();
    ordered_multiset<TypedefIdx> oms2 = ordered_multiset<TypedefIdx>();

    m2[2] = 11; om2[2] = 21; mm2.add(2, 31); omm2.add(2, 41);
    s2.add(2); ms2.add(2); oms2.add(2);

    UsingIdx u = 7;
    TypedefIdx t = 8;
    print(m1[1] + om1[1] + mm1[1][0] + omm1[1][0] + (1 in s1 ? 1 : 0) + (1 in ms1 ? 1 : 0) + (1 in oms1 ? 1 : 0));
    print(m2[2] + om2[2] + mm2[2][0] + omm2[2][0] + (2 in s2 ? 1 : 0) + (2 in ms2 ? 1 : 0) + (2 in oms2 ? 1 : 0));
    print(probeMap(u));
    print(probeMap(t));
}
)VS", "103\n107\n4\n4\n", "aliases_all_7_containers");

		// Valid shared<const C>, shared<C const>, shared<const int>, scoped enum, generic struct key
		RunExpectOutput(R"VS(
class C { public int x = 1; };
enum class Color { Red, Blue };
template<typename T>
struct KeyBox {
    T v;
    KeyBox(T x) { v = x; }
    bool operator==(const KeyBox<T>& other) const = default;
    uint64 hash() const { return cast<uint64>(v); }
};

void main()
{
    map<shared<const int>, int> m1 = map<shared<const int>, int>();
    map<shared<const C>, int> m2 = map<shared<const C>, int>();
    map<shared<C const>, int> m3 = map<shared<C const>, int>();
    map<Color, int> m4 = map<Color, int>();
    map<KeyBox<int>, int> m5 = map<KeyBox<int>, int>();
    m4[Color::Red] = 9;
    m5[KeyBox<int>(5)] = 55;
    print(m4[Color::Red]);
    print(m5[KeyBox<int>(5)]);
}
)VS", "9\n55\n", "valid_shared_const_enum_generic_struct");

		// Invalid key types and invalid aliases must be rejected
		CompileOrRunMustFail("using Bad = bool; void main() { map<Bad, int> m; }", "reject_alias_bool");
		CompileOrRunMustFail("using Bad = float; void main() { set<Bad> s; }", "reject_alias_float");
		CompileOrRunMustFail("using Bad = double; void main() { ordered_map<Bad, int> m; }", "reject_alias_double");
		CompileOrRunMustFail("using Bad = const int; void main() { map<Bad, int> m; }", "reject_alias_const_int");
		CompileOrRunMustFail("class C {}; using Bad = const C; void main() { map<Bad, int> m; }", "reject_alias_const_class");
		CompileOrRunMustFail("using Bad = const shared<int>; void main() { map<Bad, int> m; }", "reject_alias_const_shared");
		CompileOrRunMustFail("enum Unscoped { A, B }; void main() { map<Unscoped, int> m; }", "reject_unscoped_enum");
		CompileOrRunMustFail("void main() { map<variant, int> m; }", "reject_variant");
		CompileOrRunMustFail("class C {}; void main() { map<weak<C>, int> m; }", "reject_weak");
		CompileOrRunMustFail("interface IFoo { int f(); }; void main() { map<IFoo, int> m; }", "reject_interface");
		CompileOrRunMustFail("void main() { map<array<int>, int> m; }", "reject_dynamic_array");
		CompileOrRunMustFail("void main() { auto m = map<bool, int>(); }", "reject_empty_ctor_bool");
	}

	// =========================================================================
	// 2. Authoritative CORE-08 Spec Sample
	// =========================================================================
	void TestAuthoritativeSpecSample()
	{
		RunExpectOutput(R"VS(
struct Key {
    int id = 0;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id & 1); }
};

template<std::Hashable K>
bool containsKey(std::map<K,int> m, K k)
{
    return k in m;
}

void main()
{
    Key a = Key(1);
    Key b = Key(1);
    Key c = Key(3);
    print(std::hash(a) == std::hash(c));
    print(std::key_equal(a, c));

    std::map<Key,int> m = std::map<Key,int>();
    m[a] = 10;
    m[c] = 30;
    m[b] = 11;
    a.id = 9;
    print(len(m));
    print(m[b]);
    print(m[c]);
    print(containsKey(m, a));
}
)VS", "true\nfalse\n2\n11\n30\nfalse\n", "authoritative_spec_sample");
	}

	// =========================================================================
	// 3. std::Equatable, std::Hashable, std::hash, std::key_equal
	// =========================================================================
	void TestStandardConceptsAndOperations()
	{
		RunExpectOutput(R"VS(
int GProbeSideEffect = 0;

struct EqOnly {
    int x = 0;
    bool operator==(const EqOnly& other) const = default;
};

struct Key {
    int id = 0;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { GProbeSideEffect = GProbeSideEffect + 1; return cast<uint64>(id); }
};

class NoEqClass {
public:
    int v = 0;
    bool operator==(const NoEqClass const& other) const = delete;
};

class Base { public int v = 1; };
class Derived : public Base { public int w = 2; };

template<typename T>
string classify()
{
    bool eq = false;
    bool ha = false;
    if constexpr (std::Equatable<T>) { eq = true; }
    if constexpr (::std::Hashable<T>) { ha = true; }
    return (eq ? "T" : "F") + "," + (ha ? "T" : "F");
}

// Ordinary user identifiers `hash` and `key_equal` must remain usable!
int hash(int x) { return x + 100; }
int key_equal(int a, int b) { return a + b; }

void main()
{
    print(classify<EqOnly>());
    print(classify<Key>());
    print(classify<NoEqClass>());
    print(GProbeSideEffect);

    Key k1 = Key(42);
    Key k2 = Key(42);
    print(std::hash(k1) == std::hash(&k1));
    print(std::key_equal(k1, k2));
    print(std::key_equal(&k1, &k2));
    print(std::hash<Key>(Key(42)) == 42ul);

    Derived d1 = Derived();
    Derived d2 = Derived();
    print(std::key_equal<Base>(d1, d1));
    print(std::key_equal<Base>(d1, d2));

    print(hash(5));
    print(key_equal(3, 4));
}
)VS", "T,F\nT,T\nF,T\n0\ntrue\ntrue\ntrue\ntrue\ntrue\nfalse\n105\n7\n", "std_concepts_and_operations");

		// Mixed types without explicit K rejected
		CompileOrRunMustFail(R"VS(
void main() { print(std::key_equal(1, 1l)); }
)VS", "reject_mixed_key_equal_without_explicit_K");

		// Cannot take `&` of temporary in std::hash(&temp)
		CompileOrRunMustFail(R"VS(
struct Key {
    int id = 0;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
void main() { print(std::hash(&Key(1))); }
)VS", "reject_ref_temp_in_std_hash");
	}

	// =========================================================================
	// 4. Script Struct Key Protocol Negative Checks & Diagnostics
	// =========================================================================
	void TestStructKeyNegativeProtocol()
	{
		// Missing hash()
		CompileOrRunMustFail(R"VS(
struct Bad { int x = 0; bool operator==(const Bad& o) const = default; };
void main() { map<Bad, int> m; }
)VS", "neg_missing_hash", "hash");

		// Missing operator==
		CompileOrRunMustFail(R"VS(
struct Bad { int x = 0; uint64 hash() const { return cast<uint64>(x); } };
void main() { map<Bad, int> m; }
)VS", "neg_missing_eq", "operator==");

		// Non-const hash()
		CompileOrRunMustFail(R"VS(
struct Bad {
    int x = 0;
    bool operator==(const Bad& o) const = default;
    uint64 hash() { return cast<uint64>(x); }
};
void main() { map<Bad, int> m; }
)VS", "neg_nonconst_hash", "const");

		// Wrong return type on hash()
		CompileOrRunMustFail(R"VS(
struct Bad {
    int x = 0;
    bool operator==(const Bad& o) const = default;
    int hash() const { return x; }
};
void main() { map<Bad, int> m; }
)VS", "neg_wrong_hash_return", "uint64");

		// Private hash()
		CompileOrRunMustFail(R"VS(
struct Bad {
    int x = 0;
    bool operator==(const Bad& o) const = default;
    private uint64 hash() const { return cast<uint64>(x); }
};
void main() { map<Bad, int> m; }
)VS", "neg_private_hash", "public");

		// Mutable field rejected with field path
		CompileOrRunMustFail(R"VS(
struct Bad {
    int x = 0;
    mutable int cache = 0;
    bool operator==(const Bad& o) const = default;
    uint64 hash() const { return cast<uint64>(x); }
};
void main() { map<Bad, int> m; }
)VS", "neg_mutable_field", "cache");

		// Float field in nested struct rejected with nested field path
		CompileOrRunMustFail(R"VS(
struct Inner { double weight = 0.0; };
struct Bad {
    Inner inner;
    bool operator==(const Bad& o) const = default;
    uint64 hash() const { return 0ul; }
};
void main() { map<Bad, int> m; }
)VS", "neg_nested_double_field", "inner.weight");

		// Shared/handle field rejected
		CompileOrRunMustFail(R"VS(
struct Bad {
    shared<int> ptr;
    bool operator==(const Bad& o) const { return true; }
    uint64 hash() const { return 0ul; }
};
void main() { map<Bad, int> m; }
)VS", "neg_shared_field", "ptr");

		// Deleted copy constructor rejected
		CompileOrRunMustFail(R"VS(
struct Bad {
    int x = 0;
    Bad(int v) { x = v; }
    Bad(const Bad& o) = delete;
    bool operator==(const Bad& o) const = default;
    uint64 hash() const { return cast<uint64>(x); }
};
void main() { map<Bad, int> m; }
)VS", "neg_deleted_copy_ctor", "copy constructor");

		// Custom destructor rejected
		CompileOrRunMustFail(R"VS(
struct Bad {
    int x = 0;
    ~Bad() { int y = x; }
    bool operator==(const Bad& o) const = default;
    uint64 hash() const { return cast<uint64>(x); }
};
void main() { map<Bad, int> m; }
)VS", "neg_custom_dtor", "destructor");
	}

	// =========================================================================
	// 5. Two Equalities, Snapshots, All 7 Containers w/ Constant-0 Hash, Ordering & Refs
	// =========================================================================
	void TestCollisionsOrderingSnapshotsAndRefs()
	{
		std::cout << "  [5a] snapshots_and_class_identity\n" << std::flush;
		// Snapshot isolation (`id` equal, `label` distinct -> retains first `label`) + class identity
		RunExpectOutput(R"VS(
struct TagKey {
    int id;
    string label;
    TagKey(int i, string l) { id = i; label = l; }
    bool operator==(const TagKey& other) const { return id == other.id; }
    uint64 hash() const { return cast<uint64>(id); }
};

class AlwaysEqClass {
public:
    int x = 0;
    AlwaysEqClass(int v) { x = v; }
    bool operator==(const AlwaysEqClass const& other) const { return true; }
};

void main()
{
    map<TagKey, int> m = map<TagKey, int>();
    TagKey k1 = TagKey(7, "first");
    TagKey k2 = TagKey(7, "second");
    m[k1] = 100;
    m[k2] = 200;
    k1.label = "mutated_orig";
    auto ks = m.keys();
    ks[0].label = "mutated_copy";
    auto ks2 = m.keys();
    print(len(m));
    print(m[k2]);
    print(ks2[0].label);

    // Class identity keys ignore operator==
    AlwaysEqClass c1 = AlwaysEqClass(1);
    AlwaysEqClass c2 = AlwaysEqClass(2);
    map<AlwaysEqClass, int> cm = map<AlwaysEqClass, int>();
    cm[c1] = 10;
    cm[c2] = 20;
    print(c1 == c2);
    print(len(cm));
    print(cm[c1]);
    print(cm[c2]);
}
)VS", "1\n200\nfirst\ntrue\n2\n10\n20\n", "snapshots_and_class_identity");

		std::cout << "  [5b] all_7_containers_constant_zero_hash\n" << std::flush;
		// Constant-0 hash across ALL 7 containers + ordered remove-all-1 then reinsert -> 3 then 1
		RunExpectOutput(R"VS(
struct ZeroKey {
    int id;
    ZeroKey(int n) { id = n; }
    bool operator==(const ZeroKey& other) const { return id == other.id; }
    uint64 hash() const { return 0ul; }
};

void main()
{
    ZeroKey k1 = ZeroKey(1);
    ZeroKey k3 = ZeroKey(3);

    map<ZeroKey, int> m = map<ZeroKey, int>();
    m[k1] = 10; m[k3] = 30; m[k1] = 11;
    print(len(m));

    set<ZeroKey> s = set<ZeroKey>();
    s.add(k1); s.add(k3); s.add(k1);
    print(len(s));

    multimap<ZeroKey, int> mm = multimap<ZeroKey, int>();
    mm.add(k1, 10); mm.add(k3, 30); mm.add(k1, 11);
    print(len(mm));
    print(len(mm[k1]));

    multiset<ZeroKey> ms = multiset<ZeroKey>();
    ms.add(k1); ms.add(k3); ms.add(k1);
    print(len(ms));
    print(ms.count(k1));
    print(ms.remove(k1));
    print(ms.count(k1));

    ordered_map<ZeroKey, int> om = ordered_map<ZeroKey, int>();
    om[k1] = 10; om[k3] = 30; om[k1] = 11;
    om.remove(k1);
    om[k1] = 99;
    auto omk = om.keys();
    print(omk[0].id);
    print(omk[1].id);

    ordered_multiset<ZeroKey> oms = ordered_multiset<ZeroKey>();
    oms.add(k1); oms.add(k3); oms.add(k1);
    oms.remove(k1);
    oms.remove(k1);
    oms.add(k1);
    auto omsv = oms.values();
    print(omsv[0].id);
    print(omsv[1].id);
}
)VS", "2\n2\n2\n2\n3\n2\ntrue\n1\n3\n1\n3\n1\n", "all_7_containers_constant_zero_hash");

		std::cout << "  [5c] value_ref_survives_rehash\n" << std::flush;
		// Value-ref survival across rehash
		RunExpectOutput(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id) * 2654435761ul; }
};

void main()
{
    map<Key, int> m = map<Key, int>();
    Key k0 = Key(0);
    m[k0] = 5;
    int& v = m[k0];
    for (int i = 1; i <= 250; ++i)
    {
        m[Key(i)] = i * 2;
    }
    v = 777;
    print(m[k0]);
    print(len(m));
}
)VS", "777\n251\n", "value_ref_survives_rehash");

		std::cout << "  [5d] value_ref_invalidated_on_erase_reinsert\n" << std::flush;
		// Value-ref invalidation on erase + reinsert equal key (including RHS erasing before writeback)
		CompileOrRunMustFail(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};

void main()
{
    map<Key, int> m = map<Key, int>();
    Key k = Key(1);
    m[k] = 10;
    int& r = m[k];
    m.remove(k);
    m[k] = 20;
    r = 99;
}
)VS", "value_ref_invalidated_on_erase_reinsert");

		// Map entry view .first immutability vs .second writeback
		CompileOrRunMustFail(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
void main()
{
    map<Key, int> m = map<Key, int>();
    m[Key(1)] = 10;
    for (pair<Key, int>& e : m) { e.first.id = 2; }
}
)VS", "map_entry_first_immutable");

		RunExpectOutput(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
void main()
{
    map<Key, int> m = map<Key, int>();
    m[Key(1)] = 10;
    for (pair<Key, int>& e : m) { e.second = 25; }
    print(m[Key(1)]);
}
)VS", "25\n", "map_entry_second_writeback");
	}

	// =========================================================================
	// 6. Failure Safety (throw, exit, budget, reentrancy)
	// =========================================================================
	void TestFailureSafetyAndReentrancy()
	{
		// Throw during hash() and during collision operator== preserves container intact
		RunExpectOutput(R"VS(
int GMode = 0;

struct FaultKey {
    int id;
    FaultKey(int n) { id = n; }
    bool operator==(const FaultKey& other) const
    {
        if (GMode == 2) { throw "eq_boom"; }
        return id == other.id;
    }
    uint64 hash() const
    {
        if (GMode == 1) { throw "hash_boom"; }
        return 0ul;
    }
};

void main()
{
    ordered_map<FaultKey, int> m = ordered_map<FaultKey, int>();
    m[FaultKey(1)] = 10;

    GMode = 1;
    try { m[FaultKey(2)] = 20; } catch (string e) { print(e); }

    GMode = 2;
    try { m[FaultKey(2)] = 20; } catch (string e) { print(e); }

    GMode = 0;
    print(len(m));
    print(m[FaultKey(1)]);
}
)VS", "hash_boom\neq_boom\n1\n10\n", "throw_during_hash_and_eq_preserves_map");

		// Reentrancy on SAME container rejected; access to OTHER independent container allowed
		RunExpectOutput(R"VS(
map<ReKey, int> GMap;
map<int, int> GOther;
bool GTriggerSame = false;
bool GTriggerOther = false;

struct ReKey {
    int id;
    ReKey(int n) { id = n; }
    bool operator==(const ReKey& other) const = default;
    uint64 hash() const
    {
        if (GTriggerOther) { GOther[id] = id * 10; }
        if (GTriggerSame) { int n = len(GMap); return cast<uint64>(n); }
        return cast<uint64>(id);
    }
};

void main()
{
    GMap = map<ReKey, int>();
    GOther = map<int, int>();
    GTriggerOther = true;
    GMap[ReKey(5)] = 50;
    print(GOther[5]);
    print(GMap[ReKey(5)]);
}
)VS", "50\n50\n", "other_container_allowed_during_hash");

		CompileOrRunMustFail(R"VS(
map<ReKey, int> GMap;
bool GTriggerSame = false;

struct ReKey {
    int id;
    ReKey(int n) { id = n; }
    bool operator==(const ReKey& other) const = default;
    uint64 hash() const
    {
        if (GTriggerSame) { int n = len(GMap); return cast<uint64>(n); }
        return cast<uint64>(id);
    }
};

void main()
{
    GMap = map<ReKey, int>();
    GMap[ReKey(1)] = 10;
    GTriggerSame = true;
    GMap[ReKey(2)] = 20;
}
)VS", "reentrant_same_container_rejected", "reentrant");

		// exit(0) and exit(13) inside hash() propagate cleanly
		{
			auto TestExitCode = [](int Code, const char* Label)
			{
				const std::string Src =
				    "int GFire = 0;\n"
				    "struct ExitKey {\n"
				    "    int id;\n"
				    "    ExitKey(int n) { id = n; }\n"
				    "    bool operator==(const ExitKey& o) const = default;\n"
				    "    uint64 hash() const { if (GFire == 1) { exit(" + std::to_string(Code) + "); } return cast<uint64>(id); }\n"
				    "};\n"
				    "void main() {\n"
				    "    map<ExitKey, int> m = map<ExitKey, int>();\n"
				    "    m[ExitKey(1)] = 10;\n"
				    "    GFire = 1;\n"
				    "    m[ExitKey(2)] = 20;\n"
				    "}\n";
				std::ostringstream Out, Err;
				const FRunResult Res = Test::FEngine::RunSource(Src, "<exit-key>", Out, Err, ERunMode::Script);
				Expect(Res.bExitRequested && Res.ExitCode == Code, Label,
				    "bExitRequested=" + std::to_string(Res.bExitRequested) + " code=" + std::to_string(Res.ExitCode));
			};
			TestExitCode(0, "exit_0_in_hash");
			TestExitCode(13, "exit_13_in_hash");
		}
	}

	// =========================================================================
	// 7. Hot Reload Compatibility & Rejection
	// =========================================================================
	void TestHotReloadStructKeyRejection()
	{
		const std::string V1 = R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
map<Key, int> GStore;
void seed() { GStore = map<Key, int>(); GStore[Key(7)] = 42; }
int readKey() { return GStore[Key(7)]; }
void main() { seed(); }
)VS";

		// V2 changes hash() body -> MUST reject migrating live map and preserve V1 intact!
		const std::string V2BadHash = R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id ^ 123); }
};
map<Key, int> GStore;
void seed() { GStore = map<Key, int>(); GStore[Key(7)] = 42; }
int readKey() { return GStore[Key(7)]; }
void main() { seed(); }
)VS";

		// V3 keeps Key identical, only changes unrelated function -> MUST succeed!
		const std::string V3Compat = R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& other) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
map<Key, int> GStore;
void seed() { GStore = map<Key, int>(); GStore[Key(7)] = 42; }
int readKey() { return GStore[Key(7)] + 1; }
void main() { seed(); }
)VS";

		struct FSimpleHost final : IEngineHost
		{
			std::ostringstream Out;
			std::ostringstream Err;
			void OnPrintLine(const std::string_view Text) override { Out << Text << '\n'; }
			void OnDiagnosticLine(const std::string_view Text) override { Err << Text << '\n'; }
		};
		FSimpleHost Host;
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		Session.SetHotReloadEnabled(true);
		auto CompileOpts = Test::MakeCompileOptions();
		CompileOpts.Bindings = &Session.GetBindingCatalog();

		Expect(Session.LoadSource(V1, "<hotreload-keys>").bSuccess, "hotreload_load_v1", Host.Err.str());
		Expect(Session.Run().bSuccess, "hotreload_run_v1", Host.Err.str());
		FValue Ret;
		Expect(Session.CallFunction("readKey", {}, &Ret).bSuccess && std::get<std::int32_t>(Ret) == 42, "hotreload_read_v1");

		// Incompatible hash() change must be rejected!
		auto BadCompiled = VeroScriptCompile::CompileSource(V2BadHash, "<hotreload-keys>", CompileOpts);
		Expect(BadCompiled.Module != nullptr, "hotreload_compile_v2", BadCompiled.Error.Message);
		if (BadCompiled.Module)
		{
			Expect(!Session.ReloadCompiledModule(BadCompiled.Module, "<hotreload-keys>").bSuccess,
			    "hotreload_rejects_hash_change");
		}
		// Old live map must remain 100% intact!
		Expect(Session.CallFunction("readKey", {}, &Ret).bSuccess && std::get<std::int32_t>(Ret) == 42,
		    "hotreload_preserves_old_map_after_rejection");

		// Compatible reload succeeds and preserves live map!
		auto GoodCompiled = VeroScriptCompile::CompileSource(V3Compat, "<hotreload-keys>", CompileOpts);
		Expect(GoodCompiled.Module != nullptr, "hotreload_compile_v3", GoodCompiled.Error.Message);
		if (GoodCompiled.Module)
		{
			Expect(Session.ReloadCompiledModule(GoodCompiled.Module, "<hotreload-keys>").bSuccess,
			    "hotreload_accepts_compatible", Host.Err.str());
			Expect(Session.CallFunction("readKey", {}, &Ret).bSuccess && std::get<std::int32_t>(Ret) == 43,
			    "hotreload_reads_preserved_map_after_compat");
		}
	}

	// =========================================================================
	// 8. INC-01 Incremental Cache Invalidation
	// =========================================================================
	void TestIncrementalInvalidation()
	{
		Tests::FScopedTemporaryDirectory Temp("071-struct-keys-inc");
		const auto ScriptPath = Temp.Get() / "main.vs";
		const auto CacheDir = Temp.Get() / "cache";

		auto RunFile = [&](const std::string& Code, const bool bUseCache, std::string& OutText) -> bool
		{
			WriteTextFile(ScriptPath, Code);
			std::ostringstream Out, Err;
			const std::string CacheStr = bUseCache ? CacheDir.string() : std::string{};
			const FRunResult Res = Test::FEngine::RunFile(
			    ScriptPath.string(), Out, Err, {}, {}, bUseCache, nullptr, {}, CacheStr);
			OutText = Out.str();
			return Res.bSuccess;
		};

		const std::string Src1 = R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
void main() { map<Key, int> m = map<Key, int>(); m[Key(3)] = 10; print(std::hash(Key(3))); }
)VS";
		const std::string Src2 = R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id + 100); }
};
void main() { map<Key, int> m = map<Key, int>(); m[Key(3)] = 10; print(std::hash(Key(3))); }
)VS";

		std::string Out1, Out2Inc, Out2Cold;
		Expect(RunFile(Src1, true, Out1) && Out1 == "3\n", "inc_initial_run", Out1);
		Expect(RunFile(Src2, true, Out2Inc) && Out2Inc == "103\n", "inc_updated_hash_run", Out2Inc);
		Expect(RunFile(Src2, false, Out2Cold) && Out2Inc == Out2Cold, "inc_matches_cold");
	}

	// =========================================================================
	// 9. Golden 0.6.1 Artifact Rejection (VSBC 0.7.1 Contract Bump)
	// =========================================================================
	void TestGolden061ArtifactRejection()
	{
		Expect(VEROSCRIPT_VERSION == FSemanticVersion{0, 8, 1}, "product_version_is_081");
		Expect(VEROSCRIPT_BC_VERSION == FSemanticVersion{0, 7, 1}, "bc_version_is_071");

		const std::filesystem::path BaselineRoot = "G:/Cache/Vibe/work-071/baseline-061";
		if (!std::filesystem::exists(BaselineRoot))
		{
			std::cout << "[INFO] baseline-061 directory not found; skipping golden file rejection checks.\n";
			return;
		}
		// Reject any 0.6.1 .vsbc cache file
		const auto BcDir = BaselineRoot / "bc-cache";
		int TestedVsbc = 0;
		if (std::filesystem::exists(BcDir))
		{
			for (const auto& Entry : std::filesystem::recursive_directory_iterator(BcDir))
			{
				if (Entry.is_regular_file() && Entry.path().extension() == ".vsbc")
				{
					const auto Bytes = ReadBinaryFile(Entry.path());
					std::string Err;
					auto Mod = VeroScriptBytecodeIO::DeserializeBytecode(FByteView(Bytes), std::nullopt, Err);
					Expect(!Mod && !Err.empty(), "reject_061_vsbc", Entry.path().string() + " -> " + Err);
					++TestedVsbc;
				}
			}
		}
		std::cout << "[INFO] Verified rejection of " << TestedVsbc << " golden 0.6.1 .vsbc files.\n";
		const auto VslibPath = BaselineRoot / "packages/baseline061-ref.vslib";
		if (std::filesystem::exists(VslibPath))
		{
			const auto Bytes = ReadBinaryFile(VslibPath);
			std::string PkgErr;
			FPackageData Pkg;
			const bool bLoaded = ReadPackage(FByteView(Bytes), Pkg, PkgErr);
			Expect(!bLoaded && !PkgErr.empty(), "reject_061_vslib", PkgErr);
			std::cout << "[INFO] Verified rejection of golden 0.6.1 .vslib: " << PkgErr << "\n";
		}
		const auto VsappPath = BaselineRoot / "baseline061-app/dist/release/portable/application/app.vsapp";
		if (std::filesystem::exists(VsappPath))
		{
			const auto Bytes = ReadBinaryFile(VsappPath);
			std::string PkgErr;
			FPackageData Pkg;
			const bool bLoaded = ReadPackage(FByteView(Bytes), Pkg, PkgErr);
			Expect(!bLoaded && !PkgErr.empty(), "reject_061_vsapp", PkgErr);
			std::cout << "[INFO] Verified rejection of golden 0.6.1 .vsapp: " << PkgErr << "\n";
		}
	}

	// =========================================================================
	// 10. Performance Micro-Benchmark (Normal vs Full-Collision vs Scalar)
	// =========================================================================
	void TestPerfMicroBenchmark()
	{
		const std::string BenchSrc = R"VS(
int GNormalEqCalls = 0;
int GCollideEqCalls = 0;

struct NormalKey {
    int id;
    NormalKey(int n) { id = n; }
    bool operator==(const NormalKey& o) const { GNormalEqCalls = GNormalEqCalls + 1; return id == o.id; }
    uint64 hash() const { return cast<uint64>(id) * 2654435761ul; }
};

struct CollideKey {
    int id;
    CollideKey(int n) { id = n; }
    bool operator==(const CollideKey& o) const { GCollideEqCalls = GCollideEqCalls + 1; return id == o.id; }
    uint64 hash() const { return 0ul; }
};

void main()
{
    int N = 128;
    map<NormalKey, int> mn = map<NormalKey, int>();
    for (int i = 0; i < N; ++i) { mn[NormalKey(i)] = i; }
    int sumN = 0;
    for (int i = 0; i < N; ++i) { sumN = sumN + mn[NormalKey(i)]; }

    map<CollideKey, int> mc = map<CollideKey, int>();
    for (int i = 0; i < N; ++i) { mc[CollideKey(i)] = i; }
    int sumC = 0;
    for (int i = 0; i < N; ++i) { sumC = sumC + mc[CollideKey(i)]; }

    print(sumN == sumC);
    print(GNormalEqCalls);
    print(GCollideEqCalls);
}
)VS";

		const auto Start = std::chrono::steady_clock::now();
		std::ostringstream Out, Err;
		const FRunResult Res = Test::FEngine::RunSource(BenchSrc, "<perf-bench>", Out, Err, ERunMode::Script);
		const auto ElapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
		    std::chrono::steady_clock::now() - Start).count();
		Expect(Res.bSuccess, "perf_micro_benchmark", Err.str());
		if (Res.bSuccess)
		{
			std::istringstream Lines(Out.str());
			std::string MatchLine;
			int NormalEq = 0, CollideEq = 0;
			Lines >> MatchLine >> NormalEq >> CollideEq;
			Expect(MatchLine == "true", "perf_sums_equal");
			// Normal distribution should do O(N) comparisons (~128), NOT O(N^2) (~16384)!
			Expect(NormalEq <= 256, "perf_normal_is_O_N", "NormalEq=" + std::to_string(NormalEq));
			Expect(CollideEq > NormalEq * 20, "perf_collide_is_quadratic", "CollideEq=" + std::to_string(CollideEq));
			std::cout << "[PERF] N=128 struct keys: NormalEq=" << NormalEq
			          << ", CollideEq=" << CollideEq
			          << ", Elapsed=" << ElapsedMs << "ms\n";
		}
	}

	// =========================================================================
	// 11. Value Copy-Constructor Reentrancy & Destructor Guard Release
	// =========================================================================
	void TestValueCopyReentrancy()
	{
		// map<Key, Val>: reentrant access during value copy constructor must be rejected
		CompileOrRunMustFail(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
bool GTrigger = false;
map<Key, Val> GMap;
struct Val {
    int x = 0;
    Val(int v) { x = v; }
    Val(const Val& o)
    {
        x = o.x;
        if (GTrigger) { int n = len(GMap); x = x + n; }
    }
};
void main()
{
    GMap = map<Key, Val>();
    Val v = Val(7);
    GTrigger = true;
    GMap[Key(1)] = v;
}
)VS", "value_copy_reentrancy_map", "reentrant");

		// ordered_map<Key, Val>: reentrant access during value copy constructor must be rejected
		CompileOrRunMustFail(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
bool GTrigger = false;
ordered_map<Key, Val> GMap;
struct Val {
    int x = 0;
    Val(int v) { x = v; }
    Val(const Val& o)
    {
        x = o.x;
        if (GTrigger) { int n = len(GMap); x = x + n; }
    }
};
void main()
{
    GMap = ordered_map<Key, Val>();
    Val v = Val(7);
    GTrigger = true;
    GMap[Key(1)] = v;
}
)VS", "value_copy_reentrancy_ordered_map", "reentrant");

		// multimap<Key, Val>: reentrant access during value copy constructor must be rejected
		CompileOrRunMustFail(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
bool GTrigger = false;
multimap<Key, Val> GMap;
struct Val {
    int x = 0;
    Val(int v) { x = v; }
    Val(const Val& o)
    {
        x = o.x;
        if (GTrigger) { int n = len(GMap); x = x + n; }
    }
};
void main()
{
    GMap = multimap<Key, Val>();
    Val v = Val(7);
    GTrigger = true;
    GMap.add(Key(1), v);
}
)VS", "value_copy_reentrancy_multimap", "reentrant");

		// ordered_multimap<Key, Val>: reentrant access during value copy constructor must be rejected
		CompileOrRunMustFail(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
bool GTrigger = false;
ordered_multimap<Key, Val> GMap;
struct Val {
    int x = 0;
    Val(int v) { x = v; }
    Val(const Val& o)
    {
        x = o.x;
        if (GTrigger) { int n = len(GMap); x = x + n; }
    }
};
void main()
{
    GMap = ordered_multimap<Key, Val>();
    Val v = Val(7);
    GTrigger = true;
    GMap.add(Key(1), v);
}
)VS", "value_copy_reentrancy_ordered_multimap", "reentrant");

		// Overwrite destructor runs AFTER guard release so observing the map is allowed
		RunExpectOutput(R"VS(
struct Key {
    int id;
    Key(int n) { id = n; }
    bool operator==(const Key& o) const = default;
    uint64 hash() const { return cast<uint64>(id); }
};
map<Key, DtorVal> GMap;
int GObservedLen = -1;
struct DtorVal {
    int x = 0;
    DtorVal(int v) { x = v; }
    ~DtorVal() { if (x == 1) { GObservedLen = len(GMap); } }
};
void main()
{
    GMap = map<Key, DtorVal>();
    GMap[Key(1)] = DtorVal(1);
    GMap[Key(1)] = DtorVal(2);
    print(GObservedLen);
    print(GMap[Key(1)].x);
}
)VS", "1\n2\n", "overwrite_dtor_allowed_after_guard_release");
	}

	// =========================================================================
	// 12. VM vs Mixed vs JIT Differential Subscript, Compound Assign & Ref
	// =========================================================================
	std::string ResolveJitBackendPath(const char* Argv0)
	{
		if (const char* Env = std::getenv("VEROSCRIPT_TEST_JIT_BACKEND"); Env && *Env)
		{
			return Env;
		}
		if (!Argv0 || !*Argv0)
		{
			return {};
		}
		std::error_code Ec;
		const auto ExeDir = std::filesystem::weakly_canonical(std::filesystem::path(Argv0), Ec).parent_path();
		if (ExeDir.empty())
		{
			return {};
		}
		const char* Names[] = {
		    "VeroScriptJitAsmJit.dll",
		    "libVeroScriptJitAsmJit.so",
		    "libVeroScriptJitAsmJit.dylib",
		    "VeroScriptAsmJitBackend.dll",
		    "libVeroScriptAsmJitBackend.so",
		    "libVeroScriptAsmJitBackend.dylib",
		};
		for (const char* Name : Names)
		{
			const auto Candidate = ExeDir / Name;
			if (std::filesystem::exists(Candidate, Ec))
			{
				return Candidate.string();
			}
		}
		return {};
	}

	void TestBackendDifferentialStructMaps(const std::string& JitBackendPath)
	{
		const std::string Source = R"VS(
struct DiffKey {
    int id;
    DiffKey(int n) { id = n; }
    bool operator==(const DiffKey& o) const = default;
    uint64 hash() const { return cast<uint64>(id & 1); }
};

int exercise()
{
    map<DiffKey, int> m = map<DiffKey, int>();
    m[DiffKey(1)] = 10;
    m[DiffKey(2)] = 20;
    m[DiffKey(3)] = 30;
    m[DiffKey(1)] = 15;
    m[DiffKey(2)] += 7;
    int& r1 = m[DiffKey(3)];
    r1 = r1 + 5;

    ordered_map<DiffKey, int> om = ordered_map<DiffKey, int>();
    om[DiffKey(4)] = 40;
    om[DiffKey(5)] = 50;
    om[DiffKey(4)] += 6;
    int& r2 = om[DiffKey(5)];
    r2 += 9;

    int sum = m[DiffKey(1)] + m[DiffKey(2)] + m[DiffKey(3)] + om[DiffKey(4)] + om[DiffKey(5)];
    print(m[DiffKey(1)]);
    print(m[DiffKey(2)]);
    print(m[DiffKey(3)]);
    print(om[DiffKey(4)]);
    print(om[DiffKey(5)]);
    return sum;
}

void main()
{
    int total = 0;
    for (int i = 0; i < 4; ++i)
    {
        total = exercise();
    }
    print(total);
}
)VS";
		const std::string Expected =
		    "15\n27\n35\n46\n59\n"
		    "15\n27\n35\n46\n59\n"
		    "15\n27\n35\n46\n59\n"
		    "15\n27\n35\n46\n59\n"
		    "182\n";

		auto Compiled = VeroScriptCompile::CompileSource(Source, "<071-struct-keys-diff>", Test::MakeCompileOptions());
		if (!Expect(Compiled.bSuccess && Compiled.Module != nullptr, "diff_compile", Compiled.Error.Message))
		{
			return;
		}
		for (const auto Backend : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			if (Backend == EExecutionBackend::Jit && JitBackendPath.empty())
			{
				continue;
			}
			std::ostringstream Out;
			std::istringstream In;
			std::ostringstream Err;
			VeroScriptVm Vm(Out, In, Err);
			Test::Configure(Vm);
			Vm.SetExecutionBackend(Backend);
			std::string BackendErr;
			if (!JitBackendPath.empty() && Backend != EExecutionBackend::Vm)
			{
				if (!Expect(Vm.SetJitBackendPath(JitBackendPath, BackendErr), "diff_set_jit_backend", BackendErr))
				{
					continue;
				}
			}
			const bool bOk = Vm.Execute(*Compiled.Module, ERunMode::Script);
			const char* Label = Backend == EExecutionBackend::Vm
			    ? "diff_vm"
			    : (Backend == EExecutionBackend::Mixed ? "diff_mixed" : "diff_jit");
			Expect(bOk && Out.str() == Expected, Label, bOk ? Out.str() : Vm.GetError().Message);
		}
	}
} // namespace

int main(int Argc, char** Argv)
{
	const std::string JitBackendPath = Argc > 1 ? std::string(Argv[1]) : ResolveJitBackendPath(Argc > 0 ? Argv[0] : nullptr);
	(void)VeroScript::Locale::TrySetLanguageFromTag("en-US");
	std::cout << "[1] TestAliasesAndSevenContainers\n" << std::flush;
	TestAliasesAndSevenContainers();
	std::cout << "[2] TestAuthoritativeSpecSample\n" << std::flush;
	TestAuthoritativeSpecSample();
	std::cout << "[3] TestStandardConceptsAndOperations\n" << std::flush;
	TestStandardConceptsAndOperations();
	std::cout << "[4] TestStructKeyNegativeProtocol\n" << std::flush;
	TestStructKeyNegativeProtocol();
	std::cout << "[5] TestCollisionsOrderingSnapshotsAndRefs\n" << std::flush;
	TestCollisionsOrderingSnapshotsAndRefs();
	std::cout << "[6] TestFailureSafetyAndReentrancy\n" << std::flush;
	TestFailureSafetyAndReentrancy();
	std::cout << "[7] TestHotReloadStructKeyRejection\n" << std::flush;
	TestHotReloadStructKeyRejection();
	std::cout << "[8] TestIncrementalInvalidation\n" << std::flush;
	TestIncrementalInvalidation();
	std::cout << "[9] TestGolden061ArtifactRejection\n" << std::flush;
	TestGolden061ArtifactRejection();
	std::cout << "[10] TestPerfMicroBenchmark\n" << std::flush;
	TestPerfMicroBenchmark();
	std::cout << "[11] TestValueCopyReentrancy\n" << std::flush;
	TestValueCopyReentrancy();
	std::cout << "[12] TestBackendDifferentialStructMaps\n" << std::flush;
	TestBackendDifferentialStructMaps(JitBackendPath);

	if (GFailures != 0)
	{
		std::cerr << "VeroScript071StructKeysTests FAILED with " << GFailures << " failure(s).\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript071StructKeysTests PASSED.\n";
	return EXIT_SUCCESS;
}
