// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptGuiTools.h"
#include "VeroScriptGuiVersion.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptNativeExtensionLoader.h"
#if defined(VEROSCRIPT_GUI_STATIC_TOOLS)
#include "VeroScriptGuiModule.h"
#endif
#include "VeroScriptSession.h"
#include "VeroScriptPath.h"
#include "VeroScriptLocale.h"
#if defined(VEROSCRIPT_WITH_APPLICATION)
#include "VeroScriptApplication.h"
#endif
#if defined(VEROSCRIPT_GUI_TEST_PACKAGE_RUNTIME)
#include "VeroScriptPackageManager.h"
#endif
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <algorithm>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;
	void Require(bool Condition, const std::string& Error)
	{
		if (!Condition)
		{
			throw std::runtime_error(Error);
		}
	}
#if defined(_WIN32)
	void CheckLongArtifactResourceBases()
	{
		const auto Directory = "C:/" + std::string(231, 'x') + '/';
		const auto Markup = Directory + "hello.vswml";
		const auto Entry = Markup + ".gui.vs";
		const std::string StyleName = "\xE4\xB8\xBB\xE9\xA2\x98.vswcss";
		const auto Style = Directory + StyleName;
		Require(PathUtil::FromUtf8(Markup).root_name() != PathUtil::FromUtf8(Entry).root_name(),
		    "GUI fixture must cross the Windows path spelling boundary");

		auto Compilation = VeroScriptCompile::CompileSource("int main(){return 0;}", Entry);
		Require(Compilation.bSuccess && Compilation.Module, Compilation.Error.Message);
		// Use the same resource markers as markup generation without compiling the GUI framework.
		Compilation.Module->StringPool.push_back("veroscript.gui.module:" + Markup);
		Compilation.Module->StringPool.push_back("veroscript.gui.source:" + Style);
		FPackageBuildOptions Package;
		Package.PackageName = "gui.long-resources";
		Package.PackageVersion = 1;
		Package.bStripDebugInfo = true;
		std::vector<std::uint8_t> Bytes;
		std::string Error;
		ResetGuiArtifactWorkloadCounters();
		ResetPackageWorkloadCounters();
		Require(BakeGuiApplication(Compilation, Package, Bytes, Error), Error);
		const auto BorrowedStats = GetGuiArtifactWorkloadCounters();
		const auto BorrowedCoreStats = GetPackageWorkloadCounters();
		Require(BorrowedStats.ModuleDeepCopies <= 1 && BorrowedStats.IntermediatePackageEncodes == 0 &&
		        BorrowedStats.IntermediatePackageDecodes == 0 && BorrowedStats.FinalPackageEncodes == 1 &&
		        BorrowedCoreStats.PackageEncodes == 1 && BorrowedCoreStats.PackageDecodes == 0,
		    "long-resource borrowed GUI bake did not use single-pass preparation");
		FPackageData Baked;
		Require(ReadPackage({Bytes.data(), Bytes.size()}, Baked, Error), Error);
		const auto& Pool = Baked.Module->StringPool;
		Require(std::find(Pool.begin(), Pool.end(), "veroscript.gui.baked:gui.long-resources@1/hello.vswml") != Pool.end() &&
		        std::find(Pool.begin(), Pool.end(), "gui.long-resources@1/" + StyleName) != Pool.end(),
		    "GUI resource markers must retain artifact-relative paths");
		FGuiAssetOptions Assets;
		Assets.Resources.push_back("D:/" + std::string(245, 'x') + "/outside.png");
		const auto SavedBytes = Bytes;
		Require(!BakeGuiApplication(Compilation, Package, Assets, Bytes, Error) &&
		        Error == "gui.artifact.failure: gui.artifact.nonportable_resource_base" &&
		        Bytes == SavedBytes,
		    "GUI artifact accepted a resource on a different Windows volume or clobbered previous valid output");
	}
