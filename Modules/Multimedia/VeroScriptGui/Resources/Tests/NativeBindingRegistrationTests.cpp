// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Bindings/VeroScriptGuiScriptInternal.h"
#include "Compilation/VeroScriptGuiCompilerRegistration.h"
#include "VeroScriptNativeExtensionLoader.h"
#if defined(VEROSCRIPT_WITH_APPLICATION)
#include "Tools/VeroScriptGuiArtifact.h"
#include "VeroScriptApplication.h"
#include "VeroScriptGuiContext.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptNativeScriptServices.h"
#include "VeroScriptPath.h"
#include <filesystem>
#endif
#include <algorithm>
#include <cstring>
#include <iostream>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui::ScriptBindings;
	using FRegistration = std::shared_ptr<FBridge>;

	void* VEROSCRIPT_EXTENSION_CALL Register(const void* Input, char* Output, std::uint32_t Capacity)
	{
		auto Bridge = std::make_unique<FRegistration>(std::make_shared<FBridge>());
		std::string Error;
		auto& Host = *const_cast<INativeExtensionHost*>(static_cast<const INativeExtensionHost*>(Input));
		if (RegisterBindings(Host, *Bridge, Error) && Gui::RegisterGuiCompiler(Host, {}, Error)
#if defined(VEROSCRIPT_WITH_APPLICATION)
		    && Gui::RegisterGuiApplicationPreparation(Host, Error)
#endif
		    ) return Bridge.release();
		if (Output && Capacity)
		{
			const auto Count = std::min<std::size_t>(Error.size(), Capacity - 1);
			std::memcpy(Output, Error.data(), Count);
			Output[Count] = '\0';
		}
		return nullptr;
	}

	void VEROSCRIPT_EXTENSION_CALL Destroy(void* Registration)
	{
		delete static_cast<FRegistration*>(Registration);
	}

	std::uint32_t VEROSCRIPT_EXTENSION_CALL Query(std::uint32_t Version, std::uint32_t Size, void* Output)
	{
		if (Version != NativeExtensionApiVersion || Size != sizeof(FNativeExtensionDescriptor) || !Output) return 0;
		FNativeExtensionDescriptor Descriptor;
		const auto Abi = BuildNativeExtensionAbi();
		const auto* Platform = GetHostPlatformInfo().Platform;
		if (Abi.size() >= sizeof(Descriptor.Abi) || std::strlen(Platform) >= sizeof(Descriptor.Platform)) return 0;
		std::memcpy(Descriptor.Abi, Abi.c_str(), Abi.size() + 1);
		std::memcpy(Descriptor.Platform, Platform, std::strlen(Platform) + 1);
		std::memcpy(Descriptor.CoreBuild, VEROSCRIPT_CORE_IMPLEMENTATION_ID, sizeof(VEROSCRIPT_CORE_IMPLEMENTATION_ID));
		std::memcpy(Descriptor.Id, "gui-binding-registration-test", sizeof("gui-binding-registration-test"));
		std::memcpy(Descriptor.Version, Gui::Version, sizeof(Gui::Version));
		Descriptor.Roles = NativeExtensionRole(ENativeExtensionRole::Bindings) |
		    NativeExtensionRole(ENativeExtensionRole::Compiler);
#if defined(VEROSCRIPT_WITH_APPLICATION)
		Descriptor.Roles |= NativeExtensionRole(ENativeExtensionRole::Provider);
#endif
		Descriptor.Create = Register;
		Descriptor.Destroy = Destroy;
		std::memcpy(Output, &Descriptor, sizeof(Descriptor));
		return Version;
	}

	void Require(bool Result, const std::string& Error)
	{
		if (!Result) throw std::runtime_error(Error);
	}

	struct FInvoker final : IScriptCallInvoker
	{
		std::shared_ptr<const void> Owner = std::make_shared<int>(0);
		std::uint64_t Generation = 1;
		const INativeServiceEnvironment* Services = nullptr;
		const INativeServiceEnvironment* GetNativeServiceEnvironment() const noexcept override { return Services; }
		bool InvokeCallable(const FFunctionHandle&, std::vector<FValue>&, FValue&, std::string&) override
		{
			return false;
		}
		bool InvokeFunction(std::string_view, std::vector<FValue>&, FValue&, std::string&) override
		{
			return false;
		}
		std::uint64_t GetProgramGeneration() const override { return Generation; }
		std::shared_ptr<const void> GetProgramOwner() const override { return Owner; }
	};

	void CheckExecutionState()
	{
		FBridge Bridge;
		FInvoker First, Second;
		{
			FNativeBindingScope Outer(Bridge, &First);
			FInvokerScope Invoke(Bridge, &First);
			Bridge.Runtime().BindingBatchDepth = 1;
			{
				FNativeBindingScope Inner(Bridge, &Second);
				Require(!Bridge.Runtime().BindingBatchDepth && !Bridge.Runtime().Invoker,
				    "shared registration leaked state to another execution");
			}
			Require(Bridge.Runtime().BindingBatchDepth == 1 && Bridge.Runtime().Invoker == &First,
			    "nested native execution did not restore the outer binding state");
		}
		{
			FNativeBindingScope Subsequent(Bridge, &First);
			Require(Bridge.Runtime().BindingBatchDepth == 1 && !Bridge.Runtime().Invoker,
			    "binding invocation was retained beyond its call");
		}
		++First.Generation;
		FNativeBindingScope Reloaded(Bridge, &First);
		Require(!Bridge.Runtime().BindingBatchDepth, "reloaded program inherited stale binding state");
	}

	void CheckCompiler(const FNativeExtensionRegistry& Registry)
	{
		const auto Catalog = Registry.GetBindings();
		const auto& Annotations = Catalog->GetAnnotations();
		Require(std::any_of(Annotations.begin(), Annotations.end(), [](const auto& Annotation)
		{
			return Annotation.Name == "@GuiWidget" && !Annotation.CaseSensitive;
		}), "case-insensitive GUI annotation was not registered");
		const auto Processors = Registry.GetProcessors();
		const auto& Entries = Processors->GetProcessors();
		const auto Markup = std::find_if(Entries.begin(), Entries.end(), [](const auto& Entry)
		{
			return Entry.ProcessorId == "veroscript.gui.markup";
		});
		Require(Entries.size() == 2 && Markup != Entries.end(), "GUI compile processors were not registered");
		const std::vector<FAnnotationDeclarationView> Declarations;
		const FSourceMetadataSnapshot Metadata;
		FSourceDocument Source;
		Source.Id = Source.ModuleId = "fixture.vswml";
		Source.Text = "<Widget><script>public: double Count=3;</script><Widget bind:gap=\"{ Count }\"/></Widget>";
		FCompileProcessingContext Context{ECompileProcessingPhase::RawSource, ECompileProcessingEvent::Module,
		    0, Source.ModuleId, {}, nullptr, nullptr, nullptr, nullptr, &Source, Declarations, Metadata,
		    {}, {}, nullptr, {}, {}, nullptr};
		FCompileProcessingOutput Generated;
		Markup->Factory()->Process(Context, Generated);
		const auto& Operations = Generated.GetOperations();
		Require(Generated.GetDiagnostics().empty() && Operations.size() == 1 &&
		    Operations.front().Kind == ECompileOperation::EditSource &&
		    Operations.front().EditRange.SourceId == Source.Id &&
		    Operations.front().EditRange.End == Source.Text.size() && !Operations.front().SourceMappings.empty(),
		    "ML processing did not submit the mapped source edit to the native host");

		Source.Text = "<Widget><";
		FCompileProcessingOutput Rejected;
		Markup->Factory()->Process(Context, Rejected);
		Require(Rejected.GetOperations().empty() && !Rejected.GetDiagnostics().empty(),
		    "ML processing did not report the diagnostic to the native host");
	}

