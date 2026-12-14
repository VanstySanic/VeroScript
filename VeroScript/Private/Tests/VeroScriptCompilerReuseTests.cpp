// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptAst.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompileProcessing.h"
#include "VeroScriptCompiler.h"
#include "Compiler/VeroScriptDiskIncrementalCache.h"
#include "Compiler/VeroScriptEmissionCache.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptLexer.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptParser.h"
#include "VeroScriptRuntime.h"
#include "Parser/VeroScriptParserLookup.h"
#include "VeroScriptHotReloadInternal.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPath.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptVm.h"
#include "ModuleSupport/VeroScriptCompileInputTracking.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using namespace VeroScript;

	bool Expect(const bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "FAIL: " << Message << '\n';
		}
		return Condition;
	}

	bool TestDeclarationInspection()
	{
		const auto Root = std::filesystem::temp_directory_path() /
		    ("vero-frontend-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		auto Search = Root / "search";
		const auto Alternate = Root / "alternate";
		std::filesystem::create_directories(Search);
		std::filesystem::create_directories(Alternate);
		struct FRemoveFixture
		{
			const std::filesystem::path& Path;
			~FRemoveFixture()
			{
				std::error_code Error;
				std::filesystem::remove_all(Path, Error);
			}
		} Cleanup{Root};
		const auto Main = Root / PathUtil::FromUtf8("声明.vs");
		const auto Import = Search / "dep.vs";
		const auto Write = [](const auto& Path, const char* Source)
		{
			std::ofstream File(Path, std::ios::binary);
			File << Source;
			return bool(File);
		};
		const auto Label = PathUtil::ToUtf8(Main);
		const auto SearchPath = PathUtil::ToUtf8(Search);
		const auto AlternatePath = PathUtil::ToUtf8(Alternate);
		constexpr char SearchSource[] = "export constexpr int Extent(){return 2;}\n";
		constexpr char AlternateSource[] = "export constexpr int Extent(){return 4;}\n";
		auto Options = VeroScript::Test::MakeCompileOptions();
		Options.bTrackInputSnapshot = true;
		Options.ImportPaths.push_back(SearchPath);
		Options.ImportPaths.push_back(AlternatePath);
		if (!Write(Import, SearchSource) ||
		    !Write(Alternate / "dep.vs", AlternateSource) ||
		    !Write(Main, "import \"dep.vs\";\n"
		        "/// A wide value\n@Hint using Slot = int64;\n"
		        "namespace Lexical { @Hint typedef int Value; }\n"
		        "int elements[Extent()];\n"
		        "Slot declared(Lexical::Value count=2){ return undefined_value+count; }\n"))
		{
			return false;
		}
		{
			CompileInputs::FTrackingScope Tracking(true);
			bool bReadNested = false;
			FAnalysisControlScope Control([&]()
			{
				if (!bReadNested)
				{
					bReadNested = true;
					Tracking.Read(PathUtil::ToUtf8(Alternate / "dep.vs"), AlternateSource);
				}
				return false;
			});
			Tracking.Read(PathUtil::ToUtf8(Import), SearchSource);
			const auto Inputs = Tracking.Finish(true, 0);
			if (!Expect(bReadNested && Inputs && Inputs->Files.size() == 2 && Inputs->AreInputsCurrent(),
			        "a synchronous input read during hashing preserves both recorded file identities"))
			{
				return false;
			}
		}
		const auto Inspection = VeroScriptCompile::InspectFile(Label, Options);
		if (!Inspection.bSuccess)
		{
			std::cerr << Inspection.Error.Message << '\n';
		}
		if (!Expect(Inspection.bSuccess && Inspection.PreparedProgram, "declaration checks retain constexpr layout and skip ordinary body lowering"))
		{
			return false;
		}
		const auto& Decls = Inspection.GetDeclarations();
		const auto InvalidBody = VeroScriptCompile::InspectFile(Label, Options, EDeclarationInspectionMode::FullCompile);
		if (!Expect(!InvalidBody.bSuccess && !InvalidBody.CompiledModule && !InvalidBody.Diagnostics.empty(),
		        "full inspection validates ordinary function bodies"))
		{
			return false;
		}
		const auto Full = VeroScriptCompile::InspectSource(
		    "import \"dep.vs\";\n#define VALUE 7\n"
		    "export class Base{public:int base = 5;};"
		    "@Hint export class Item:public Base{public:@Hint int field = VALUE;"
		    "int Read(int offset=11){return field+offset;}};"
		    "int main(){return Item().Read()+Extent();}", Label, Options, EDeclarationInspectionMode::FullCompile);
		const auto Has = [&](const auto& Test)
		{
			return std::any_of(Full.GetDeclarations().begin(), Full.GetDeclarations().end(), Test);
		};
		if (!Expect(Full.bSuccess && Full.CompiledModule &&
			Has([](const auto& D)
			{
				return D.Name == "Extent";
			}) &&
			Has([](const auto& D)
			{
				return D.Name == "Item" && D.CanonicalBaseTypes.size() == 1 && D.Metadata.Annotations.size() == 1;
			}) &&
			Has([](const auto& D)
			{
				return D.Name == "field" && D.bHasDefault && D.Metadata.Annotations.size() == 1;
			}) &&
			Has([](const auto& D)
			{
				return D.Name == "Read" && D.Parameters.size() == 1 && D.Parameters[0].bHasDefault;
			}),
			"full inspection provides imported declarations and a compiled candidate with canonical metadata"))
		{
			std::cerr << Full.Error.Message << '\n';
			return false;
		}
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
		if (!Expect(Vm.Execute(*Full.CompiledModule, ERunMode::Script) && Vm.GetProcessExitCode() == 20,
		        "the compiled candidate executes with the inspected defaults and imports"))
		{
			return false;
		}
		const auto Count = std::count_if(Decls.begin(), Decls.end(), [](const auto& D)
		{
			return D.Target == EAnnotationTarget::TypeAlias &&
			    (D.Name == "Slot" || D.Name == "Lexical.Value") && D.Metadata.Annotations.size() == 1;
		});
		if (!Expect(Count == 2, "annotations survive on top-level and namespace aliases") ||
		    !Expect(!VeroScriptCompile::CompileFile(Label, Options).bSuccess, "executable compilation checks the complete function body") ||
		    !Expect(Inspection.InputSnapshot && Inspection.InputSnapshot->Files.size() == 2 &&
		            Inspection.InputSnapshot->AreInputsCurrent(), "unchanged physical inspection inputs are reusable"))
		{
			return false;
		}
		std::swap(Options.ImportPaths.front(), Options.ImportPaths.back());
		const auto Reordered = VeroScriptCompile::InspectFile(Label, Options);
		if (!Expect(Reordered.bSuccess && Reordered.InputSnapshot && Reordered.InputSnapshot->AreInputsCurrent() &&
		        Reordered.InputSnapshot->ModuleResolutionFingerprint != Inspection.InputSnapshot->ModuleResolutionFingerprint &&
		        Inspection.InputSnapshot->AreInputsCurrent(), "changing root priority changes resolution identity even when the files are unchanged"))
		{
			return false;
		}
		if (!Write(Root / "dep.vs", "export constexpr int Extent(){return 3;}\n") ||
		    !Expect(!Inspection.InputSnapshot->AreInputsCurrent(), "a newly visible nearer import invalidates the input snapshot"))
		{
			return false;
		}
		Options.SourceOverlays.push_back({Label, "int main(){return 0;}"});
		const auto Overlay = VeroScriptCompile::InspectFile(Label, Options);
		return Expect(Overlay.bSuccess && Overlay.InputSnapshot && !Overlay.InputSnapshot->bComplete &&
		        !Overlay.InputSnapshot->AreInputsCurrent(), "overlays inspect normally without persistent physical reuse");
	}

	bool TestReceiverInitializerAndWideEnum()
	{
		const auto Result = VeroScriptCompile::CompileSource(
		    "namespace N { enum Large : int64 { Big = 5000000000L }; }"
		    "using Alias = N::Large;"
		    "struct Item { int value=7; int Read(); };"
		    "void Set(Item& item){item.value=42;}"
		    "int Item::Read(){ Set(&this); int k=1; int data[2]={k, this.value}; return data[0]+data[1]; }"
		    "void main(){ Item item=Item(); print(item.Read()); print(item.value); print(Alias::Big); }",
		    "receiver-context.vs");
		if (!Result.bSuccess)
		{
			std::cerr << Result.Error.Message << '\n';
		}
		if (!Expect(Result.bSuccess, "reference receiver and array initializer use the enclosing callable")) return false;
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
		return Expect(Vm.Execute(*Result.Module, ERunMode::Script) && Output.str() == "43\n42\n5000000000\n",
		    "receiver writes and scoped wide enum values survive execution");
	}

	bool TestCoroutineBytecode()
	{
		auto Options = VeroScript::Test::MakeCompileOptions();
		Options.bEmitCoroutineBytecode = true;
		const auto Result = VeroScriptCompile::CompileSource(
		    "import \"concurrent.vs\";"
		    "int await(int value){return value;} namespace Ordinary{int yield(){return await(1);}}"
		    "int suspend(task<int> waiting){bool flag=false; yield; yield false; yield flag; return await waiting;}"
		    "int blocking(task<int> waiting){return waiting.await();}"
		    "void main(){int yield=3;yield;print(Ordinary::yield());}",
		    "coroutine-codegen.vs", Options);
		if (!Result.bSuccess)
		{
			std::cerr << Result.Error.Message << '\n';
		}
		if (!Expect(Result.bSuccess, "contextual coroutine forms coexist with identifier and method calls")) return false;
		std::vector<std::uint8_t> Yields;
		std::vector<std::string> AwaitTypes;
		for (const auto& Function : Result.Module->Functions)
		{
			for (std::size_t Ip = 0; Ip < Function.Code.size();)
			{
				const auto Op = static_cast<EOpcode>(Function.Code[Ip]);
				if (Op == EOpcode::SuspendYield)
				{
					Yields.push_back(Function.Code.at(Ip + 1));
				}
				else if (Op == EOpcode::SuspendAwait)
				{
					AwaitTypes.push_back(Result.Module->StringPool.at(Bytecode::ReadU16LE(Function.Code.data() + Ip + 1)));
				}
				Ip += Bytecode::InstructionSize(Op);
			}
		}
		std::vector<std::uint8_t> Bytes;
		std::string Error;
		if (!Expect(Yields == std::vector<std::uint8_t>{0, 1, 1} && AwaitTypes == std::vector<std::string>{"int"},
		        "yield operand and await result type are encoded separately") ||
		    !VeroScriptBytecodeIO::SerializeBytecode(*Result.Module, 123, Bytes, Error) ||
		    !VeroScriptBytecodeIO::DeserializeBytecode(FByteView(Bytes), 123, Error))
		{
			if (!Error.empty())
			{
				std::cerr << Error << '\n';
			}
			return false;
		}
		for (const char* Invalid : {"int bad(){return await 1;}",
		         "void bad(){try{}finally{yield;}}",
		         "void point(){yield;}void relay(){point();}void bad(){try{}finally{relay();}}",
		         "void point(){yield;}struct A{A(){point();}};",
		         "void point(){yield;}class A{public:~A(){point();}};"})
		{
			if (!Expect(!VeroScriptCompile::CompileSource(Invalid, "invalid-suspension.vs", Options).bSuccess,
			        "forbidden suspension and await operands are diagnosed"))
			{
				return false;
			}
		}
		for (const char* Ordinary : {
		         "int main(){using yield=int; yield n=4; return n;}",
		         "int await(int n){return n;} void main(){int yield=await(3);yield;auto read=[=]()->void{yield;};read();}",
		         "constexpr int read(int yield){yield;return yield;} constexpr int n=read(7);int main(){return n;}"})
		{
			if (!Expect(VeroScriptCompile::CompileSource(Ordinary, "ordinary-identifiers.vs").bSuccess,
			        "contextual yield preserves local types, capture analysis and constant evaluation"))
			{
				return false;
			}
		}
		return Expect(!VeroScriptCompile::CompileSource("void main(){yield;}", "synchronous.vs").bSuccess,
		    "suspending code requires an opt-in frontend consumer");
	}

	std::unique_ptr<FProgram> Parse(const char* Source, const char* FileLabel)
	{
		VeroScriptModuleLoader Loader("");
		auto Program = Loader.LoadSourceModule(Source, FileLabel);
		if (!Program)
		{
			std::cerr << Loader.GetError().Message << '\n';
		}
		return Program;
	}

	bool TestDiagnosticsAfterFailure()
	{
		auto Invalid = Parse(
		    "int first(){return missing_first;} int second(){return missing_second;}"
		    "int third(){return missing_third;}",
		    "invalid.vs");
		auto Valid = Parse("int main(){return 42;}", "valid.vs");
		if (!Invalid || !Valid)
		{
			return false;
		}
		for (const bool CollectMultiple : {false, true})
		{
			VeroScriptCompiler Compiler;
			Compiler.SetCollectMultipleErrors(CollectMultiple, 2);
			for (const char* ReservedName : {"optional", "weak"})
			{
				if (!Expect(!Compiler.Compile(*Invalid) && Compiler.HasError() && Compiler.GetDiagnostics().size() == (CollectMultiple ? 2u : 1u),
				        "diagnostic collection configuration survives compiler reuse"))
				{
					return false;
				}
				FProgram Reserved;
				FStructDecl Declaration;
				Declaration.Name = ReservedName;
				Reserved.Structs.push_back(std::move(Declaration));
				const std::string Expected =
				    std::string("reserved builtin type name cannot be redeclared: ") + ReservedName;
				if (!Expect(!Compiler.Compile(Reserved) && Compiler.HasError() && Compiler.GetError().Message == Expected && Compiler.GetDiagnostics().size() == 1 && Compiler.GetDiagnostics().front().Message == Expected,
				        "early validation replaces previous diagnostics"))
				{
					return false;
				}
				if (!Expect(Compiler.Compile(*Valid) && !Compiler.HasError() && Compiler.GetError().Message.empty() && Compiler.GetDiagnostics().empty(),
				        "successful compile clears previous errors"))
				{
					return false;
				}
			}
		}
		return true;
	}

	bool TestDeterministicReuse()
	{
		auto Program = Parse(
		    "fn(int)->int make(){return [](int x)->int=>x+2;}"
		    "void main(){print(make()(40));}",
		    "reuse.vs");
		auto Invalid = Parse(
		    "fn(int)->int make(){return [](int x)->int=>x+2;}"
		    "int main(){return missing;}",
		    "invalid-lambda.vs");
		if (!Program || !Invalid)
		{
			return false;
		}
		VeroScriptCompiler Compiler;
		std::vector<std::uint8_t> Baseline;
		std::string Error;
		for (int Iteration = 0; Iteration < 3; ++Iteration)
		{
			if (Iteration == 2 && !Expect(!Compiler.Compile(*Invalid), "failed compile after emitting a lambda"))
			{
				return false;
			}
			auto Module = Compiler.Compile(*Program);
			if (!Expect(Module && !Compiler.HasError(), "reused compiler succeeds"))
			{
				return false;
			}
			std::vector<std::uint8_t> Bytes;
			if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*Module, 123, Bytes, Error),
			        "reused compiler emits valid serializable bytecode"))
			{
				return false;
			}
			if (Iteration == 0)
			{
				Baseline = Bytes;
			}
			else if (!Expect(Bytes == Baseline,
			             "identical input preserves bytecode and anonymous function identity"))
			{
				return false;
			}
			std::ostringstream Output, Errors;
			std::istringstream Input;
			VeroScriptVm Vm(Output, Input, Errors);
			VeroScript::Test::Configure(Vm);
			if (!Expect(Vm.Execute(*Module, ERunMode::Script) && Output.str() == "42\n",
			        "repeatedly compiled program executes correctly"))
			{
				return false;
			}
		}
		return true;
	}

	bool TestWideForeach()
	{
		auto Program = Parse(
		    "void main(){array<int> a=array<int>();a.push(10);a.push(20);a.push(30);"
		    "int sum=0;for(int value:a){if(value==20)continue;sum+=value;}print(sum);}",
		    "wide-foreach.vs");
		if (!Program)
		{
			return false;
		}
		VeroScriptCompiler Compiler;
		auto Module = Compiler.Compile(*Program);
		if (!Expect(Module != nullptr, "wide foreach fixture compiles"))
		{
			return false;
		}
		std::ostringstream Output, Errors;
		std::istringstream Input;
		VeroScriptVm Vm(Output, Input, Errors);
		VeroScript::Test::Configure(Vm);
		return Expect(Vm.Execute(*Module, ERunMode::Script) && Output.str() == "40\n",
		    "wide foreach indices preserve continue behavior");
	}

	bool TestRetainedClosureMigration()
	{
		auto Program = Parse(
		    "template<int N> struct Gate{template<typename T> T add(T value){return value+N;}};"
		    "fn(int)->int saved = [](int x)->int{Gate<2> gate=Gate<2>();return gate.add(x);};"
		    "void main(){print(saved(40));}",
		    "reload.vs");
		if (!Program)
		{
			return false;
		}
		VeroScriptCompiler Compiler;
		auto Original = Compiler.Compile(*Program);
		auto Replacement = Compiler.Compile(*Program);
		if (!Original || !Replacement)
		{
			return false;
		}
		std::ostringstream Output, Errors;
		std::istringstream Input;
		VeroScriptVm Vm(Output, Input, Errors);
		VeroScript::Test::Configure(Vm);
		FHotReloadState State;
		if (!Expect(Vm.ExecutePersistent(*Original, ERunMode::Script, State),
		        "initialize retained closure"))
		{
			return false;
		}
		std::string Error;
		if (!Expect(MigrateHotReloadState(State, *Replacement, nullptr, Error),
		        "identical source from reused compiler preserves retained closures"))
		{
			std::cerr << Error << '\n';
			return false;
		}
		return Expect(Vm.ExecutePersistent(*Replacement, ERunMode::Script, State) && Output.str() == "42\n42\n" && Vm.DiscardPersistentState(*Replacement, State),
		    "migrated closure remains callable and can be released");
	}

	bool TestCompilationStateIsolation()
	{
		const char* Sources[] = {
		    "namespace Alpha { struct S { int value; }; }"
		    "int main(){Alpha::S s=Alpha::S();return s.value;}",
		    "struct Box<T>{T value;}; int main(){Box<int> b=Box<int>();b.value=42;return b.value;}",
		    "int answer=42; int main(){return answer;}",
		    "int broken=missing_global; int main(){return broken;}",
		    "int answer=7; int main(){return answer;}",
		    "class Counter{public: static int initial=5; int value=1;"
		    "int get(){return value+Counter::initial;}} int main(){Counter c=Counter();return c.get();}",
		    "int main(){try{throw 1;}catch(int x){return x;}return 0;}",
		    "int main(){goto absent;return 0;}",
		    "fn()->int saved=[]()->int=>41; int main(){return saved();}",
		    "class Entry{public:virtual int read()=0;};"
		    "class Entry<T>{public:virtual T read(){return 7;}};"
		    "int main(){Entry<int> value=Entry<int>();return value.read();}",
		    "class Entry{public:virtual int read(){return 7;}};"
		    "class Entry<T>{public:virtual T read()=0;};"
		    "int main(){Entry<int> value=Entry<int>();return 0;}"};
		VeroScriptCompiler Reused;
		std::size_t SuccessfulInputs = 0;
		for (const char* Source : Sources)
		{
			auto Program = Parse(Source, "state-isolation.vs");
			if (!Program)
			{
				return false;
			}
			VeroScriptCompiler Fresh;
			auto Expected = Fresh.Compile(*Program);
			auto Actual = Reused.Compile(*Program);
			if (!Expect(static_cast<bool>(Actual) == static_cast<bool>(Expected) && Reused.HasError() == Fresh.HasError() && Reused.GetError().Message == Fresh.GetError().Message && Reused.GetDiagnostics().size() == Fresh.GetDiagnostics().size(),
			        "reused and fresh compilers agree across different programs and failures"))
			{
				return false;
			}
			if (!Expected)
			{
				continue;
			}
			++SuccessfulInputs;
			std::string Error;
			std::vector<std::uint8_t> ExpectedBytes, ActualBytes;
			if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*Expected, 0, ExpectedBytes, Error) && VeroScriptBytecodeIO::SerializeBytecode(*Actual, 0, ActualBytes, Error) && ActualBytes == ExpectedBytes,
			        "previous scopes, generics, globals and exception state do not affect bytecode"))
			{
				return false;
			}
		}
		return Expect(SuccessfulInputs == 8, "state isolation covers eight valid programs and three errors");
	}

	bool TestHardFailureStartsFreshCompilation()
	{
		auto Invalid = Parse(
		    "int broken(int value){while(value>0){try{value--;}catch(int error){"
		    "return missing;}}return value;}",
		    "hard-failure.vs");
		auto Valid = Parse(
		    "struct Box<T>{static int seed=2;T value;};"
		    "fn(int)->int make(int offset){return [offset](int value)->int=>value+offset;}"
		    "int main(){Box<int> box=Box<int>();box.value=40;return make(Box<int>::seed)(box.value);}",
		    "fresh-after-failure.vs");
		if (!Invalid || !Valid)
		{
			return false;
		}

		VeroScriptCompiler Reused;
		Reused.SetCollectMultipleErrors(false);
		if (!Expect(!Reused.Compile(*Invalid), "hard failure interrupts the first compilation"))
		{
			return false;
		}
		VeroScriptCompiler Fresh;
		Fresh.SetCollectMultipleErrors(false);
		auto Expected = Fresh.Compile(*Valid);
		auto Actual = Reused.Compile(*Valid);
		if (!Expect(Expected && Actual && !Reused.HasError(),
		        "hard failure does not leak compiler scope state"))
		{
			return false;
		}
		std::string Error;
		std::vector<std::uint8_t> ExpectedBytes, ActualBytes;
		return Expect(VeroScriptBytecodeIO::SerializeBytecode(*Expected, 0, ExpectedBytes, Error) && VeroScriptBytecodeIO::SerializeBytecode(*Actual, 0, ActualBytes, Error) && ExpectedBytes == ActualBytes,
		    "fresh and reused compilers agree after an interrupting failure");
	}

	bool TestTypeResolutionDepth()
	{
		std::string Dimensions;
		for (std::size_t Index = 0; Index < Runtime::MaxNativeArrayDimensions; ++Index)
		{
			Dimensions += "[1]";
		}
		std::string ValueDimensions;
		std::string Indices;
		for (std::size_t Index = 0; Index < 16; ++Index)
		{
			ValueDimensions += "[1]";
			Indices += "[0]";
		}
		const std::string BoundarySource = "struct NativeBoundary{int boundary" + Dimensions + ";int value" + ValueDimensions + ";};"
		    "class IndexedBoundary{public:int value=42;IndexedBoundary operator[](int i){return this;}};"
		    "int main(){int boundary" + Dimensions + ";int local" + ValueDimensions + ";NativeBoundary item=NativeBoundary();"
		    "IndexedBoundary cursor=IndexedBoundary();assert(cursor" + Indices + ".value==42);"
		    "local" + Indices + "=21;item.value" + Indices + "=21;return local" + Indices + "+item.value" + Indices + ";}";
		auto Boundary = Parse(BoundarySource.c_str(), "native-array-type-boundary.vs");
		if (!Boundary) return false;
		VeroScriptCompiler BoundaryCompiler;
		auto BoundaryModule = BoundaryCompiler.Compile(*Boundary);
		if (!Expect(BoundaryModule && !BoundaryCompiler.HasError(),
		        "the native-array dimension limit remains valid for locals and fields"))
		{
			std::cerr << BoundaryCompiler.GetError().Message << '\n';
			return false;
		}
		std::ostringstream BoundaryOutput;
		VeroScriptVm BoundaryVm(BoundaryOutput);
		Test::Configure(BoundaryVm);
		if (!Expect(BoundaryVm.Execute(*BoundaryModule, ERunMode::Script) && BoundaryVm.GetProcessExitCode() == 42,
				"boundary native arrays construct and indexed locals and fields retain values"))
		{
			return false;
		}
		auto Valid = Parse(
		    "class Link{public:Link next;int value=7;};"
		    "class Left{public:Right next;};class Right{public:Left next;};"
		    "class Base{public:int value=7;};class Derived:public Base{};"
		    "struct Box<T>{T value;};"
		    "int main(){Box<int> box=Box<int>();box.value=35;"
		    "Link link=Link();Derived item=Derived();return box.value+link.value;}",
		    "valid-after-type-depth.vs");
		if (!Valid) return false;
		VeroScriptCompiler Fresh;
		auto Expected = Fresh.Compile(*Valid);
		std::vector<std::uint8_t> ExpectedBytes;
		std::string Error;
		if (!Expect(Expected && VeroScriptBytecodeIO::SerializeBytecode(*Expected, 0, ExpectedBytes, Error),
				"ordinary inheritance, generics and reference cycles compile"))
		{
			return false;
		}
		for (const bool CollectMultiple : {false, true})
		{
			VeroScriptCompiler Reused;
			Reused.SetCollectMultipleErrors(CollectMultiple, 2);
			for (int Kind = 0; Kind < 6; ++Kind)
			{
				std::string Source;
				for (int Index = 0; Index <= 400; ++Index)
				{
					const bool Generic = Kind == 2 || Kind == 3;
					const bool Struct = Kind == 1 || Kind == 3;
					const auto Type = [&](const int Number)
					{
						return "Node_" + std::to_string(Number) + (Generic ? "<T>" : "");
					};
					Source += std::string(Struct ? "struct " : "class ") + Type(Index);
					if (Kind == 4 && Index < 400)
					{
						Source += ":public " + Type(Index + 1);
					}
					Source += "{public:";
					if (Index < 400 && Kind != 4)
					{
						const auto FieldType = Kind == 5 ? "array<" + Type(Index + 1) + ">" : Type(Index + 1);
						Source += FieldType + " next=" + FieldType + "();";
					}
					Source += "};\n";
				}
				Source += (Kind == 2 || Kind == 3) ? "Node_0<int> root=Node_0<int>();" : "Node_0 root=Node_0();";
				auto Invalid = Parse(Source.c_str(), "deep-type-dependencies.vs");
				if (!Invalid) return false;
				if (!Expect(!Reused.Compile(*Invalid) && Reused.HasError() &&
				        Reused.GetError().Message.find("nesting limit exceeded") != std::string::npos &&
				        Reused.GetError().Location.Line != 0,
				        "deep field, generic, base and container dependencies return a located diagnostic"))
				{
					std::cerr << "dependency kind " << Kind << ": " << Reused.GetError().Message << '\n';
					return false;
				}
				auto Actual = Reused.Compile(*Valid);
				std::vector<std::uint8_t> ActualBytes;
				if (!Expect(Actual && !Reused.HasError() && Reused.GetDiagnostics().empty() &&
								VeroScriptBytecodeIO::SerializeBytecode(*Actual, 0, ActualBytes, Error) && ActualBytes == ExpectedBytes,
						"type depth failures do not leak compilation or type-building state"))
				{
					return false;
				}
			}
		}
		return true;
	}

	bool TestPersistentWeakAcrossVmInstances()
	{
		auto Program = Parse(
		    "class Model{public:int value=7;};Model owner=Model();"
		    "weak<Model> observer=weak<Model>(owner);"
		    "int Read(){Model target=observer.lock();return target==nullptr?-1:target.value;}"
		    "void Expire(){owner=nullptr;}",
		    "persistent-weak.vs");
		if (!Program)
		{
			return false;
		}
		VeroScriptCompiler Compiler;
		auto Module = Compiler.Compile(*Program);
		if (!Expect(Module != nullptr, "persistent weak fixture compiles"))
		{
			return false;
		}
		FHotReloadState State;
		std::ostringstream Output;
		{
			VeroScriptVm Vm(Output);
			VeroScript::Test::Configure(Vm);
			if (!Expect(Vm.ExecutePersistent(*Module, ERunMode::EvalOnce, State), "initialize persistent weak state"))
			{
				return false;
			}
		}
		int Expected = 7;
		for (const auto* Function : {"Read", "Expire", "Read"})
		{
			VeroScriptVm Vm(Output);
			VeroScript::Test::Configure(Vm);
			FValue Result;
			if (!Expect(Vm.ExecuteFreeFunction(*Module, Function, {}, &State, nullptr, &Result),
			        "weak references can be used by a new persistent VM"))
			{
				return false;
			}
			if (std::string_view(Function) == "Expire")
			{
				Expected = -1;
			}
			else if (!Expect(std::get<std::int32_t>(Result) == Expected, "weak target lifetime crosses VM calls"))
			{
				return false;
			}
		}
		return true;
	}

	bool TestDoWhileFailureIsolation()
	{
		auto Invalid = Parse(
		    "void main(){do{continue;}while(1);}", "invalid-do-while.vs");
		auto Valid = Parse(
		    "void main(){int i=0;do{i++;}while(i<2);print(i);}",
		    "valid-do-while.vs");
		if (!Invalid || !Valid)
		{
			return false;
		}

		VeroScriptCompiler Reused;
		if (!Expect(!Reused.Compile(*Invalid) && Reused.HasError(),
		        "non-bool do-while condition fails compilation"))
		{
			return false;
		}
		auto Module = Reused.Compile(*Valid);
		if (!Expect(Module && !Reused.HasError(),
		        "do-while failure leaves no loop patches or diagnostics"))
		{
			return false;
		}
		std::ostringstream Output, Errors;
		std::istringstream Input;
		VeroScriptVm Vm(Output, Input, Errors);
		VeroScript::Test::Configure(Vm);
		return Expect(
		    Vm.Execute(*Module, ERunMode::Script) && Output.str() == "2\n" && Errors.str().empty(),
		    "valid do-while executes after compiler reuse");
	}

	bool TestParserLookupSnapshotInvalidation()
	{
		const std::string Source = "class Base{public:struct Item{int value=7;};};"
		                           "class Owner:public Base{public:using Base::Item;};";
		VeroScriptLexer Lexer(Source, "lookup-snapshot.vs");
		VeroScriptParser Parser(Lexer.Tokenize(), "lookup-snapshot.vs");
		auto Program = Parser.ParseProgram();
		if (!Expect(Program && !Parser.HasError() && Program->Classes.size() == 2 && Program->Structs.size() == 1, "lookup snapshot fixture parses"))
		{
			return false;
		}
		FParserLookupContext Context(*Program, nullptr);
		const auto ParseType = [&](const std::string& Text, const std::string& Expected)
		{
			VeroScriptLexer FragmentLexer(Text, "lookup-snapshot.vs");
			VeroScriptParser Fragment(FragmentLexer.Tokenize(), "lookup-snapshot.vs", Program.get());
			Context.Attach(Fragment);
			const auto Type = Fragment.ParseTypeFragment(std::string{}, std::vector<std::string>{});
			return Expect(Expected.empty() ? Fragment.HasError() : !Fragment.HasError() && Type == Expected,
			    "shared parser snapshot preserves inherited children and refreshes after declaration changes");
		};
		if (!ParseType("Owner::Item", Program->Structs.front().Name))
		{
			return false;
		}
		for (int Index = 0; Index < 128; ++Index)
		{
			FClassDecl Noise;
			Noise.Name = "Noise" + std::to_string(Index);
			Noise.ModulePath = "lookup-snapshot.vs";
			Program->Classes.push_back(std::move(Noise));
		}
		FStructDecl Fresh;
		Fresh.Name = "Owner$arity0.Fresh";
		Fresh.ModulePath = "lookup-snapshot.vs";
		Fresh.Scope = Program->Structs.front().Scope;
		Fresh.Scope.ScopeId = Program->Classes[1].Scope.Id;
		Fresh.Scope.OwnerTypeName = "Owner";
		Fresh.Scope.SimpleName = "Fresh";
		Fresh.Scope.DisplayName = "Owner.Fresh";
		Fresh.Scope.QualifiedName = Fresh.Name;
		Fresh.Scope.Id = Program->Classes[1].Scope.Id + "/fresh";
		Program->Structs.push_back(std::move(Fresh));
		if (!ParseType("Owner::Fresh", "Owner$arity0.Fresh") || !ParseType("Owner::Item", Program->Structs.front().Name))
		{
			return false;
		}
		Program->Structs.pop_back();
		Program->Classes.resize(2);
		return ParseType("Owner::Fresh", {}) && ParseType("Owner::Item", Program->Structs.front().Name);
	}

	bool TestImportVisibilityReuse()
	{
		VeroScriptModuleLoader Loader("");
		Loader.SetSourceOverlay("visibility-reuse/facade.vs", "export import \"leaf.vs\";");
		Loader.SetSourceOverlay("visibility-reuse/leaf.vs",
		    "export class Probe{public:int Read() const{return 42;}};");
		auto Program = Loader.LoadSourceModule(
		    "import \"facade.vs\"; int main(){Probe value=Probe();return value.Read();}",
		    "visibility-reuse/main.vs");
		if (!Expect(Program != nullptr, "import visibility fixture loads")) return false;

		const auto ReExport = std::find_if(Program->Imports.begin(), Program->Imports.end(),
		    [](const FImportDecl& Import)
		{
			return Import.bReExport;
		});
		if (!Expect(ReExport != Program->Imports.end(), "fixture has a resolved re-export")) return false;

		VeroScriptCompiler Compiler;
		if (!Expect(Compiler.Compile(*Program) != nullptr, "transitive re-export exposes the type")) return false;
		ReExport->bReExport = false;
		if (!Expect(!Compiler.Compile(*Program) && Compiler.HasError(),
		        "same-size import graph edit revokes transitive visibility"))
		{
			return false;
		}
		ReExport->bReExport = true;
		return Expect(Compiler.Compile(*Program) != nullptr && !Compiler.HasError(),
		    "restoring the re-export works on the same compiler");
	}

	bool TestRuntimeTypeScopeReuse()
	{
		const char* Source =
		    "class Base{public:struct Inherited{int value=7;};};"
		    "class Outer<T>:public Base{public:struct Item<U>{T first;U second;};"
		    "enum class State{Ready=3};class Other{};};"
		    "void main(){Outer<int> outer=Outer<int>();"
		    "Outer<int>::Item<string> item=Outer<int>::Item<string>();"
		    "Outer<int>::State state=Outer<int>::State::Ready;"
		    "Outer<int>::Inherited inherited=Outer<int>::Inherited();}";
		auto First = Parse(Source, "scope-reuse-a.vs");
		auto Second = Parse(Source, "scope-reuse-b.vs");
		if (!First || !Second) return false;
		VeroScriptCompiler Reused;
		for (const auto* Program : {First.get(), Second.get(), First.get()})
		{
			auto Module = Reused.Compile(*Program);
			VeroScriptCompiler Fresh;
			auto Reference = Fresh.Compile(*Program);
			if (!Expect(Module && Reference, "runtime type scope fixtures compile across compiler reuse"))
			{
				std::cerr << Reused.GetError().Message << '\n';
				return false;
			}
			bool FoundOuter = false;
			for (const auto& Type : Module->Types)
			{
				if (Type.Scope.SimpleName != "Outer" || Type.Scope.ConcreteTypeArguments != std::vector<std::string>{"int"})
				{
					continue;
				}
				FoundOuter = true;
				std::vector<std::string> Names;
				for (const auto& Child : Type.NestedTypes)
				{
					Names.push_back(Child.Scope.SimpleName);
					if (!Expect(Child.Scope.ModulePath == Type.Scope.ModulePath && Child.Scope.ScopeId == Type.Scope.Id,
					        "nested runtime metadata retains exact module and scope ownership"))
					{
						return false;
					}
				}
				if (!Expect(Names == std::vector<std::string>{"Item", "State", "Other"},
				        "runtime child metadata retains source order across declaration kinds"))
				{
					return false;
				}
			}
			if (!Expect(FoundOuter, "runtime scope metadata retains concrete template arguments")) return false;
			std::vector<std::uint8_t> Bytes, ReferenceBytes;
			std::string Error;
			if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*Module, 123, Bytes, Error) && VeroScriptBytecodeIO::SerializeBytecode(*Reference, 123, ReferenceBytes, Error) && Bytes == ReferenceBytes, "runtime scope indexes are isolated between compiler inputs"))
			{
				return false;
			}
		}
		return true;
	}

	bool TestCompileReuseSession()
	{
		const auto Root = std::filesystem::temp_directory_path() /
		    ("vero-w10-reuse-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		const auto SearchFirst = Root / "first";
		const auto SearchSecond = Root / "second";
		std::filesystem::create_directories(SearchFirst);
		std::filesystem::create_directories(SearchSecond);
		struct FRemoveFixture
		{
			const std::filesystem::path& Path;
			~FRemoveFixture()
			{
				std::error_code Error;
				std::filesystem::remove_all(Path, Error);
			}
		} Cleanup{Root};
		const auto Write = [](const std::filesystem::path& Path, std::string_view Source)
		{
			std::ofstream File(Path, std::ios::binary | std::ios::trunc);
			File << Source;
			return bool(File);
		};
		const auto Main = Root / "main.vs";
		const auto Indep = Root / "indep.vs";
		const auto Dep = SearchSecond / "dep.vs";
		if (!Write(Dep, "export constexpr int Compute() { return 10; }\nexport int Pick(int x) { return x + Compute(); }\n") ||
		    !Write(Indep, "export struct Box { public: int v = 7; };\nexport int IndepVal() { Box b = Box(); return b.v; }\n") ||
		    !Write(Main, "import \"indep.vs\";\nimport \"dep.vs\";\nint main() { return Pick(5) + IndepVal(); }\n"))
		{
			return false;
		}

		const auto RunVm = [](const FBytecodeModule& Module, int& ExitCode)
		{
			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			VeroScript::Test::Configure(Vm);
			if (!Vm.Execute(Module, ERunMode::Script)) return false;
			ExitCode = Vm.GetProcessExitCode();
			return true;
		};

		const auto Session = std::make_shared<FCompileReuseSession>(2);
		const std::string FirstStr = PathUtil::ToUtf8(SearchFirst);
		const std::string SecondStr = PathUtil::ToUtf8(SearchSecond);
		const std::string MainStr = PathUtil::ToUtf8(Main);

		auto MakeOpts = [&]()
		{
			auto Opts = VeroScript::Test::MakeCompileOptions();
			Opts.ImportPaths = {FirstStr, SecondStr};
			Opts.ReuseSession = Session;
			Opts.bTrackInputSnapshot = true;
			return Opts;
		};

		// 1. Cold compile populates syntax + prepared caches.
		auto R1 = VeroScriptCompile::CompileFile(MainStr, MakeOpts());
		int Code = 0;
		if (!Expect(R1.bSuccess && R1.Module && RunVm(*R1.Module, Code) && Code == 22, "w10 cold compile")) return false;
		if (!Expect(R1.ReuseStatistics.PreparedPrograms == 1 && R1.ReuseStatistics.ReusedPreparedPrograms == 0 &&
		        R1.ReuseStatistics.ParsedModules >= 3, "w10 cold stats"))
			return false;

		// 2. Unchanged re-compile hits both module syntax and prepared program caches.
		auto R2 = VeroScriptCompile::CompileFile(MainStr, MakeOpts());
		if (!Expect(R2.bSuccess && R2.Module && RunVm(*R2.Module, Code) && Code == 22, "w10 warm compile")) return false;
		if (!Expect(R2.ReuseStatistics.PreparedPrograms == 0 && R2.ReuseStatistics.ReusedPreparedPrograms == 1 &&
		        R2.ReuseStatistics.ReusedParsedModules >= 3, "w10 warm stats must reuse prepared program and parsed modules"))
			return false;

		// 3. Body-only edit in dep.vs: independent indep.vs reuses parsed AST while dependent modules re-prepare.
		if (!Write(Dep, "export constexpr int Compute() { return 20; }\nexport int Pick(int x) { return x + Compute(); }\n")) return false;
		auto R3 = VeroScriptCompile::CompileFile(MainStr, MakeOpts());
		if (!Expect(R3.bSuccess && R3.Module && RunVm(*R3.Module, Code) && Code == 32, "w10 body edit")) return false;
		if (!Expect(R3.ReuseStatistics.PreparedPrograms == 1 && R3.ReuseStatistics.ReusedPreparedPrograms == 0 &&
		        R3.ReuseStatistics.ReusedParsedModules >= 1,
		        "w10 body edit must reuse unchanged independent module"))
			return false;

		// 4. Same-size, same-mtime edit must invalidate via content SHA-256.
		const auto SavedTime = std::filesystem::last_write_time(Dep);
		if (!Write(Dep, "export constexpr int Compute() { return 30; }\nexport int Pick(int x) { return x + Compute(); }\n")) return false;
		std::filesystem::last_write_time(Dep, SavedTime);
		auto R4 = VeroScriptCompile::CompileFile(MainStr, MakeOpts());
		if (!Expect(R4.bSuccess && R4.Module && RunVm(*R4.Module, Code) && Code == 42, "w10 same-size same-mtime edit")) return false;

		// 5. Missing import candidate shadowing: creating dep.vs in higher-priority SearchFirst must invalidate!
		if (!Write(SearchFirst / "dep.vs", "export constexpr int Compute() { return 50; }\nexport int Pick(int x) { return x + Compute(); }\n")) return false;
		auto R5 = VeroScriptCompile::CompileFile(MainStr, MakeOpts());
		if (!Expect(R5.bSuccess && R5.Module && RunVm(*R5.Module, Code) && Code == 62, "w10 missing candidate shadowing")) return false;

		// 6. Constant-eval budget tightening must invalidate cached entry from looser budget.
		auto TightOpts = MakeOpts();
		TightOpts.ConstantEvaluationLimits.MaxWork = 1;
		auto R6 = VeroScriptCompile::CompileFile(MainStr, TightOpts);
		if (!Expect(R6.ReuseStatistics.ReusedPreparedPrograms == 0, "w10 budget tightening must not reuse looser cache entry")) return false;

		// 7. Capacity eviction check.
		if (!Expect(Session->GetStatistics().CacheEvictions >= 1, "w10 bounded session must record cache evictions")) return false;

		return true;
	}

	bool TestCore03GenerationPhaseInputProofAndCore04LockFreeCancel()
	{
		const auto Root = std::filesystem::temp_directory_path() /
		    ("vero-core0304-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(Root);
		struct FRemoveFixture
		{
			const std::filesystem::path& Path;
			~FRemoveFixture()
			{
				std::error_code Error;
				std::filesystem::remove_all(Path, Error);
			}
		} Cleanup{Root};

		const auto SourceFile = Root / "source.vs";
		const std::array<std::string, 3> PhaseFiles = {
		    "types-settings.txt", "members-settings.txt", "bodies-settings.txt"
		};
		const auto WriteText = [](const std::filesystem::path& Path, std::string_view Text)
		{
			std::ofstream File(Path, std::ios::binary | std::ios::trunc);
			File << Text;
			return bool(File);
		};
		if (!WriteText(SourceFile, "int main() { return 42; }\n")) return false;
		for (const auto& Name : PhaseFiles)
		{
			if (!WriteText(Root / Name, "original\n")) return false;
		}

		struct FPhaseReader final : ICompileProcessor
		{
			const std::array<std::string, 3>* Files = nullptr;
			int* Calls = nullptr;
			void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput&) override
			{
				std::size_t Index = 0;
				switch (Context.Phase)
				{
				case ECompileProcessingPhase::Types: Index = 0; break;
				case ECompileProcessingPhase::Members: Index = 1; break;
				case ECompileProcessingPhase::Bodies: Index = 2; break;
				default: return;
				}
				std::string Bytes;
				if (Context.ReadDependency(Files->at(Index), Bytes))
				{
					++(*Calls);
				}
			}
		};

		int ProcessorReads = 0;
		auto Processors = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "core03.phase-deps";
		Desc.Version = "1";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types) |
		    CompilePhaseMask(ECompileProcessingPhase::Members) |
		    CompilePhaseMask(ECompileProcessingPhase::Bodies);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module});
		Desc.Factory = [&]()
		{
			auto Instance = std::make_unique<FPhaseReader>();
			Instance->Files = &PhaseFiles;
			Instance->Calls = &ProcessorReads;
			return Instance;
		};
		std::string RegError;
		if (!Expect(Processors->Register(std::move(Desc), RegError), "register CORE-03 phase processor")) return false;
		Processors->Freeze();

		FModuleEnvironmentDesc EnvDesc;
		EnvDesc.Scopes.push_back({"review", {}, false});
		EnvDesc.EntryOwnerId = "review";
		EnvDesc.SourceRoots.push_back({PathUtil::ToUtf8(Root), "review"});
		EnvDesc.CompileProcessing.Registry = Processors;
		auto Env = FModuleEnvironment::Create(std::move(EnvDesc), RegError);
		if (!Expect(static_cast<bool>(Env), "create CORE-03 module environment")) return false;

		auto Session = std::make_shared<FCompileReuseSession>(4);
		auto MakeOpts = [&]()
		{
			auto Opts = VeroScript::Test::MakeCompileOptions();
			Opts.bTrackInputSnapshot = true;
			Opts.ModuleEnvironment = Env;
			Opts.ReuseSession = Session;
			return Opts;
		};

		// 1. Cold CompileFile records source.vs + all 3 generation phase dependencies with accurate purposes.
		const auto Cold = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(SourceFile), MakeOpts());
		if (!Expect(Cold.bSuccess && Cold.InputSnapshot && ProcessorReads == 3, "CORE-03 cold compile ran all 3 phases"))
		{
			return false;
		}
		const auto& ColdSnap = *Cold.InputSnapshot;
		if (!Expect(ColdSnap.HasGenerationPhaseProof() && ColdSnap.AreInputsCurrent() && ColdSnap.Files.size() == 4,
		        "CORE-03 snapshot must include source.vs plus Types/Members/Bodies dependencies"))
		{
			return false;
		}
		bool bSawScriptPurpose = false;
		int DepPurposeCount = 0;
		for (const auto& F : ColdSnap.Files)
		{
			const auto Leaf = PathUtil::FromUtf8(F.PhysicalPath).filename().string();
			if (Leaf == "source.vs" && (F.PurposeMask & CompileInputPurposeMask(ECompileInputPurpose::ScriptSource)) != 0)
			{
				bSawScriptPurpose = true;
			}
			else if ((F.PurposeMask & CompileInputPurposeMask(ECompileInputPurpose::ProcessorDependency)) != 0)
			{
				++DepPurposeCount;
			}
		}
		if (!Expect(bSawScriptPurpose && DepPurposeCount == 3, "CORE-03 read purposes must classify script vs processor dependencies"))
		{
			return false;
		}

		// 2. Modifying ANY of Types / Members / Bodies files must invalidate AreInputsCurrent().
		for (const auto& Name : PhaseFiles)
		{
			if (!WriteText(Root / Name, "changed\n")) return false;
			const bool bCurrent = ColdSnap.AreInputsCurrent();
			if (!WriteText(Root / Name, "original\n")) return false;
			if (!Expect(!bCurrent, "CORE-03 modifying phase file must invalidate InputSnapshot")) return false;
		}

		// 3. Reject incomplete / legacy proof.
		{
			FCompileInputSnapshot Legacy = ColdSnap;
			Legacy.ProofVersion = 1;
			if (!Expect(!Legacy.AreInputsCurrent() && !Legacy.HasGenerationPhaseProof(), "CORE-03 reject legacy ProofVersion")) return false;
			FCompileInputSnapshot PreGen = ColdSnap;
			PreGen.bIncludesGenerationPhases = false;
			if (!Expect(!PreGen.AreInputsCurrent() && !PreGen.HasGenerationPhaseProof(), "CORE-03 reject pre-generation proof")) return false;
		}

		// 4. CORE-04: Warm Prepared hit with ShouldCancel reading Session->GetStatistics() must NOT deadlock/abort,
		//    and must merge generation-phase dependencies into the returned InputSnapshot.
		{
			int CallbackHits = 0;
			FAnalysisControlScope ControlScope([&]() -> bool
			{
				++CallbackHits;
				const auto Stats = Session->GetStatistics();
				(void)Stats;
				return false;
			});
			const auto Warm = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(SourceFile), MakeOpts());
			if (!Expect(Warm.bSuccess && Warm.ReuseStatistics.ReusedPreparedPrograms == 1 && CallbackHits > 0,
			        "CORE-04 warm hit with ShouldCancel calling GetStatistics() must succeed without deadlock"))
			{
				return false;
			}
			if (!Expect(Warm.InputSnapshot && Warm.InputSnapshot->Files.size() == 4 && Warm.InputSnapshot->AreInputsCurrent(),
			        "CORE-03 warm Prepared hit must merge generation-phase dependencies into InputSnapshot"))
			{
				return false;
			}
		}

		// 5. CORE-04: Clear() during Prepared validation invalidates pre-Clear candidate generation.
		{
			bool bClearedOnce = false;
			FAnalysisControlScope ControlScope([&]() -> bool
			{
				if (!bClearedOnce)
				{
					bClearedOnce = true;
					Session->Clear();
				}
				return false;
			});
			const auto AfterClear = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(SourceFile), MakeOpts());
			if (!Expect(AfterClear.bSuccess && bClearedOnce && AfterClear.ReuseStatistics.ReusedPreparedPrograms == 0 &&
			        AfterClear.ReuseStatistics.PreparedPrograms == 1,
			        "CORE-04 Clear() during validation must reject stale generation and re-prepare cleanly"))
			{
				return false;
			}
		}

		// 6. CORE-04: Cancellation during Prepared validation unwinds cleanly and allows subsequent warm retry.
		{
			bool bCaughtCancel = false;
			try
			{
				FAnalysisControlScope ControlScope([]() -> bool { return true; });
				(void)VeroScriptCompile::CompileFile(PathUtil::ToUtf8(SourceFile), MakeOpts());
			}
			catch (const FAnalysisCancelled&)
			{
				bCaughtCancel = true;
			}
			if (!Expect(bCaughtCancel, "CORE-04 ShouldCancel=true must throw FAnalysisCancelled cleanly")) return false;
			const auto Retry = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(SourceFile), MakeOpts());
			if (!Expect(Retry.bSuccess && Retry.ReuseStatistics.ReusedPreparedPrograms == 1,
			        "CORE-04 retry after cancellation must recover and hit Prepared cache"))
			{
				return false;
			}
		}

		return true;
	}

	bool TestCore05StageSnapshotsAndHostAliasProofs()
	{
		struct FNoopTypesProcessor final : ICompileProcessor
		{
			void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override {}
		};
		auto Processors = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "core05.noop-types";
		Desc.Version = "1";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module});
		Desc.Factory = []() { return std::make_unique<FNoopTypesProcessor>(); };
		std::string RegError;
		if (!Expect(Processors->Register(std::move(Desc), RegError), "CORE-05 register noop Types processor")) return false;
		Processors->Freeze();

		FHostBindingRegistry BaseBindings;
		if (!Expect(BaseBindings.RegisterTypeAlias("CatalogAlias", {}, "int", RegError), "CORE-05 register CatalogAlias")) return false;

		const std::string Source =
		    "int Keep() { return 7; }\n"
		    "int main() { CatalogAlias value = 2; return Keep() + value; }\n";
		auto Session = std::make_shared<FCompileReuseSession>(8);
		auto MakeOpts = [&](const IHostBindingCatalog* Bindings, bool bUseSession)
		{
			auto Opts = VeroScript::Test::MakeCompileOptions();
			Opts.Bindings = Bindings;
			Opts.CompileProcessing.Registry = Processors;
			if (bUseSession) Opts.ReuseSession = Session;
			return Opts;
		};
		const auto RunExit = [](const FBytecodeModule& Mod, const IHostBindingCatalog* Bindings, int& OutCode)
		{
			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			VeroScript::Test::Configure(Vm);
			if (Bindings) Vm.SetMemoryHostBindings(Bindings);
			if (!Vm.Execute(Mod, ERunMode::Script, {}, Bindings ? &Bindings->GetNativeFunctions() : nullptr)) return false;
			OutCode = Vm.GetProcessExitCode();
			return true;
		};

		// 1. InspectSource followed by CompileSource with identical host bindings reuses syntax + deferred fragments.
		const auto Inspected = VeroScriptCompile::InspectSource(Source, "core05.vs", MakeOpts(&BaseBindings, true));
		if (!Expect(Inspected.bSuccess && Inspected.PreparedProgram, "CORE-05 InspectSource succeeds")) return false;

		const auto CompiledSame = VeroScriptCompile::CompileSource(Source, "core05.vs", MakeOpts(&BaseBindings, true));
		int Code = 0;
		if (!Expect(CompiledSame.bSuccess && CompiledSame.Module && RunExit(*CompiledSame.Module, &BaseBindings, Code) && Code == 9,
		        "CORE-05 CompileSource with same bindings returns 9"))
			return false;
		if (!Expect(CompiledSame.ReuseStatistics.ReusedPreparedPrograms >= 1 ||
		        (CompiledSame.ReuseStatistics.ReusedParsedModules >= 1 &&
		            CompiledSame.ReuseStatistics.ReusedDeferredFragments >= 1),
		        "CORE-05 Inspect->Compile reuses prepared program or stage syntax and deferred fragments"))
			return false;

		// 2. Adding an unrelated host alias still achieves provable syntax hit via lookup proofs!
		FHostBindingRegistry ExtendedBindings;
		if (!Expect(ExtendedBindings.RegisterTypeAlias("CatalogAlias", {}, "int", RegError) &&
		        ExtendedBindings.RegisterTypeAlias("UnusedHostAlias", {}, "int64", RegError),
		        "CORE-05 register extended bindings"))
			return false;
		const auto CompiledExtra = VeroScriptCompile::CompileSource(Source, "core05.vs", MakeOpts(&ExtendedBindings, true));
		if (!Expect(CompiledExtra.bSuccess && CompiledExtra.Module && RunExit(*CompiledExtra.Module, &ExtendedBindings, Code) && Code == 9,
		        "CORE-05 CompileSource with unrelated extra alias returns 9"))
			return false;
		if (!Expect(CompiledExtra.ReuseStatistics.ReusedParsedModules >= 1,
		        "CORE-05 unrelated host alias addition must still reuse syntax via lookup proof"))
			return false;

		// 3. Removing referenced CatalogAlias invalidates lookup proof and matches cold diagnostic & location.
		FHostBindingRegistry MissingBindings;
		const auto WarmMissing = VeroScriptCompile::CompileSource(Source, "core05.vs", MakeOpts(&MissingBindings, true));
		const auto ColdMissing = VeroScriptCompile::CompileSource(Source, "core05.vs", MakeOpts(&MissingBindings, false));
		if (!Expect(!WarmMissing.bSuccess && !ColdMissing.bSuccess &&
		        WarmMissing.Error.MessageId == ColdMissing.Error.MessageId &&
		        WarmMissing.Error.Location.Line == ColdMissing.Error.Location.Line &&
		        WarmMissing.Error.Location.Column == ColdMissing.Error.Location.Column,
		        "CORE-05 removing referenced alias invalidates proof and matches cold diagnostic/location"))
			return false;

		return true;
	}

	bool TestCore06IncrementalMetadataAndPrimitives()
	{
		struct FReadOnlyMultiPhase final : ICompileProcessor
		{
			int SeenTypes = 0;
			int SeenMembers = 0;
			void Process(const FCompileProcessingContext& Ctx, FCompileProcessingOutput&) override
			{
				if (Ctx.Phase == ECompileProcessingPhase::Types) ++SeenTypes;
				if (Ctx.Phase == ECompileProcessingPhase::Members) ++SeenMembers;
			}
		};
		auto Processors = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "core06.readonly";
		Desc.Version = "1";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types) | CompilePhaseMask(ECompileProcessingPhase::Members);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module});
		Desc.Factory = []() { return std::make_unique<FReadOnlyMultiPhase>(); };
		std::string RegError;
		if (!Expect(Processors->Register(std::move(Desc), RegError), "CORE-06 register readonly processor")) return false;
		Processors->Freeze();

		const std::string Source =
		    "struct Point { public: int x = 1; float y = 2.0f; string label = \"p\"; };\n"
		    "int Compute(int a, double b, bool c) { return c ? a + cast<int>(b) : a; }\n"
		    "int main() { Point p = Point(); return Compute(p.x, 3.0, true); }\n";
		auto Session = std::make_shared<FCompileReuseSession>(4);
		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.CompileProcessing.Registry = Processors;
		Opts.ReuseSession = Session;
		const auto Res = VeroScriptCompile::CompileSource(Source, "core06.vs", Opts);
		if (!Expect(Res.bSuccess && Res.Module, "CORE-06 compile succeeds")) return false;
		if (!Expect(Res.ReuseStatistics.ReusedMetadataGroups >= 1 &&
		        Res.ReuseStatistics.ReusedOutlinePrimitives >= 3,
		        "CORE-06 reuses unchanged metadata groups across phases and fast-paths canonical primitives"))
			return false;
		return true;
	}

	bool TestCore07ModuleBoundaryRelocationAndRollback()
	{
		const auto Root = std::filesystem::temp_directory_path() /
		    ("vero-core07-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(Root);
		struct FRemoveFixture
		{
			const std::filesystem::path& Path;
			~FRemoveFixture()
			{
				std::error_code Error;
				std::filesystem::remove_all(Path, Error);
			}
		} Cleanup{Root};
		const auto Write = [](const std::filesystem::path& Path, std::string_view Source)
		{
			std::ofstream File(Path, std::ios::binary | std::ios::trunc);
			File << Source;
			return bool(File);
		};
		const auto MainPath = Root / "main.vs";
		const auto ExtraPath = Root / "extra.vs";
		const auto HelperPath = Root / "helper.vs";
		if (!Write(ExtraPath, "export int Extra() { return 9; }\n") ||
		    !Write(HelperPath,
		        "int Offset = 17;\n"
		        "int Local(int value) { return value + Offset; }\n"
		        "export int Read(int value) { return Local(value); }\n") ||
		    !Write(MainPath,
		        "import \"extra.vs\";\n"
		        "import \"helper.vs\";\n"
		        "int main() { return Read(8); }\n"))
		{
			return false;
		}

		const auto RunExit = [](const FBytecodeModule& Mod, int& OutCode)
		{
			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			VeroScript::Test::Configure(Vm);
			if (!Vm.Execute(Mod, ERunMode::Script)) return false;
			OutCode = Vm.GetProcessExitCode();
			return true;
		};

		auto Session = std::make_shared<FCompileReuseSession>(8);
		const std::string RootStr = PathUtil::ToUtf8(Root);
		const std::string MainStr = PathUtil::ToUtf8(MainPath);
		auto MakeOpts = [&](bool bUseSession)
		{
			auto Opts = VeroScript::Test::MakeCompileOptions();
			Opts.ImportPaths = {RootStr};
			Opts.bTrackInputSnapshot = true;
			if (bUseSession) Opts.ReuseSession = Session;
			return Opts;
		};

		// 1. Initial compile populates emission cache.
		const auto R1 = VeroScriptCompile::CompileFile(MainStr, MakeOpts(true));
		int Code = 0;
		if (!Expect(R1.bSuccess && R1.Module && RunExit(*R1.Module, Code) && Code == 25,
		        "CORE-07 initial compile returns 25"))
			return false;
		std::uint16_t HelperReadIdx1 = 0xFFFF;
		std::uint16_t HelperOffsetSlot1 = 0xFFFF;
		for (const auto& [FnName, Idx] : R1.Module->FunctionIndices)
		{
			if (FnName.find("Read") != std::string::npos) HelperReadIdx1 = Idx;
		}
		for (const auto& [GName, Slot] : R1.Module->GlobalSlots)
		{
			if (GName.find("Offset") != std::string::npos) HelperOffsetSlot1 = Slot;
		}

		// 2. Mutate extra.vs to shift function and global slots and change Extra's return type.
		if (!Write(ExtraPath,
		        "int Padding = 100;\n"
		        "export int UsePadding() { return Padding; }\n"
		        "export float Extra() { return 9.0f; }\n"))
		{
			return false;
		}
		const auto R2 = VeroScriptCompile::CompileFile(MainStr, MakeOpts(true));
		const auto Cold2 = VeroScriptCompile::CompileFile(MainStr, MakeOpts(false));
		if (!Expect(R2.bSuccess && R2.Module && Cold2.bSuccess && Cold2.Module &&
		        RunExit(*R2.Module, Code) && Code == 25,
		        "CORE-07 shifted warm compile returns 25"))
			return false;
		std::uint16_t HelperReadIdx2 = 0xFFFF;
		std::uint16_t HelperOffsetSlot2 = 0xFFFF;
		for (const auto& [FnName, Idx] : R2.Module->FunctionIndices)
		{
			if (FnName.find("Read") != std::string::npos) HelperReadIdx2 = Idx;
		}
		for (const auto& [GName, Slot] : R2.Module->GlobalSlots)
		{
			if (GName.find("Offset") != std::string::npos) HelperOffsetSlot2 = Slot;
		}
		if (!Expect(HelperReadIdx2 != HelperReadIdx1 && HelperOffsetSlot2 != HelperOffsetSlot1,
		        "CORE-07 fixture must actually shift helper.vs function and global indices"))
			return false;
		if (!Expect(R2.ReuseStatistics.ReusedFunctions >= 2 && R2.ReuseStatistics.RelocatedIndices >= 1,
		        "CORE-07 helper.vs must reuse and relocate emitted functions across shifted slots"))
			return false;
		std::vector<std::uint8_t> WarmBytes, ColdBytes;
		std::string SerErr;
		if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*R2.Module, 777, WarmBytes, SerErr) &&
		        VeroScriptBytecodeIO::SerializeBytecode(*Cold2.Module, 777, ColdBytes, SerErr) &&
		        WarmBytes == ColdBytes,
		        "CORE-07 relocated warm bytecode must be byte-identical to cold compile"))
			return false;

		// 3. Simulated mid-batch relocation failure must roll back atomically and still match cold bytes!
		if (!Write(ExtraPath,
		        "int Padding = 100;\n"
		        "int Padding2 = 200;\n"
		        "export int UsePadding() { return Padding + Padding2; }\n"
		        "export float Extra() { return 9.0f; }\n"))
		{
			return false;
		}
		FCompileResult RolledBack;
		{
			FCompileEmissionFaultScope Fault(1);
			RolledBack = VeroScriptCompile::CompileFile(MainStr, MakeOpts(true));
		}
		const auto Cold3 = VeroScriptCompile::CompileFile(MainStr, MakeOpts(false));
		if (!Expect(RolledBack.bSuccess && RolledBack.Module && Cold3.bSuccess && Cold3.Module &&
		        RolledBack.ReuseStatistics.FallbackRollback >= 1 &&
		        RunExit(*RolledBack.Module, Code) && Code == 25,
		        "CORE-07 atomic rollback falls back cleanly to normal emit"))
			return false;
		WarmBytes.clear();
		ColdBytes.clear();
		if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*RolledBack.Module, 778, WarmBytes, SerErr) &&
		        VeroScriptBytecodeIO::SerializeBytecode(*Cold3.Module, 778, ColdBytes, SerErr) &&
		        WarmBytes == ColdBytes,
		        "CORE-07 rolled-back module must be byte-identical to cold compile"))
			return false;

		return true;
	}

	bool TestCore08FineGrainedInvalidationPoolsAndSideEffects()
	{
		const auto RunExit = [](const FBytecodeModule& Mod, int& OutCode)
		{
			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			VeroScript::Test::Configure(Vm);
			if (!Vm.Execute(Mod, ERunMode::Script)) return false;
			OutCode = Vm.GetProcessExitCode();
			return true;
		};
		auto Session = std::make_shared<FCompileReuseSession>(8);
		auto MakeOpts = [&](bool bUseSession)
		{
			auto Opts = VeroScript::Test::MakeCompileOptions();
			if (bUseSession) Opts.ReuseSession = Session;
			return Opts;
		};

		// 1. Same-module method-body edit reuses unchanged method while re-emitting edited method.
		const std::string SrcV1 =
		    "int Pick(double x) { return cast<int>(x) + 1; }\n"
		    "class Calc {\n"
		    "public:\n"
		    "    int base = 3;\n"
		    "    int Keep(int x) {\n"
		    "        const int k = 5;\n"
		    "        static int s = 10;\n"
		    "        string narrow = \"abc\";\n"
		    "        wstring wide = L\"wxyz\";\n"
		    "        auto fn_add = [k](int v) -> int { return v + k; };\n"
		    "        return fn_add(x) + base + s + Pick(1.0) + len(narrow) + len(wide);\n"
		    "    }\n"
		    "    int Edited(int x) { return x + 1; }\n"
		    "};\n"
		    "int main() { Calc c = Calc(); return c.Keep(2) + c.Edited(4); }\n";
		const auto R1 = VeroScriptCompile::CompileSource(SrcV1, "core08.vs", MakeOpts(true));
		int Code = 0;
		if (!Expect(R1.bSuccess && R1.Module && RunExit(*R1.Module, Code) && Code == 34,
		        "CORE-08 initial compile with strings/wstrings/closure/local-static returns 34"))
			return false;

		// Edit ONLY Edited()'s body and add a new string in Edited() to shift pools!
		const std::string SrcV2 =
		    "int Pick(double x) { return cast<int>(x) + 1; }\n"
		    "class Calc {\n"
		    "public:\n"
		    "    int base = 3;\n"
		    "    int Keep(int x) {\n"
		    "        const int k = 5;\n"
		    "        static int s = 10;\n"
		    "        string narrow = \"abc\";\n"
		    "        wstring wide = L\"wxyz\";\n"
		    "        auto fn_add = [k](int v) -> int { return v + k; };\n"
		    "        return fn_add(x) + base + s + Pick(1.0) + len(narrow) + len(wide);\n"
		    "    }\n"
		    "    int Edited(int x) { string tag = \"shifted\"; return x + 100 + len(tag); }\n"
		    "};\n"
		    "int main() { Calc c = Calc(); return c.Keep(2) + c.Edited(4); }\n";
		const auto R2 = VeroScriptCompile::CompileSource(SrcV2, "core08.vs", MakeOpts(true));
		const auto Cold2 = VeroScriptCompile::CompileSource(SrcV2, "core08.vs", MakeOpts(false));
		if (!Expect(R2.bSuccess && R2.Module && Cold2.bSuccess && Cold2.Module &&
		        RunExit(*R2.Module, Code) && Code == 140,
		        "CORE-08 method-body edit returns 140"))
			return false;
		if (!Expect(R2.ReuseStatistics.ReusedFunctions >= 1 &&
		        R2.ReuseStatistics.EmittedFunctions >= 1 &&
		        R2.ReuseStatistics.ReplayedSideEffects >= 2,
		        "CORE-08 method-body edit replays unchanged Keep (with closure + local static) and re-emits Edited"))
			return false;

		// Verify FLocalDebugInfo survived replay on Keep!
		bool bFoundConstK = false;
		for (const auto& Fn : R2.Module->Functions)
		{
			if (Fn.Name.find("Keep") != std::string::npos)
			{
				for (const auto& Dbg : Fn.LocalDebugInfos)
				{
					if (Dbg.Name == "k" && Dbg.bSlotConst) bFoundConstK = true;
				}
			}
		}
		if (!Expect(bFoundConstK, "CORE-08 replayed Keep preserves FLocalDebugInfo two-level const metadata")) return false;

		// 2. Adding a better overload for Pick(int) invalidates Keep via FallbackQuery!
		const std::string SrcV3 =
		    "int Pick(double x) { return cast<int>(x) + 1; }\n"
		    "int Pick(int x) { return x + 50; }\n"
		    "class Calc {\n"
		    "public:\n"
		    "    int base = 3;\n"
		    "    int Keep(int x) {\n"
		    "        const int k = 5;\n"
		    "        static int s = 10;\n"
		    "        string narrow = \"abc\";\n"
		    "        wstring wide = L\"wxyz\";\n"
		    "        auto fn_add = [k](int v) -> int { return v + k; };\n"
		    "        return fn_add(x) + base + s + Pick(1) + len(narrow) + len(wide);\n"
		    "    }\n"
		    "    int Edited(int x) { string tag = \"shifted\"; return x + 100 + len(tag); }\n"
		    "};\n"
		    "int main() { Calc c = Calc(); return c.Keep(2) + c.Edited(4); }\n";
		const auto R3 = VeroScriptCompile::CompileSource(SrcV3, "core08.vs", MakeOpts(true));
		if (!Expect(R3.bSuccess && R3.Module && RunExit(*R3.Module, Code) && Code == 189 &&
		        R3.ReuseStatistics.FallbackQuery >= 1,
		        "CORE-08 adding better overload invalidates Keep via FallbackQuery and returns 189"))
			return false;

		// 3. Changing field layout on Calc invalidates methods via FallbackTypeOrLayout!
		const std::string SrcV4 =
		    "int Pick(double x) { return cast<int>(x) + 1; }\n"
		    "int Pick(int x) { return x + 50; }\n"
		    "class Calc {\n"
		    "public:\n"
		    "    int extra_field = 1;\n"
		    "    int base = 3;\n"
		    "    int Keep(int x) {\n"
		    "        const int k = 5;\n"
		    "        static int s = 10;\n"
		    "        string narrow = \"abc\";\n"
		    "        wstring wide = L\"wxyz\";\n"
		    "        auto fn_add = [k](int v) -> int { return v + k; };\n"
		    "        return fn_add(x) + base + s + Pick(1) + len(narrow) + len(wide);\n"
		    "    }\n"
		    "    int Edited(int x) { string tag = \"shifted\"; return x + 100 + len(tag); }\n"
		    "};\n"
		    "int main() { Calc c = Calc(); return c.Keep(2) + c.Edited(4); }\n";
		const auto R4 = VeroScriptCompile::CompileSource(SrcV4, "core08.vs", MakeOpts(true));
		if (!Expect(R4.bSuccess && R4.Module && RunExit(*R4.Module, Code) && Code == 189 &&
		        R4.ReuseStatistics.CacheMemoryBytes > 0 && R4.ReuseStatistics.PeakCacheMemoryBytes >= R4.ReuseStatistics.CacheMemoryBytes,
		        "CORE-08 field layout change invalidates cleanly and tracks cache memory telemetry"))
			return false;

		return true;
	}

	bool TestCore09ParallelCompileAndArenaDeterminism()
	{
		const auto Dir = std::filesystem::temp_directory_path() / "vs_core09_parallel_test";
		std::error_code Ec;
		std::filesystem::remove_all(Dir, Ec);
		std::filesystem::create_directories(Dir, Ec);

		const auto WriteFile = [&](const std::string& Name, const std::string& Text)
		{
			std::ofstream Out(Dir / Name, std::ios::binary | std::ios::trunc);
			Out << Text;
		};

		// 12 independent leaf modules + 2 mid-level modules + entry.vs.
		std::string EntrySrc;
		for (int I = 0; I < 12; ++I)
		{
			const std::string ModName = "leaf_" + std::to_string(I) + ".vs";
			WriteFile(ModName,
			    "export class Leaf" + std::to_string(I) + " {\n"
			    "public:\n"
			    "    int base = " + std::to_string(I + 1) + ";\n"
			    "    int Compute(int x) {\n"
			    "        static int bias = " + std::to_string(I * 2) + ";\n"
			    "        string tag = \"leaf_" + std::to_string(I) + "\";\n"
			    "        return base + x + bias + len(tag);\n"
			    "    }\n"
			    "};\n"
			    "export int LeafFn" + std::to_string(I) + "(int v) {\n"
			    "    Leaf" + std::to_string(I) + " o = Leaf" + std::to_string(I) + "();\n"
			    "    return o.Compute(v);\n"
			    "}\n");
		}
		WriteFile("mid_a.vs",
		    "import \"leaf_0.vs\";\nimport \"leaf_1.vs\";\nimport \"leaf_2.vs\";\n"
		    "export int MidA(int x) { return LeafFn0(x) + LeafFn1(x) + LeafFn2(x); }\n");
		WriteFile("mid_b.vs",
		    "import \"leaf_3.vs\";\nimport \"leaf_4.vs\";\nimport \"leaf_5.vs\";\n"
		    "export int MidB(int x) { return LeafFn3(x) + LeafFn4(x) + LeafFn5(x); }\n");

		EntrySrc =
		    "import \"mid_a.vs\";\nimport \"mid_b.vs\";\n"
		    "import \"leaf_6.vs\";\nimport \"leaf_7.vs\";\nimport \"leaf_8.vs\";\n"
		    "import \"leaf_9.vs\";\nimport \"leaf_10.vs\";\nimport \"leaf_11.vs\";\n"
		    "int main() {\n"
		    "    return MidA(1) + MidB(2) + LeafFn6(1) + LeafFn7(1) + LeafFn8(1) + LeafFn9(1) + LeafFn10(1) + LeafFn11(1);\n"
		    "}\n";
		WriteFile("entry.vs", EntrySrc);

		const std::string EntryPath = PathUtil::ToUtf8(Dir / "entry.vs");
		const std::string DirPath = PathUtil::ToUtf8(Dir);

		FCompileOptions SingleOpts;
		SingleOpts.ImportPaths = {DirPath};
		SingleOpts.MaxParallelCompileThreads = 1;
		const auto SingleRes = VeroScriptCompile::CompileFile(EntryPath, SingleOpts);
		if (!Expect(SingleRes.bSuccess && SingleRes.Module, "CORE-09 single-thread compile succeeds")) return false;
		if (!Expect(SingleRes.ReuseStatistics.ParallelCompiledModules == 0 &&
		        SingleRes.ReuseStatistics.ParallelCompiledFunctions == 0,
		        "CORE-09 single-thread path does zero parallel dispatch"))
			return false;

		FCompileOptions ParallelOpts;
		ParallelOpts.ImportPaths = {DirPath};
		ParallelOpts.MaxParallelCompileThreads = 4;
		const auto ParallelRes = VeroScriptCompile::CompileFile(EntryPath, ParallelOpts);
		if (!Expect(ParallelRes.bSuccess && ParallelRes.Module, "CORE-09 multi-core compile succeeds")) return false;
		if (!Expect(ParallelRes.ReuseStatistics.ParallelCompiledModules >= 12 &&
		        ParallelRes.ReuseStatistics.ParallelCompiledFunctions >= 12,
		        "CORE-09 multi-core compile uses parallel module parsing and function optimization"))
			return false;

		std::vector<std::uint8_t> SingleBytes, ParallelBytes;
		std::string Err1, Err2;
		if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*SingleRes.Module, 901, SingleBytes, Err1) &&
		        VeroScriptBytecodeIO::SerializeBytecode(*ParallelRes.Module, 901, ParallelBytes, Err2) &&
		        SingleBytes == ParallelBytes,
		        "CORE-09 single-thread vs multi-core serialized bytecode is 100% byte-for-byte identical"))
			return false;

		int Code1 = 0, Code2 = 0;
		const auto RunExit = [](const FBytecodeModule& Mod, int& Out) -> bool
		{
			std::ostringstream Stream;
			VeroScriptVm Vm(Stream);
			VeroScript::Test::Configure(Vm);
			if (!Vm.Execute(Mod, ERunMode::Script)) return false;
			Out = Vm.GetProcessExitCode();
			return true;
		};
		if (!Expect(RunExit(*SingleRes.Module, Code1) && RunExit(*ParallelRes.Module, Code2) && Code1 == Code2,
		        "CORE-09 single-thread and multi-core bytecode produce identical execution result"))
			return false;

		// Diagnostic ordering determinism between threads=1 and threads=4.
		WriteFile("bad_a.vs", "export int BadA() { int x = ; return 1; }\n");
		WriteFile("bad_b.vs", "export int BadB() { return @@@; }\n");
		WriteFile("bad_entry.vs", "import \"bad_a.vs\";\nimport \"bad_b.vs\";\nint main() { return BadA() + BadB(); }\n");
		const std::string BadPath = PathUtil::ToUtf8(Dir / "bad_entry.vs");
		const auto BadSingle = VeroScriptCompile::CompileFile(BadPath, SingleOpts);
		const auto BadParallel = VeroScriptCompile::CompileFile(BadPath, ParallelOpts);
		bool bSameDiagnostics = !BadSingle.bSuccess && !BadParallel.bSuccess &&
		    BadSingle.Diagnostics.size() == BadParallel.Diagnostics.size();
		for (std::size_t I = 0; bSameDiagnostics && I < BadSingle.Diagnostics.size(); ++I)
		{
			if (BadSingle.Diagnostics[I].Message != BadParallel.Diagnostics[I].Message ||
			    BadSingle.Diagnostics[I].Location.Line != BadParallel.Diagnostics[I].Location.Line ||
			    BadSingle.Diagnostics[I].Location.Column != BadParallel.Diagnostics[I].Location.Column)
			{
				bSameDiagnostics = false;
			}
		}
		if (!Expect(bSameDiagnostics, "CORE-09 single-thread vs multi-core diagnostics are 100% deterministic"))
			return false;

		// Concurrent ShouldCancel race test under multi-core compilation.
		std::atomic<int> PollCount{0};
		bool bCaughtCancel = false;
		try
		{
			FAnalysisControlScope CancelScope([&PollCount]() -> bool
			{
				return PollCount.fetch_add(1, std::memory_order_relaxed) >= 4;
			});
			(void)VeroScriptCompile::CompileFile(EntryPath, ParallelOpts);
		}
		catch (const FAnalysisCancelled&)
		{
			bCaughtCancel = true;
		}
		if (!Expect(bCaughtCancel, "CORE-09 concurrent ShouldCancel throws FAnalysisCancelled cleanly without races"))
			return false;

		// Subsequent compile after cancel succeeds cleanly.
		const auto AfterCancel = VeroScriptCompile::CompileFile(EntryPath, ParallelOpts);
		if (!Expect(AfterCancel.bSuccess && AfterCancel.Module, "CORE-09 compile after concurrent cancel succeeds cleanly"))
			return false;

		std::filesystem::remove_all(Dir, Ec);
		return true;
	}

	bool TestCore10FineGrainedCrossModuleDependencyGraph()
	{
		const auto Dir = std::filesystem::temp_directory_path() / "vs_core10_depgraph_test";
		std::error_code Ec;
		std::filesystem::remove_all(Dir, Ec);
		std::filesystem::create_directories(Dir, Ec);

		const auto WriteFile = [&](const std::string& Name, const std::string& Text)
		{
			std::ofstream Out(Dir / Name, std::ios::binary | std::ios::trunc);
			Out << Text;
		};
		const auto RunExit = [](const FBytecodeModule& Mod, int& Out) -> bool
		{
			std::ostringstream Stream;
			VeroScriptVm Vm(Stream);
			VeroScript::Test::Configure(Vm);
			if (!Vm.Execute(Mod, ERunMode::Script)) return false;
			Out = Vm.GetProcessExitCode();
			return true;
		};

		WriteFile("widget.vs",
		    "@Tag(Version=\"v1\")\n"
		    "export class Widget {\n"
		    "public:\n"
		    "    int base = 10;\n"
		    "    int HotMethod(int x = 5) { return base + x; }\n"
		    "    int ColdMethod(int a) { return a * 2; }\n"
		    "};\n");
		WriteFile("consumer.vs",
		    "import \"widget.vs\";\n"
		    "export int UseHot() { Widget w = Widget(); return w.HotMethod(); }\n"
		    "export int PureHelper(int k) { return k + 7; }\n");
		WriteFile("entry.vs",
		    "import \"consumer.vs\";\n"
		    "int main() { return UseHot() + PureHelper(3); }\n");

		const std::string DirPath = PathUtil::ToUtf8(Dir);
		const std::string EntryPath = PathUtil::ToUtf8(Dir / "entry.vs");
		auto Session = std::make_shared<FCompileReuseSession>(32);

		FCompileOptions Opts;
		Opts.ImportPaths = {DirPath};
		Opts.ReuseSession = Session;
		Opts.MaxParallelCompileThreads = 2;

		const auto R1 = VeroScriptCompile::CompileFile(EntryPath, Opts);
		int Code = 0;
		if (!R1.bSuccess) std::cerr << "CORE-10 R1 err: " << R1.Error.Message << "\n";
		if (!Expect(R1.bSuccess && R1.Module && RunExit(*R1.Module, Code) && Code == 25,
		        "CORE-10 baseline compile returns 25"))
			return false;

		// 1. Cold-member signature edit on Widget: downstream UseHot/PureHelper/main MUST NOT recompile!
		WriteFile("widget.vs",
		    "@Tag(Version=\"v1\")\n"
		    "export class Widget {\n"
		    "public:\n"
		    "    int base = 10;\n"
		    "    int HotMethod(int x = 5) { return base + x; }\n"
		    "    double ColdMethod(int a, string label) { return cast<double>(a + len(label)); }\n"
		    "};\n");
		const auto R2 = VeroScriptCompile::CompileFile(EntryPath, Opts);
		if (!Expect(R2.bSuccess && R2.Module && RunExit(*R2.Module, Code) && Code == 25,
		        "CORE-10 cold-member signature edit still returns 25"))
			return false;
		if (!Expect(R2.ReuseStatistics.ReusedFunctions >= 4 && R2.ReuseStatistics.FallbackQuery == 0 &&
		        R2.ReuseStatistics.FallbackTypeOrLayout == 0,
		        "CORE-10 cold-member signature edit re-emits ONLY ColdMethod and reuses all downstream functions"))
			return false;

		// Cold vs warm bytecode must be byte-for-byte identical.
		FCompileOptions ColdOpts;
		ColdOpts.ImportPaths = {DirPath};
		const auto R2Cold = VeroScriptCompile::CompileFile(EntryPath, ColdOpts);
		std::vector<std::uint8_t> WarmBytes, ColdBytes;
		std::string Err1, Err2;
		if (!Expect(R2Cold.bSuccess && R2Cold.Module &&
		        VeroScriptBytecodeIO::SerializeBytecode(*R2.Module, 1001, WarmBytes, Err1) &&
		        VeroScriptBytecodeIO::SerializeBytecode(*R2Cold.Module, 1001, ColdBytes, Err2) &&
		        WarmBytes == ColdBytes,
		        "CORE-10 cold-member edit produces byte-for-byte identical bytecode to cold compile"))
			return false;

		// 2. Referenced default argument edit on HotMethod MUST invalidate UseHot!
		WriteFile("widget.vs",
		    "@Tag(Version=\"v1\")\n"
		    "export class Widget {\n"
		    "public:\n"
		    "    int base = 10;\n"
		    "    int HotMethod(int x = 9) { return base + x; }\n"
		    "    double ColdMethod(int a, string label) { return cast<double>(a + len(label)); }\n"
		    "};\n");
		const auto R3 = VeroScriptCompile::CompileFile(EntryPath, Opts);
		if (!Expect(R3.bSuccess && R3.Module && RunExit(*R3.Module, Code) && Code == 29 &&
		        R3.ReuseStatistics.FallbackQuery >= 1,
		        "CORE-10 referenced default argument change invalidates UseHot and returns 29"))
			return false;

		// 3. Layout-affecting field addition on Widget MUST invalidate layout-dependent functions!
		WriteFile("widget.vs",
		    "@Tag(Version=\"v1\")\n"
		    "export class Widget {\n"
		    "public:\n"
		    "    int pad = 1;\n"
		    "    int base = 10;\n"
		    "    int HotMethod(int x = 9) { return base + x; }\n"
		    "    double ColdMethod(int a, string label) { return cast<double>(a + len(label)); }\n"
		    "};\n");
		const auto R4 = VeroScriptCompile::CompileFile(EntryPath, Opts);
		if (!Expect(R4.bSuccess && R4.Module && RunExit(*R4.Module, Code) && Code == 29 &&
		        R4.ReuseStatistics.FallbackTypeOrLayout >= 1,
		        "CORE-10 layout-affecting field edit triggers FallbackTypeOrLayout"))
			return false;

		// 4. Annotation metadata edit on Widget MUST invalidate functions referencing Widget!
		WriteFile("widget.vs",
		    "@Tag(Version=\"v2\")\n"
		    "export class Widget {\n"
		    "public:\n"
		    "    int pad = 1;\n"
		    "    int base = 10;\n"
		    "    int HotMethod(int x = 9) { return base + x; }\n"
		    "    double ColdMethod(int a, string label) { return cast<double>(a + len(label)); }\n"
		    "};\n");
		const auto R5 = VeroScriptCompile::CompileFile(EntryPath, Opts);
		if (!Expect(R5.bSuccess && R5.Module && RunExit(*R5.Module, Code) && Code == 29 &&
		        R5.ReuseStatistics.FallbackQuery >= 1,
		        "CORE-10 annotation metadata edit invalidates functions referencing Widget"))
			return false;

		std::filesystem::remove_all(Dir, Ec);
		return true;
	}

	bool TestCore11DiskPersistentIncrementalCache()
	{
		const auto Dir = std::filesystem::temp_directory_path() / "vs_core11_diskcache_test";
		const auto CacheDir = Dir / "disk_cache";
		std::error_code Ec;
		std::filesystem::remove_all(Dir, Ec);
		std::filesystem::create_directories(Dir, Ec);

		const auto WriteFile = [&](const std::string& Name, const std::string& Text)
		{
			std::ofstream Out(Dir / Name, std::ios::binary | std::ios::trunc);
			Out << Text;
		};
		const auto RunExit = [](const FBytecodeModule& Mod, int& Out) -> bool
		{
			std::ostringstream Stream;
			VeroScriptVm Vm(Stream);
			VeroScript::Test::Configure(Vm);
			if (!Vm.Execute(Mod, ERunMode::Script)) return false;
			Out = Vm.GetProcessExitCode();
			return true;
		};

		WriteFile("mod_a.vs",
		    "export int Alpha(int x) { return x + 10; }\n"
		    "export int AlphaStable(int x) { return x * 3; }\n");
		WriteFile("mod_b.vs",
		    "export int Beta(int x) { return x + 20; }\n");
		WriteFile("entry.vs",
		    "import \"mod_a.vs\";\nimport \"mod_b.vs\";\n"
		    "int main() { return Alpha(1) + AlphaStable(2) + Beta(3); }\n");

		const std::string DirPath = PathUtil::ToUtf8(Dir);
		const std::string EntryPath = PathUtil::ToUtf8(Dir / "entry.vs");
		const std::string CachePath = PathUtil::ToUtf8(CacheDir);

		// 1. Cold compile populates disk cache (no ReuseSession).
		FCompileOptions ColdDiskOpts;
		ColdDiskOpts.ImportPaths = {DirPath};
		ColdDiskOpts.IncrementalCacheDirectory = CachePath;
		const auto R1 = VeroScriptCompile::CompileFile(EntryPath, ColdDiskOpts);
		int Code = 0;
		if (!Expect(R1.bSuccess && R1.Module && RunExit(*R1.Module, Code) && Code == 40 &&
		        R1.ReuseStatistics.DiskCacheWrites >= 3,
		        "CORE-11 initial compile writes per-module .vsic cache files to disk"))
			return false;

		// 2. Simulate process restart (brand-new compile with NO prior ReuseSession) after editing Alpha body.
		WriteFile("mod_a.vs",
		    "export int Alpha(int x) { return x + 15; }\n"
		    "export int AlphaStable(int x) { return x * 3; }\n");
		FCompileOptions RestartOpts;
		RestartOpts.ImportPaths = {DirPath};
		RestartOpts.IncrementalCacheDirectory = CachePath;
		RestartOpts.ReuseSession = std::make_shared<FCompileReuseSession>(16); // brand-new empty session!
		const auto R2 = VeroScriptCompile::CompileFile(EntryPath, RestartOpts);
		if (!Expect(R2.bSuccess && R2.Module && RunExit(*R2.Module, Code) && Code == 45 &&
		        R2.ReuseStatistics.DiskCacheHits >= 3 &&
		        R2.ReuseStatistics.ReusedFunctions >= 3 &&
		        R2.ReuseStatistics.FallbackQuery == 1,
		        "CORE-11 fresh session after restart hits disk cache and replays unchanged functions"))
			return false;

		// Byte-for-byte identical to a clean cold compile with no disk cache.
		FCompileOptions CleanColdOpts;
		CleanColdOpts.ImportPaths = {DirPath};
		const auto R2Clean = VeroScriptCompile::CompileFile(EntryPath, CleanColdOpts);
		std::vector<std::uint8_t> DiskBytes, CleanBytes;
		std::string Err1, Err2;
		if (!Expect(R2Clean.bSuccess && R2Clean.Module &&
		        VeroScriptBytecodeIO::SerializeBytecode(*R2.Module, 1101, DiskBytes, Err1) &&
		        VeroScriptBytecodeIO::SerializeBytecode(*R2Clean.Module, 1101, CleanBytes, Err2) &&
		        DiskBytes == CleanBytes,
		        "CORE-11 disk-replayed bytecode is 100% byte-for-byte identical to clean cold compile"))
			return false;

		// 3. Corrupt cache file -> automatic safe invalidation & fallback rebuild.
		const auto ModBCacheFile = CacheDir / DiskIncrementalCache::MakeModuleCacheFileName(PathUtil::ToUtf8(Dir / "mod_b.vs"));
		{
			std::ofstream Corrupt(ModBCacheFile, std::ios::binary | std::ios::trunc);
			Corrupt << "VSIC\x01\x00\x00\x00corrupted_payload";
		}
		const auto R3 = VeroScriptCompile::CompileFile(EntryPath, ColdDiskOpts);
		if (!Expect(R3.bSuccess && R3.Module && RunExit(*R3.Module, Code) && Code == 45 &&
		        R3.ReuseStatistics.DiskCacheInvalidations >= 1,
		        "CORE-11 corrupt disk cache file safely invalidates and falls back to rebuild"))
			return false;

		// 4. Version mismatch in cache header -> automatic safe invalidation & fallback rebuild.
		{
			std::fstream Patch(ModBCacheFile, std::ios::binary | std::ios::in | std::ios::out);
			if (Patch.is_open())
			{
				Patch.seekp(4);
				const std::uint32_t BadVer = 9999;
				Patch.write(reinterpret_cast<const char*>(&BadVer), sizeof(BadVer));
			}
		}
		const auto R4 = VeroScriptCompile::CompileFile(EntryPath, ColdDiskOpts);
		if (!Expect(R4.bSuccess && R4.Module && RunExit(*R4.Module, Code) && Code == 45 &&
		        R4.ReuseStatistics.DiskCacheInvalidations >= 1,
		        "CORE-11 version mismatch in disk cache safely invalidates and falls back to rebuild"))
			return false;

		// 5. Cacheable=false processor option bypasses disk cache completely.
		FCompileOptions UncacheableOpts = ColdDiskOpts;
		UncacheableOpts.CompileProcessing.bCacheable = false;
		const auto R5 = VeroScriptCompile::CompileFile(EntryPath, UncacheableOpts);
		if (!Expect(R5.bSuccess && R5.Module &&
		        R5.ReuseStatistics.DiskCacheHits == 0 && R5.ReuseStatistics.DiskCacheWrites == 0,
		        "CORE-11 Cacheable=false bypasses disk cache safely"))
			return false;

		// 6. Read-only / unwritable cache directory (blocked by a regular file) silently falls back to in-memory compile!
		WriteFile("blocker_file", "not a directory");
		FCompileOptions UnwritableOpts;
		UnwritableOpts.ImportPaths = {DirPath};
		UnwritableOpts.IncrementalCacheDirectory = PathUtil::ToUtf8(Dir / "blocker_file" / "subcache");
		const auto R6 = VeroScriptCompile::CompileFile(EntryPath, UnwritableOpts);
		if (!Expect(R6.bSuccess && R6.Module && RunExit(*R6.Module, Code) && Code == 45 &&
		        R6.ReuseStatistics.DiskCacheWrites == 0,
		        "CORE-11 unwritable/read-only cache path silently falls back without failing compilation"))
			return false;

		std::filesystem::remove_all(Dir, Ec);
		return true;
	}

	bool TestCore12LazyDeclarationInspection()
	{
		const auto Dir = std::filesystem::temp_directory_path() / "vs_core12_lazy_test";
		std::error_code Ec;
		std::filesystem::remove_all(Dir, Ec);
		std::filesystem::create_directories(Dir, Ec);

		const auto WriteFile = [&](const std::string& Name, const std::string& Text)
		{
			std::ofstream Out(Dir / Name, std::ios::binary | std::ios::trunc);
			Out << Text;
		};

		WriteFile("lib.vs",
		    "export constexpr int ConstVal() { return 42; }\n"
		    "export int HeavyBody(int x) {\n"
		    "    int uninitialized;\n"
		    "    return uninitialized + x;\n"
		    "}\n"
		    "export int AnotherBody(int x) { return x * 2; }\n");
		WriteFile("entry.vs",
		    "import \"lib.vs\";\n"
		    "int main() { return ConstVal() + AnotherBody(3); }\n");

		const std::string DirPath = PathUtil::ToUtf8(Dir);
		const std::string EntryPath = PathUtil::ToUtf8(Dir / "entry.vs");

		FCompileOptions Opts;
		Opts.ImportPaths = {DirPath};

		// 1. Declarations mode skips ordinary function bodies while keeping constexpr & declaration views.
		const auto DeclRes = VeroScriptCompile::InspectFile(EntryPath, Opts, EDeclarationInspectionMode::Declarations);
		if (!Expect(DeclRes.bSuccess && DeclRes.PreparedProgram &&
		        DeclRes.ReuseStatistics.SkippedLazyFunctionBodies >= 3,
		        "CORE-12 Declarations mode lazily skips ordinary function bodies while succeeding"))
			return false;

		// 2. FullCompile mode NEVER skips function bodies and MUST report definite-assignment error in HeavyBody!
		const auto FullRes = VeroScriptCompile::InspectFile(EntryPath, Opts, EDeclarationInspectionMode::FullCompile);
		if (!Expect(!FullRes.bSuccess && FullRes.ReuseStatistics.SkippedLazyFunctionBodies == 0 &&
		        !FullRes.Diagnostics.empty(),
		        "CORE-12 FullCompile mode never skips static/definite-assignment diagnostics"))
			return false;

		std::filesystem::remove_all(Dir, Ec);
		return true;
	}

	bool TestInc01SymbolProofAndTransitiveDependencies()
	{
		const auto RunPair = [](const std::string& A, const std::string& B, int ExpectedA, int ExpectedB,
		                         bool bExpectEditFail, const char* Label) -> bool
		{
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.ReuseSession = std::make_shared<FCompileReuseSession>();
			const std::string File = "inc01.vs";
			const auto Seed = VeroScriptCompile::CompileSource(A, File, Opt);
			if (!Expect(Seed.bSuccess && Seed.Module != nullptr, Label)) return false;
			{
				std::ostringstream Out;
				VeroScriptVm Vm(Out);
				VeroScript::Test::Configure(Vm);
				if (!Expect(Vm.Execute(*Seed.Module, ERunMode::Script) && Vm.GetProcessExitCode() == ExpectedA, Label))
					return false;
			}
			const auto Warm = VeroScriptCompile::CompileSource(B, File, Opt);
			FCompileOptions ColdOpt = VeroScript::Test::MakeCompileOptions();
			const auto Cold = VeroScriptCompile::CompileSource(B, File, ColdOpt);
			if (bExpectEditFail)
			{
				return Expect(!Warm.bSuccess && !Cold.bSuccess, Label);
			}
			if (!Expect(Warm.bSuccess && Cold.bSuccess && Warm.Module && Cold.Module, Label)) return false;
			std::vector<std::uint8_t> WarmBytes, ColdBytes;
			std::string Err;
			if (!Expect(VeroScriptBytecodeIO::SerializeBytecode(*Warm.Module, 0, WarmBytes, Err) &&
			        VeroScriptBytecodeIO::SerializeBytecode(*Cold.Module, 0, ColdBytes, Err) &&
			        WarmBytes == ColdBytes, Label))
				return false;
			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			VeroScript::Test::Configure(Vm);
			return Expect(Vm.Execute(*Warm.Module, ERunMode::Script) && Vm.GetProcessExitCode() == ExpectedB, Label);
		};

		if (!RunPair(
		        "namespace A{int Call(){return 1;}} namespace B{int Call(){return 2;}}\nusing namespace A;\nint Read(){return Call();} int main(){return Read();}",
		        "namespace A{int Call(){return 1;}} namespace B{int Call(){return 2;}}\nusing namespace B;\nint Read(){return Call();} int main(){return Read();}",
		        1, 2, false, "INC-01 using namespace switch"))
			return false;
		if (!RunPair(
		        "struct N{int operator+(float x){return 3;}};\nint Read(N a){return a+1;} int main(){return Read(N());}",
		        "struct N{int operator+(float x){return 3;} int operator+(int x){return 7;}};\nint Read(N a){return a+1;} int main(){return Read(N());}",
		        3, 7, false, "INC-01 better operator overload"))
			return false;
		if (!RunPair(
		        "constexpr int B(){return 1;} constexpr int A(){return B();}\nint Read(){constexpr int v=A();return v;} int main(){return Read();}",
		        "constexpr int B(){return 2;} constexpr int A(){return B();}\nint Read(){constexpr int v=A();return v;} int main(){return Read();}",
		        1, 2, false, "INC-01 transitive constexpr callee"))
			return false;
		if (!RunPair(
		        "int F(      int a) {a=4;return a;}\nint main(){return F(2);}",
		        "int F(const int a) {a=4;return a;}\nint main(){return F(2);}",
		        4, 0, true, "INC-01 const parameter invalidation"))
			return false;
		if (!RunPair(
		        "class A{public:int Get(){return 3;}};class B{public:int Get(){return 7;}};class C:public A{};\nint Call(C x){return x.Get();} int main(){return Call(C());}",
		        "class A{public:int Get(){return 3;}};class B{public:int Get(){return 7;}};class C:public B{};\nint Call(C x){return x.Get();} int main(){return Call(C());}",
		        3, 7, false, "INC-01 base swap"))
			return false;
		if (!RunPair(
		        "class Item{public:int Value=1;};\nint Read(Item x){return x.Value;} int main(){return Read(Item());}",
		        "class Item{private:int Value=1;};\nint Read(Item x){return x.Value;} int main(){return Read(Item());}",
		        1, 0, true, "INC-01 field visibility change"))
			return false;
		return true;
	}

	bool TestInc02DiskCacheLocalStaticConstexprAndV1Invalidation()
	{
		const auto Dir = std::filesystem::temp_directory_path() /
		    ("vero-inc02-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		const auto CacheDir = Dir / "cache";
		std::error_code Ec;
		std::filesystem::create_directories(CacheDir, Ec);
		const auto ScriptPath = Dir / "static.vs";
		{
			std::ofstream Out(ScriptPath, std::ios::binary);
			Out << "int Read(){static constexpr int x=2;return x;}\nint main(){return Read()+1;}\n";
		}
		const std::string ScriptUtf8 = PathUtil::ToUtf8(ScriptPath);
		const std::string CacheUtf8 = PathUtil::ToUtf8(CacheDir);

		// 1. Write to disk cache.
		FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
		Opt.IncrementalCacheDirectory = CacheUtf8;
		const auto First = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
		if (!Expect(First.bSuccess && First.Module && First.ReuseStatistics.DiskCacheWrites > 0,
		        "INC-02 first compile writes local static constexpr to disk cache"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}
		// 2. Fresh compile without shared ReuseSession hits disk cache, serializes cleanly, and executes VM:3.
		const auto Second = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
		FCompileOptions ColdOpt = VeroScript::Test::MakeCompileOptions();
		const auto Cold = VeroScriptCompile::CompileFile(ScriptUtf8, ColdOpt);
		std::vector<std::uint8_t> WarmBytes, ColdBytes;
		std::string Err;
		if (!Expect(Second.bSuccess && Second.Module && Cold.bSuccess && Cold.Module &&
		        Second.ReuseStatistics.DiskCacheHits > 0 && Second.ReuseStatistics.ReusedFunctions >= 2 &&
		        VeroScriptBytecodeIO::SerializeBytecode(*Second.Module, 0, WarmBytes, Err) &&
		        VeroScriptBytecodeIO::SerializeBytecode(*Cold.Module, 0, ColdBytes, Err) &&
		        WarmBytes == ColdBytes,
		        "INC-02 disk cache hit restores ConstantValue and serializes identically to cold"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}
		{
			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			VeroScript::Test::Configure(Vm);
			if (!Expect(Vm.Execute(*Second.Module, ERunMode::Script) && Vm.GetProcessExitCode() == 3,
			        "INC-02 replayed local static constexpr executes to 3"))
			{
				std::filesystem::remove_all(Dir, Ec);
				return false;
			}
		}
		// 3. Verify written shard header is VSIC v3, then verify legacy v1 and v2 shards are auto-invalidated and rewritten cleanly as v3.
		const auto ShardPath = CacheDir / DiskIncrementalCache::MakeModuleCacheFileName(ScriptUtf8);
		const auto ReadShardVersion = [&](const std::filesystem::path& P, std::uint32_t& OutVer) -> bool
		{
			std::ifstream In(P, std::ios::binary);
			if (!In.is_open()) return false;
			char Header[8]{};
			if (!In.read(Header, 8)) return false;
			if (std::memcmp(Header, DiskIncrementalCache::Magic, 4) != 0) return false;
			OutVer = static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[4])) |
			    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[5])) << 8u) |
			    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[6])) << 16u) |
			    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[7])) << 24u);
			return true;
		};
		std::uint32_t InitialVer = 0;
		if (!Expect(ReadShardVersion(ShardPath, InitialVer) && InitialVer == DiskIncrementalCache::FormatVersion && InitialVer == 3u,
		        "INC-02 written shard has VSIC magic and FormatVersion 3"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}
		{
			std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
			const std::uint8_t V1Header[16] = {'V', 'S', 'I', 'C', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
			Out.write(reinterpret_cast<const char*>(V1Header), sizeof(V1Header));
		}
		const auto AfterV1 = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
		std::uint32_t AfterV1Ver = 0;
		if (!Expect(AfterV1.bSuccess && AfterV1.ReuseStatistics.DiskCacheInvalidations > 0 &&
		        AfterV1.ReuseStatistics.DiskCacheWrites > 0 &&
		        ReadShardVersion(ShardPath, AfterV1Ver) && AfterV1Ver == 3u,
		        "INC-02 legacy v1 shard auto-invalidates and rewrites as v3"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}
		// 4. Legacy FormatVersion 2 shard is auto-invalidated, rewritten cleanly as v3, and hits on reopen.
		{
			std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
			const std::uint8_t V2Header[16] = {'V', 'S', 'I', 'C', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
			Out.write(reinterpret_cast<const char*>(V2Header), sizeof(V2Header));
		}
		const auto AfterV2 = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
		std::uint32_t AfterV2Ver = 0;
		const auto ReopenV3 = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
		if (!Expect(AfterV2.bSuccess && AfterV2.ReuseStatistics.DiskCacheInvalidations > 0 &&
		        AfterV2.ReuseStatistics.DiskCacheWrites > 0 &&
		        ReadShardVersion(ShardPath, AfterV2Ver) && AfterV2Ver == 3u &&
		        ReopenV3.bSuccess && ReopenV3.ReuseStatistics.DiskCacheHits > 0 &&
		        ReopenV3.ReuseStatistics.ReusedFunctions >= 2,
		        "INC-02 legacy v2 shard auto-invalidates, rewrites as v3, and hits cleanly on reopen"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}
		std::filesystem::remove_all(Dir, Ec);
		return true;
	}

	bool TestInc03OwnedFileLabelAndShiftedFragmentReuse()
	{
		// 1. Owned FileLabel lifetime check: destroy temporary label/source/result before second compile.
		auto Session = std::make_shared<FCompileReuseSession>();
		{
			auto TempLabel = std::make_unique<std::string>("ephemeral-label-inc03.vs");
			auto TempSrc = std::make_unique<std::string>(
			    "int Helper(int x) { auto f = [x](int y) -> int => x + y; return f(2); }\n"
			    "int main() { return Helper(3); }\n");
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.ReuseSession = Session;
			const auto Seed = VeroScriptCompile::CompileSource(*TempSrc, *TempLabel, Opt);
			if (!Expect(Seed.bSuccess, "INC-03 lifecycle seed compile succeeds")) return false;
			TempLabel->assign(64, 'X');
			TempSrc->assign(64, 'Y');
		}
		{
			const std::string ShiftedSrc =
			    "\n"
			    "int Helper(int x) { auto f = [x](int y) -> int => x + y; return f(2); }\n"
			    "int main() { return Helper(3); }\n";
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.ReuseSession = Session;
			const auto Warm = VeroScriptCompile::CompileSource(ShiftedSrc, "ephemeral-label-inc03.vs", Opt);
			Opt.ReuseSession.reset();
			const auto Cold = VeroScriptCompile::CompileSource(ShiftedSrc, "ephemeral-label-inc03.vs", Opt);
			std::vector<std::uint8_t> A, B;
			std::string Err;
			if (!Expect(Warm.bSuccess && Cold.bSuccess &&
			        Warm.ReuseStatistics.EmittedFunctions == 0 &&
			        VeroScriptBytecodeIO::SerializeBytecode(*Warm.Module, 0, A, Err) &&
			        VeroScriptBytecodeIO::SerializeBytecode(*Cold.Module, 0, B, Err) && A == B,
			        "INC-03 shifted function with closure reuses cleanly with owned FileLabel and cold-equal bytes"))
				return false;
		}
		// 2. Multiline function shifted horizontally on line 1 must only shift column on OriginLine, never lines 2+.
		{
			const std::string Base =
			    "int F(int x) {\n"
			    "    int y = x + 1;\n"
			    "    return y;\n"
			    "}\n"
			    "int main() { return F(4); }\n";
			const std::string ShiftedCol = "    " + Base;
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.ReuseSession = std::make_shared<FCompileReuseSession>();
			const auto Seed = VeroScriptCompile::CompileSource(Base, "col-shift.vs", Opt);
			const auto Warm = VeroScriptCompile::CompileSource(ShiftedCol, "col-shift.vs", Opt);
			Opt.ReuseSession.reset();
			const auto Cold = VeroScriptCompile::CompileSource(ShiftedCol, "col-shift.vs", Opt);
			std::vector<std::uint8_t> A, B;
			std::string Err;
			if (!Expect(Seed.bSuccess && Warm.bSuccess && Cold.bSuccess &&
			        VeroScriptBytecodeIO::SerializeBytecode(*Warm.Module, 0, A, Err) &&
			        VeroScriptBytecodeIO::SerializeBytecode(*Cold.Module, 0, B, Err) && A == B,
			        "INC-03 horizontal shift on line 1 preserves exact debug columns on lines 2+"))
				return false;
		}
		return true;
	}

	bool TestInc04DeferredShadowingAndScopedTypeUsesCaching()
	{
		class FEmptyTypesProc final : public ICompileProcessor
		{
			void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override {}
		};
		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "tests.inc04-scope";
		Desc.Version = "1";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module});
		Desc.Factory = [] { return std::make_unique<FEmptyTypesProc>(); };
		std::string Err;
		if (!Expect(Registry->Register(std::move(Desc), Err), "INC-04 register processor")) return false;
		Registry->Freeze();

		// 1. reverse-shadow must not reuse shadowed parameter AST.
		{
			const std::string Ns = "namespace Lab { struct Token { int Count; }; }\n";
			const std::string A = Ns + "struct Source { int Token() { return 1; } };\nint Probe(Source Lab) { auto item = Lab.Token(); return 7; }\nint main() { return 1; }\n";
			const std::string B = Ns + "struct Source { int Token() { return 2; } };\nint Probe(Source arg) { auto item = Lab.Token(); return 7; }\nint main() { return 2; }\n";
			const std::string C = Ns + "struct Source { int Token() { return 2; } };\nint Probe(Source arg) { auto item = Lab::Token(); return 7; }\nint main() { return 2; }\n";
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.CompileProcessing.Registry = Registry;
			Opt.ReuseSession = std::make_shared<FCompileReuseSession>();
			const auto Seed = VeroScriptCompile::CompileSource(A, "inc04.vs", Opt);
			const auto WarmDot = VeroScriptCompile::CompileSource(B, "inc04.vs", Opt);
			const auto WarmScope = VeroScriptCompile::CompileSource(C, "inc04.vs", Opt);
			Opt.ReuseSession.reset();
			const auto ColdDot = VeroScriptCompile::CompileSource(B, "inc04.vs", Opt);
			const auto ColdScope = VeroScriptCompile::CompileSource(C, "inc04.vs", Opt);
			std::vector<std::uint8_t> WB, CB;
			if (!Expect(Seed.bSuccess && !WarmDot.bSuccess && !ColdDot.bSuccess &&
			        WarmScope.bSuccess && ColdScope.bSuccess &&
			        VeroScriptBytecodeIO::SerializeBytecode(*WarmScope.Module, 0, WB, Err) &&
			        VeroScriptBytecodeIO::SerializeBytecode(*ColdScope.Module, 0, CB, Err) && WB == CB,
			        "INC-04 reverse-shadow matches cold compile"))
				return false;
		}
		// 2. ScopedTypeUses caching: editing main reuses Read fragment.
		{
			const std::string Src =
			    "namespace Lab { struct Token { int Count; }; }\n"
			    "int Read(int arg) { auto item = Lab::Token(); item.Count = 7; return item.Count; }\n"
			    "int main() { return Read(1); }\n";
			std::string Edited = Src;
			Edited[Edited.rfind('1')] = '2';
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.CompileProcessing.Registry = Registry;
			Opt.ReuseSession = std::make_shared<FCompileReuseSession>();
			const auto Seed = VeroScriptCompile::CompileSource(Src, "inc04-caller.vs", Opt);
			const auto Warm = VeroScriptCompile::CompileSource(Edited, "inc04-caller.vs", Opt);
			if (!Expect(Seed.bSuccess && Warm.bSuccess &&
			        Warm.ReuseStatistics.ReusedDeferredFragments >= 1 &&
			        Warm.ReuseStatistics.ParsedDeferredFragments == 1,
			        "INC-04 caller:: reuses Read deferred fragment with ScopedTypeUses"))
				return false;
		}
		return true;
	}

	bool TestInc05NativeSignatureValidationAndFineGrainedHostInvalidation()
	{
		std::vector<FNativeFunction> Base(1);
		Base[0].Name = "HostRead";
		Base[0].ReturnType = ENativeType::Int;
		Base[0].Origin.ProviderId = "tests.inc05-a";
		Base[0].Callback = [](const FNativeCallContext&, FValue& Out, std::string&)
		{
			Out = std::int32_t{7};
			return true;
		};
		auto Extended = Base;
		Extended.push_back(Base[0]);
		Extended.back().Name = "UnusedHostFn";

		// 1. Native call reuse with FallbackPool == 0.
		{
			const std::string Input = "int Read(){return HostRead();} int main(){return Read()+1;}";
			const std::string Edited = "int Read(){return HostRead();} int main(){return Read()+2;}";
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.Natives = &Base;
			Opt.ReuseSession = std::make_shared<FCompileReuseSession>();
			const auto Seed = VeroScriptCompile::CompileSource(Input, "inc05-nat.vs", Opt);
			const auto Warm = VeroScriptCompile::CompileSource(Edited, "inc05-nat.vs", Opt);
			if (!Expect(Seed.bSuccess && Warm.bSuccess &&
			        Warm.ReuseStatistics.EmittedFunctions == 1 &&
			        Warm.ReuseStatistics.FallbackPool == 0,
			        "INC-05 native call reuses Read with FallbackPool == 0"))
				return false;
		}
		// 2. Adding/removing unrelated native emits 0 unchanged script functions.
		{
			const std::string Src = "int F0(int x){return x+1;} int main(){return F0(1);}";
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.Natives = &Base;
			Opt.ReuseSession = std::make_shared<FCompileReuseSession>();
			const auto Seed = VeroScriptCompile::CompileSource(Src, "inc05-unused.vs", Opt);
			Opt.Natives = &Extended;
			const auto Added = VeroScriptCompile::CompileSource(Src, "inc05-unused.vs", Opt);
			Opt.Natives = &Base;
			const auto Removed = VeroScriptCompile::CompileSource(Src, "inc05-unused.vs", Opt);
			if (!Expect(Seed.bSuccess && Added.bSuccess && Removed.bSuccess &&
			        Added.ReuseStatistics.EmittedFunctions == 0 &&
			        Removed.ReuseStatistics.EmittedFunctions == 0,
			        "INC-05 unrelated native add/remove emits 0 unchanged script functions"))
				return false;
		}
		return true;
	}
}

int main()
{
	bool Success = TestDiagnosticsAfterFailure();
	Success = TestDeclarationInspection() && Success;
	Success = TestReceiverInitializerAndWideEnum() && Success;
	Success = TestCoroutineBytecode() && Success;
	Success = TestDeterministicReuse() && Success;
	Success = TestRetainedClosureMigration() && Success;
	Success = TestCompilationStateIsolation() && Success;
	Success = TestHardFailureStartsFreshCompilation() && Success;
	Success = TestTypeResolutionDepth() && Success;
	Success = TestDoWhileFailureIsolation() && Success;
	Success = TestPersistentWeakAcrossVmInstances() && Success;
	Success = TestWideForeach() && Success;
	Success = TestParserLookupSnapshotInvalidation() && Success;
	Success = TestImportVisibilityReuse() && Success;
	Success = TestRuntimeTypeScopeReuse() && Success;
	Success = TestCompileReuseSession() && Success;
	Success = TestCore03GenerationPhaseInputProofAndCore04LockFreeCancel() && Success;
	Success = TestCore05StageSnapshotsAndHostAliasProofs() && Success;
	Success = TestCore06IncrementalMetadataAndPrimitives() && Success;
	Success = TestCore07ModuleBoundaryRelocationAndRollback() && Success;
	Success = TestCore08FineGrainedInvalidationPoolsAndSideEffects() && Success;
	Success = TestCore09ParallelCompileAndArenaDeterminism() && Success;
	Success = TestCore10FineGrainedCrossModuleDependencyGraph() && Success;
	Success = TestCore11DiskPersistentIncrementalCache() && Success;
	Success = TestCore12LazyDeclarationInspection() && Success;
	Success = TestInc01SymbolProofAndTransitiveDependencies() && Success;
	Success = TestInc02DiskCacheLocalStaticConstexprAndV1Invalidation() && Success;
	Success = TestInc03OwnedFileLabelAndShiftedFragmentReuse() && Success;
	Success = TestInc04DeferredShadowingAndScopedTypeUsesCaching() && Success;
	Success = TestInc05NativeSignatureValidationAndFineGrainedHostInvalidation() && Success;
	if (!Success)
	{
		return EXIT_FAILURE;
	}
	std::cout << "VeroScriptCompilerReuseTests passed\n";
	return EXIT_SUCCESS;
}