#endif

	void CheckGuiArtifactSinglePassAndWorkload(const std::filesystem::path& Directory,
	    const std::function<int(std::size_t, std::vector<std::string>)>& RunCommand)
	{
		std::cout << "GUI tools J19/J20 single-pass artifact & workload checks\n"
		          << std::flush;
		const auto ProjectDir = Directory / "gui01_j19_j20";
		const auto SubDir = ProjectDir / "sub";
		std::filesystem::create_directories(SubDir);
		const auto MainFile = ProjectDir / "app.vs";
		const auto NestedPage = SubDir / "panel.vswml";
		const auto AssetFile = SubDir / "icon.bin";
		{
			std::ofstream File(AssetFile, std::ios::binary);
			const char Data[] = {'G', 'U', 'I', '0', '1'};
			File.write(Data, sizeof(Data));
		}
		{
			std::ofstream File(NestedPage);
			File << "<Widget><script>public: double GapVal=4;</script><Widget bind:gap=\"{ GapVal }\"/></Widget>";
		}
		{
			std::ofstream File(MainFile);
			File << "import \"sub/panel.vswml\";\n"
			        "int gGlobalCount = 3;\n"
			        "int gGui01Synth = 7;\n"
			        "int gui01SynthHelper() { return gGui01Synth; }\n"
			        "void main(){\n"
			        "  VS::Gui::Widget w = VS::Gui::LoadFactory<VS::Gui::Widget>(\"sub/panel.vswml\").Create();\n"
			        "  assert(w.GetChild(0).GetGap() == 4 && gGlobalCount == 3 && gui01SynthHelper() == 7);\n"
			        "}\n";
		}

		FCompileOptions CompileOpts;
		VeroScript::Test::Configure(CompileOpts);
		CompileOpts.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);

		const auto PrepareFixture = [&](std::size_t& OutSynthFnIdx, std::size_t& OutSynthGlobalIdx) -> FCompileResult
		{
			auto Compiled = CompileGuiFile(PathUtil::ToUtf8(MainFile), CompileOpts);
			Require(Compiled.bSuccess && Compiled.Module, "J19 fixture compile failed: " + Compiled.Error.Message);
			// Assign a synthetic <vslib:...> module path to a real compiled function and global,
			// and attach a public macro + template facade entry to verify single-pass projection,
			// synthetic path preservation, and application stripping.
			OutSynthFnIdx = Compiled.Module->Functions.size();
			for (std::size_t I = 0; I < Compiled.Module->Functions.size(); ++I)
			{
				if (Compiled.Module->Functions[I].Name.find("gui01SynthHelper") != std::string::npos)
				{
					Compiled.Module->Functions[I].ModulePath = "<vslib:dep.synth:module-0123456789abcdef>";
					OutSynthFnIdx = I;
					break;
				}
			}
			Require(OutSynthFnIdx < Compiled.Module->Functions.size(), "J19 fixture missing gui01SynthHelper");
			OutSynthGlobalIdx = Compiled.Module->GlobalMetadata.size();
			for (std::size_t I = 0; I < Compiled.Module->GlobalNames.size() && I < Compiled.Module->GlobalMetadata.size(); ++I)
			{
				if (Compiled.Module->GlobalNames[I].find("gGui01Synth") != std::string::npos)
				{
					Compiled.Module->GlobalMetadata[I].ModulePath = "<vslib:dep.synth:module-0123456789abcdef>";
					OutSynthGlobalIdx = I;
					break;
				}
			}
			Require(OutSynthGlobalIdx < Compiled.Module->GlobalMetadata.size(), "J19 fixture missing gGui01Synth");
			FBytecodePackageTemplateModule TemplateMod;
			TemplateMod.ModulePath = PathUtil::ToUtf8(MainFile);
			TemplateMod.Source = "export template<typename T> T gui01_id(T v) { return v; }";
			TemplateMod.bFromPackage = false;
			TemplateMod.bPackageSurface = true;
			Compiled.Module->PackageTemplateModules.push_back(std::move(TemplateMod));
			FPublicMacro Macro;
			Macro.Name = "GUI01_APP_MACRO";
			Macro.Body = "1";
			Macro.OriginModule = PathUtil::ToUtf8(MainFile);
			Compiled.Module->PublicMacros.push_back(std::move(Macro));
			return Compiled;
		};

		FGuiAssetOptions Assets;
		Assets.Resources.push_back(PathUtil::ToUtf8(AssetFile));

		for (const bool bStripDebug : {true, false})
		{
			std::size_t SynthFnIdx = 0, SynthGlobalIdx = 0;
			std::size_t OwnedSynthFnIdx = 0, OwnedSynthGlobalIdx = 0;
			auto Borrowed = PrepareFixture(SynthFnIdx, SynthGlobalIdx);
			auto Owned = PrepareFixture(OwnedSynthFnIdx, OwnedSynthGlobalIdx);

			FPackageBuildOptions Package;
			Package.PackageName = bStripDebug ? "gui01.j19.stripped" : "gui01.j19.unstripped";
			Package.PackageVersion = 2;
			Package.bStripDebugInfo = bStripDebug;

			const std::string SavedEntry = Borrowed.Module->EntryModulePath;
			const std::vector<std::string> SavedPool = Borrowed.Module->StringPool;
			const std::size_t SavedMacros = Borrowed.Module->PublicMacros.size();
			const std::size_t SavedTemplates = Borrowed.Module->PackageTemplateModules.size();

			// Borrowed path: <= 1 whole-module deep copy, 0 intermediate encodes/decodes, 1 final encode.
			std::vector<std::uint8_t> BorrowedBytes;
			std::string Error;
			ResetGuiArtifactWorkloadCounters();
			ResetPackageWorkloadCounters();
			const bool bBorrowedOk = BakeGuiApplication(Borrowed, Package, Assets, BorrowedBytes, Error);
			Require(bBorrowedOk, "J19 borrowed bake failed: " + Error);
			const auto BorrowedGuiStats = GetGuiArtifactWorkloadCounters();
			const auto BorrowedCoreStats = GetPackageWorkloadCounters();
			Require(BorrowedGuiStats.ModuleDeepCopies <= 1 &&
			        BorrowedGuiStats.IntermediatePackageEncodes == 0 &&
			        BorrowedGuiStats.IntermediatePackageDecodes == 0 &&
			        BorrowedGuiStats.FinalPackageEncodes == 1 &&
			        BorrowedGuiStats.LegacyFallbackBuilds == 0 &&
			        BorrowedCoreStats.PackageEncodes == 1 &&
			        BorrowedCoreStats.PackageDecodes == 0,
			    "J20 borrowed workload counts out of bounds");
			Require(Borrowed.Module->EntryModulePath == SavedEntry &&
			        Borrowed.Module->StringPool == SavedPool &&
			        Borrowed.Module->PublicMacros.size() == SavedMacros &&
			        Borrowed.Module->PackageTemplateModules.size() == SavedTemplates,
			    "J19/J20 borrowed input module was mutated");

			// Reuse same borrowed input: deterministic identical bytes.
			std::vector<std::uint8_t> BorrowedRepeatBytes;
			const bool bRepeatOk = BakeGuiApplication(Borrowed, Package, Assets, BorrowedRepeatBytes, Error);
			Require(bRepeatOk && BorrowedRepeatBytes == BorrowedBytes,
			    "J19 borrowed repeat bake was not deterministic: " + Error);

			// Exclusive / owned path: 0 whole-module deep copies, 0 copy bytes, 0 intermediate encodes/decodes, 1 final encode.
			std::vector<std::uint8_t> OwnedBytes;
			ResetGuiArtifactWorkloadCounters();
			ResetPackageWorkloadCounters();
			const bool bOwnedOk = BakeGuiApplication(std::move(Owned), Package, Assets, OwnedBytes, Error);
			Require(bOwnedOk, "J19 owned bake failed: " + Error);
			const auto OwnedGuiStats = GetGuiArtifactWorkloadCounters();
			const auto OwnedCoreStats = GetPackageWorkloadCounters();
			Require(OwnedGuiStats.ModuleDeepCopies == 0 &&
			        OwnedGuiStats.ModuleDeepCopyBytes == 0 &&
			        OwnedGuiStats.IntermediatePackageEncodes == 0 &&
			        OwnedGuiStats.IntermediatePackageDecodes == 0 &&
			        OwnedGuiStats.FinalPackageEncodes == 1 &&
			        OwnedGuiStats.LegacyFallbackBuilds == 0 &&
			        OwnedCoreStats.ModuleDeepCopies == 0 &&
			        OwnedCoreStats.ModuleDeepCopyBytes == 0 &&
			        OwnedCoreStats.PackageEncodes == 1 &&
			        OwnedCoreStats.PackageDecodes == 0,
			    "J20 owned workload counts must have 0 deep copies and 1 final encode");
			Require(OwnedBytes == BorrowedBytes, "J19 owned and borrowed bakes must produce identical bytes");

			// Independent ReadPackage + resource base & framework verification
			FPackageData Decoded;
			const bool bDecodedOk = ReadPackage({OwnedBytes.data(), OwnedBytes.size()}, Decoded, Error);
			Require(bDecodedOk && Decoded.Module, "J19 independent ReadPackage failed: " + Error);
			Require(Decoded.Module->PublicMacros.empty() && Decoded.Module->PackageTemplateModules.empty(),
			    "J19 baked GUI application retained public macros or template facade");
			Require(Decoded.Module->Functions[OwnedSynthFnIdx].ModulePath == "<vslib:dep.synth:module-0123456789abcdef>" &&
			        Decoded.Module->GlobalMetadata[OwnedSynthGlobalIdx].ModulePath == "<vslib:dep.synth:module-0123456789abcdef>",
			    "J19 synthetic <vslib:...> module path was not preserved");

			FScriptServices Services;
			const bool bServicesOk = ConfigureGuiArtifactServices(Decoded, Services, Error);
			Require(bServicesOk, "J19 ConfigureGuiArtifactServices failed: " + Error);
			std::string AssetId;
			std::vector<std::uint8_t> EmbeddedAsset;
			const bool bResolved = Services.ResolveResourceReference(
			    Decoded.Module->EntryModulePath, "sub/icon.bin", AssetId, Error);
			const bool bReadAsset = bResolved && Services.ReadResource(AssetId, EmbeddedAsset, Error);
			Require(bReadAsset && EmbeddedAsset == std::vector<std::uint8_t>({'G', 'U', 'I', '0', '1'}),
			    "J19 nested resource base failed to resolve: " + Error);

			// J20 error boundaries on borrowed input + previous valid output preservation:
			const std::vector<std::uint8_t> PreviousValid = OwnedBytes;
			// (a) Invalid resource (missing asset file)
			FGuiAssetOptions BadAssets;
			BadAssets.Resources.push_back(PathUtil::ToUtf8(ProjectDir / "does-not-exist.png"));
			Require(!BakeGuiApplication(Borrowed, Package, BadAssets, OwnedBytes, Error) &&
			        OwnedBytes == PreviousValid &&
			        Borrowed.Module->StringPool == SavedPool,
			    "J20 invalid resource must fail and preserve borrowed input and previous valid bytes");
			// (b) Metadata budget exceeded (> 4096 entries)
			FPackageBuildOptions OverflowMeta = Package;
			for (std::uint32_t I = 0; I < 4097; ++I)
			{
				OverflowMeta.HostMetadata.emplace("m" + std::to_string(I), std::vector<std::uint8_t>{1});
			}
			Require(!BakeGuiApplication(Borrowed, OverflowMeta, Assets, OwnedBytes, Error) &&
			        OwnedBytes == PreviousValid &&
			        Borrowed.Module->StringPool == SavedPool,
			    "J20 metadata overflow must fail and preserve borrowed input and previous valid bytes");
		}

		// (c) Write failure preserves existing valid output file on disk
