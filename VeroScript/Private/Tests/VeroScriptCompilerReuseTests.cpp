// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptAst.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptLexer.h"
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
		    "void Set(ref Item item){item.value=42;}"
		    "int Item::Read(){ Set(ref this); int k=1; int data[2]={k, this.value}; return data[0]+data[1]; }"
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
		    "int main(){Alpha.S s=Alpha.S();return s.value;}",
		    "struct Box<T>{T value;}; int main(){Box<int> b=Box<int>();b.value=42;return b.value;}",
		    "int answer=42; int main(){return answer;}",
		    "int broken=missing_global; int main(){return broken;}",
		    "int answer=7; int main(){return answer;}",
		    "class Counter{public: static int initial=5; int value=1;"
		    "int get(){return value+Counter.initial;}} int main(){Counter c=Counter();return c.get();}",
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
		    "int main(){Box<int> box=Box<int>();box.value=40;return make(Box<int>.seed)(box.value);}",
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
	if (!Success)
	{
		return EXIT_FAILURE;
	}
	std::cout << "VeroScriptCompilerReuseTests passed\n";
	return EXIT_SUCCESS;
}
