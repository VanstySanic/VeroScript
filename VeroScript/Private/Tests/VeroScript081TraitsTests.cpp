// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptBytecode.h"
#include "VeroScriptCompile.h"
#include "VeroScriptEngine.h"
#include "VeroScriptHost.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptStandardLibrary.h"
#include "VeroScriptTestEngine.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int GFailures = 0;

	void Check(const bool Condition, const char* Label)
	{
		if (!Condition)
		{
			std::cerr << "FAIL [" << Label << "]\n";
			++GFailures;
		}
	}

	std::string StdlibDir()
	{
#ifdef VEROSCRIPT_TEST_STDLIB
		return VEROSCRIPT_TEST_STDLIB;
#else
		return {};
#endif
	}

	bool RunWithStdlib(
	    const std::string& Source,
	    const std::string& Expected,
	    const char* Label,
	    const std::vector<std::string>& SearchPaths = {},
	    const VeroScript::IHostBindingCatalog* Bindings = nullptr)
	{
		const std::vector<std::string> Paths = SearchPaths.empty() ? std::vector<std::string>{StdlibDir()} : SearchPaths;
		VeroScript::FCompileOptions Options;
		for (const auto& P : Paths)
		{
			Options.StdlibSearchPaths.push_back(P);
		}
		Options.Bindings = Bindings;
		const VeroScript::FCompileResult Compiled =
		    VeroScript::VeroScriptCompile::CompileSource(Source, "<081-traits>", Options);
		if (!Compiled.bSuccess || !Compiled.Module)
		{
			std::cerr << "FAIL [" << Label << "]: compile failed at line " << Compiled.Error.Location.Line << ": " << Compiled.Error.Message << '\n';
			++GFailures;
			return false;
		}
		std::ostringstream Out;
		std::istringstream In;
		std::ostringstream Err;
		VeroScript::VeroScriptVm Vm(Out, In, Err);
		VeroScript::Test::Configure(Vm);
		if (!Vm.Execute(*Compiled.Module, VeroScript::ERunMode::Script))
		{
			std::cerr << "FAIL [" << Label << "]: runtime failed: " << Vm.GetError().Message << " " << Err.str() << '\n';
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

	void CompileExpectFail(
	    const std::string& Source,
	    const char* Label,
	    const std::vector<std::string>& SearchPaths = {},
	    const bool bIsolateStdlib = false)
	{
		const std::vector<std::string> Paths = SearchPaths.empty() ? std::vector<std::string>{StdlibDir()} : SearchPaths;
		VeroScript::FCompileOptions Options;
		if (bIsolateStdlib)
		{
			VeroScript::FModuleEnvironmentDesc EnvDesc;
			EnvDesc.EntryOwnerId = "entry";
			EnvDesc.Scopes.push_back({"entry", {}, false});
			EnvDesc.StdlibSearchPaths = Paths;
			EnvDesc.bAllowAmbientSearch = false;
			EnvDesc.bStrictSources = false;
			std::string EnvErr;
			Options.ModuleEnvironment = VeroScript::FModuleEnvironment::Create(std::move(EnvDesc), EnvErr);
			if (!Options.ModuleEnvironment)
			{
				std::cerr << "FAIL [" << Label << "]: FModuleEnvironment::Create failed: " << EnvErr << '\n';
				++GFailures;
				return;
			}
		}
		else
		{
			for (const auto& P : Paths)
			{
				Options.StdlibSearchPaths.push_back(P);
			}
		}
		const VeroScript::FCompileResult Compiled =
		    VeroScript::VeroScriptCompile::CompileSource(Source, "<081-traits-neg>", Options);
		if (Compiled.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly compiled!\n";
			++GFailures;
		}
	}

	void TestQ1ImportVisibilityAndIsolation()
	{
		const std::string Body =
		    "template<typename T>\n"
		    "int category(T x) {\n"
		    "    if constexpr (std::traits::is_integral<T>()) { return 1; }\n"
		    "    else { return 0; }\n"
		    "}\n"
		    "void main() {\n"
		    "    int n = 3;\n"
		    "    using V = std::traits::remove_reference_t<decltype((n))>;\n"
		    "    assert(std::traits::is_same<V, int>());\n"
		    "    assert(::std::traits::is_same<V, int>());\n"
		    "    assert(category(n) == 1 && category(2.5) == 0);\n"
		    "    print(\"ok\");\n"
		    "}\n";

		RunWithStdlib("import \"traits.vs\";\n" + Body, "ok\n", "Q1.only-traits");
		RunWithStdlib("import \"core.vs\";\n" + Body, "ok\n", "Q1.only-core");
		RunWithStdlib("import \"traits.vs\";\nimport \"core.vs\";\n" + Body, "ok\n", "Q1.both-traits-and-core");

		// No import -> must fail.
		CompileExpectFail(
		    "void main() { bool b = std::traits::is_integral<int>(); }\n",
		    "Q1.no-import-query");
		CompileExpectFail(
		    "void main() { using V = std::traits::remove_reference_t<int&>; }\n",
		    "Q1.no-import-transform");

		// Private transitive import -> must fail.
		const auto TempRoot = std::filesystem::temp_directory_path() / "vs081_traits_q1";
		std::error_code Ec;
		std::filesystem::remove_all(TempRoot, Ec);
		std::filesystem::create_directories(TempRoot, Ec);
		{
			std::ofstream Dep(TempRoot / "private_dep.vs");
			Dep << "import \"traits.vs\";\nexport int helper() { return std::traits::is_integral<int>() ? 1 : 0; }\n";
		}
		CompileExpectFail(
		    "import \"private_dep.vs\";\nvoid main() { bool b = std::traits::is_integral<int>(); }\n",
		    "Q1.private-transitive-import",
		    {TempRoot.string(), StdlibDir()});

		// Fake local traits.vs without reserved marker -> must fail.
		const auto FakeRoot = TempRoot / "fake_stdlib";
		std::filesystem::create_directories(FakeRoot, Ec);
		{
			std::ofstream Fake(FakeRoot / "traits.vs");
			Fake << "export struct __std_traits_library_anchor {};\n";
		}
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { bool b = std::traits::is_integral<int>(); }\n",
		    "Q1.fake-traits-file",
		    {FakeRoot.string()});

		// User same-named functions and types remain valid.
		RunWithStdlib(
		    "import \"traits.vs\";\n"
		    "bool is_same() { return true; }\n"
		    "struct remove_reference_t { int v = 7; };\n"
		    "void main() {\n"
		    "    remove_reference_t r = remove_reference_t();\n"
		    "    assert(is_same() && r.v == 7);\n"
		    "    assert(std::traits::is_same<int, int>());\n"
		    "    print(\"user-ok\");\n"
		    "}\n",
		    "user-ok\n",
		    "Q1.user-same-names");

		std::filesystem::remove_all(TempRoot, Ec);
	}

	void TestQ2CategoriesAndIdentity()
	{
		VeroScript::FHostBindingRegistry Registry;
		{
			VeroScript::FHostTypeId Id{};
			std::string RegErr;
			Registry.RegisterType("HostWidget", VeroScript::EHostTypeKind::Class, Id, RegErr);
			Registry.RegisterType("HostVec2", VeroScript::EHostTypeKind::Struct, Id, RegErr);
			Registry.RegisterType("HostMode", VeroScript::EHostTypeKind::Enum, Id, RegErr);
		}

		const std::string Source =
		    "import \"traits.vs\";\n"
		    "enum UnscopedE { A = 1 };\n"
		    "enum class ScopedE { X = 2 };\n"
		    "class MyClass { public: int v = 0; };\n"
		    "struct MyStruct { int v = 0; };\n"
		    "interface IMyIface { virtual void ping() = 0; };\n"
		    "template<typename T> struct Box { T val; };\n"
		    "namespace userns { template<typename T> struct shared { T v; }; }\n"
		    "using IntAlias = int;\n"
		    "void main() {\n"
		    "    // Integrals (including char, all widths; excluding bool and enums)\n"
		    "    assert(std::traits::is_integral<char>());\n"
		    "    assert(std::traits::is_integral<int8>());\n"
		    "    assert(std::traits::is_integral<uint8>());\n"
		    "    assert(std::traits::is_integral<int16>());\n"
		    "    assert(std::traits::is_integral<uint16>());\n"
		    "    assert(std::traits::is_integral<int32>());\n"
		    "    assert(std::traits::is_integral<uint32>());\n"
		    "    assert(std::traits::is_integral<int64>());\n"
		    "    assert(std::traits::is_integral<uint64>());\n"
		    "    assert(std::traits::is_integral<const int>());\n"
		    "    assert(!std::traits::is_integral<bool>());\n"
		    "    assert(!std::traits::is_integral<float>());\n"
		    "    assert(!std::traits::is_integral<double>());\n"
		    "    assert(!std::traits::is_integral<UnscopedE>());\n"
		    "    assert(!std::traits::is_integral<ScopedE>());\n"
		    "    assert(!std::traits::is_integral<int&>());\n"
		    "    // Floating point & arithmetic\n"
		    "    assert(std::traits::is_floating_point<float>());\n"
		    "    assert(std::traits::is_floating_point<double>());\n"
		    "    assert(std::traits::is_floating_point<const double>());\n"
		    "    assert(!std::traits::is_floating_point<int>());\n"
		    "    assert(!std::traits::is_floating_point<double&>());\n"
		    "    assert(std::traits::is_arithmetic<int>());\n"
		    "    assert(std::traits::is_arithmetic<double>());\n"
		    "    assert(!std::traits::is_arithmetic<bool>());\n"
		    "    assert(!std::traits::is_arithmetic<UnscopedE>());\n"
		    "    assert(!std::traits::is_arithmetic<MyStruct>());\n"
		    "    // Declaration kinds (script + host)\n"
		    "    assert(std::traits::is_class<MyClass>(), \"is_class MyClass\");\n"
		    "    assert(std::traits::is_class<const MyClass const>(), \"is_class const MyClass const\");\n"
		    "    assert(!std::traits::is_class<MyClass&>(), \"!is_class MyClass&\");\n"
		    "    assert(!std::traits::is_class<IMyIface>(), \"!is_class IMyIface\");\n"
		    "    assert(!std::traits::is_class<MyStruct>(), \"!is_class MyStruct\");\n"
		    "    assert(!std::traits::is_class<std::shared<MyClass>>(), \"!is_class shared\");\n"
		    "    assert(std::traits::is_class<HostWidget>(), \"is_class HostWidget\");\n"
		    "    assert(std::traits::is_struct<MyStruct>(), \"is_struct MyStruct\");\n"
		    "    assert(std::traits::is_struct<Box<int>>(), \"is_struct Box<int>\");\n"
		    "    assert(std::traits::is_struct<HostVec2>(), \"is_struct HostVec2\");\n"
		    "    assert(!std::traits::is_struct<MyClass>(), \"!is_struct MyClass\");\n"
		    "    assert(std::traits::is_interface<IMyIface>(), \"is_interface IMyIface\");\n"
		    "    assert(!std::traits::is_interface<MyClass>(), \"!is_interface MyClass\");\n"
		    "    assert(std::traits::is_enum<UnscopedE>(), \"is_enum UnscopedE\");\n"
		    "    assert(std::traits::is_enum<ScopedE>(), \"is_enum ScopedE\");\n"
		    "    assert(std::traits::is_enum<HostMode>(), \"is_enum HostMode\");\n"
		    "    assert(!std::traits::is_same<UnscopedE, int>(), \"!is_same UnscopedE int\");\n"
		    "    assert(!std::traits::is_same<ScopedE, int>(), \"!is_same ScopedE int\");\n"
		    "    // Wrappers & identity\n"
		    "    assert(std::traits::is_same<IntAlias, int>(), \"is_same IntAlias int\");\n"
		    "    assert(std::traits::is_same<std::handle<int>, std::shared<int>>(), \"is_same handle shared\");\n"
		    "    assert(std::traits::is_shared<std::shared<int>>(), \"is_shared shared\");\n"
		    "    assert(std::traits::is_shared<std::handle<int>>(), \"is_shared handle\");\n"
		    "    assert(std::traits::is_shared<const std::shared<int>>(), \"is_shared const shared\");\n"
		    "    assert(!std::traits::is_shared<std::shared<int>&>(), \"!is_shared shared&\");\n"
		    "    assert(!std::traits::is_shared<std::weak<int>>(), \"!is_shared weak\");\n"
		    "    assert(!std::traits::is_shared<MyClass>(), \"!is_shared MyClass\");\n"
		    "    assert(!std::traits::is_shared<userns::shared<int>>(), \"!is_shared userns::shared\");\n"
		    "    assert(std::traits::is_weak<std::weak<int>>(), \"is_weak weak\");\n"
		    "    assert(!std::traits::is_weak<std::shared<int>>(), \"!is_weak shared\");\n"
		    "    assert(std::traits::is_reference<int&>());\n"
		    "    assert(std::traits::is_reference<const int&>());\n"
		    "    assert(!std::traits::is_reference<int>());\n"
		    "    print(\"q2-ok\");\n"
		    "}\n";

		RunWithStdlib(Source, "q2-ok\n", "Q2.categories-and-identity", {}, &Registry);
	}

	void TestQ3TwoLayerConstMatrix()
	{
		const std::string Source =
		    "import \"traits.vs\";\n"
		    "class C { public: int v = 0; };\n"
		    "void main() {\n"
		    "    // Non-reference C matrix: (obj, slot, is_const)\n"
		    "    assert(!std::traits::is_object_const<C>() && !std::traits::is_slot_const<C>() && !std::traits::is_const<C>());\n"
		    "    assert( std::traits::is_object_const<const C>() && !std::traits::is_slot_const<const C>() && !std::traits::is_const<const C>());\n"
		    "    assert(!std::traits::is_object_const<C const>() &&  std::traits::is_slot_const<C const>() &&  std::traits::is_const<C const>());\n"
		    "    assert( std::traits::is_object_const<const C const>() &&  std::traits::is_slot_const<const C const>() &&  std::traits::is_const<const C const>());\n"
		    "    // Reference C matrix: (obj, slot, is_const==false)\n"
		    "    assert(!std::traits::is_object_const<C&>() && !std::traits::is_slot_const<C&>() && !std::traits::is_const<C&>());\n"
		    "    assert( std::traits::is_object_const<const C&>() && !std::traits::is_slot_const<const C&>() && !std::traits::is_const<const C&>());\n"
		    "    assert(!std::traits::is_object_const<C const&>() &&  std::traits::is_slot_const<C const&>() && !std::traits::is_const<C const&>());\n"
		    "    assert( std::traits::is_object_const<const C const&>() &&  std::traits::is_slot_const<const C const&>() && !std::traits::is_const<const C const&>());\n"
		    "    // Value types and wrappers\n"
		    "    assert(!std::traits::is_object_const<const int>() && std::traits::is_slot_const<const int>() && std::traits::is_const<const int>());\n"
		    "    assert(!std::traits::is_object_const<const int&>() && std::traits::is_slot_const<const int&>() && !std::traits::is_const<const int&>());\n"
		    "    assert(std::traits::is_same<const int, int const>());\n"
		    "    assert(std::traits::is_same<const int&, int const&>());\n"
		    "    assert(!std::traits::is_object_const<const std::shared<C>>() && std::traits::is_slot_const<const std::shared<C>>() && std::traits::is_const<const std::shared<C>>());\n"
		    "    assert(!std::traits::is_object_const<std::shared<const C>>() && !std::traits::is_slot_const<std::shared<const C>>() && !std::traits::is_const<std::shared<const C>>());\n"
		    "    print(\"q3-ok\");\n"
		    "}\n";

		RunWithStdlib(Source, "q3-ok\n", "Q3.two-layer-const-matrix");
	}

	void TestQ4TypeTransforms()
	{
		const std::string Source =
		    "import \"traits.vs\";\n"
		    "class C { public: int v = 0; };\n"
		    "void main() {\n"
		    "    assert(std::traits::is_same<std::traits::remove_cvref_t<const C const&>, const C>());\n"
		    "    assert(std::traits::is_same<std::traits::remove_reference_t<const int&>, const int>());\n"
		    "    assert(std::traits::is_same<std::traits::remove_const_t<const C const>, const C>());\n"
		    "    assert(std::traits::is_same<std::traits::remove_const_t<const C>, const C>());\n"
		    "    assert(std::traits::is_same<std::traits::add_const_t<C>, C const>());\n"
		    "    assert(std::traits::is_same<std::traits::add_const_t<const C>, const C const>());\n"
		    "    assert(std::traits::is_same<std::traits::add_const_t<C const>, C const>());\n"
		    "    assert(std::traits::is_reference<std::traits::remove_const_t<const int&>>());\n"
		    "    assert(std::traits::is_same<std::traits::remove_const_t<const int&>, const int&>());\n"
		    "    assert(std::traits::is_same<std::traits::add_const_t<int&>, int&>());\n"
		    "    assert(std::traits::is_same<std::traits::remove_reference_t<std::traits::remove_reference_t<int&>>, int>());\n"
		    "    print(\"q4-ok\");\n"
		    "}\n";

		RunWithStdlib(Source, "q4-ok\n", "Q4.type-transforms");

		// Ordinary containers/templates still reject reference arguments.
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { array<std::traits::remove_const_t<const int&>> a; }\n",
		    "Q4.reject-array-of-ref-transform");
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { array<int&> a; }\n",
		    "Q4.reject-array-of-ref");
	}

	void TestQ5CapabilityQueries()
	{
		const std::string Source =
		    "import \"traits.vs\";\n"
		    "int gProbeCount = 0;\n"
		    "struct ExplicitOnly {\n"
		    "    int x = 0;\n"
		    "    explicit ExplicitOnly(int v) { gProbeCount += 1; x = v; }\n"
		    "};\n"
		    "struct ImplicitFromInt {\n"
		    "    int x = 0;\n"
		    "    ImplicitFromInt(int v) { gProbeCount += 1; x = v; }\n"
		    "};\n"
		    "struct NoCopy {\n"
		    "    int x = 0;\n"
		    "    NoCopy() {}\n"
		    "    NoCopy(const NoCopy& other) = delete;\n"
		    "};\n"
		    "class PrivCtor {\n"
		    "private:\n"
		    "    PrivCtor() {}\n"
		    "public:\n"
		    "    static bool probeInside() { return std::traits::is_constructible<PrivCtor>(); }\n"
		    "};\n"
		    "struct RefOnly {\n"
		    "    int x = 0;\n"
		    "    RefOnly(int& r) { gProbeCount += 1; x = r; }\n"
		    "};\n"
		    "struct Defaultable { int x = 1; };\n"
		    "void main() {\n"
		    "    // Explicit vs implicit single-arg ctor\n"
		    "    assert(std::traits::is_constructible<ExplicitOnly, int>());\n"
		    "    assert(!std::traits::is_convertible<int, ExplicitOnly>());\n"
		    "    assert(std::traits::is_constructible<ImplicitFromInt, int>());\n"
		    "    assert(std::traits::is_convertible<int, ImplicitFromInt>());\n"
		    "    // Missing default ctor, deleted copy ctor, private ctor (unprivileged)\n"
		    "    assert(!std::traits::is_constructible<ExplicitOnly>());\n"
		    "    assert(std::traits::is_constructible<Defaultable>());\n"
		    "    assert(std::traits::is_copy_constructible<Defaultable>());\n"
		    "    assert(!std::traits::is_copy_constructible<NoCopy>());\n"
		    "    assert(!std::traits::is_constructible<PrivCtor>());\n"
		    "    assert(!PrivCtor::probeInside());\n"
		    "    // Ref-only ctor: int& true, int and const int& false\n"
		    "    assert(std::traits::is_constructible<RefOnly, int&>());\n"
		    "    assert(!std::traits::is_constructible<RefOnly, int>());\n"
		    "    assert(!std::traits::is_constructible<RefOnly, const int&>());\n"
		    "    // void & reference binding\n"
		    "    assert(!std::traits::is_constructible<void>());\n"
		    "    assert(!std::traits::is_copy_constructible<void>());\n"
		    "    assert(std::traits::is_convertible<void, void>());\n"
		    "    assert(!std::traits::is_convertible<void, int>());\n"
		    "    assert(!std::traits::is_convertible<int, void>());\n"
		    "    assert(std::traits::is_copy_constructible<int&>());\n"
		    "    assert(std::traits::is_convertible<int&, int&>());\n"
		    "    assert(!std::traits::is_convertible<int, int&>());\n"
		    "    assert(!std::traits::is_convertible<const int&, int&>());\n"
		    "    assert(std::traits::is_convertible<int, const int&>());\n"
		    "    assert(gProbeCount == 0);\n"
		    "    print(\"q5-ok\");\n"
		    "}\n";

		RunWithStdlib(Source, "q5-ok\n", "Q5.capability-queries");

		// Misspelled type & wrong arity must diagnose.
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { bool b = std::traits::is_integral<NoSuchTypeName>(); }\n",
		    "Q5.misspelled-type");
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { bool b = std::traits::is_same<int>(); }\n",
		    "Q5.wrong-arity-binary");
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { bool b = std::traits::is_integral<int, double>(); }\n",
		    "Q5.wrong-arity-unary");
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() { bool b = std::traits::is_constructible<>(); }\n",
		    "Q5.wrong-arity-constructible");
	}

	void TestQ6CompileTimeAndZeroOverhead()
	{
		const std::string Source =
		    "import \"traits.vs\";\n"
		    "constexpr bool kDoubleIsFloat = std::traits::is_floating_point<double>();\n"
		    "constexpr bool kRefIsRef = std::traits::is_reference<int&>();\n"
		    "concept IntegralType<T> = std::traits::is_integral<T>();\n"
		    "template<typename T>\n"
		    "int constrainedByConcept(T x) requires IntegralType<T> { return x + 2; }\n"
		    "template<typename T>\n"
		    "int onlyInt(T x) requires (std::traits::is_integral<T>()) { return x + 1; }\n"
		    "template<typename... Ts>\n"
		    "constexpr bool allIntegral() {\n"
		    "    return (std::traits::is_integral<Ts>() && ...);\n"
		    "}\n"
		    "void main() {\n"
		    "    assert(kDoubleIsFloat && kRefIsRef);\n"
		    "    assert(constrainedByConcept(40) == 42);\n"
		    "    assert(onlyInt(41) == 42);\n"
		    "    assert(allIntegral<int, char, int64>());\n"
		    "    assert(!allIntegral<int, double>());\n"
		    "    print(\"q6-ok\");\n"
		    "}\n";

		RunWithStdlib(Source, "q6-ok\n", "Q6.compile-time-contexts");

		// Verify zero runtime trait calls / type-name string queries in bytecode.
		const std::string StdPath = StdlibDir();
		VeroScript::FCompileOptions Options;
		Options.StdlibSearchPaths = {StdPath};
		const VeroScript::FCompileResult Compiled = VeroScript::VeroScriptCompile::CompileSource(
		    "import \"traits.vs\";\n"
		    "bool check() { return std::traits::is_integral<int>() && !std::traits::is_floating_point<int&>(); }\n"
		    "void main() { assert(check()); }\n",
		    "<081-traits-zero-overhead>",
		    Options);
		Check(Compiled.bSuccess && Compiled.Module != nullptr, "Q6.zero-overhead-compile");
		if (Compiled.bSuccess && Compiled.Module)
		{
			bool bFoundCheck = false;
			bool bHasRuntimeCall = false;
			for (const auto& Fn : Compiled.Module->Functions)
			{
				if (Fn.Name.find("check") != std::string::npos)
				{
					bFoundCheck = true;
					for (std::size_t I = 0; I < Fn.Code.size();)
					{
						const auto Op = static_cast<VeroScript::EOpcode>(Fn.Code[I]);
						if (Op == VeroScript::EOpcode::Call || Op == VeroScript::EOpcode::CallBuiltin ||
						    Op == VeroScript::EOpcode::CallNative)
						{
							bHasRuntimeCall = true;
						}
						const std::size_t Sz = VeroScript::Bytecode::InstructionSize(Op);
						if (Sz == 0) break;
						I += Sz;
					}
				}
			}
			Check(bFoundCheck, "Q6.zero-overhead-found-check");
			Check(!bHasRuntimeCall, "Q6.zero-overhead-no-runtime-call");
		}
	}

	void TestQ7IsolatedStdlibAndI18nCoexistence()
	{
		const auto TempRoot = std::filesystem::temp_directory_path() / "vs081_traits_q7";
		const auto IsolatedStdlib = TempRoot / "stdlib";
		std::error_code Ec;
		std::filesystem::remove_all(TempRoot, Ec);
		std::filesystem::create_directories(IsolatedStdlib, Ec);
		std::filesystem::copy(StdlibDir(), IsolatedStdlib, std::filesystem::copy_options::recursive, Ec);
		Check(!Ec, "Q7.copy-isolated-stdlib");

		const std::string Combined =
		    "import \"core.vs\";\n"
		    "void main() {\n"
		    "    assert(std::traits::is_integral<int>());\n"
		    "    std::i18n::configuration cfg = std::i18n::configuration();\n"
		    "    cfg.language = \"en-US\";\n"
		    "    std::i18n::context ctx = std::i18n::context(cfg);\n"
		    "    std::i18n::text msg = std::i18n::text(\"hello\");\n"
		    "    assert(ctx.resolve(msg) == \"hello\");\n"
		    "    print(\"q7-ok\");\n"
		    "}\n";
		RunWithStdlib(Combined, "q7-ok\n", "Q7.isolated-traits-and-i18n", {IsolatedStdlib.string()});

		// Removing traits.vs from isolated copy must fail core.vs and traits.vs imports.
		std::filesystem::remove(IsolatedStdlib / "traits.vs", Ec);
		CompileExpectFail(
		    "import \"core.vs\";\nvoid main() {}\n",
		    "Q7.missing-traits-breaks-core",
		    {IsolatedStdlib.string()},
		    /*bIsolateStdlib=*/true);
		CompileExpectFail(
		    "import \"traits.vs\";\nvoid main() {}\n",
		    "Q7.missing-traits-breaks-direct",
		    {IsolatedStdlib.string()},
		    /*bIsolateStdlib=*/true);

		std::filesystem::remove_all(TempRoot, Ec);
	}
}

int main()
{
	TestQ1ImportVisibilityAndIsolation();
	TestQ2CategoriesAndIdentity();
	TestQ3TwoLayerConstMatrix();
	TestQ4TypeTransforms();
	TestQ5CapabilityQueries();
	TestQ6CompileTimeAndZeroOverhead();
	TestQ7IsolatedStdlibAndI18nCoexistence();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081TraitsTests FAILED with " << GFailures << " failure(s).\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript081TraitsTests PASSED.\n";
	return EXIT_SUCCESS;
}