#if defined(VEROSCRIPT_WITH_APPLICATION)
		const auto ExistingOut = Directory / "j20_preserved.vsapp";
		Require(RunCommand(1, {"main.vs", "--output", PathUtil::ToUtf8(ExistingOut)}) == 0,
		    "J20 baseline gui-compile output failed");
		const auto OriginalSize = std::filesystem::file_size(ExistingOut);
		const auto DirAsOutput = Directory / "j20_dir_target.vsapp";
		std::filesystem::create_directories(DirAsOutput);
		Require(RunCommand(1, {"main.vs", "--output", PathUtil::ToUtf8(DirAsOutput)}) != 0,
		    "J20 write to directory path must fail");
		Require(std::filesystem::file_size(ExistingOut) == OriginalSize,
		    "J20 failed write altered previous valid output");
#endif
	}

	class FCommands final : public ICommandLineExtensionService
	{
	public:
		bool Register(FCommandLineModule Input, std::string&) const override
		{
			Module = std::move(Input);
			return true;
		}
		mutable FCommandLineModule Module;
	};
	struct FHost final : IEngineHost
	{
		void OnPrintLine(std::string_view) override
		{
		}
		void OnDiagnosticLine(std::string_view Text) override
		{
			std::cerr << Text << '\n';
		}
	};
	class FCallerProcessor final : public ICompileProcessor
	{
	public:
		void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override
		{
		}
	};
#if defined(VEROSCRIPT_WITH_APPLICATION) && defined(VEROSCRIPT_GUI_TEST_PACKAGE_RUNTIME)
	void BakeInstalledRuntimeFixture()
	{
		const auto Root = std::filesystem::current_path();
		const auto Source = PathUtil::ToUtf8(Root / "sdk-bake.vs");
		Packages::FEnvironmentInput Input;
		Input.WorkingDirectory = PathUtil::ToUtf8(Root);
		Packages::FDiagnostic PackageError;
		Require(Packages::DiscoverProject(Source, {}, Input.Root, PackageError), PackageError.Message);
		Require(!Input.Root.empty(), "SDK bake needs the installed project's native providers");
		Packages::FPackageManager Manager;
		Packages::FClientOptions Client;
		Client.Offline = true;
		std::shared_ptr<const Packages::FInstalledEnvironment> Installed;
		Require(Manager.Load(Input, Installed, PackageError, Client), PackageError.Message);
		Packages::FCoreEnvironmentOptions Environment;
		Environment.EntryRoot = Input.Root;
		Environment.StdlibSearchPaths = {VEROSCRIPT_GUI_STDLIB};
		FCompileOptions Options;
		VeroScript::Test::Configure(Options);
		Options.StdlibSearchPaths = {VEROSCRIPT_GUI_STDLIB};
		Require(Installed->BuildCoreEnvironment(Environment, Options.ModuleEnvironment, PackageError), PackageError.Message);
		const auto Compiled = VeroScriptCompile::CompileFile(Source, Options);
		Require(Compiled.bSuccess && Compiled.Module, Compiled.Error.Message);
		const auto& Bindings = Options.ModuleEnvironment->GetDescription().Bindings;
		const auto* Signal = Bindings ? Bindings->FindType("VS.Gui.__NativeSignal") : nullptr;
		Require(Signal && !Signal->Origin.ProviderId.empty() &&
		        std::any_of(Compiled.Module->NativeReferences.begin(), Compiled.Module->NativeReferences.end(),
		            [&](const auto& Reference) { return Reference.ProviderId == Signal->Origin.ProviderId; }),
		    "SDK bake did not record the installed GUI provider");
		FGuiAssetOptions Assets;
		Assets.Resources.push_back(PathUtil::ToUtf8(Root / "sample.tga"));
		FPackageBuildOptions Package;
		Package.PackageName = "gui.sdk-bake";
		Package.PackageVersion = 1;
		std::vector<std::uint8_t> Image;
		std::string Error;
		Require(BakeGuiApplication(Compiled, Package, Assets, Image, Error), Error);
		FPackageData Baked;
		Require(ReadPackage({Image.data(), Image.size()}, Baked, Error), Error);
		FScriptServices Services;
		Require(ConfigureGuiArtifactServices(Baked, Services, Error), Error);
		const auto* Framework = Options.ModuleEnvironment->FindModule("VeroScriptGui.vs");
		Require(Framework != nullptr, "Missing installed GUI framework module");
		const auto WidgetModule = PathUtil::ToUtf8(PathUtil::FromUtf8(Framework->Path).parent_path() / "Gui/Widget.vs");
		const auto& Functions = Compiled.Module->Functions;
		const auto WidgetFunction = std::find_if(Functions.begin(), Functions.end(),
		    [&](const auto& Function) { return PathUtil::Equal(Function.ModulePath, WidgetModule); });
		Require(Baked.Module->Functions.size() == Functions.size() && WidgetFunction != Functions.end() &&
		        Services.IsFrameworkModule(Baked.Module->Functions[WidgetFunction - Functions.begin()].ModulePath),
		    "SDK bake did not retain the installed GUI framework resource base");
		std::vector<Application::FContentFile> Files;
		Application::FDiagnostic Diagnostic;
		Require(Application::BuildApplication(std::move(Image), Version, {}, Files, Diagnostic), Diagnostic.Message);
		Require(Application::WriteArchive(Files, PathUtil::ToUtf8(Root / "sdk-bake.vsapp"), Diagnostic), Diagnostic.Message);
	}