#if defined(VEROSCRIPT_WITH_APPLICATION)
	void CheckPreparation(const FNativeExtensionRegistry& Registry)
	{
		std::string Error;
		const auto Providers = Registry.GetProviders();
		auto Instance = CreateNativeService(Providers, Application::ApplicationPreparationServiceId, "gui",
		    Application::ApplicationPreparationContractId, Application::ApplicationPreparationContractVersion,
		    {}, Error);
		Require(Instance != nullptr, Error);
		auto& Preparation = *static_cast<Application::IApplicationPackagePreparation*>(Instance->Get());
		FPackageData Package;
		Require(!Preparation.Prepare(Package, Error) && !Gui::GetPreparedGuiArtifactServices(Preparation),
		    "malformed GUI artifact published preparation state");
		const auto Contract = std::string(Gui::ContractId) + ':' + Gui::ContractVersion;
		Package.HostMetadata[Gui::GuiArtifactContractKey] = {Contract.begin(), Contract.end()};
		auto& Manifest = Package.HostMetadata["veroscript.gui.resources"];
		for (const std::string_view Text : {"veroscript.gui.resources:2", "fixture@1", "resource", "local.png",
		         "asset", "local.png", "0"})
		{
			Manifest.insert(Manifest.end(), {static_cast<std::uint8_t>(Text.size()), 0, 0, 0});
			Manifest.insert(Manifest.end(), Text.begin(), Text.end());
		}
		Package.HostMetadata["veroscript.gui.asset.0"] = {3, 7, 11};
		Require(Preparation.Prepare(Package, Error), Error);
		const auto* Services = Gui::GetPreparedGuiArtifactServices(Preparation);
		std::string Identity;
		std::vector<std::uint8_t> Bytes;
		Require(Services && Services->ResolveResourceReference("fixture@1/entry.vs", "local.png", Identity, Error) &&
		    Services->ReadResource(Identity, Bytes, Error) && Bytes == std::vector<std::uint8_t>{3, 7, 11},
		    "application preparation did not expose the app's embedded resource: " + Error);
		Require(!Preparation.Prepare(Package, Error), "prepared resource state must be immutable");
	}

	class FStyleBackend final : public Gui::IBackendContext
	{
	public:
		Gui::FCapabilities GetCapabilities() const noexcept override { return {true}; }
		bool Synchronize(const Gui::FViewport&, const std::vector<Gui::FBackendNode>& Value, std::string&) override
		{
			Nodes = Value;
			return true;
		}
		bool Update(double, std::vector<Gui::FLayoutBox>& Boxes, std::string&) override
		{
			for (const auto& Node : Nodes) Boxes.push_back({Node.Id, {0, 0, 100, 100}, {0, 0, 100, 100}});
			return true;
		}
		bool Render(bool& Presented, std::string&) override { Presented = false; return true; }
		bool Close(std::string&) override { return true; }

	private:
		std::vector<Gui::FBackendNode> Nodes;
	};

	void CheckStyleEnvironmentIsolation(const FNativeExtensionRegistry& Registry)
	{
		std::string Error;
		const auto Catalog = Registry.GetBindings();
		const auto* Type = Catalog->FindType(TypeNames[0]);
		Require(Type != nullptr, "missing GUI widget registration for style isolation");
		const auto Attach = std::find_if(Type->Members.begin(), Type->Members.end(), [](const auto& Member)
		{
			return Member.Name == "AttachStyleSheet" && Member.Kind == EHostMemberKind::Method;
		});
		Require(Attach != Type->Members.end() && Attach->Callback, "missing registered style attachment");
		const auto Absolute = PathUtil::ToUtf8(std::filesystem::absolute("gui-style-external.png").lexically_normal());
		const auto Css = "#part { background-image: url(image.png); } #part.external { background-image: url(\"" +
		    Absolute + "\"); }";
		std::array<std::shared_ptr<Gui::FWidget>, 2> Widgets;
		std::array<std::shared_ptr<Gui::FContext>, 2> Contexts;
		for (std::size_t I = 0; I < Widgets.size(); ++I)
		{
			FModuleEnvironmentDesc Description;
			Description.EntryOwnerId = "gui-native-fixture";
			Description.Scopes.push_back({Description.EntryOwnerId, {}});
			Description.ServiceProviders = Registry.GetProviders();
			auto Environment = FModuleEnvironment::Create(std::move(Description), Error);
			Require(Environment != nullptr, "style environment: " + Error);
			std::string Choice;
			FBackendSelectionResult Selection;
			auto Instance = Environment->ResolveSharedNativeService(Application::ApplicationPreparationServiceId, "gui",
			    Application::ApplicationPreparationContractId, Application::ApplicationPreparationContractVersion,
			    Choice, Selection, Error);
			Require(Instance != nullptr, "style application preparation: " + Error);
			FPackageData Package;
			const auto Contract = std::string(Gui::ContractId) + ':' + Gui::ContractVersion;
			Package.HostMetadata[Gui::GuiArtifactContractKey] = {Contract.begin(), Contract.end()};
			auto& Manifest = Package.HostMetadata["veroscript.gui.resources"];
			const std::string Scope = I == 0 ? "style-a@1" : "style-b@1";
			for (const std::string_view Field : {"veroscript.gui.resources:2", Scope.c_str(), "module",
			         "same-style.vswcss", "styles/theme.vswcss", "resource", "styles/image.png",
			         "asset", "styles/image.png", "0"})
			{
				Manifest.insert(Manifest.end(), {static_cast<std::uint8_t>(Field.size()), 0, 0, 0});
				Manifest.insert(Manifest.end(), Field.begin(), Field.end());
			}
			Package.HostMetadata["veroscript.gui.asset.0"] = {static_cast<std::uint8_t>(I + 1)};
			auto& Preparation = *static_cast<Application::IApplicationPackagePreparation*>(Instance->Get());
			Require(Preparation.Prepare(Package, Error), "style application manifest: " + Error);
			Widgets[I] = Gui::FWidget::Create();
			Require(Widgets[I]->SetDeclarationScope(1, Error) && Widgets[I]->SetId("part", Error), Error);
			// Invoke the registered binding with its actual native receiver payload.
			FWidgetView Receiver{Widgets[I], {}};
			std::array<FValue, 4> Arguments{FValue{}, std::int64_t{1}, std::string("same-style.vswcss"), Css};
			FInvoker Invoker;
			Invoker.Services = Environment.get();
			FNativeCallContext Call;
			Call.Args = Arguments.data();
			Call.ArgCount = Arguments.size();
			Call.HostThis = &Receiver;
			Call.UserData = Attach->UserData;
			Call.ScriptInvoker = &Invoker;
			FValue Ignored;
			Require(Attach->Callback(Call, Ignored, Error), "registered style attachment: " + Error);
			Contexts[I] = Gui::FContext::Create(std::make_unique<FStyleBackend>(), {100, 100, 1}, Error);
			Require(Contexts[I] && Contexts[I]->SetRoot(Widgets[I], Error), "style context: " + Error);
		}
		// CSS URLs resolve after both invokers and local preparation/environment owners leave scope.
		for (std::size_t I = 0; I < Widgets.size(); ++I)
		{
			Require(Contexts[I]->Update(0, Error), "delayed style resolution: " + Error);
			Gui::FPropertyValue Value;
			const std::string Scope = I == 0 ? "style-a@1" : "style-b@1";
			const auto Expected = "url(\"veroscript.gui.baked:" + Scope + "/styles/image.png\")";
			Require(Widgets[I]->Get(Gui::EProperty::BackgroundImage, Value, Error) &&
			    std::get<std::string>(Value) == Expected, "same stylesheet crossed application environments: " + Error);
			Require(Widgets[I]->SetClass("external", true, Error) && Contexts[I]->Update(1, Error), Error);
			Require(Widgets[I]->Get(Gui::EProperty::BackgroundImage, Value, Error) &&
			    std::get<std::string>(Value) == "url(\"" + Absolute + "\")", "absolute CSS file identity changed: " + Error);
			Require(Contexts[I]->Close(Error), Error);
		}
	}

	void CheckGui01LegacyFallbackAndProjectionConflicts()
	{
		// 1. Legacy 0.3.1 service fallback vs single-pass path must produce byte-for-byte identical output.
		const std::string EntryPath = "C:/gui01-native-test/app/main.vs";
		auto Compiled = VeroScriptCompile::CompileSource(
		    "int gCount = 5;\n"
		    "int main() { return gCount; }\n",
		    EntryPath);
		Require(Compiled.bSuccess && Compiled.Module, "GUI-01 legacy fallback compile failed");
		Compiled.Module->StringPool.push_back("veroscript.gui.module:C:/gui01-native-test/app/sub/page.vswml");

		FPackageBuildOptions Package;
		Package.Kind = EPackageKind::Application;
		Package.PackageName = "gui01.legacy.compare";
		Package.PackageVersion = 4;
		Package.bStripDebugInfo = true;

		std::vector<std::uint8_t> SinglePassBytes, LegacyBytes;
		std::string Error;
		Gui::ResetGuiArtifactWorkloadCounters();
		ResetPackageWorkloadCounters();
		Require(Gui::BuildGuiArtifact(Compiled, Package, SinglePassBytes, Error),
		    "GUI-01 single-pass BuildGuiArtifact failed: " + Error);
		const auto SinglePassStats = Gui::GetGuiArtifactWorkloadCounters();
		Require(SinglePassStats.IntermediatePackageEncodes == 0 &&
		        SinglePassStats.IntermediatePackageDecodes == 0 &&
		        SinglePassStats.FinalPackageEncodes == 1 &&
		        SinglePassStats.LegacyFallbackBuilds == 0,
		    "GUI-01 single-pass path counters mismatch");

		Gui::ResetGuiArtifactWorkloadCounters();
		ResetPackageWorkloadCounters();
		Require(Gui::BuildGuiArtifactWithLegacyPackageService(Compiled, Package, LegacyBytes, Error),
		    "GUI-01 legacy 0.3.1 fallback BuildGuiArtifact failed: " + Error);
		const auto LegacyStats = Gui::GetGuiArtifactWorkloadCounters();
		Require(LegacyStats.LegacyFallbackBuilds == 1 &&
		        LegacyStats.IntermediatePackageEncodes == 1 &&
		        LegacyStats.IntermediatePackageDecodes == 1 &&
		        LegacyStats.FinalPackageEncodes == 1 &&
		        LegacyBytes == SinglePassBytes,
		    "GUI-01 legacy 0.3.1 fallback must produce identical bytes to single-pass path");

		// 2. Projection base conflict & slot mismatch must be explicitly rejected.
		FBytecodeModule Portable;
		Portable.EntryModulePath = "<vslib:pkg:module-entry>";
		FBytecodeFunction Fn0, Fn1;
		Fn0.ModulePath = "<vslib:pkg:module-shared>";
		Fn1.ModulePath = "<vslib:pkg:module-shared>";
		Portable.Functions.push_back(Fn0);
		Portable.Functions.push_back(Fn1);

		// Two different original relative bases projecting to the SAME packaged path -> conflict!
		FPackagePathProjection ConflictProjection;
		ConflictProjection.Entry = {EntryPath, Portable.EntryModulePath};
		ConflictProjection.Functions = {
		    {"C:/gui01-native-test/app/a.vs", "<vslib:pkg:module-shared>"},
		    {"C:/gui01-native-test/app/b.vs", "<vslib:pkg:module-shared>"}
		};
		Require(!Gui::ValidateGuiArtifactPathProjectionForTest(Portable, ConflictProjection, EntryPath, {}, Error) &&
		        Error.rfind("gui.artifact.module_base_conflict:", 0) == 0,
		    "GUI-01 base conflict was not rejected: " + Error);

		// Same original relative base projecting to the same packaged path -> deduplicated, succeeds!
		FPackagePathProjection DedupProjection;
		DedupProjection.Entry = {EntryPath, Portable.EntryModulePath};
		DedupProjection.Functions = {
		    {"C:/gui01-native-test/app/a.vs", "<vslib:pkg:module-shared>"},
		    {"C:/gui01-native-test/app/a.vs", "<vslib:pkg:module-shared>"}
		};
		Require(Gui::ValidateGuiArtifactPathProjectionForTest(Portable, DedupProjection, EntryPath, {}, Error),
		    "GUI-01 identical mapping deduplication failed: " + Error);

		// Framework vs non-framework projecting to the same packaged path -> conflict!
		FPackagePathProjection FrameworkConflictProjection;
		FrameworkConflictProjection.Entry = {EntryPath, Portable.EntryModulePath};
		FrameworkConflictProjection.Functions = {
		    {"veroscript.gui.framework/Widget.vs", "<vslib:pkg:module-shared>"},
		    {"C:/gui01-native-test/app/a.vs", "<vslib:pkg:module-shared>"}
		};
		Require(!Gui::ValidateGuiArtifactPathProjectionForTest(Portable, FrameworkConflictProjection, EntryPath, {}, Error) &&
		        Error.rfind("gui.artifact.module_base_conflict:", 0) == 0,
		    "GUI-01 framework vs non-framework conflict was not rejected: " + Error);

		// Slot mismatch (packaged path in projection does not match portable module slot) -> rejected!
		FPackagePathProjection SlotMismatchProjection = DedupProjection;
		SlotMismatchProjection.Functions[1].PackagedPath = "<vslib:pkg:module-other>";
		Require(!Gui::ValidateGuiArtifactPathProjectionForTest(Portable, SlotMismatchProjection, EntryPath, {}, Error) &&
		        Error == "gui.artifact.module_mapping_mismatch",
		    "GUI-01 slot mismatch was not rejected: " + Error);

		// Empty/non-empty mismatch -> rejected!
		FPackagePathProjection EmptyMismatchProjection = DedupProjection;
		EmptyMismatchProjection.Functions[0].OriginalPath.clear();
		Require(!Gui::ValidateGuiArtifactPathProjectionForTest(Portable, EmptyMismatchProjection, EntryPath, {}, Error) &&
		        Error == "gui.artifact.module_mapping_mismatch",
		    "GUI-01 empty original path with non-empty packaged path was not rejected: " + Error);
	}

