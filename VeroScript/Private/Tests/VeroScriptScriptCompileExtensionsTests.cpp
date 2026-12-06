// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptTestTemporaryDirectory.h"
#include "../ConstantEvaluation/VeroScriptConstantRequest.h"
#include "VeroScriptCompile.h"
#include "VeroScriptPackage.h"
#include "VeroScriptVm.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptArtifact.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPath.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#endif

using namespace VeroScript;
namespace
{
	const char* Builder = R"vs(
import "compiler.vs";
using callback=fn(std::compiler::context,std::compiler::output)->void;
callback make_builder(){return [](std::compiler::context ctx,std::compiler::output out)->void{
 if(ctx.phase()==std::compiler::phase::types)
  out.add_declaration(ctx.top_scope(),"class CardBuilder { public: Card value=Card(); CardBuilder Text(string s){value.text=s;return this;} Card Build(){return value;} };");
 else out.add_declaration(ctx.member_scope(),"public: static CardBuilder Create(){return CardBuilder();}");
};}
export void register_extension(std::compiler::registration reg){
 std::compiler::annotation_definition a = std::compiler::annotation_definition(); a.name="@Builder"; a.documentation="builder documentation"; a.targets=array<std::compiler::target>{std::compiler::target::class_type}; reg.register_annotation(a);
 std::compiler::subscription s = std::compiler::subscription(); s.event=std::compiler::event::annotation; s.annotation_name="@Builder"; s.targets=array<std::compiler::target>{std::compiler::target::class_type};
 std::compiler::processor_definition d = std::compiler::processor_definition(); d.id="test.builder";d.version="0.1.1";d.phases=array<std::compiler::phase>{std::compiler::phase::types,std::compiler::phase::members};d.operations=array<std::compiler::operation>{std::compiler::operation::add_declaration};d.subscriptions=array<std::compiler::subscription>{s};reg.register_processor(d,make_builder);
}
)vs";
	bool Check(bool V, const char* Label)
	{
		if (!V)
		{
			std::cerr << "FAIL: " << Label << '\n';
		}

		return V;
	}
	std::string Handler(
		std::string Body, std::string Phases, std::string Operations, std::string Globals = {})
	{
		return "import \"compiler.vs\";import \"string.vs\"; using "
			   "callback=fn(std::compiler::context,std::compiler::output)->void;" +
			Globals +
			"callback create(){return [](std::compiler::context ctx,std::compiler::output out)->void{" +
			Body +
			"};}"
			"export void register_extension(std::compiler::registration reg){std::compiler::subscription "
			"s=std::compiler::subscription();s.event=std::compiler::event::module;"
			"std::compiler::processor_definition "
			"d=std::compiler::processor_definition();d.id=\"test.handler\";d.version=\"0.1.1\";d.phases=array<std::"
			"compiler::phase>{" +
			Phases + "};d.operations=array<std::compiler::operation>{" + Operations +
			"};d.subscriptions=array<std::compiler::subscription>{s};reg.register_processor(d,create);}";
	}
	FCompileOptions SemanticCompileOptions()
	{
		// Semantic cases need room for cold compiler-service loading under emulation.
		FCompileOptions Options = VeroScript::Test::MakeCompileOptions();
		Options.ScriptCompileExtensions.TimeoutMilliseconds = 20000;
		return Options;
	}
	std::string OverlayPath(const char* File)
	{
		// These overlays need an absolute platform path, but no physical directory.
		static const auto Root = std::filesystem::temp_directory_path() / "VeroScriptTests";
		return PathUtil::ToUtf8(Root / File);
	}
	bool CreateDirectoryAlias(const std::filesystem::path& Alias, const std::filesystem::path& Target)
	{
		std::error_code Error;
		#if defined(_WIN32)
		// A junction works on Windows without the symbolic-link privilege.
		const auto NativeTarget = Target.wstring();
		const auto Substitute = L"\\??\\" + (NativeTarget.rfind(L"\\\\?\\", 0) == 0 ?
		    NativeTarget.substr(4) : NativeTarget);
		struct FMountPoint
		{
			DWORD Tag = IO_REPARSE_TAG_MOUNT_POINT;
			WORD Length = 0, Reserved = 0;
			WORD TargetOffset = 0, TargetLength = 0, PrintOffset = 0, PrintLength = 0;
			wchar_t Names[1024]{};
		} Data;
		if (Substitute.size() + 2 > sizeof(Data.Names) / sizeof(wchar_t) ||
		    !std::filesystem::create_directory(Alias, Error))
		{
			return false;
		}
		std::copy(Substitute.begin(), Substitute.end(), Data.Names);
		Data.TargetLength = static_cast<WORD>(Substitute.size() * sizeof(wchar_t));
		Data.PrintOffset = static_cast<WORD>(Data.TargetLength + sizeof(wchar_t));
		Data.Length = static_cast<WORD>(4 * sizeof(WORD) + Data.PrintOffset + sizeof(wchar_t));
		const auto Directory = CreateFileW(Alias.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
		    FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
		if (Directory == INVALID_HANDLE_VALUE) return false;
		DWORD Written = 0;
		const auto Created = DeviceIoControl(Directory, FSCTL_SET_REPARSE_POINT, &Data,
		    static_cast<DWORD>(sizeof(DWORD) + 2 * sizeof(WORD) + Data.Length), nullptr, 0, &Written, nullptr);
		CloseHandle(Directory);
		return Created != FALSE;
		#else
		std::filesystem::create_directory_symlink(Target, Alias, Error);
		return !Error;
		#endif
	}
	FCompileResult CompileHandler(
		std::string Extension, std::string Source = "int main(){return 0;}", FCompileOptions O = SemanticCompileOptions())
	{
		static const auto MainPath = OverlayPath("main.vs");
		O.SourceOverlays.push_back({OverlayPath("handler.vs"), std::move(Extension)});
		O.ScriptCompileExtensions.Roots.push_back({OverlayPath("handler.vs"), {}});
		return VeroScriptCompile::CompileSource(Source, MainPath, O);
	}

	bool BootstrapBudgetAndDependencies()
	{
		const Tests::FScopedTemporaryDirectory Directory("compiler-bootstrap-");
		if (!Check(bool(Directory), "create bootstrap dependency fixture")) return false;
		const auto Root = Directory.Get();
		const auto Fallback = Root / "fallback";
		std::filesystem::create_directory(Fallback);
		const auto WriteHelper = [](const std::filesystem::path& Path, const int Value)
		{
			std::ofstream File(Path, std::ios::binary);
			File << "export string compilerInput(){return \"" << Value << "\";}";
			return bool(File);
		};
		if (!Check(WriteHelper(Fallback / "input.vs", 40), "write fallback compiler input")) return false;

		const auto HandlerPath = PathUtil::ToUtf8(Root / "handler.vs");
		const auto MainPath = PathUtil::ToUtf8(Root / "main.vs");
		const auto SearchPath = PathUtil::ToUtf8(Fallback);
		auto Extension = Handler(
			"if(std::strings::ends_with(ctx.module_id(),\"/business.vs\"))return;"
			"assert(++calls==1);"
			"out.add_declaration(ctx.top_scope(),\"int generated(){return \" + compilerInput() + "
			"\" + \" + ctx.configuration(\"shift\").value() + \";}\");",
			"std::compiler::phase::members", "std::compiler::operation::add_declaration",
			"import \"input.vs\";int calls=0;constexpr int compilerBias(int n){return n+2;}"
			"struct CompilerConstants{static constexpr int bias=compilerBias(-2);};");
		const auto RegisterBody = Extension.find("{std::compiler::subscription");
		if (!Check(RegisterBody != std::string::npos, "locate registration body")) return false;
		Extension.insert(RegisterBody + 1, "assert(CompilerConstants::bias==0);");
		auto Options = SemanticCompileOptions();
		Options.ImportPaths.push_back(SearchPath);
		Options.SourceOverlays = {{HandlerPath, std::move(Extension)}};
		Options.ScriptCompileExtensions.Roots = {{HandlerPath, {}}};
		Options.ScriptCompileExtensions.Configuration["shift"] = "1";

		struct FProbe
		{
			FCompileResult Result;
			std::uint64_t Work = 0;
			std::size_t ReusedModules = 0;
			bool bCompiled = false;
		};
		const auto Compile = [&](const FConstantEvaluationLimits& Limits, const std::uint64_t InitialWork = 0,
			const std::string_view Source = "int main(){return generated();}")
		{
			FProbe Probe;
			const FConstantEvaluationRequestScope Budget(Limits);
			const auto Request = CurrentConstantEvaluationRequest();
			Request->Work = InitialWork;
			const FAnalysisControlScope Stages({}, [&](const std::string_view Stage, double)
			{
				Probe.bCompiled |= Stage == "extension.compile";
				Probe.ReusedModules += Stage == "module.parse.reused";
			});
			Probe.Result = VeroScriptCompile::CompileSource(Source, MainPath, Options);
			Probe.Work = Request->Work;
			return Probe;
		};
		const auto Execute = [&](const FProbe& Probe, const int Expected)
		{
			if (!Check(Probe.Result.bSuccess, Probe.Result.Error.Message.c_str())) return false;
			std::ostringstream Output;
			VeroScriptVm Vm(Output);
			VeroScript::Test::Configure(Vm);
			return Check(Vm.Execute(*Probe.Result.Module, ERunMode::Script) && Vm.GetProcessExitCode() == Expected,
				"bootstrapped processor emitted the expected result");
		};

		const FConstantEvaluationLimits Limits;
		const auto Cold = Compile(Limits);
		const auto Warm = Compile(Limits);
		if (!Execute(Cold, 41) || !Execute(Warm, 41) ||
			!Check(Cold.bCompiled && !Warm.bCompiled && Cold.Work > 1 && Cold.Work == Warm.Work,
				"verified bootstrap reuse charges the same work as a cold compile"))
		{
			return false;
		}

		auto Tight = Limits;
		Tight.MaxWork = Cold.Work - 1;
		const auto Limited = Compile(Tight);
		const auto PartlySpent = Compile(Limits, Limits.MaxWork - Cold.Work + 1);
		if (!Check(!Limited.Result.bSuccess && !PartlySpent.Result.bSuccess,
				"prewarmed bootstrap cannot evade a tighter or partly spent constant budget"))
		{
			return false;
		}
		Tight.MaxWork = Cold.Work;
		const auto Exact = Compile(Tight);
		const auto ExactWarm = Compile(Tight);
		const auto Exhausted = Compile(Tight, 0,
			"constexpr int extra(int n){return n+1;}constexpr int value=extra(3);"
			"int main(){return generated()+value;}");
		if (!Execute(Exact, 41) || !Execute(ExactWarm, 41) ||
			!Check(!ExactWarm.bCompiled && ExactWarm.Work == Tight.MaxWork && !Exhausted.Result.bSuccess,
				"the cached bootstrap spends the remaining work before later constant evaluation"))
		{
			return false;
		}

		Options.ScriptCompileExtensions.Configuration["shift"] = "2";
		if (!Execute(Compile(Limits), 42)) return false;
		if (!Check(WriteHelper(Fallback / "input.vs", 50), "change the compiler input")) return false;
		const auto Changed = Compile(Limits);
		if (!Execute(Changed, 52) || !Check(Changed.bCompiled, "changed input invalidates cached bootstrap"))
		{
			return false;
		}
		if (!Check(WriteHelper(Root / "input.vs", 60), "create a nearer compiler input")) return false;
		std::filesystem::resize_file(Fallback / "input.vs", Options.CompileProcessing.MaxInputBytes + 1);
		const auto Shadowed = Compile(Limits);
		const auto ShadowedWarm = Compile(Limits);
		if (!Execute(Shadowed, 62) || !Execute(ShadowedWarm, 62) ||
			!Check(Shadowed.bCompiled && !ShadowedWarm.bCompiled, "nearer import displaces an oversized cached fallback"))
		{
			return false;
		}

		{
			const std::string First = "import \"business.vs\"; int main(){return generated()+business();}";
			const std::string Edited = "import \"business.vs\"; int main(){return generated()+business()+1;}";
			Options.SourceOverlays.push_back({PathUtil::ToUtf8(Root / "business.vs"),
			    "export int business(){return 100;}"});
			Options.SourceOverlays.push_back({MainPath, First});
			{
				const FModuleAnalysisScope Analysis(std::make_shared<FModuleAnalysisSession>());
				const auto FirstDraft = Compile(Limits, 0, First);
				Options.SourceOverlays.back().Source = Edited;
				const auto SecondDraft = Compile(Limits, 0, Edited);
				if (!Execute(FirstDraft, 162) || !Execute(SecondDraft, 163) ||
				    !Check(FirstDraft.bCompiled && !SecondDraft.bCompiled && SecondDraft.ReusedModules > 0 &&
				            FirstDraft.Work == SecondDraft.Work,
				        "editing an independent entry preserves bootstrap and business parser reuse"))
				{
					return false;
				}
			}

			Options.SourceOverlays.push_back({PathUtil::ToUtf8(Root / "input.vs"),
			    "export string compilerInput(){return \"70\";}"});
			const auto ReadOverlay = Compile(Limits, 0, Edited);
			Options.SourceOverlays.back().Source = "export string compilerInput(){return \"80\";}";
			const auto ChangedOverlay = Compile(Limits, 0, Edited);
			if (!Execute(ReadOverlay, 173) || !Execute(ChangedOverlay, 183) ||
			    !Check(ReadOverlay.bCompiled && ChangedOverlay.bCompiled,
			        "editing a source overlay read during bootstrap invalidates it"))
			{
				return false;
			}
			Options.SourceOverlays.resize(1);
		}

		{
			const auto Dependency = Root / "a-dependency.vs";
			const auto Importer = Root / "z-importer.vs";
			{
				std::ofstream Leaf(Dependency, std::ios::binary);
				std::ofstream Parent(Importer, std::ios::binary);
				Leaf << "export string helperValue(){return \"60\";}";
				Parent << "import \"a-dependency.vs\";export string compilerInput(){return helperValue();}";
				if (!Check(Leaf && Parent, "write transitive bootstrap dependency fixture")) return false;
			}
			auto& ExtensionSource = Options.SourceOverlays.front().Source;
			const auto PreviousSource = ExtensionSource;
			const std::string Import = "import \"input.vs\";";
			ExtensionSource.replace(ExtensionSource.find(Import), Import.size(), "import \"z-importer.vs\";");
			const auto TransitiveCold = Compile(Limits);
			const auto TransitiveWarm = Compile(Limits);
			if (!Execute(TransitiveCold, 62) || !Execute(TransitiveWarm, 62) ||
			    !Check(TransitiveCold.bCompiled && !TransitiveWarm.bCompiled, "warm the transitive bootstrap graph"))
			{
				return false;
			}

			std::filesystem::resize_file(Dependency, Options.CompileProcessing.MaxInputBytes + 1);
			const auto StillRequired = Compile(Limits);
			Options.Defines.push_back("BOOTSTRAP_TRANSITIVE_COLD=1");
			const auto StillRequiredCold = Compile(Limits);
			Options.Defines.pop_back();
			if (!Check(StillRequired.bCompiled && !StillRequired.Result.bSuccess &&
			            !StillRequiredCold.Result.bSuccess &&
			            StillRequired.Result.Error.Message == StillRequiredCold.Result.Error.Message,
			        "a required oversized dependency reports the normal preparation diagnostic"))
			{
				return false;
			}

			if (!Check(WriteHelper(Importer, 80), "remove the import from the current source")) return false;
			const auto Removed = Compile(Limits);
			const auto RemovedWarm = Compile(Limits);
			if (!Execute(Removed, 82) || !Execute(RemovedWarm, 82) ||
			    !Check(Removed.bCompiled && !RemovedWarm.bCompiled && Removed.Work == RemovedWarm.Work,
			        "obsolete oversized dependency does not block preparation"))
			{
				return false;
			}
			ExtensionSource = PreviousSource;
		}

		{
			const auto Original = Root / "original";
			const auto Alternate = Root / "alternate";
			const auto Alias = Root / "alias";
			std::filesystem::create_directory(Original);
			std::filesystem::create_directory(Alternate);
			const auto WriteLeaf = [](const std::filesystem::path& Path)
			{
				std::ofstream File(Path, std::ios::binary);
				File << "// identical compiler helper\n";
				return bool(File);
			};
			if (!Check(WriteLeaf(Original / "leaf.vs") && WriteLeaf(Alternate / "leaf.vs") &&
			        CreateDirectoryAlias(Alias, Alternate), "create compiler import directory alias"))
			{
				return false;
			}
			auto& ExtensionSource = Options.SourceOverlays.front().Source;
			const auto PreviousSource = ExtensionSource;
			ExtensionSource.insert(0, "import \"original/leaf.vs\";import \"alias/leaf.vs\";");
			const auto AliasCold = Compile(Limits);
			const auto AliasWarm = Compile(Limits);
			if (!Execute(AliasCold, 62) || !Execute(AliasWarm, 62) ||
			    !Check(AliasCold.bCompiled && !AliasWarm.bCompiled, "unchanged physical import alias is reused"))
			{
				return false;
			}
			std::error_code RemoveError;
			if (!Check(std::filesystem::remove(Alias, RemoveError) && CreateDirectoryAlias(Alias, Original),
			        "retarget compiler import directory alias"))
			{
				return false;
			}
			const auto Redirected = Compile(Limits);
			Options.Defines.push_back("BOOTSTRAP_ALIAS_COLD=1");
			const auto ColdRedirected = Compile(Limits);
			Options.Defines.pop_back();
			if (!Execute(Redirected, 62) || !Execute(ColdRedirected, 62) ||
			    !Check(Redirected.bCompiled && ColdRedirected.bCompiled && Redirected.Work == ColdRedirected.Work,
			        "retargeted alias with identical bytes uses the current physical module graph"))
			{
				return false;
			}
			ExtensionSource = PreviousSource;
		}

		Options.ScriptCompileExtensions.ExecutionControl = std::make_shared<FExecutionControl>();
		Options.ScriptCompileExtensions.ExecutionControl->RequestCancel();
		if (!Check(!Compile(Limits).Result.bSuccess, "cancellation prevents reuse of a warmed extension"))
		{
			return false;
		}
		Options.ScriptCompileExtensions.ExecutionControl.reset();

		const auto First = PathUtil::ToUtf8(Root / "first.vs");
		const auto Second = PathUtil::ToUtf8(Root / "second.vs");
		const std::string Shared =
			"import \"compiler.vs\";import \"input.vs\";"
			"export void register_extension(std::compiler::registration reg){assert(len(compilerInput())>0);}";
		Options.SourceOverlays = {{First, Shared}, {Second, Shared}};
		Options.ScriptCompileExtensions.Roots = {{First, {}}, {Second, {}}};
		const auto Stable = VeroScriptCompile::CompileSource("int main(){return 0;}", MainPath, Options);
		if (!Check(Stable.bSuccess, Stable.Error.Message.c_str())) return false;

		// Change the execution profile's input to require cold bootstraps without
		// changing either of the selected helper paths.
		Options.Defines.push_back("BOOTSTRAP_TEST_CHANGED=1");
		bool bChanged = false;
		const FAnalysisControlScope Stages({}, [&](const std::string_view Stage, double)
		{
			if (Stage == "extension.compile" && !bChanged)
			{
				bChanged = WriteHelper(Root / "input.vs", 70);
			}
		});
		const auto Conflict = VeroScriptCompile::CompileSource("int main(){return 0;}", MainPath, Options);
		return Check(bChanged && !Conflict.bSuccess &&
				Conflict.Error.Message.find("compilation source changed during preparation") != std::string::npos,
			"shared helper cannot change between bootstraps in one request");
	}

	bool BinaryBootstrapDependencies()
	{
		const Tests::FScopedTemporaryDirectory Directory("compiler-library-");
		if (!Check(bool(Directory), "create binary dependency fixture")) return false;
		const auto Root = Directory.Get();
		const auto Fallback = Root / "fallback";
		std::filesystem::create_directory(Fallback);
		const auto Library = Fallback / "helper.VsLiB";
		const auto Nearer = Root / "helper.VsLiB";
		auto Sidecar = Library;
		Sidecar += ".sig.json";
		const auto Write = [](const std::filesystem::path& Path, const std::string_view Bytes)
		{
			std::ofstream File(Path, std::ios::binary);
			File.write(Bytes.data(), static_cast<std::streamsize>(Bytes.size()));
			File.close();
			return bool(File);
		};
		const auto BytesOf = [](const std::vector<std::uint8_t>& Data)
		{
			return std::string_view(reinterpret_cast<const char*>(Data.data()), Data.size());
		};
		const auto BuildHelper = [](const int Value, std::vector<std::uint8_t>& Bytes)
		{
			auto Helper = VeroScriptCompile::CompileSource(
				"#define_export BOOTSTRAP_ENABLED " + std::string(Value == 7 ? "1\n" : "0\n") +
				    "#define_export GENERATED_METHOD \"int generated(){return " + std::to_string(Value) + ";}\"\n",
				"cached-helper.vs");
			FPackageBuildOptions Package;
			Package.Kind = EPackageKind::Library;
			Package.PackageName = "CachedHelper";
			Package.bStripDebugInfo = true;
			std::string Error;
			return Helper.bSuccess && BuildPackage(*Helper.Module, Package, Bytes, Error);
		};
		std::vector<std::uint8_t> Before, After;
		if (!Check(BuildHelper(7, Before) && BuildHelper(9, After) && Write(Library, BytesOf(Before)),
				"create binary helpers"))
		{
			return false;
		}

		const std::string LibraryImport = "import \"helper.VsLiB\";\n";
		auto Extension = LibraryImport +
			Handler("out.add_declaration(ctx.top_scope(), GENERATED_METHOD);",
				"std::compiler::phase::members", "std::compiler::operation::add_declaration",
				"constexpr int bump(int n){return n+1;}struct Config{static constexpr int value=bump(1);};");
		const auto RegisterBody = Extension.find("{std::compiler::subscription");
		if (!Check(RegisterBody != std::string::npos, "locate binary fixture registration body")) return false;
		Extension.insert(RegisterBody + 1, "assert(Config::value==2);");
		const auto Handler = Root / "handler.vs";
		const auto Main = Root / "main.vs";
		if (!Check(Write(Main, "int main(){return generated();}") && Write(Handler, Extension),
				"write binary fixture sources"))
		{
			return false;
		}

		auto Options = SemanticCompileOptions();
		const auto SearchPath = PathUtil::ToUtf8(Fallback);
		const auto MainPath = PathUtil::ToUtf8(Main);
		const auto SidecarPath = PathUtil::ToUtf8(Sidecar);
		const auto SidecarIdentity = PathUtil::IdentityKey(SidecarPath);
		Options.ImportPaths.push_back(SearchPath);
		Options.ScriptCompileExtensions.Roots = {{PathUtil::ToUtf8(Handler), {}}};
		Options.bTrackInputSnapshot = true;
		struct FProbe
		{
			FCompileResult Result;
			std::uint64_t Work = 0;
			bool bCompiled = false;
		};
		const auto Compile = [&](const std::function<void()>& AfterBootstrap = {})
		{
			FProbe Probe;
			const FConstantEvaluationRequestScope Budget(FConstantEvaluationLimits{});
			const FAnalysisControlScope Stages({}, [&](const std::string_view Stage, double)
			{
				if (Stage == "extension.compile")
				{
					Probe.bCompiled = true;
					if (AfterBootstrap) AfterBootstrap();
				}
			});
			Probe.Result = VeroScriptCompile::CompileFile(MainPath, Options);
			Probe.Work = CurrentConstantEvaluationRequest()->Work;
			return Probe;
		};
		const auto CheckResult = [&](const FProbe& Probe, const std::filesystem::path& Selected,
			const int Expected)
		{
			const auto& Result = Probe.Result;
			if (!Check(Result.bSuccess, Result.Error.Message.c_str())) return false;
			const auto Identity = PathUtil::IdentityKey(PathUtil::ToUtf8(Selected));
			bool bObservedBytes = false, bObservedAbsentSidecar = false;
			const auto Signature = PathUtil::IdentityKey(PathUtil::ToUtf8(Selected) + ".sig.json");
			for (const auto& Dependency : Result.PreparedProgram->GetDependencies())
			{
				const auto Path = PathUtil::IdentityKey(Dependency.Path);
				bObservedBytes |= Path == Identity && Dependency.bExists &&
				    Dependency.Content == BytesOf(Expected == 7 ? Before : After);
				bObservedAbsentSidecar |= Path == Signature && !Dependency.bExists && Dependency.Content.empty();
			}
			bool bHasEntryDocument = false;
			if (Result.Module->SourceMetadata)
			{
				for (const auto& Document : Result.Module->SourceMetadata->Documents)
				{
					bHasEntryDocument |= Document.ModuleId == Result.Module->EntryModulePath;
				}
			}
			std::ostringstream Output;
			VeroScriptVm Vm(Output);
			VeroScript::Test::Configure(Vm);
			return Check(bObservedBytes && bObservedAbsentSidecar && Result.PreparedProgram->IsCacheable(),
					"plain library records its actual bytes and absent sidecar") &&
				Check(Result.InputSnapshot && Result.InputSnapshot->bCacheable,
					"plain library preserves the physical input receipt") &&
				Check(Result.Module->EntryModulePath == Result.PreparedProgram->GetProgram().EntryModulePath &&
					bHasEntryDocument, "package-seeded compilation preserves the source entry and metadata") &&
				Check(Vm.Execute(*Result.Module, ERunMode::Script) && Vm.GetProcessExitCode() == Expected,
					"binary helper uses the selected package bytes");
		};

		const auto Cold = Compile();
		const auto Warm = Compile();
		if (!CheckResult(Cold, Library, 7) || !CheckResult(Warm, Library, 7) ||
		    !Check(Cold.bCompiled && !Warm.bCompiled && Cold.Work > 0 && Cold.Work == Warm.Work &&
		            Warm.Result.InputSnapshot->AreInputsCurrent(),
		        "plain library is actually reused and charges the same constant work"))
		{
			return false;
		}

		// A default reader rejects a present, unverified sidecar even when
		// the library bytes and size still match an existing cache entry.
		if (!Check(Write(Sidecar, ""), "add empty signature sidecar")) return false;
		const auto Signed = Compile();
		if (!Check(!Warm.Result.InputSnapshot->AreInputsCurrent() && Signed.bCompiled &&
		            !Signed.Result.bSuccess && Signed.Result.Error.Message.find("signed artifact") != std::string::npos,
		        "new sidecar invalidates both bootstrap code and its receipt"))
		{
			return false;
		}
		std::filesystem::remove(Sidecar);
		std::filesystem::create_directory(Sidecar);
		if (!Check(!Warm.Result.InputSnapshot->AreInputsCurrent() && !Compile().Result.bSuccess,
				"a non-file signature path is a change as well"))
		{
			return false;
		}
		std::filesystem::remove(Sidecar);
		const auto Restored = Compile();
		if (!CheckResult(Restored, Library, 7) ||
		    !Check(!Restored.bCompiled && Restored.Work == Cold.Work, "removing the sidecar restores the verified entry"))
		{
			return false;
		}

		// Force a new cold request and replace the file only after its bytes
		// have been used, before the extension publishes its dependency proof.
		Options.Defines.push_back("BINARY_BOOTSTRAP_RELOAD=1");
		bool bReplaced = false;
		const auto ReplacedDuringCompile = Compile([&] { bReplaced = Write(Library, BytesOf(After)); });
		if (!CheckResult(ReplacedDuringCompile, Library, 7) ||
		    !Check(bReplaced && ReplacedDuringCompile.bCompiled &&
		            !ReplacedDuringCompile.Result.InputSnapshot->AreInputsCurrent(),
		        "the observed input remains A when replacement B appears before publication"))
		{
			return false;
		}
		const auto Recompiled = Compile();
		const auto Reused = Compile();
		if (!CheckResult(Recompiled, Library, 9) || !CheckResult(Reused, Library, 9) ||
		    !Check(Recompiled.bCompiled && !Reused.bCompiled && Recompiled.Work == Reused.Work &&
		            Reused.Result.InputSnapshot->AreInputsCurrent(), "changed library recompiles, then reuses B"))
		{
			return false;
		}
		if (!Check(Write(Nearer, BytesOf(Before)) && !Reused.Result.InputSnapshot->AreInputsCurrent(),
				"nearer library changes the recorded import selection"))
		{
			return false;
		}
		const auto Shadowed = Compile();
		const auto ShadowedWarm = Compile();
		if (!CheckResult(Shadowed, Nearer, 7) || !CheckResult(ShadowedWarm, Nearer, 7) ||
		    !Check(Shadowed.bCompiled && !ShadowedWarm.bCompiled, "warm library validation follows import shadowing"))
		{
			return false;
		}

		std::filesystem::remove(Nearer);
		{
			const auto Mapped = Fallback / "mapped.vs";
			auto MappedExtension = Extension;
			MappedExtension.insert(LibraryImport.size(), "#if BOOTSTRAP_ENABLED\nimport \"mapped.vs\";\n#endif\n");
			if (!Check(Write(Handler, MappedExtension) && Write(Library, BytesOf(Before)) &&
			           Write(Mapped, "export int mapped_value(){return 1;}"),
			        "create an import controlled by an exported library macro"))
			{
				return false;
			}

			VeroScriptModuleLoader Resolver(MainPath);
			std::string CompilerModule;
			if (!Check(Resolver.ResolveImportPath("compiler.vs", PathUtil::ToUtf8(Root), CompilerModule,
			               PathUtil::ToUtf8(Handler)),
			        "resolve the standard compiler services for the scoped fixture"))
			{
				return false;
			}
			const auto Stdlib = PathUtil::ToUtf8(PathUtil::FromUtf8(CompilerModule).parent_path());
			FModuleEnvironmentDesc Environment;
			Environment.Scopes = {{"test.app", {"test.helper"}}, {"test.helper", {}}, {"test.stdlib", {}, true}};
			Environment.EntryOwnerId = "test.app";
			Environment.SourceRoots = {{PathUtil::ToUtf8(Root), "test.app"},
			    {PathUtil::ToUtf8(Fallback), "test.helper"}, {Stdlib, "test.stdlib"}};
			Environment.StdlibSearchPaths = {Stdlib};
			FResolvedModule Module;
			Module.Name = "mapped.vs";
			Module.Id = "test.mapped";
			Module.Path = PathUtil::ToUtf8(Mapped);
			Module.OwnerId = "test.helper";
			Module.ContentIdentity = "mapped-v1";
			Environment.Modules.push_back(std::move(Module));
			std::string Error;
			Options.ModuleEnvironment = FModuleEnvironment::Create(std::move(Environment), Error);
			if (!Check(bool(Options.ModuleEnvironment), Error.c_str())) return false;

			const auto Enabled = Compile();
			const auto WarmEnabled = Compile();
			if (!CheckResult(Enabled, Library, 7) || !CheckResult(WarmEnabled, Library, 7) ||
			    !Check(Enabled.bCompiled && !WarmEnabled.bCompiled, "mapped bootstrap import has a warm entry"))
			{
				return false;
			}

			if (!Check(Write(Root / "mapped.vs", "export int mapped_value(){return 2;}"),
			        "create a local collision for the old mapped import"))
			{
				return false;
			}
			const auto Ambiguous = Compile();
			if (!Check(Ambiguous.bCompiled && !Ambiguous.Result.bSuccess &&
			            Ambiguous.Result.Error.Message.find("ambiguous mapped/local import") != std::string::npos,
			        "an active ambiguous import gets its diagnostic from cold compilation"))
			{
				return false;
			}

			if (!Check(Write(Library, BytesOf(After)), "disable the mapped import through the library macro"))
			{
				return false;
			}
			const auto Disabled = Compile();
			const auto WarmDisabled = Compile();
			if (!CheckResult(Disabled, Library, 9) || !CheckResult(WarmDisabled, Library, 9) ||
			    !Check(Disabled.bCompiled && !WarmDisabled.bCompiled,
			        "changed library macros discard stale import edges before replay"))
			{
				return false;
			}
		}

		// With a decoder, the original bytes alone cannot establish that
		// two extensions in the same compilation prepared the same library.
		enum class EDecodeChange { Stable, Payload, Signature, Trust };
		class FTestDecoder final : public IArtifactDecoder
		{
		public:
			FTestDecoder(EDecodeChange InChange, const std::vector<std::uint8_t>& InReplacement)
			    : Change(InChange), Replacement(InReplacement)
			{
			}
			std::string GetIdentity() const override { return "compiler-fixture-decoder"; }
			bool Decode(const FArtifactRequest& Request, const FArtifactWork&, FArtifactData& Data,
				std::string&) const override
			{
				if (Request.Kind == "library")
				{
					++Reads;
					if (Change == EDecodeChange::Payload && Reads > 1) Data.Bytes = Replacement;
					Data.TrustIdentity = Change == EDecodeChange::Trust && Reads > 1 ? "second" : "first";
					Data.SignatureRecords.reset();
				}
				return true;
			}
			mutable unsigned Reads = 0;
		private:
			EDecodeChange Change;
			const std::vector<std::uint8_t>& Replacement;
		};

		const auto First = Root / "first.vs";
		const auto Second = Root / "second.vs";
		const std::string Shared =
			"import \"compiler.vs\";import \"helper.VsLiB\";"
			"export void register_extension(std::compiler::registration reg){assert(len(GENERATED_METHOD)>0);}";
		if (!Check(Write(Main, "int main(){return 0;}") && Write(First, Shared) && Write(Second, Shared),
				"write two independent extensions using one library"))
		{
			return false;
		}
		Options.ScriptCompileExtensions.Roots = {{PathUtil::ToUtf8(First), {}}, {PathUtil::ToUtf8(Second), {}}};
		Options.bTrackInputSnapshot = false;
		for (const auto Change : {EDecodeChange::Stable, EDecodeChange::Payload,
		        EDecodeChange::Signature, EDecodeChange::Trust})
		{
			const auto Decoder = std::make_shared<FTestDecoder>(Change, Before);
			FModuleEnvironmentDesc Environment;
			Environment.Scopes.push_back({"test.app", {}});
			Environment.EntryOwnerId = "test.app";
			Environment.bAllowAmbientSearch = true;
			Environment.bStrictSources = false;
			Environment.ArtifactDecoder = Decoder;
			std::string Error;
			Options.ModuleEnvironment = FModuleEnvironment::Create(std::move(Environment), Error);
			if (!Check(bool(Options.ModuleEnvironment), Error.c_str())) return false;
			bool bReplacedSignature = false;
			if (Change == EDecodeChange::Signature && !Check(Write(Sidecar, "first-record"), "write sidecar"))
			{
				return false;
			}
			const auto Probe = Compile([&]
			{
				if (Change == EDecodeChange::Signature && !bReplacedSignature)
				{
					bReplacedSignature = Write(Sidecar, "second-record");
				}
			});
			if (Change == EDecodeChange::Signature) std::filesystem::remove(Sidecar);
			if (!Check(Decoder->Reads == 2, "both bootstraps observe the opaque decoder"))
			{
				return false;
			}
			if (Change == EDecodeChange::Stable)
			{
				if (!Check(Probe.Result.bSuccess, Probe.Result.Error.Message.c_str()) ||
				    !Check(!Probe.Result.PreparedProgram->IsCacheable(), "opaque decoding disables cross-request reuse"))
				{
					return false;
				}
			}
			else if (!Check((Change != EDecodeChange::Signature || bReplacedSignature) &&
			        !Probe.Result.bSuccess &&
			        Probe.Result.Error.Message.find("compiler library decode changed") != std::string::npos,
			    "a shared opaque library must keep the same payload and decode identity throughout the task"))
			{
				return false;
			}
		}
		return true;
	}
} // namespace
int main()
{
	if (!BootstrapBudgetAndDependencies()) return EXIT_FAILURE;
	const auto MainPath = OverlayPath("main.vs");
	const auto BuilderPath = OverlayPath("builder.vs");
	const auto PackageMainPath = OverlayPath("package_main.vs");
	const auto CacheMainPath = OverlayPath("cache_main.vs");
	const auto ProducerPath = OverlayPath("producer.vs");
	{
		auto Options = SemanticCompileOptions();
		FModuleEnvironmentDesc Description;
		Description.ScriptCompileExtensions.TimeoutMilliseconds = Options.ScriptCompileExtensions.TimeoutMilliseconds;
		Description.Scopes.push_back({"test.app", {}});
		Description.EntryOwnerId = "test.app";
		Description.bAllowAmbientSearch = true;
		Description.bStrictSources = false;
		Description.ImplicitImports.push_back(OverlayPath("implicit.vs"));
		std::string Error;
		Options.ModuleEnvironment = FModuleEnvironment::Create(std::move(Description), Error);
		if (!Check(bool(Options.ModuleEnvironment), Error.c_str())) return 1;
		Options.SourceOverlays = {
		    {OverlayPath("implicit.vs"), "export int marker(){return 4;}"},
		    {OverlayPath("helper.vs"), "export int marker(){return 7;}"},
		    {OverlayPath("dep.vs"), "export int Imported(){return 1;}"},
		};
		auto Result = CompileHandler(Handler(
		    "if(!ctx.has_top_level_function(\"::Lex::Make\")){return;}"
		    "assert(marker()==7);assert(!ctx.has_top_level_function(\"Imported\"));"
		    "assert(!ctx.has_top_level_function(\"Read\"));"
		    "auto all=ctx.declarations();auto local=ctx.declarations(std::compiler::target::free_function,ctx.module_id(),\"\");"
		    "assert(len(all)>len(local));assert(len(local)==2);"
		    "assert(local[0].name()==\"Lex.Make\");assert(local[1].name()==\"main\");"
		    "auto owners=ctx.declarations(std::compiler::target::struct_type,ctx.module_id(),\"\");"
		    "assert(len(owners)==1);"
		    "auto fields=ctx.declarations(std::compiler::target::field,ctx.module_id(),owners[0].id());"
		    "assert(len(fields)==1);assert(fields[0].name()==\"Slot\");"
		    "assert(len(ctx.declarations(std::compiler::target::field,\"absent\",owners[0].id()))==0);",
		    "std::compiler::phase::members", "", "import \"helper.vs\";"),
		    "import \"dep.vs\";"
		    "namespace Lex{int Make(){return Imported();}}"
		    "struct Owner{int Slot;int Read(){return Slot;}};"
		    "void main(){print(marker());}",
		    std::move(Options));
		if (!Check(Result.bSuccess, Result.Error.Message.c_str())) return 1;
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
		if (!Check(Vm.Execute(*Result.Module, ERunMode::Script) && Output.str() == "4\n",
		        "application implicit imports are retained after an isolated extension bootstrap"))
		{
			return 1;
		}
	}
	{
		auto Options = SemanticCompileOptions();
		const auto LowRoot = OverlayPath("low");
		const auto HighRoot = OverlayPath("high");
		Options.StdlibSearchPaths = {LowRoot, HighRoot};
		Options.SourceOverlays = {
		    {OverlayPath("low/priority-marker.vs"), "export int priority_marker(){return 3;}"},
		    {OverlayPath("high/priority-marker.vs"), "export int priority_marker(){return 8;}"},
		};
		auto Result = CompileHandler(
		    "import \"compiler.vs\";import \"priority-marker.vs\";"
		    "export void register_extension(std::compiler::registration reg){assert(priority_marker()==8);}",
		    "import \"priority-marker.vs\";void main(){print(priority_marker());}",
		    std::move(Options));
		if (!Check(Result.bSuccess, Result.Error.Message.c_str())) return 1;
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
		if (!Check(Vm.Execute(*Result.Module, ERunMode::Script) && Output.str() == "8\n",
		        "compiler extensions and applications share standard-library search priority"))
		{
			return 1;
		}
	}
	{
		auto Result = CompileHandler(Handler(
			"out.add_declaration(ctx.top_scope(),\"template<typename T,int N=3> struct GeneratedBuffer{T data[N];template<typename U> U echo(U value){return value;}};\");",
			"std::compiler::phase::types", "std::compiler::operation::add_declaration"),
			"int main(){GeneratedBuffer<int,4> value=GeneratedBuffer<int,4>();value.data[0]=7;print(value.echo(value.data[0]));return 0;}");
		if (!Check(Result.bSuccess, "script processor generates mixed type and method templates"))
		{
			std::cerr << Result.Error.Message << '\n';
			return 1;
		}
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
		if (!Check(Vm.Execute(*Result.Module, ERunMode::Script) && Output.str() == "7\n", "script-generated mixed templates execute")) return 1;
	}

	{
		auto Generated = CompileHandler(Handler(
			"for(std::compiler::block_info block:ctx.blocks()){"
			"if(block.module_id()==ctx.module_id() && len(block.statements())>0){"
			"auto anchor=block.statements()[0];assert(anchor.range().source_id!=\"\");"
			"out.add_declaration(ctx.block_scope(block.scope_id(),anchor.id()),\"struct Generated{int value=7;};\");return;}}",
			"std::compiler::phase::types", "std::compiler::operation::add_declaration"),
			"int main(){Generated value=Generated();print(value.value);return 0;}");
		if (!Check(Generated.bSuccess, "script processors can generate a local type at a block boundary"))
		{
			std::cerr << Generated.Error.Message << '\n';
			return 1;
		}
		std::ostringstream Output;
		VeroScriptVm Machine(Output);
		VeroScript::Test::Configure(Machine);
		if (!Check(Machine.Execute(*Generated.Module, ERunMode::Script) && Output.str() == "7\n",
			"script-generated local type executes"))
		{
			std::cerr << Machine.GetError().Message << '\n';
			return 1;
		}
	}
	{
		auto Options = SemanticCompileOptions();
		auto EmptyAnnotation = CompileHandler(
			Handler("assert(!ctx.annotation().matches_name(\"\"));", "std::compiler::phase::types", ""),
			"int main(){return 0;}", Options);
		if (!Check(EmptyAnnotation.bSuccess, "invalid compilation annotations do not match an empty name"))
		{
			std::cerr << EmptyAnnotation.Error.Message << '\n';
			return 1;
		}
	}
	{
		std::string Extension = Builder;
		Extension.insert(Extension.find("a.name=\"@Builder\";"), "a.case_sensitive=false;");
		Extension.insert(Extension.find("std::compiler::subscription s"),
			"assert(!reg.find_annotation(\"@BUILDER\").case_sensitive());");
		auto Configured = CompileHandler(Extension,
			"@bUiLdEr class Card{public:string text;};int main(){Card c=Card::Create().Text(\"ok\").Build();assert(c.text==\"ok\");assert(type<Card>().has_annotation(\"BUILDER\"));return 0;}");
		if (!Check(Configured.bSuccess, "script registration exposes annotation name policy"))
		{
			std::cerr << Configured.Error.Message << '\n';
			return 1;
		}
		std::ostringstream Out;
		VeroScriptVm Machine(Out);
		VeroScript::Test::Configure(Machine);
		if (!Check(Machine.Execute(*Configured.Module, ERunMode::Script),
				"script processor dispatch and reflection share the name policy"))
		{
			std::cerr << Machine.GetError().Message << '\n';
			return 1;
		}
	}
	auto O = SemanticCompileOptions();
	O.SourceOverlays = {{BuilderPath, Builder}};
	auto C = VeroScriptCompile::CompileSource(
		"import compiler \"builder.vs\";\n@Builder class Card {public:string text;}; int main(){Card "
		"c=Card::Create().Text(\"Save\").Build();print(c.text);return 0;}",
		MainPath, O);
	if (!C.bSuccess)
	{
		std::cerr << C.Error.Message << '\n';
		return 1;
	}
	std::ostringstream Output;
	VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
	Vm.SetExecutionBackend(EExecutionBackend::Vm);
	if (!Check(Vm.Execute(*C.Module, ERunMode::Script), "execute builder") ||
		!Check(Output.str().find("Save") != std::string::npos, "builder result"))
	{
		return 1;
	}

	bool Definition = false;
	for (const auto& D : C.PreparedProgram->GetSourceMetadata().Definitions)
	{
		if (D.Name == "@Builder")
		{
			Definition = D.Targets == 2 && D.Documentation == "builder documentation";
		}
	}

	if (!Check(Definition, "annotation description"))
	{
		return 1;
	}

	auto YieldOptions = SemanticCompileOptions();
	YieldOptions.bEmitCoroutineBytecode = true;
	const auto Yield = CompileHandler(Handler("", "std::compiler::phase::bodies", ""),
	    "namespace Plain { struct yield{int x;}; int read(){yield value=yield();value.x=7;return value.x;} }"
	    "int work(int value){yield value;return value;} void main(){print(Plain::read());}", YieldOptions);
	if (!Check(Yield.bSuccess, Yield.Error.Message.c_str()))
	{
		return 1;
	}
	std::ostringstream YieldOutput;
	VeroScriptVm YieldVm(YieldOutput);
	VeroScript::Test::Configure(YieldVm);
	if (!Check(YieldVm.Execute(*Yield.Module, ERunMode::Script) && YieldOutput.str() == "7\n",
	        "a scoped type named yield remains a type without hiding coroutine syntax elsewhere"))
	{
		return 1;
	}

	const auto Catalog = GetScriptCompileServiceCatalog();
	if (!Check(Catalog->FindType("std.compiler.context") != nullptr, "compiler analysis catalog"))
	{
		return 1;
	}

	auto Extension = CompileScriptCompileExtensionSource(Builder, BuilderPath, SemanticCompileOptions());
	if (!Extension.bSuccess)
	{
		std::cerr << Extension.Error.Message << '\n';
		return 1;
	}
	FPackageBuildOptions PackageOptions;
	PackageOptions.Kind = EPackageKind::Library;
	PackageOptions.PackageName = "Builder";
	PackageOptions.bStripDebugInfo = true;
	PackageOptions.CompileExtension = FCompileExtensionManifest{};
	std::vector<std::uint8_t> Bytes;
	std::string Error;
	if (!BuildPackage(*Extension.Module, PackageOptions, Bytes, Error))
	{
		std::cerr << Error << '\n';
		return 1;
	}
	FPackageData Package;
	if (!ReadPackage(FByteView(Bytes.data(), Bytes.size()), Package, Error))
	{
		std::cerr << Error << '\n';
		return 1;
	}
	if (!Check(Package.CompileExtension.has_value(), "extension package manifest"))
	{
		return 1;
	}

	// Malformed manifest lengths are ordinary package errors, not exceptions.
	const auto ValidExtensionBytes = Bytes;
	const auto ManifestOffset = 28 + PackageOptions.PackageName.size();
	try
	{
		for (const auto Length : {std::uint32_t{65537}, std::uint32_t{0xffffffff}})
		{
			auto Corrupt = ValidExtensionBytes;
			for (unsigned I = 0; I < 4; ++I)
			{
				Corrupt[ManifestOffset + 4 + I] = static_cast<std::uint8_t>(Length >> (I * 8));
			}

			if (!Check(
					!ReadPackage(FByteView(Corrupt.data(), Corrupt.size()), Package, Error) && !Error.empty(),
					"corrupt manifest length rejected"))
			{
				return 1;
			}
		}
		if (!Check(!ReadPackage(FByteView(Bytes.data(), ManifestOffset + 6), Package, Error),
				"truncated manifest rejected"))
		{
			return 1;
		}

		auto OversizedOptions = PackageOptions;
		OversizedOptions.CompileExtension->RegistrationEntry.assign(65537, 'x');
		std::vector<std::uint8_t> RejectedBytes;
		if (!Check(!BuildPackage(*Extension.Module, OversizedOptions, RejectedBytes, Error) &&
					RejectedBytes.empty(),
				"oversized manifest input rejected"))
		{
			return 1;
		}

	}
	catch (const std::exception& Exception)
	{
		std::cerr << "package validation escaped: " << Exception.what() << '\n';
		return 1;
	}
	auto Path = std::filesystem::temp_directory_path() / "veroscript_builder_extension_test.VsLiB";
	{
		std::ofstream F(Path, std::ios::binary);
		F.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
	}
	auto Packed = SemanticCompileOptions();
	Packed.ScriptCompileExtensions.Roots.push_back({Path.generic_string(), {}});
	auto FromPackage = VeroScriptCompile::CompileSource(
		"@Builder class Card {public:string text;}; int main(){Card "
		"c=Card::Create().Text(\"Package\").Build();print(c.text);return 0;}",
		PackageMainPath, Packed);
	std::filesystem::remove(Path);
	if (!FromPackage.bSuccess)
	{
		std::cerr << FromPackage.Error.Message << '\n';
		return 1;
	}
	std::ostringstream PackageOutput;
	VeroScriptVm PackageVm(PackageOutput);
		VeroScript::Test::Configure(PackageVm);
	if (!Check(PackageVm.Execute(*FromPackage.Module, ERunMode::Script), "execute package generated code") ||
		!Check(PackageOutput.str().find("Package") != std::string::npos, "package generated result"))
	{
		return 1;
	}

	if (!BinaryBootstrapDependencies()) return 1;
	auto State = CompileHandler(Handler("calls+=1;if(ctx.phase()==std::compiler::phase::bodies && "
										"calls!=5)out.report_diagnostic(\"lost extension state\",0);",
		"std::compiler::phase::raw_source,std::compiler::phase::active_source,std::compiler::"
		"phase::types,std::compiler::phase::members,std::compiler::phase::bodies",
		"", "int calls=0;"));
	if (!State.bSuccess)
	{
		std::cerr << State.Error.Message << '\n';
		return 1;
	}
	auto Raw = CompileHandler(
		Handler(
			"int p=std::strings::find(ctx.source().text(),\"MAGIC\");if(p>=0){std::compiler::source_range "
			"r=std::compiler::source_range();r.source_id=ctx.module_id();r.begin=p;r.end=p+5;out.edit_source(r,"
			"\"7\");}",
			"std::compiler::phase::raw_source", "std::compiler::operation::edit_source"),
		"int main(){return MAGIC;}");
	if (!Raw.bSuccess)
	{
		std::cerr << Raw.Error.Message << '\n';
		return 1;
	}
	VeroScriptVm RawVm(Output);
		VeroScript::Test::Configure(RawVm);
	if (!Check(RawVm.Execute(*Raw.Module, ERunMode::Script) && RawVm.GetProcessExitCode() == 7,
			"raw source transform"))
	{
		return 1;
	}

	auto Denied =
		CompileHandler(Handler("int64 now=std::chrono::now();", "std::compiler::phase::bodies", ""));
	if (!Check(!Denied.bSuccess && Denied.Error.Message.find("non-deterministic") != std::string::npos,
			"clock permission"))
	{
		return 1;
	}

	auto Budget = SemanticCompileOptions();
	Budget.ScriptCompileExtensions.MaxInstructions = 500;
	auto Limited = CompileHandler(
		Handler("while(true){}", "std::compiler::phase::bodies", ""), "int main(){return 0;}", Budget);
	if (!Check(!Limited.bSuccess && Limited.Error.Message.find("instruction") != std::string::npos,
			"total instruction budget"))
	{
		return 1;
	}

	auto Dependencies = SemanticCompileOptions();
	Dependencies.CompileProcessing.ReadDependency = [](std::string_view P, std::string& S)
	{
		S = P.find("missing") != P.npos ? "" : "data";
		return !S.empty();
	};
	auto Read = CompileHandler(
		Handler(
			"auto a=std::compiler::read_dependency(\"data.txt\");auto b=ctx.read_dependency(\"missing.txt\");",
			"std::compiler::phase::bodies", ""),
		"int main(){return 0;}", Dependencies);
	if (!Read.bSuccess)
	{
		std::cerr << Read.Error.Message << '\n';
		return 1;
	}
	std::size_t ResourceCount = 0;
	for (const auto& D : Read.PreparedProgram->GetDependencies())
	{
		if (D.Path.find("data.txt") != D.Path.npos || D.Path.find("missing.txt") != D.Path.npos)
		{
			++ResourceCount;
		}
	}

	if (!Check(ResourceCount == 2, "resource dependency recording"))
	{
		return 1;
	}

	auto Metadata = CompileHandler(Handler(
		"if(ctx.phase()==std::compiler::phase::members){std::compiler::metadata "
		"m=std::compiler::metadata();std::compiler::annotation "
		"a=std::compiler::annotation();a.name=\"@Generated\";m.annotations_present=true;m.annotations=array<std::"
		"compiler::annotation>{a};out.set_metadata(ctx.find_declaration(ctx.declarations()[0].id()).id(),m);}",
		"std::compiler::phase::members", "std::compiler::operation::set_metadata"));
	if (!Metadata.bSuccess)
	{
		std::cerr << Metadata.Error.Message << '\n';
		return 1;
	}
	auto Generic = CompileHandler(
		Handler("out.add_declaration(ctx.top_scope(),\"template<T> class GeneratedBox {public:T value;};\");",
			"std::compiler::phase::types", "std::compiler::operation::add_declaration"),
		"int main(){GeneratedBox<int> b=GeneratedBox<int>();b.value=19;return b.value;}");
	if (!Generic.bSuccess)
	{
		std::cerr << Generic.Error.Message << '\n';
		return 1;
	}
	VeroScriptVm GenericVm(Output);
		VeroScript::Test::Configure(GenericVm);
	if (!Check(GenericVm.Execute(*Generic.Module, ERunMode::Script) && GenericVm.GetProcessExitCode() == 19,
			"generated generic type"))
	{
		return 1;
	}

	auto Virtual =
		CompileHandler(Handler("auto ds=ctx.declarations();for(int i=0;i<len(ds);i+=1){auto "
							   "d=ds[i];if(d.target()==std::compiler::target::method && !d.has_body() && "
							   "!d.is_pure_virtual())out.complete_body(d.id(),\"{return 1;}\");}",
						   "std::compiler::phase::bodies", "std::compiler::operation::complete_body"),
			"class Base{public:virtual int Get();};class Derived:public Base{public:int Get() "
			"override{return 23;}};int main(){Base b=Derived();return b.Get();}");
	if (!Virtual.bSuccess)
	{
		std::cerr << Virtual.Error.Message << '\n';
		return 1;
	}
	VeroScriptVm VirtualVm(Output);
		VeroScript::Test::Configure(VirtualVm);
	if (!Check(VirtualVm.Execute(*Virtual.Module, ERunMode::Script) && VirtualVm.GetProcessExitCode() == 23,
			"virtual generated default and override"))
	{
		return 1;
	}

	auto Cancel = SemanticCompileOptions();
	auto CleanupExtension = Handler("if(kept==nullptr)return;", "std::compiler::phase::bodies", "",
		"class Broken{public:~Broken(){int zero=0;int value=1/zero;}};");
	const std::string FactoryPrefix = "callback create(){return []";
	const auto FactoryOffset = CleanupExtension.find(FactoryPrefix);
	if (!Check(FactoryOffset != std::string::npos, "cleanup test callback factory"))
	{
		return 1;
	}

	CleanupExtension.replace(
		FactoryOffset, FactoryPrefix.size(), "callback create(){Broken kept=Broken();return [kept]");
	auto FailedCleanup = CompileHandler(CleanupExtension);
	if (!Check(!FailedCleanup.bSuccess &&
				FailedCleanup.Error.Message.find("compiler extension cleanup failed: division by zero") !=
					std::string::npos,
			"callable cleanup failures retain their diagnostic when persistent-state cleanup succeeds"))
	{
		std::cerr << FailedCleanup.Error.Message << '\n';
		return 1;
	}
	Cancel.ScriptCompileExtensions.ExecutionControl = std::make_shared<FExecutionControl>();
	Cancel.ScriptCompileExtensions.ExecutionControl->RequestCancel();
	auto Cancelled =
		CompileHandler(Handler("", "std::compiler::phase::bodies", ""), "int main(){return 0;}", Cancel);
	if (!Check(!Cancelled.bSuccess && Cancelled.Error.Message.find("cancel") != std::string::npos,
			"extension cancellation"))
	{
		return 1;
	}

	auto Late = SemanticCompileOptions();
	Late.SourceOverlays = {
		{OverlayPath("late.vs"), "import compiler \"builder.vs\";export int value(){return 1;}"},
		{BuilderPath, Builder}};
	auto LateImport = VeroScriptCompile::CompileSource(
		"import \"late.vs\";int main(){return value();}", MainPath, Late);
	if (!Check(!LateImport.bSuccess, "late extension discovery rejected"))
	{
		return 1;
	}

	auto Cycle = SemanticCompileOptions();
	Cycle.SourceOverlays = {
		{OverlayPath("a.vs"),
			"import compiler \"b.vs\";export void register_extension(std::compiler::registration r){}"},
		{OverlayPath("b.vs"),
			"import compiler \"a.vs\";export void register_extension(std::compiler::registration r){}"}};
	Cycle.ScriptCompileExtensions.Roots = {{OverlayPath("a.vs"), {}}};
	auto Cyclic =
		VeroScriptCompile::CompileSource("int main(){return 0;}", MainPath, Cycle);
	if (!Check(!Cyclic.bSuccess && Cyclic.Error.Message.find("cyclic") != std::string::npos,
			"extension cycle rejected"))
	{
		return 1;
	}

	O.ScriptCompileExtensions.bAllowSourceImports = false;
	auto Disabled = VeroScriptCompile::CompileSource(
		"import compiler \"builder.vs\"; int main(){return 0;}", MainPath, O);
	if (!Check(!Disabled.bSuccess, "disabled source imports"))
	{
		return 1;
	}

	// Value descriptors must be independently mutable after copying.
	auto Values = CompileHandler(Handler(
		"std::compiler::source_range a=std::compiler::source_range();a.begin=2;"
		"std::compiler::source_range b=a;b.begin=5;if(a.begin!=2)out.report_diagnostic(\"aliased descriptor\",0);"
		"if(!ctx.source().is_valid()||len(ctx.source().line_offsets())==0)out.report_diagnostic(\"missing source "
		"query\",0);",
		"std::compiler::phase::bodies", ""));
	if (!Check(Values.bSuccess, Values.Error.Message.c_str()))
	{
		return 1;
	}

	auto CachedOptions = SemanticCompileOptions();
	CachedOptions.SourceOverlays = {
		{OverlayPath("cached.vs"), Handler("", "std::compiler::phase::bodies", "")}};
	CachedOptions.ScriptCompileExtensions.Roots = {{OverlayPath("cached.vs"), {}}};
	auto Cached = VeroScriptCompile::CompileSource(
		"int main(){return 0;}", CacheMainPath, CachedOptions);
	if (!Check(Cached.bSuccess, Cached.Error.Message.c_str()))
	{
		return 1;
	}

	std::vector<FScriptError> CachedDiagnostics;
	auto Task = LoadScriptCompileExtensions(
		"int main(){return 0;}", CacheMainPath, CachedOptions, CachedDiagnostics);
	if (!Check(Task && Task->MatchesPreparedProgram(*Cached.PreparedProgram),
			"prepared cache validates fresh registration, factories and dependencies"))
	{
		return 1;
	}

	if (!Check(Task->Close(CachedDiagnostics), "cache-hit task cleanup"))
	{
		return 1;
	}

	auto Expired = CompileHandler(
		Handler("if(len(saved)==0)saved=array<std::compiler::context>{ctx};else saved[0].phase();",
			"std::compiler::phase::raw_source,std::compiler::phase::active_source", "",
			"array<std::compiler::context> saved=array<std::compiler::context>{};"));
	if (!Check(!Expired.bSuccess && Expired.Error.Message.find("expired") != std::string::npos,
			"expired context rejected"))
	{
		return 1;
	}

	auto ExpiredScope = CompileHandler(Handler(
		"if(ctx.phase()==std::compiler::phase::types)saved=array<std::compiler::scope>{ctx.top_scope()};"
		"else out.add_declaration(saved[0],\"int generated(){return 1;}\");",
		"std::compiler::phase::types,std::compiler::phase::members",
		"std::compiler::operation::add_declaration",
		"array<std::compiler::scope> saved=array<std::compiler::scope>{};"));
	if (!Check(!ExpiredScope.bSuccess && ExpiredScope.Error.Message.find("expired") != std::string::npos,
			"expired scope rejected"))
	{
		return 1;
	}

	auto NamespaceOptions = SemanticCompileOptions();
	NamespaceOptions.SourceOverlays = O.SourceOverlays;
	auto Namespace = VeroScriptCompile::CompileSource(
		"import compiler \"builder.vs\";namespace Demo{@Builder class Card{public:string text;};}"
		"int main(){Demo::Card c=Demo::Card::Create().Text(\"Scoped\").Build();print(c.text);return 0;}",
		MainPath, NamespaceOptions);
	if (!Check(Namespace.bSuccess, Namespace.Error.Message.c_str()))
	{
		return 1;
	}

	VeroScriptVm NamespaceVm(Output);
		VeroScript::Test::Configure(NamespaceVm);
	if (!Check(NamespaceVm.Execute(*Namespace.Module, ERunMode::Script), "namespace builder execution"))
	{
		return 1;
	}

	std::string AllReads =
		Handler("auto r=ctx.read_dependency(\"callback.txt\");", "std::compiler::phase::bodies", "",
			"std::compiler::dependency initial=std::compiler::read_dependency(\"init.txt\");");
	AllReads.replace(AllReads.find("callback create(){"), std::string("callback create(){").size(),
		"callback create(){auto f=std::compiler::read_dependency(\"factory.txt\");");
	AllReads.replace(AllReads.find("reg.register_processor(d,create);"),
		std::string("reg.register_processor(d,create);").size(),
		"auto r=std::compiler::read_dependency(\"registration.txt\");reg.register_processor(d,create);");
	auto Ledger = CompileHandler(AllReads, "int main(){return 0;}", Dependencies);
	if (!Check(Ledger.bSuccess, Ledger.Error.Message.c_str()))
	{
		return 1;
	}

	std::size_t Count = 0;
	for (const auto& D : Ledger.PreparedProgram->GetDependencies())
	{
		if (D.Path.find(".txt") != D.Path.npos)
		{
			++Count;
		}
	}

	if (!Check(Count == 4, "initialization, registration, factory and callback dependencies recorded"))
	{
		return 1;
	}

	auto VolatileOptions = SemanticCompileOptions();
	FHostBindingRegistry ExtraBindings;
	VolatileOptions.ScriptCompileExtensions.Bindings = &ExtraBindings;
	auto Volatile = CompileHandler(
		Handler("", "std::compiler::phase::bodies", ""), "int main(){return 0;}", VolatileOptions);
	if (!Check(Volatile.bSuccess && !Volatile.PreparedProgram->IsCacheable(),
			"non-deterministic extra services disable caching"))
	{
		return 1;
	}

	auto Open = CompileHandler(
		Handler("out.add_declaration(ctx.top_scope(),\"class Generated<T>{public:T value;};\");",
			"std::compiler::phase::types", "std::compiler::operation::add_declaration"),
		"export T Build<T>(T value){Generated<T> g=Generated<T>();g.value=value;return g.value;}");
	if (!Check(Open.bSuccess, Open.Error.Message.c_str()))
	{
		return 1;
	}

	FPackageBuildOptions OpenOptions;
	OpenOptions.Kind = EPackageKind::Library;
	OpenOptions.PackageName = "GeneratedGeneric";
	OpenOptions.bStripDebugInfo = true;
	if (!Check(BuildPackage(*Open.Module, OpenOptions, Bytes, Error), Error.c_str()))
	{
		return 1;
	}

	auto OpenPath = std::filesystem::temp_directory_path() / "veroscript_script_extension_open_generic.vslib";
	{
		std::ofstream File(OpenPath, std::ios::binary);
		File.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
	}
	auto Consumer = VeroScriptCompile::CompileSource(
		"import \"" + OpenPath.generic_string() + "\";int main(){return Build<int>(29);}");
	std::filesystem::remove(OpenPath);
	if (!Check(Consumer.bSuccess, Consumer.Error.Message.c_str()))
	{
		return 1;
	}

	VeroScriptVm ConsumerVm(Output);
		VeroScript::Test::Configure(ConsumerVm);
	if (!Check(
			ConsumerVm.Execute(*Consumer.Module, ERunMode::Script) && ConsumerVm.GetProcessExitCode() == 29,
			"open generic consumer needs no extension VM"))
	{
		return 1;
	}

	// The external cancellation predicate must work when both ordinary limits are unlimited.
	auto Endless = VeroScriptCompile::CompileSource("int main(){while(true){}return 0;}");
	if (!Check(Endless.bSuccess, Endless.Error.Message.c_str()))
	{
		return 1;
	}

	VeroScriptVm PredicateVm(Output);
		VeroScript::Test::Configure(PredicateVm);
	int Polls = 0;
	PredicateVm.SetExecutionCheck(
		[&]
		{
			return ++Polls < 30;
		});
	if (!Check(!PredicateVm.Execute(*Endless.Module, ERunMode::Script) && Polls == 30,
			"unlimited execution still checks external cancellation"))
	{
		return 1;
	}

	// A malformed extension entry must be rejected before its initializer can run.
	auto InvalidModule = *Extension.Module;
	for (auto& F : InvalidModule.Functions)
	{
		if (F.ClosureTypeName == "fn(std.compiler.registration)->void")
		{
			F.ClosureTypeName = "fn(int)->void";
		}
	}

	if (!Check(
			!BuildPackage(InvalidModule, PackageOptions, Bytes, Error), "package entry signature validation"))
	{
		return 1;
	}

	if (!Check(HasScriptCompileExtensionImport("/* root */import /* marker */compiler \"x.vs\";"),
			"stable prefix recognition with comments"))
	{
		return 1;
	}

	FHostBindingRegistry FunctionBindings;
	FHostTypeId Provider;
	if (!Check(FunctionBindings.RegisterType("FactoryProvider", EHostTypeKind::Class, Provider, Error),
			Error.c_str()))
	{
		return 1;
	}

	FHostMemberDesc Constructor;
	Constructor.Name = "FactoryProvider";
	Constructor.Kind = EHostMemberKind::Constructor;
	Constructor.ReturnType = ENativeType::HostObject;
	Constructor.ReturnHostTypeName = "FactoryProvider";
	Constructor.Callback = BindingCatalogStubNative;
	FHostMemberDesc FactoryProperty;
	FactoryProperty.Name = "factory";
	FactoryProperty.Kind = EHostMemberKind::PropertyGetter;
	FactoryProperty.ReturnType = ENativeType::Function;
	FactoryProperty.ReturnHostTypeName = "fn()->fn(std.compiler.context,std.compiler.output)->void";
	FactoryProperty.Callback = BindingCatalogStubNative;
	if (!Check(FunctionBindings.RegisterMember(Provider, Constructor, Error) &&
				FunctionBindings.RegisterMember(Provider, FactoryProperty, Error),
			Error.c_str()))
	{
		return 1;
	}

	std::string PropertySource = Handler("", "std::compiler::phase::bodies", "");
	PropertySource.replace(PropertySource.find("reg.register_processor(d,create)"),
		std::string("reg.register_processor(d,create)").size(),
		"FactoryProvider p=FactoryProvider();reg.register_processor(d,p.factory)");
	auto PropertyOptions = SemanticCompileOptions();
	PropertyOptions.ScriptCompileExtensions.Bindings = &FunctionBindings;
	auto FunctionProperty =
		CompileScriptCompileExtensionSource(PropertySource, "function-property.vs", PropertyOptions);
	if (!Check(FunctionProperty.bSuccess, FunctionProperty.Error.Message.c_str()))
	{
		return 1;
	}

	auto CommentError = VeroScriptCompile::CompileSource("/* never closed\n", "unterminated-comment.vs");
	if (!Check(!CommentError.bSuccess && CommentError.Error.Message.find("unterminated") != std::string::npos,
			"prefix probing preserves lexer errors"))
	{
		return 1;
	}

	auto ManifestOptions = SemanticCompileOptions();
	const std::string Registration =
		"import \"compiler.vs\";export void register_extension(std::compiler::registration reg){}";
	ManifestOptions.SourceOverlays = {{OverlayPath("dependency.vs"), Registration}};
	ManifestOptions.ScriptCompileExtensions.Roots = {{"dependency.vs", {}}};
	auto SharedDependency =
		CompileScriptCompileExtensionSource("import compiler \"dependency.vs\";" + Registration,
			ProducerPath, ManifestOptions);
	if (!Check(SharedDependency.bSuccess && SharedDependency.CompileExtensionManifest &&
				SharedDependency.CompileExtensionManifest->Dependencies.size() == 1,
			"manifest deduplicates configured and source dependencies"))
	{
		return 1;
	}

	auto SharedPackageOptions = PackageOptions;
	SharedPackageOptions.CompileExtension = *SharedDependency.CompileExtensionManifest;
	if (!Check(BuildPackage(*SharedDependency.Module, SharedPackageOptions, Bytes, Error), Error.c_str()))
	{
		return 1;
	}

	ManifestOptions.ScriptCompileExtensions.Roots = {{"producer.vs", {}}};
	auto SelfRoot =
		CompileScriptCompileExtensionSource(Registration, ProducerPath, ManifestOptions);
	if (!Check(SelfRoot.bSuccess && SelfRoot.CompileExtensionManifest &&
				SelfRoot.CompileExtensionManifest->Dependencies.empty(),
			"manifest excludes the configured producer root"))
	{
		return 1;
	}

	const auto RestrictedExtension = std::filesystem::temp_directory_path() / "veroscript-allowed-root.vs";
	auto RootOptions = SemanticCompileOptions();
	RootOptions.SourceOverlays = {{RestrictedExtension.generic_string(),
		"import \"compiler.vs\";export void register_extension(std::compiler::registration reg){"
		"auto resource=std::compiler::read_dependency(\"allowed-root-input.txt\");}"}};
	RootOptions.CompileProcessing.ReadDependency = [](std::string_view, std::string& Content)
	{
		Content = "allowed";
		return true;
	};
	RootOptions.ScriptCompileExtensions.Roots = {{RestrictedExtension.generic_string(), {}}};
	RootOptions.ScriptCompileExtensions.AllowedRoots = {RestrictedExtension.root_path().generic_string()};
	auto AllowedRoot =
		VeroScriptCompile::CompileSource("int main(){return 0;}", "allowed-root.vs", RootOptions);
	if (!Check(AllowedRoot.bSuccess, "filesystem root includes its descendant extensions"))
	{
		return 1;
	}

	RootOptions.ScriptCompileExtensions.AllowedRoots = {
		RestrictedExtension.parent_path().generic_string() + "-other"};
	if (!Check(!VeroScriptCompile::CompileSource("int main(){return 0;}", "allowed-root.vs", RootOptions)
				   .bSuccess,
			"a directory prefix is not an allowed ancestor"))
	{
		return 1;
	}

	RootOptions.ScriptCompileExtensions.AllowedRoots = {""};
	if (!Check(!VeroScriptCompile::CompileSource("int main(){return 0;}", "allowed-root.vs", RootOptions)
				   .bSuccess,
			"an empty path does not authorize a filesystem root"))
	{
		return 1;
	}

	std::cout << "script compilation extensions passed\n";
	return 0;
}