#endif
	void CheckBackendSelection(const std::filesystem::path& Directory)
	{
		const auto Entry = Directory / "backend-entry.vs";
		const auto Extension = PathUtil::ToUtf8(Directory / "backend-selection.vs");
		std::ofstream(Entry) << "int main(){return 0;}";
		const auto Factory = VeroScript::Test::VmFactory();
		const char* Library = std::getenv("VEROSCRIPT_TEST_VM_BACKEND");
		#ifdef VEROSCRIPT_TEST_VM_LIBRARY
		if (!Library)
		{
			Library = VEROSCRIPT_TEST_VM_LIBRARY;
		}
		#endif
		Require(Library && *Library, "backend selection requires a real VM library");
		const auto Check = [&](FEngineConfig Engine, const std::string& Expected)
		{
			Engine.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
			Engine.ScriptCompileExtensions.Roots = {{Extension, {}}};
			// Stop at the first source callback, before compiling the full GUI graph.
			Engine.SourceOverlays = {{Extension, R"VS(
import "compiler.vs";
using callback=fn(std::compiler::context,std::compiler::output)->void;
callback create(){return [](std::compiler::context ctx,std::compiler::output out)->void{
 out.report_diagnostic("gui-vm-selection-reached",0);
};}
export void register_extension(std::compiler::registration reg){
 std::compiler::subscription s=std::compiler::subscription();s.event=std::compiler::event::module;
 std::compiler::processor_definition d=std::compiler::processor_definition();
 d.id="gui.vm.selection";d.version="1";d.phases=array<std::compiler::phase>{std::compiler::phase::raw_source};
 d.subscriptions=array<std::compiler::subscription>{s};reg.register_processor(d,create);
}
)VS"}};
			FToolOptions Input;
			Input.Engine = std::move(Engine);
			auto Service = CreateCommandLineService(std::move(Input));
			auto Registration = Service->CreateRegistration();
			std::ostringstream Output, Errors;
			FCommandLineContext Context;
			Context.WorkingDirectory = PathUtil::ToUtf8(Directory);
			Context.Output = &Output;
			Context.Errors = &Errors;
			std::string Error;
			Require(Registration.Module.Configure(Context, {}, Registration.Module.UserData, Error), Error);
			const auto& Command = Registration.Module.Commands.at(0);
			const auto Code = Command.Run(Context, {PathUtil::ToUtf8(Entry)}, Command.UserData);
			const auto Message = Expected == "diag.vm_backend_required" ? Locale::FormatEnglish(Expected) : Expected;
			Require(Code == 1 && Errors.str().find(Message) != std::string::npos,
			    "GUI compiler VM selection expected " + Message + ": " + Errors.str());
		};
		FEngineConfig Fallback;
		Fallback.FallbackVmBackendFactory = Factory;
		Check(Fallback, "gui-vm-selection-reached");
		Fallback.FallbackVmBackendFactory.reset();
		Fallback.FallbackVmBackendPath = Library;
		Check(Fallback, "gui-vm-selection-reached");
		FEngineConfig Explicit;
		Explicit.VmBackendFactory = Factory;
		Explicit.FallbackVmBackendPath = "fallback-missing-vm";
		Check(Explicit, "gui-vm-selection-reached");
		Explicit = {};
		Explicit.FallbackVmBackendFactory = Factory;
		Explicit.VmBackendPath = Library;
		Check(Explicit, "gui-vm-selection-reached");
		Explicit.VmBackendPath = "explicit-missing-vm";
		Check(Explicit, "explicit-missing-vm");
		Explicit.ScriptCompileExtensions.VmBackendFactory = Factory;
		Check(Explicit, "gui-vm-selection-reached");
		Explicit.ScriptCompileExtensions.VmBackendFactory.reset();
		Explicit.ScriptCompileExtensions.VmBackendPath = "extension-missing-vm";
		Check(Explicit, "extension-missing-vm");
		Fallback.bClearVmBackend = true;
		Check(Fallback, "diag.vm_backend_required");
		FEngineConfig Controlled;
		Controlled.VmBackendFactory = Factory;
		Controlled.ExecutionControl = std::make_shared<FExecutionControl>();
		Controlled.ExecutionControl->RequestCancel();
		Check(Controlled, "compilation extension cancelled");
		Controlled.ScriptCompileExtensions.ExecutionControl = std::make_shared<FExecutionControl>();
		Check(Controlled, "gui-vm-selection-reached");
		Controlled.ExecutionControl->Reset();
		Controlled.ScriptCompileExtensions.ExecutionControl->RequestCancel();
		Check(Controlled, "compilation extension cancelled");
	}
} // namespace
int main(int Argc, char** Argv)
{
	try
	{
#if defined(VEROSCRIPT_WITH_APPLICATION) && defined(VEROSCRIPT_GUI_TEST_PACKAGE_RUNTIME)
		if (Argc == 2 && std::string_view(Argv[1]) == "--bake-sdk-fixture")
		{
			BakeInstalledRuntimeFixture();
			return 0;
		}
#endif
#if defined(_WIN32)
		if (Argc == 2 && std::string_view(Argv[1]) == "--check-artifact-resource-bases")
		{
			CheckLongArtifactResourceBases();
			return 0;
		}
#endif
		std::string Scenario = "All", ModulePath;
		for (int Index = 1; Index < Argc; ++Index)
		{
			const std::string Argument = Argv[Index];
			if (Argument == "--scenario")
			{
				Require(++Index < Argc, "--scenario requires All, Content, Check, Artifact, Host, SourceImports, SourceDetection or BackendSelection");
				Scenario = Argv[Index];
			}
			else
			{
				Require(ModulePath.empty(), "expected at most one native GUI tools module path");
				ModulePath = Argument;
			}
		}
		Require(Scenario == "All" || Scenario == "Content" || Scenario == "Check" || Scenario == "Artifact" ||
		        Scenario == "Host" || Scenario == "SourceImports" || Scenario == "SourceDetection" || Scenario == "BackendSelection",
		    "unknown GUI tools scenario: " + Scenario);
		const auto Selected = [&](const char* Name)
		{
			return Scenario == "All" || Scenario == Name;
		};
		if (Selected("Content"))
		{
			std::cout << "GUI tools content compilation and resources\n"
			          << std::flush;
			FCompileOptions ContentOptions;
			VeroScript::Test::Configure(ContentOptions);
			ContentOptions.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
			const auto Content = PathUtil::FromUtf8(__FILE__).parent_path().parent_path() / "Examples/Content/main.vs";
			const auto ContentCompilation = CompileGuiFile(PathUtil::ToUtf8(Content), ContentOptions);
			Require(ContentCompilation.bSuccess, "content example compilation: " + ContentCompilation.Error.Message);
			FGuiAssetOptions Assets;
			Assets.Resources.push_back(PathUtil::ToUtf8(Content.parent_path() / "sample.tga"));
			FPackageBuildOptions PackageOptions;
			PackageOptions.PackageName = "gui-content";
			PackageOptions.bStripDebugInfo = true;
			std::vector<std::uint8_t> ContentBytes;
			std::string ContentError;
			Require(BakeGuiApplication(ContentCompilation, PackageOptions, Assets, ContentBytes, ContentError),
			    ContentError);
			FPackageData Package;
			Require(ReadPackage({ContentBytes.data(), ContentBytes.size()}, Package, ContentError), ContentError);
			FScriptServices AssetServices;
			AssetServices.ReadResource = [](const auto& Identity, auto& Data, auto&)
			{
				Data = {9, 8, 7};
				return Identity == "memory:host";
			};
			Require(ConfigureGuiArtifactServices(Package, AssetServices, ContentError), ContentError);
			std::string AssetIdentity;
			std::vector<std::uint8_t> Embedded, Original;
			Require(AssetServices.ResolveResourceReference(Package.Module->EntryModulePath, "sample.tga", AssetIdentity,
			            ContentError) &&
			        AssetServices.ReadResource(AssetIdentity, Embedded, ContentError) &&
			        ReadGuiResourceFile(Assets.Resources.front(), Original, ContentError) && Embedded == Original,
			    "content image did not survive source-free baking: " + ContentError);
			Require(ResolveGuiResourceReference(PathUtil::ToUtf8(Content), "memory:host", AssetIdentity, ContentError) &&
			        AssetIdentity == "memory:host" &&
			        AssetServices.ResolveResourceReference(Package.Module->EntryModulePath, "memory:host",
			            AssetIdentity, ContentError) &&
			        AssetIdentity == "memory:host" &&
			        AssetServices.ReadResource(AssetIdentity, Embedded, ContentError) &&
			        Embedded == std::vector<std::uint8_t>({9, 8, 7}),
			    "opaque host resource identity changed during source-free baking: " + ContentError);
		}
		FToolOptions Options;
		VeroScript::Test::Configure(Options.Engine);
		Options.Engine.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
		auto Service = CreateCommandLineService(Options);
		auto Registration = Service->CreateRegistration();
		auto Independent = Service->CreateRegistration();
		const auto Directory =
		    PathUtil::MakeTemporarySiblingPath(std::filesystem::temp_directory_path() / "VeroScriptGuiToolsTests");
		std::filesystem::create_directories(Directory);
		struct FCleanup
		{
			std::filesystem::path Path;
			~FCleanup()
			{
				std::error_code Error;
				std::filesystem::remove_all(Path, Error);
			}
		} Cleanup{Directory};
		if (Selected("BackendSelection"))
		{
			CheckBackendSelection(Directory);
		}
		// Only this test's uniquely named leaf is removed by the local cleanup object.
		const auto Main = Directory / "main.vs";
		const auto Page = Directory / "page.vswml";
		{
			std::ofstream File(Main);
			File << "void main(){VS::Gui::Widget "
			        "w=VS::Gui::Widget::Create().Gap(6).Text(\"Hello\").FontSize(20).ClipContent(true);assert(w.GetGap("
			        ")==6 && w.GetText()==\"Hello\" && w.GetFontSize()==20 && w.GetClipContent());}";
		}
		{
			std::ofstream File(Page);
			File << "<Widget><script>public: double Count=3;</script><Widget bind:gap=\"{ Count }\"/></Widget>";
		}
		std::ostringstream Output, Errors;
		FCommandLineContext Context;
		Context.WorkingDirectory = PathUtil::ToUtf8(Directory);
		Context.Output = &Output;
		Context.Errors = &Errors;
		std::string Error;
		Require(
		    Registration.Module.Configure(Context, {{"gui-backend", {"chosen"}}}, Registration.Module.UserData, Error),
		    Error);
		Require(Independent.Module.Configure(Context, {}, Independent.Module.UserData, Error), Error);
		if (Selected("BackendSelection"))
		{
			auto Rejected = Options.Engine;
			Rejected.bClearVmBackend = true;
			Registration.SetEngineOptions(Rejected);
			const auto& Preview = Registration.Module.Commands.at(2);
			const auto RejectedCode = Preview.Run(Context, {PathUtil::ToUtf8(Main)}, Preview.UserData);
			Require(RejectedCode == 2 &&
			        Errors.str().find("VM factory, path and clear settings are exclusive") != std::string::npos,
			    "GUI preview continued after its engine configuration was rejected: " + Errors.str());
			Registration.SetEngineOptions(Options.Engine);
			Errors.str("");
			Errors.clear();
		}
		if (Selected("SourceImports") || Selected("SourceDetection"))
		{
			std::cout << "GUI tools demand imports\n"
			          << std::flush;
			FHostBindingRegistry Bindings;
			Require(Registration.RegisterBindings(Bindings, Error), Error);
			FEngineConfig Engine = Options.Engine;
			// The script processor runs after cold preparation of the complete GUI source graph.
			Engine.ScriptCompileExtensions.TimeoutMilliseconds = 180000;
			Engine.ScriptCompileExtensions.MaxInstructions = 2000000;
			Require(Registration.ConfigureEngine(Engine, &Bindings, Error), Error);
			Require(Registration.ConfigureEngine(Engine, &Bindings, Error), Error);
			Require(Engine.ImplicitImportPaths.empty(), "ordinary CLI still implicitly loads GUI");
			Require(Engine.ModuleEnvironment != nullptr, "GUI tools did not create a module environment");
			FCompileOptions CallerLimits;
			CallerLimits.ScriptCompileExtensions.TimeoutMilliseconds = 240000;
			CallerLimits.ScriptCompileExtensions.MaxInstructions = 3000000;
			CallerLimits.ScriptCompileExtensions.MaxRoots = 80;
			Require(Engine.ModuleEnvironment->Apply(CallerLimits, Error), Error);
			Require(CallerLimits.ScriptCompileExtensions.TimeoutMilliseconds == 240000 &&
			    CallerLimits.ScriptCompileExtensions.MaxInstructions == 3000000 &&
			    CallerLimits.ScriptCompileExtensions.MaxRoots == 80,
			    "GUI tools added limits to caller compiler extension options");

			auto RestrictedEngine = Engine;
			auto RestrictedEnvironment = Engine.ModuleEnvironment->GetDescription();
			RestrictedEnvironment.ScriptCompileExtensions.TimeoutMilliseconds = 50;
			RestrictedEnvironment.ScriptCompileExtensions.MaxInstructions = 10000;
			RestrictedEnvironment.ScriptCompileExtensions.MaxRoots = 4;
			RestrictedEngine.ModuleEnvironment = FModuleEnvironment::Create(std::move(RestrictedEnvironment), Error);
			Require(RestrictedEngine.ModuleEnvironment != nullptr, Error);
			Require(Registration.ConfigureEngine(RestrictedEngine, &Bindings, Error), Error);
			FCompileOptions RestrictedLimits;
			RestrictedLimits.ScriptCompileExtensions = Engine.ScriptCompileExtensions;
			Require(RestrictedEngine.ModuleEnvironment->Apply(RestrictedLimits, Error), Error);
			Require(RestrictedLimits.ScriptCompileExtensions.TimeoutMilliseconds == 50 &&
			    RestrictedLimits.ScriptCompileExtensions.MaxInstructions == 10000 &&
			    RestrictedLimits.ScriptCompileExtensions.MaxRoots == 4,
			    "GUI tools relaxed the supplied module environment compiler extension policy");
			const auto& Processing = Engine.ModuleEnvironment ? Engine.ModuleEnvironment->GetDescription().CompileProcessing
			                                                  : Engine.CompileProcessing;
			Require(Processing.Registry != nullptr, "GUI source processor is missing");
			const auto& Processors = Processing.Registry->GetProcessors();
			const auto Importer = std::find_if(Processors.begin(), Processors.end(),
			    [](const auto& Value)
			{
				return Value.ProcessorId == "veroscript.gui.source-imports";
			});
			Require(Importer != Processors.end(), "GUI source processor is missing");
			const auto CheckDemand = [&](const char* Text, bool Needed)
			{
				FSourceDocument Document;
				Document.Text = Text;
				const std::vector<FAnnotationDeclarationView> Declarations;
				const FSourceMetadataSnapshot Metadata;
				FCompileProcessingContext Input{ECompileProcessingPhase::RawSource, ECompileProcessingEvent::Module,
				    0, PathUtil::ToUtf8(Directory / "detection.vs"), {}, nullptr, nullptr, nullptr, nullptr,
				    &Document, Declarations, Metadata, {}, {}, nullptr, {}, {}, nullptr};
				Input.ReadDependency = [&](std::string_view Path, std::string& Bytes)
				{
					std::ifstream File(Directory / PathUtil::FromUtf8(Path), std::ios::binary);
					if (!File) return false;
					Bytes.assign(std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>());
					return !File.bad();
				};
				FCompileProcessingOutput Changes;
				Importer->Factory()->Process(Input, Changes);
				Require(!Changes.GetOperations().empty() == Needed,
				    std::string("GUI demand detection misclassified: ") + Text);
			};
			CheckDemand("int main(){int Gui=42;return Gui;}", false);
			CheckDemand("struct Model { int Gui=1; }; int main(){Model value;return value.Gui;}", false);
			CheckDemand("int answer(int Gui){return Gui;}", false);
			CheckDemand("// VS::Gui\nstring value=\"Gui @GuiWidget\";", false);
			CheckDemand("import \"math.vs\";int main(){return 42;}", false);
			CheckDemand("#include \"math.vs\"\nint main(){return 42;}", false);
			CheckDemand("#export define VALUE 21\nint main(){return VALUE;}", false);
			CheckDemand("#define VALUE() (3*7)\nint main(){return VALUE();}", false);
			CheckDemand("#export define VALUE() (3*7)\nint main(){return VALUE();}", false);
			CheckDemand("#export define VALUE \\\n 21\nint main(){return VALUE;}", false);
			CheckDemand("#export define DOUBLE(x) ((x)*2)\n", true);
			CheckDemand("#export define WIDGET VS::Gui::Widget\n", true);
			CheckDemand("#export define \\\n WIDGET \\\n VS::Gui::Widget\n", true);
			CheckDemand("#export\n", true);
			CheckDemand("#export NAME\n", true);
			CheckDemand("#export define\n", true);
			CheckDemand("#define_export VALUE 21\n", true);
			CheckDemand("#if ENABLED\nint main(){return 42;}\n#endif\n", false);
			CheckDemand("void main(){VS::Gui::Widget value;}", true);
			CheckDemand("void main(){auto value=VS::Gui::Widget::Create();}", true);
			CheckDemand("using namespace VS;void main(){Gui::Widget value;}", true);
			CheckDemand("using namespace VS;void main(){auto value=Gui::Widget::Create();}", true);
			CheckDemand("using namespace VS;using namespace Gui;void main(){Widget value;}", true);
			CheckDemand("using namespace VS::Gui;void main(){Widget value;}", true);
			CheckDemand("namespace VS { namespace Gui { class Extra : public Widget {}; } }", true);
			CheckDemand("@GUIWIDGET export class Card {};", true);
			CheckDemand("#define GUI_NS VS::Gui\n", true);
			CheckDemand("#define GUI_NS Gui\n", true);
			CheckDemand("#define JOIN(a,b) a ## b\n", true);
			CheckDemand("#define TEXT(x) #x\n", true);
			CheckDemand("#define IDENTITY(x) x\n", true);
			CheckDemand("#define PREFIX(x) {} x\nusing namespace VS;void main(){PREFIX(Gui)::Widget::Create();}", true);
			CheckDemand("#define IDENTITY(int) int\n", true);
			CheckDemand("#define IDENTITY(x) ((x))\n", true);
			CheckDemand("#define NAMESPACE(x) using namespace x;\n", true);
			CheckDemand("#define ACCESS(x) x::Widget\n", true);
			CheckDemand("#define IMPORT import \"ordinary.vs\";\n", true);
			CheckDemand("int main(){int Gui=42;return identity(Gui);}", false);
			CheckDemand("import \"unknown.vslib\";int main(){return 42;}", true);
			CheckDemand("#include \"unknown.vslib\"\nint main(){return 42;}", true);
			auto ExplicitEngine = Options.Engine;
			Require(ConfigureGuiScriptEngine(ExplicitEngine, Error), Error);
			const std::string FrameworkPath(ExplicitEngine.ImplicitImportPaths.back());
			const auto CheckHostMacros = [&](FEngineConfig Input, bool Needed)
			{
				Require(Registration.ConfigureEngine(Input, &Bindings, Error), Error);
				const bool Imported = std::any_of(Input.ImplicitImportPaths.begin(), Input.ImplicitImportPaths.end(),
				    [&](const auto Path)
				{
					return PathUtil::Equal(std::string(Path), FrameworkPath);
				});
				Require(Imported == Needed, "GUI host macro demand misclassified");
			};
			auto HostEngine = Options.Engine;
			HostEngine.Defines.push_back("HOST_VALUE=1");
			HostEngine.PredefinedMacros.push_back({"F", {}, false, "7"});
			CheckHostMacros(HostEngine, false);
			HostEngine.Defines.push_back("UI=Gui");
			CheckHostMacros(HostEngine, true);
			HostEngine.Defines.pop_back();
			HostEngine.ImplicitImportPaths.push_back("opaque.vslib");
			CheckHostMacros(HostEngine, true);
			HostEngine.ImplicitImportPaths.clear();
			HostEngine.PredefinedMacros.push_back({"PREFIX", {"value"}, false, "{} value"});
			CheckHostMacros(HostEngine, true);
			HostEngine.PredefinedMacros.pop_back();
			HostEngine.PredefinedMacros.push_back({"IDENTITY", {"x"}, false, "x"});
			CheckHostMacros(HostEngine, true);
			HostEngine.PredefinedMacros.push_back({"JOIN", {"a", "b"}, false, "a ## b"});
			CheckHostMacros(HostEngine, true);
			const auto CheckBinaryMacro = [&](const char* Name, const char* Source, const char* Consumer, bool Needed)
			{
				FCompileOptions Producer;
				VeroScript::Test::Configure(Producer);
				auto Compiled = VeroScriptCompile::CompileSource(Source,
				    PathUtil::ToUtf8(Directory / (std::string(Name) + ".vs")), Producer);
				Require(Compiled.bSuccess, "binary macro fixture: " + Compiled.Error.Message);
				Require(Compiled.Module->PublicMacros.size() == 1, "binary macro fixture lost its export");
				FPackageBuildOptions Package;
				Package.Kind = EPackageKind::Library;
				Package.PackageName = Name;
				Package.bStripDebugInfo = true;
				std::vector<std::uint8_t> Bytes;
				Require(BuildPackage(*Compiled.Module, Package, Bytes, Error), Error);
				FPackageData Decoded;
				Require(ReadPackage(FByteView(Bytes), Decoded, Error) && Decoded.Module &&
				    Decoded.Module->PublicMacros.size() == 1, "binary macro fixture roundtrip failed: " + Error);
				const auto& Original = Compiled.Module->PublicMacros.front();
				const auto& Restored = Decoded.Module->PublicMacros.front();
				Require(Restored.Parameters == Original.Parameters && Restored.bVariadic == Original.bVariadic &&
				    Restored.Body == Original.Body, "binary macro fixture changed its expansion");
				std::ofstream File(Directory / (std::string(Name) + ".vslib"), std::ios::binary);
				File.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
				File.close();
				Require(bool(File), "binary macro fixture write failed");
				CheckDemand(Consumer, Needed);
			};
			CheckBinaryMacro("literal", "#export define VALUE 42\n",
			    "import \"literal.vslib\";int main(){return VALUE;}", false);
			CheckDemand("#include \"literal.vslib\"\nint main(){return VALUE;}", false);
			CheckBinaryMacro("forwarding", "#export define PREFIX(x) {} x\n",
			    "import \"forwarding.vslib\";using namespace VS;void main(){PREFIX(Gui)::Widget::Create();}", true);
			CheckBinaryMacro("variadic", "#export define FORWARD(...) __VA_ARGS__\n",
			    "import \"variadic.vslib\";using namespace VS;void main(){FORWARD(Gui)::Widget::Create();}", true);
			CheckBinaryMacro("scope", "#export define SCOPE ::\n",
			    "import \"scope.vslib\";void main(){VS SCOPE Gui SCOPE Widget SCOPE Create();}", true);
			CheckDemand("#include \"scope.vslib\"\nint main(){return 42;}", true);
			if (Scenario == "SourceDetection")
			{
				std::cout << "GUI source demand detection passed\n";
				return 0;
			}
			const auto CompileOptions = [&]
			{
				FCompileOptions Input;
				VeroScript::Test::Configure(Input);
				Input.StdlibSearchPaths = Engine.StdlibSearchPaths;
				Input.SourceOverlays = Engine.SourceOverlays;
				Input.ImplicitImportPaths = Engine.ImplicitImportPaths;
				Input.ModuleEnvironment = Engine.ModuleEnvironment;
				Input.CompileProcessing = Engine.CompileProcessing;
				Input.ScriptCompileExtensions.TimeoutMilliseconds = Engine.ScriptCompileExtensions.TimeoutMilliseconds;
				Input.ScriptCompileExtensions.MaxInstructions = Engine.ScriptCompileExtensions.MaxInstructions;
				return Input;
			};
			const auto Compile = [&](const std::string& Source, bool NeedsGui)
			{
				std::cout << "GUI demand: framework " << (NeedsGui ? "required" : "absent") << '\n'
				          << std::flush;
				auto Result = VeroScriptCompile::CompileSource(Source, PathUtil::ToUtf8(Directory / "demand.vs"), CompileOptions());
				Require(Result.bSuccess, "demand source compilation: " + Result.Error.Message);
				const auto GuiLoaded = std::any_of(Result.LoadedModulePaths.begin(), Result.LoadedModulePaths.end(),
				    [](const auto& Path)
				{
					return Path.find("__veroscript_gui__") != std::string::npos;
				});
				Require(GuiLoaded == NeedsGui, "GUI framework loaded for an unrelated source, or missing for a GUI source");
			};
			Compile("// VS::Gui @GuiWidget\nint main(){string value=\"Gui @GuiWidget\";return 42;}", false);
			Compile("import \"math.vs\";int main(){return 42;}", false);
			Compile("#include \"math.vs\"\nint main(){return std::clamp_int(42,0,42);}", false);
			Compile("int main(){int Gui=42;return Gui;}", false);
			Compile("using namespace VS::Gui;void main(){Widget w=Widget::Create().Gap(6);assert(w.GetGap()==6);}", true);
			const auto Library = [&](const char* Name, const std::string& Source)
			{
				FCompileOptions Producer;
				VeroScript::Test::Configure(Producer);
				Producer.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
				auto Compiled = VeroScriptCompile::CompileSource(Source,
				    PathUtil::ToUtf8(Directory / (std::string(Name) + ".vs")), Producer);
				Require(Compiled.bSuccess, "binary import fixture: " + Compiled.Error.Message);
				FPackageBuildOptions Package;
				Package.Kind = EPackageKind::Library;
				Package.PackageName = Name;
				Package.bStripDebugInfo = true;
				std::vector<std::uint8_t> Bytes;
				Require(BuildPackage(*Compiled.Module, Package, Bytes, Error), Error);
				std::ofstream File(Directory / (std::string(Name) + ".vslib"), std::ios::binary);
				File.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
				Require(bool(File), "binary import fixture write failed");
			};
			Library("ordinary", "export int answer(){return 42;}");
			Compile("import \"ordinary.vslib\";int main(){return answer();}", false);
			Library("attributes", "export import \"attribute.vs\";"
			                      "export attribute<T> copied<T>(T value){return attribute<T>(value);}");
			Compile("import \"attributes.vslib\";int main(){auto value=copied(42);return value.get();}", false);
			Library("plain-macro", "#export define VALUE 42\n");
			Compile("import \"plain-macro.vslib\";int main(){return VALUE;}", false);
			Compile("#include \"plain-macro.vslib\"\nint main(){return VALUE;}", false);
			Library("ui-macro", "#export define UI VS::Gui\n");
			Compile("import \"ui-macro.vslib\";void main(){UI::Widget w=UI::Widget::Create();}", true);
			const auto Helper = Directory / "helper.vs";
			{
				std::ofstream File(Helper);
				File << "export class DemandBase : public VS::Gui::Widget {}"
				        "export VS::Gui::Widget MakeWidget(){return VS::Gui::Widget::Create().Gap(7);}";
			}
			Compile("import \"helper.vs\";int main(){auto widget=MakeWidget();return 42;}", true);
			Compile("import \"helper.vs\";@GUIWIDGET(Mark=\"demand\")export class DemandCard : public DemandBase {"
			        "public:@GUIPROPERTY std::attribute<int> Count=std::attribute<int>(7);}"
			        "void main(){DemandCard w=DemandCard::Create().Count(9);assert(w.GetCount()==9);}",
			    true);
			{
				std::ofstream File(Directory / "macros.vs");
				File << "#export define UI VS::Gui\n";
			}
			Compile("import \"macros.vs\";void main(){UI::Widget w=UI::Widget::Create();}", true);
			Compile("#if 0\nVS::Gui::Widget unused;\n#endif\nint main(){return 42;}", true);
			{
				std::ofstream File(Directory / "generator.vs");
				File << R"vs(
import "compiler.vs";
import "string.vs";
using callback=fn(std::compiler::context,std::compiler::output)->void;
callback create(){return [](std::compiler::context ctx,std::compiler::output out)->void{
    if(std::strings::ends_with(ctx.module_id(),"demand.vs"))
        out.add_declaration(ctx.top_scope(),"class GeneratedCard : public VS::Gui::Widget {public:int Value=7;};");
};}
export void register_extension(std::compiler::registration reg){
    std::compiler::subscription s=std::compiler::subscription();s.event=std::compiler::event::module;
    std::compiler::processor_definition d=std::compiler::processor_definition();d.id="test.gui.generator";d.version="0.1.1";
    d.phases=array<std::compiler::phase>{std::compiler::phase::types};
    d.operations=array<std::compiler::operation>{std::compiler::operation::add_declaration};
    d.subscriptions=array<std::compiler::subscription>{s};reg.register_processor(d,create);
}
)vs";
			}
			Compile("import compiler \"generator.vs\";void main(){GeneratedCard w=GeneratedCard();"
			        "assert(w.Value==7);w.SetGap(9);assert(w.GetGap()==9);}",
			    true);
			const auto Invalid = VeroScriptCompile::CompileSource("using namespace VS::Gui;\nint main(){return missing_name;}",
			    PathUtil::ToUtf8(Directory / "invalid.vs"), CompileOptions());
			Require(!Invalid.bSuccess && Invalid.Error.Location.Line == 2,
			    "ordinary source diagnostic changed after GUI configuration");
			const auto LegacyMacro = VeroScriptCompile::CompileSource(
			    "int ok = 1;\n  #define_export VALUE 21\nint main(){return VALUE;}",
			    PathUtil::ToUtf8(Directory / "legacy_macro.vs"), CompileOptions());
			Require(!LegacyMacro.bSuccess && LegacyMacro.Error.Location.Line == 2 &&
			        LegacyMacro.Error.Location.Column == 4 &&
			        LegacyMacro.Error.Message.find("#export define") != std::string::npos,
			    "GUI source imports must not swallow #define_export preprocessing error or shift its location");
			const auto MalformedExport = VeroScriptCompile::CompileSource(
			    "#export NAME\nint main(){return 0;}",
			    PathUtil::ToUtf8(Directory / "malformed_export.vs"), CompileOptions());
			Require(!MalformedExport.bSuccess && MalformedExport.Error.Location.Line == 1 &&
			        MalformedExport.Error.Location.Column == 9,
			    "GUI source imports must preserve malformed #export error location");
			// Explicit host opt-in restores the original full import and removes the CLI source processor.
			Require(ConfigureGuiScriptEngine(Engine, Error), Error);
			Require(Engine.ImplicitImportPaths.size() == 1, "explicit GUI configuration lost its framework import");
			if (Engine.CompileProcessing.Registry)
			{
				for (const auto& Processor : Engine.CompileProcessing.Registry->GetProcessors())
				{
					Require(Processor.ProcessorId != "veroscript.gui.source-imports", "explicit GUI kept demand processing");
				}
			}
			Require(Registration.ConfigureEngine(Engine, &Bindings, Error) && Engine.ImplicitImportPaths.size() == 1,
			    "CLI configuration discarded the host's explicit GUI import");
			auto MacroEngine = Options.Engine;
			MacroEngine.Defines.push_back("HOST_VALUE=1");
			Require(Registration.ConfigureEngine(MacroEngine, &Bindings, Error) && MacroEngine.ImplicitImportPaths.empty(),
			    "ordinary host macros implicitly load the GUI framework");
			auto CallerEngine = Options.Engine;
			auto CallerRegistry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Caller;
			Caller.ProcessorId = "test.caller";
			Caller.Version = "1";
			Caller.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
			Caller.Operations = CompileOperationMask(ECompileOperation::SetMetadata);
			Caller.Subscriptions.push_back({ECompileProcessingEvent::Module});
			Caller.Factory = []
			{
				return std::make_unique<FCallerProcessor>();
			};
			Require(CallerRegistry->Register(std::move(Caller), Error), Error);
			CallerRegistry->Freeze();
			CallerEngine.CompileProcessing.Registry = CallerRegistry;
			Require(Registration.ConfigureEngine(CallerEngine, &Bindings, Error) && CallerEngine.ImplicitImportPaths.size() == 1,
			    "caller generators lost conservative GUI import behavior");
		}
		const auto Run = [&](std::size_t Index, std::vector<std::string> Arguments)
		{
			Errors.str("");
			Errors.clear();
			const auto& Command = Registration.Module.Commands.at(Index);
			std::cout << "GUI tools command: " << Command.Name;
			if (!Arguments.empty())
			{
				std::cout << ' ' << Arguments.front();
			}
			std::cout << '\n'
			          << std::flush;
			const int Code = Command.Run(Context, Arguments, Command.UserData);
			if (Code != 0)
			{
				std::cerr << Command.Name << " returned " << Code << ": " << Errors.str();
			}
			return Code;
		};
		if (Selected("Check"))
		{
			Require(Run(0, {"page.vswml"}) == 0, Errors.str());
			Require(Run(0, {"main.vs"}) == 0, Errors.str());
			const auto Notifications = PathUtil::FromUtf8(__FILE__).parent_path().parent_path() /
			    "Examples/Notifications/main.vs";
			Require(Run(0, {PathUtil::ToUtf8(Notifications)}) == 0, Errors.str());
			Require(Run(0, {"page.vswml", "--frames", "1"}) == 2, "check accepted a preview-only option");
		}
		if (Selected("Artifact"))
		{
			#if defined(VEROSCRIPT_WITH_APPLICATION)
			Require(Run(1, {"page.vswml", "--output", "output.vsapp"}) == 0, Errors.str());
			Require(Run(1, {"main.vs", "--output", "main.vs"}) == 2, "compiler accepted overwriting a source file");
			Require(Run(1, {"main.vs", "--output", "plain.vsapp"}) == 0, Errors.str());
			Require(Run(0, {"plain.vsapp"}) == 0, Errors.str());
			Require(Run(2, {"plain.vsapp"}) == 0, Errors.str());
			Require(std::filesystem::file_size(Directory / "output.vsapp") > 100,
			    "GUI compiler did not write its application");
			FModuleEnvironmentDesc HostEnvironment;
			HostEnvironment.EntryOwnerId = "gui-artifact-host";
			HostEnvironment.Scopes.push_back({HostEnvironment.EntryOwnerId, {}});
			HostEnvironment.Bindings = std::make_shared<FHostBindingRegistry>();
			Context.Environment = FModuleEnvironment::Create(std::move(HostEnvironment), Error);
			Require(Context.Environment != nullptr, Error);
			Require(Run(2, {"plain.vsapp"}) == 0,
			    "GUI artifact preview lost the prepared host binding catalog: " + Errors.str());
			Context.Environment.reset();
			#else
			Require(Run(1, {"page.vswml", "--output", "output.vsapp"}) == 2,
			    "GUI compiler wrote an application without container support");
			#endif
			CheckGuiArtifactSinglePassAndWorkload(Directory, Run);
		}
		if (Selected("Host"))
		{
			FPackageData OtherPackage;
			OtherPackage.HostMetadata["test.other-host"] = {1};
			Error = "stale";
			Require(Registration.UseArtifact(OtherPackage, Error) && Error.empty(),
			    "GUI preparation rejected an unrelated application's metadata");
			OtherPackage.HostMetadata["veroscript.gui.contract"] = {1};
			Require(!Registration.UseArtifact(OtherPackage, Error) && Error == "gui.artifact.incompatible_contract",
			    "GUI preparation accepted incompatible GUI metadata");
			Require(Run(2, {"main.vs"}) == 0, Errors.str());
			Require(Run(2, {"main.vs", "--frames", "1"}) == 2, "VS preview ignored its unsupported frame bound");
			std::cout << "GUI tools host hooks\n"
			          << std::flush;
			FHost Host;
			VeroScriptSession Session(Host);
			VeroScript::Test::Configure(Session);
			Require(Registration.RegisterBindings(Session.GetBindingRegistry(), Error), Error);
			FEngineConfig Engine = Options.Engine;
			Require(Registration.ConfigureEngine(Engine, nullptr, Error), Error);
			Session.ApplyConfig(Engine);
			auto Loaded = Session.LoadFile(PathUtil::ToUtf8(Main));
			Require(Loaded.bSuccess, Loaded.Error.Message);
			Require(Session.Run().bSuccess, "host hook execution failed");
		}
		#if defined(VEROSCRIPT_GUI_STATIC_TOOLS)
		const bool bCheckNativeRegistration = Selected("Check");
		#else
		const bool bCheckNativeRegistration = Selected("Check") && !ModulePath.empty();
		#endif
		if (bCheckNativeRegistration)
		{
			std::cout << "GUI tools native registration\n"
			          << std::flush;
			auto Commands = std::make_shared<FCommands>();
			FNativeExtensionLoadOptions Load;
			Load.ExpectedId = "veroscript-gui-tools";
			#if defined(VEROSCRIPT_GUI_STATIC_TOOLS)
			auto Module = QueryNativeExtension(veroscript_gui_tools_query, {}, Error, Load);
			#else
			auto Module = LoadNativeExtension(ModulePath, Error, Load);
			#endif
			Require(Module != nullptr, Error);
			FNativeExtensionRegistrationOptions Input;
			Input.Origin.ProviderId = "gui.tools.test";
			FNativeExtensionRegistry Registry;
			const auto CliRole = NativeExtensionRole(ENativeExtensionRole::CommandLine);
			if (Module->GetDescriptor().Roles != CliRole)
			{
				// Same registration path as the catalog producer, with no CLI
				// service or installed source environment supplied.
				Require(Registry.Add(Module, Input, Error), Error);
				const auto Catalog = Registry.GetBindings();
				Require(Catalog->FindType("VS.Gui.__NativeWidget") &&
				    Catalog->FindType("VS.Image.Bitmap") && Catalog->FindType("VS.Font.Face"),
				    "packaged GUI adapter did not publish its native declarations");
				Require(Registry.GetProcessors()->GetProcessors().size() >= 2 && !Registry.GetProviders().empty(),
				    "packaged GUI adapter did not publish compiler and application capabilities");
			}
			else
			{
				FNativeExtensionServiceBinding CliBinding;
				CliBinding.Id = CommandLineServiceId;
				CliBinding.Version = CommandLineServiceVersion;
				CliBinding.Service = Commands;
				Input.Services.push_back(std::move(CliBinding));
				FNativeExtensionServiceBinding ToolBinding;
				ToolBinding.Id = ToolServiceId;
				ToolBinding.Version = ToolServiceVersion;
				ToolBinding.Service = Service;
				Input.Services.push_back(std::move(ToolBinding));
				Require(Registry.Add(Module, Input, Error), Error);
				Require(Commands->Module.Commands.size() == 3, "native GUI adapter lost its commands");
				const auto& Check = Commands->Module.Commands[0];
				Require(Check.Run(Context, {"page.vswml"}, Check.UserData) == 0, Errors.str());
				Commands->Module = {}; // Borrowed module state is released after its descriptor.
			}
		}
		if (Scenario == "All")
		{
			std::cout << "GUI offline tasks, host hooks and native CLI forwarding passed\n";
		}
		else
		{
			std::cout << "GUI tools " << Scenario << " scenario passed\n";
		}
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