#endif
} // namespace

int main()
{
	try
	{
		CheckExecutionState();
		std::string Error;
		std::weak_ptr<const FLoadedNativeExtension> Lifetime;
		FValue Value;
		{
			auto Extension = QueryNativeExtension(Query, {}, Error);
			Require(Extension != nullptr, Error);
			Lifetime = Extension;
			FNativeExtensionRegistry Registry;
			FNativeExtensionRegistrationOptions Options;
			Options.Origin.ProviderId = "gui-native-fixture";
			Require(Registry.Add(std::move(Extension), std::move(Options), Error), Error);
			CheckCompiler(Registry);
#if defined(VEROSCRIPT_WITH_APPLICATION)
			CheckPreparation(Registry);
			CheckStyleEnvironmentIsolation(Registry);
			CheckGui01LegacyFallbackAndProjectionConflicts();
#else
			std::cout << "Application style environment isolation not covered: Application support disabled\n";
#endif
			const auto Catalog = Registry.GetBindings();
			const auto* Type = Catalog->FindType(TypeNames[0]);
			Require(Type != nullptr, "missing GUI widget registration");
			const auto Constructor = std::find_if(Type->Members.begin(), Type->Members.end(), [](const auto& Member)
			{
				return Member.Kind == EHostMemberKind::Constructor && Member.ParamTypes.empty();
			});
			Require(Constructor != Type->Members.end() && Constructor->Callback, "missing GUI widget constructor");
			FNativeCallContext Call;
			Call.UserData = Constructor->UserData;
			FInvoker PublishedProgram;
			Call.ScriptInvoker = &PublishedProgram;
			bool Created = false;
			std::thread ProgramThread([&]
			{
				FValue Widget;
				Created = Constructor->Callback(Call, Widget, Error) && Gui::GetScriptWidget(Widget, Error);
			});
			ProgramThread.join();
			Require(Created, "the published GUI environment must accept a program on its owner thread: " + Error);
			Require(!Constructor->Callback(Call, Value, Error) && Error == "gui.wrong_thread",
			    "a GUI program must reject calls from a different thread");
			Call.ScriptInvoker = nullptr;
			Require(!Constructor->Callback(Call, Value, Error) && Error == "gui.script_invoker_missing",
			    "GUI widget observation requires an executing program");
			FInvoker LocalProgram;
			Call.ScriptInvoker = &LocalProgram;
			Error.clear();
			Require(Constructor->Callback(Call, Value, Error), Error);
			const auto* Handle = std::get_if<FHostObjectHandle>(&Value);
			Require(Handle && *Handle && (*Handle)->PayloadOwner && (*Handle)->ProviderIdentity,
				"the binding must create native objects through the host");
		}
		Require(!Lifetime.expired(), "the returned GUI widget must retain its registration");
		Require(Gui::GetScriptWidget(Value, Error) != nullptr, Error);
		Value = FValue{};
		Require(Lifetime.expired(), "the registration outlived the last GUI handle");
		std::cout << "GUI native bindings, compiler registration and host ownership passed\n";
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
