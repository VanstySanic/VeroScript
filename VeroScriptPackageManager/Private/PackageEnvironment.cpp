// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "PackageInstalledInternal.h"
#include "VeroScriptAst.h"
#include "VeroScriptPackageCommandLine.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptVmBackendLoader.h"
#include "VeroScriptNativeExtensionLoader.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptScriptFragment.h"
#include <algorithm>
#include <array>
#include <fstream>
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace VeroScript::Packages
{
	using namespace Detail;
	std::string NativeProviderId(const std::string& Package, const std::string& Module,
	    const std::string& Sha)
	{
		if (!Name(Package) || !Name(Module) || !Digest(Sha))
		{
			throw std::invalid_argument("invalid native provider identity");
		}
		return "native." + Id(J{{"package", Package}, {"module", Module}, {"sha256", Sha}});
	}

	namespace
	{
		using FAnalysisImports = std::map<std::string, std::string, std::less<>>;

		using FAnalysisFormatClaims = std::map<std::string, std::vector<std::pair<std::string, std::string>>>;

		void ClaimAnalysisFormats(FAnalysisFormatClaims& Claims, const FInstalledPackage& Package,
		    const J& Formats, const FModuleEnvironment& Environment)
		{
			for (auto Format = Formats.begin(); Format != Formats.end(); ++Format)
			{
				auto& Owners = Claims[Format.key()];
				for (const auto& Claim : Owners)
				{
					const auto& Owner = Claim.first;
					const auto& Name = Claim.second;
					const auto& Scopes = Environment.GetDescription().Scopes;
					const bool Overlap = std::any_of(Scopes.begin(), Scopes.end(), [&](const auto& Scope)
					{
						return Environment.CanAccessOwner(Scope.Id, Owner) &&
						    Environment.CanAccessOwner(Scope.Id, Package.TextDomain);
					});
					if (Overlap)
						Fail("analysis-source-extension-conflict",
						    Format.key() + " is claimed by analysis compilers in " + Name + " and " + Package.Name,
						    Package.Name);
				}
				Owners.emplace_back(Package.TextDomain, Package.Name);
			}
		}

		class FFrameworkAnalysisProcessor final : public ICompileProcessor
		{
		public:
			FFrameworkAnalysisProcessor(std::unique_ptr<ICompileProcessor> Processor,
			    std::shared_ptr<const FModuleEnvironment> Environment, std::string Owner)
			    : Processor(std::move(Processor)), Environment(std::move(Environment)), Owner(std::move(Owner)) {}

			void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
			{
				if (Snapshot != Context.Snapshot)
				{
					Declarations.clear();
					std::map<std::string_view, bool> Modules;
					if (const auto* Program = Context.Program)
					{
						for (const auto& Module : Program->PackageSourceModules)
						{
							if (Module.bFromPackage && !Module.SourceOwnerId.empty())
								Modules.try_emplace(Module.ModulePath, Module.SourceOwnerId == Owner);
						}
						for (const auto& [Module, SourceOwner] : Program->ModuleSourceOwners)
							Modules.try_emplace(Module, SourceOwner == Owner);
					}
					for (const auto& Declaration : Context.Declarations)
					{
						if (Context.CheckCancelled) Context.CheckCancelled();
						const auto [Module, Inserted] = Modules.try_emplace(Declaration.ModulePath, false);
						if (Inserted) Module->second = Environment->GetSourceOwner(Declaration.ModulePath) == Owner;
						if (Module->second) Declarations.push_back(Declaration);
					}
					Snapshot = Context.Snapshot;
				}
				// The framework needs its complete schema, but other modules must not contribute annotations.
				const FCompileProcessingContext Framework{Context.Phase, Context.Event, Context.Snapshot,
				    Context.ModuleId, Context.EventId, Context.Declaration, Context.Annotation, Context.Comment,
				    Context.Syntax, Context.Source, Declarations, Context.SourceMetadata, Context.CheckCancelled,
				    Context.ReadDependency, Context.Program, Context.ReadResource, Context.ResourceRequester, Context.Blocks};
				Processor->Process(Framework, Output);
			}

		private:
			std::unique_ptr<ICompileProcessor> Processor;
			std::shared_ptr<const FModuleEnvironment> Environment;
			std::string Owner;
			std::optional<std::uint64_t> Snapshot;
			std::vector<FAnnotationDeclarationView> Declarations;
		};

		bool DescribeAnalysisCompiler(const FCoreEnvironmentOptions::FAnalysisCompiler& Compiler,
		    const FInstalledPackage& Package, const J& Entry, const std::string& Provider,
		    const std::shared_ptr<const FModuleEnvironment>& Environment, std::vector<FCompileProcessorDesc>& Processors,
		    std::string& Error, const FWork& Work, bool bFrameworkOnly = false)
		{
			const auto& Formats = Entry.at("sourceExtensions");
			const auto* Framework = Environment->FindModule(Compiler.FrameworkModule);
			if (Package.Version != Compiler.Version || Entry.at("componentVersion") != Compiler.Version ||
			    Formats.size() != 1 || !Formats.contains(Compiler.SourceExtension) ||
			    !Framework || Framework->OwnerId != Package.TextDomain ||
			    Framework->ContentIdentity != Compiler.FrameworkContentIdentity)
			{
				Error = "The installed package does not match the host compiler's framework identity.";
				return false;
			}
			Work.Check();
			std::vector<FCompileProcessorDesc> Descriptions;
			const auto& Describe = bFrameworkOnly ? Compiler.DescribeFramework : Compiler.Describe;
			if (!Describe(*Framework, Descriptions, Error)) return false;
			Work.Check();
			for (auto& Description : Descriptions)
			{
				Description.Origin.ProviderId = bFrameworkOnly ? Package.TextDomain : Provider;
				Description.ConfigurationKey += ':' + Framework->ContentIdentity;
				if (bFrameworkOnly)
				{
					Description.Origin.bExported = false;
					Description.ConfigurationKey += ":framework";
					if (Description.Factory)
					{
						Description.Factory = [Factory = std::move(Description.Factory), Environment,
						    Owner = Package.TextDomain]() -> std::unique_ptr<ICompileProcessor>
						{
							auto Processor = Factory();
							if (!Processor) return {};
							return std::make_unique<FFrameworkAnalysisProcessor>(std::move(Processor), Environment, Owner);
						};
					}
				}
				Processors.push_back(std::move(Description));
			}
			return true;
		}

		FAnalysisImports BuildAnalysisImports(const J& Declarations)
		{
			FAnalysisImports Result;
			for (auto Item = Declarations.begin(); Item != Declarations.end(); ++Item)
			{
				auto& Source = Result[Item.key()];
				for (const auto& Module : *Item)
					Source += "export import " + Module.dump() + ";\n";
			}
			return Result;
		}

		class FAnalysisSourceProcessor final : public ICompileProcessor
		{
		public:
			FAnalysisSourceProcessor(std::string Package, std::string Owner, std::string Failure, FAnalysisImports Formats,
			    FAnalysisImports SourceImports, std::shared_ptr<const FModuleEnvironment> Environment)
			    : Package(std::move(Package)), Owner(std::move(Owner)), Failure(std::move(Failure)), Formats(std::move(Formats)),
			      SourceImports(std::move(SourceImports)), Environment(std::move(Environment)) {}

			void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
			{
				if (!Context.Source) return;
				const auto& File = Context.ModuleId;
				const auto SourceOwner = Environment->GetSourceOwner(File);
				if (!Environment->CanAccessOwner(SourceOwner, Owner)) return;
				FSourceRange Range;
				Range.SourceId = Context.Source->Id;
				Range.End = Context.Source->Text.size();
				const auto Extension = PathUtil::ToUtf8(PathUtil::FromUtf8(File).extension());
				if (const auto Format = Formats.find(Extension); Format != Formats.end())
				{
					FScriptError Error;
					Error.MessageId = "package.analysis.source_processor_unavailable";
					Error.Message = "Package " + Package + " processes " + Extension +
					    " in the CLI build. Native compiler processors are unavailable in package analysis.";
					if (!Failure.empty()) Error.Message += " " + Failure;
					if (!Format->second.empty())
					{
						Output.EditSource(std::move(Range), Format->second);
						Error.Severity = ECompileDiagnosticSeverity::Warning;
						Error.Message += " Public declarations are available.";
					}
					Error.Location = FSourceLocation{File, 1, 1};
					Error.bPhysicalLocation = true;
					Output.ReportDiagnostic(std::move(Error));
					return;
				}
				if (SourceOwner == Owner || Extension != ".vs" || SourceImports.empty() ||
				    std::none_of(SourceImports.begin(), SourceImports.end(), [&](const auto& Import)
				    {
					    return Context.Source->Text.find(Import.first) != std::string::npos;
				    })) return;
				if (Context.CheckCancelled) Context.CheckCancelled();
				const auto Tokens = TokenizeScript(Context.Source->Text, File);
				std::set<std::string_view> Imports;
				for (const auto& Token : Tokens.Tokens)
				{
					if (Token.Kind != ETokenKind::Identifier) continue;
					const auto Import = SourceImports.find(Token.Lexeme);
					if (Import != SourceImports.end()) Imports.insert(Import->second);
				}
				if (Imports.empty()) return;
				std::string Projection = "\n\n";
				for (const auto Source : Imports) Projection += Source;
				Range.Begin = Range.End;
				Output.EditSource(std::move(Range), std::move(Projection));
			}

		private:
			std::string Package;
			std::string Owner, Failure;
			FAnalysisImports Formats, SourceImports;
			std::shared_ptr<const FModuleEnvironment> Environment;
		};

		FCompileProcessorDesc MakeAnalysisSourceProcessor(const std::string& Provider,
		    const FInstalledPackage& Package, const J& Entry,
		    const std::shared_ptr<const FModuleEnvironment>& Environment, std::string Failure)
		{
			const auto Extensions = Entry.value("sourceExtensions", J::object());
			const auto SourceImports = Entry.value("analysisImports", J::object());
			FCompileProcessorDesc Processor;
			Processor.Origin.ProviderId = Provider;
			Processor.ProcessorId = "package-analysis:" + Provider;
			Processor.Version = "1";
			Processor.ConfigurationKey = J{Extensions, SourceImports, Failure}.dump();
			Processor.Phases = CompilePhaseMask(ECompileProcessingPhase::RawSource);
			Processor.Operations = CompileOperationMask(ECompileOperation::EditSource);
			Processor.Subscriptions.push_back({ECompileProcessingEvent::Module});
			Processor.Factory = [Name = Package.Name, Owner = Package.TextDomain, Environment,
			    Failure = std::move(Failure), Formats = BuildAnalysisImports(Extensions),
			    Imports = BuildAnalysisImports(SourceImports)]()
			{
				return std::make_unique<FAnalysisSourceProcessor>(Name, Owner, Failure, Formats, Imports, Environment);
			};
			return Processor;
		}

		class FDeferredCommandLineRegistration final : public IDeferredCommandLineExtensionService
		{
		public:
			bool Register(FDeferredCommandLineRegister Register, void* Data, std::string& Error) const override
			{
				if (!Open || !Register || Callback)
				{
					Error = "invalid or duplicate deferred command-line registrar";
					return false;
				}
				Callback = Register;
				UserData = Data;
				Error.clear();
				return true;
			}

			void Close() { Open = false; }
			bool HasRegistrar() const { return Callback != nullptr; }

			bool Activate(const ICommandLineExtensionService& Cli, std::string& Error)
			{
				const auto Register = std::exchange(Callback, nullptr);
				const auto Data = std::exchange(UserData, nullptr);
				try
				{
					return Register && Register(Cli, Data, Error);
				}
				catch (const std::exception& Failure)
				{
					Error = Failure.what();
				}
				catch (...)
				{
					Error = "deferred command-line registrar threw an exception";
				}
				return false;
			}

		private:
			bool Open = true;
			mutable FDeferredCommandLineRegister Callback = nullptr;
			mutable void* UserData = nullptr;
		};

		std::string NativeIdentity(const fs::path& P, const FWork& W)
		{
			NoLinks(P);
			if (fs::file_size(P) > W.Options.Limits.MaxFileBytes)
			{
				Fail("native-limit", "native catalog file exceeds budget");
			}
			std::ifstream In(P, std::ios::binary);
			if (!In)
			{
				Fail("native-read", "cannot read native file");
			}
			std::array<char, 65536> Buffer;
			std::uint64_t Hash = 14695981039346656037ull;
			while (In)
			{
				W.Check();
				In.read(Buffer.data(), Buffer.size());
				Hash = Runtime::Fnv1a64(Hash, Buffer.data(), static_cast<std::size_t>(In.gcount()));
			}
			if (!In.eof())
			{
				Fail("native-read", "failed reading native identity");
			}
			return "binary-fnv64:" + std::to_string(Hash);
		}
		fs::path LoaderPath(const std::string& Root, const std::string& Relative)
		{
			CheckPath(Relative);
			auto P = U8Path(Root) / U8Path(Relative);
			if (!Under(P, U8Path(Root)))
			{
				Fail("loader-path", "loader entry escapes generated root");
			}
			NoLinks(P);
			return P;
		}
	} // namespace
	namespace
	{
		class FPackageResources final : public IResourceProvider
		{
		public:
			bool Read(const FResourceRequest& R, const FResourceWork& Work, FResourceData& Out,
			    std::string& Error) const override
			{
				try
				{
					Out = {};
					Error.clear();
					if (Work.CheckCancelled)
					{
						Work.CheckCancelled();
					}
					CheckPath(R.Path);
					auto IsGenerated = R.Group == "generated";
					if (!IsGenerated && !Groups.contains(R.Group))
					{
						Fail("resource-group", "package has no such resource group");
					}
					auto Base =
					    IsGenerated ? Generated : Root / U8Path(Groups.at(R.Group).get<std::string>());
					auto P = Base / U8Path(R.Path);
					if (!Under(P, Base))
					{
						Fail("resource-path", "resource escaped package group");
					}
					NoLinks(P, true);
					auto Relative = PathUtil::ToUtf8(P.lexically_relative(IsGenerated ? Generated : Root));
					const auto& Inventory = IsGenerated ? GeneratedFiles : Files;
					auto F = std::find_if(Inventory.begin(), Inventory.end(),
					    [&](const J& V)
					{
						return V.at("path") == Relative;
					});
					if (!fs::exists(P))
					{
						if (F != Inventory.end())
						{
							Fail("resource-integrity", "resource is missing from its immutable installation");
						}
						return true;
					}
					if (F == Inventory.end() || F->at("directory").get<bool>())
					{
						Fail("resource-integrity", "resource is absent from its immutable receipt");
					}
					FClientOptions O;
					O.CheckCancelled = Work.CheckCancelled;
					O.Limits.MaxFileBytes = Work.MaxBytes ? Work.MaxBytes : 64ull << 20;
					FWork W{O};
					auto Bytes = Detail::Read(P, O.Limits.MaxFileBytes, &W);
					auto Digest = Hash(Bytes);
					if (F->at("sha256") != Digest)
					{
						Fail("resource-integrity", "resource changed after installation");
					}
					Out.Bytes.assign(Bytes.begin(), Bytes.end());
					Out.ContentIdentity = std::move(Digest);
					Out.PhysicalPath = NativePathText(P);
					Out.Owner = Owner;
					Out.bExists = true;
					return true;
				}
				catch (const FFailure& X)
				{
					Error = X.Diagnostic.Code + ": " + X.Diagnostic.Message;
					Out = {};
					return false;
				}
				catch (const std::exception& X)
				{
					Error = X.what();
					Out = {};
					return false;
				}
			}

			std::shared_ptr<const FInstalledEnvironment::FImpl> Owner;

			fs::path Root, Generated;

			J Groups, Files, GeneratedFiles;
		};
		struct FAuxiliaryLibrary
		{
			std::shared_ptr<const void> Lease;
			#if defined(_WIN32)
			HMODULE Handle = nullptr;
			~FAuxiliaryLibrary()
			{
				if (Handle)
				{
					FreeLibrary(Handle);
				}
			}
			#else
			void* Handle = nullptr;
			~FAuxiliaryLibrary()
			{
				if (Handle)
				{
					dlclose(Handle);
				}
			}
			#endif
		};
		struct FNativeFiles
		{
			std::shared_ptr<const FInstalledEnvironment::FImpl> Snapshot;
			std::vector<std::shared_ptr<FAuxiliaryLibrary>> Libraries;
		};
		std::shared_ptr<FAuxiliaryLibrary> LoadAuxiliary(const fs::path& P, std::shared_ptr<const void> Lease)
		{
			NoLinks(P);
			auto Owner = std::make_shared<FAuxiliaryLibrary>();
			Owner->Lease = std::move(Lease);
			#if defined(_WIN32)
			Owner->Handle = LoadLibraryExW(
			    P.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
			#else
			Owner->Handle = dlopen(P.c_str(), RTLD_NOW | RTLD_LOCAL);
			#endif
			if (!Owner->Handle)
			{
				Fail("native-library", "failed loading a declared native dependency",
				    NativePathText(P.filename()));
			}
			return Owner;
		}

		std::map<std::string, std::string> NativeProviders(const FInstalledPackage& P, const J& Files)
		{
			std::map<std::string, std::string> Result;
			auto M = Parse(P.ManifestJson, {});
			for (const auto& N : M.value("entries", J::object()).value("native", J::array()))
			{
				auto I = std::find_if(Files.begin(), Files.end(),
				    [&](const J& F)
				{
					return F.at("path") == N.at("path") && !F.at("directory").get<bool>();
				});
				if (I == Files.end())
				{
					Fail("native-receipt", "native entry is missing from source inventory", P.Name);
				}
				std::string Module = N.at("id");
				Result[Module] = NativeProviderId(P.Name, Module, I->at("sha256"));
			}
			return Result;
		}

	} // namespace
	const FEnvironmentLayout& FInstalledEnvironment::GetLayout() const
	{
		return Impl->Layout;
	}
	const std::vector<FInstalledPackage>& FInstalledEnvironment::GetPackages() const
	{
		return Impl->Packages;
	}
	std::uint64_t FInstalledEnvironment::GetGeneration() const
	{
		return Impl->Generation;
	}
	const std::string& FInstalledEnvironment::GetFingerprint() const
	{
		return Impl->Fingerprint;
	}
	std::string FInstalledEnvironment::ToJson() const
	{
		J Packages = J::array();
		for (const auto& P : Impl->Packages)
		{
			Packages.push_back({{"name", P.Name},
			    {"version", P.Version},
			    {"sourceId", P.SourceId},
			    {"artifactId", P.ArtifactId},
			    {"sha256", P.Sha256},
			    {"path", P.Path},
			    {"enabled", P.Enabled},
			    {"dependencies", P.Dependencies},
			    {"usage", P.Usage},
			    {"textDomain", P.TextDomain}});
		}
		const char* Scope = Impl->Layout.Scope == EEnvironmentScope::Project ? "project"
		    : Impl->Layout.Scope == EEnvironmentScope::Sdk                   ? "sdk"
		                                                                     : "runtime";
		return J{{"format", "veroscript-installed-environment"},
		    {"formatVersion", FormatVersion},
		    {"scope", Scope},
		    {"root", Impl->Layout.Root},
		    {"management", Impl->Layout.Management},
		    {"packagesDirectory", Impl->Layout.Packages},
		    {"target", TargetJson(Impl->Layout.Target)},
		    {"generation", Impl->Generation},
		    {"fingerprint", Impl->Fingerprint},
		    {"composition", Impl->Composition},
		    {"services", Impl->Project.value("services", J::object())},
		    {"packages", Packages}}
		    .dump(2);
	}
	std::string FInstalledEnvironment::GetSelectedBackend(std::string_view Service) const
	{
		const auto Services = Impl->Project.value("services", J::object());
		const auto Found = Services.find(std::string(Service));
		if (Found == Services.end() || !Found->contains("backend"))
		{
			return std::string(AutomaticBackend);
		}
		const auto Id = Found->at("backend").get<std::string>();
		return Id.empty() ? std::string(DisabledBackend) : Id;
	}
	std::vector<std::string> FInstalledEnvironment::GetBackendCandidates(const std::string_view Service) const
	{
		std::vector<std::string> Candidates;
		for (const auto& Package : Impl->Packages)
		{
			if (!Package.Enabled)
			{
				continue;
			}
			const auto Manifest = Parse(Package.ManifestJson, {});
			for (const auto& Backend : Manifest.value("entries", J::object()).value("backends", J::array()))
			{
				if (Backend.at("service").get_ref<const std::string&>() == Service)
				{
					Candidates.push_back(Backend.at("id").get<std::string>());
				}
			}
		}
		std::sort(Candidates.begin(), Candidates.end());
		return Candidates;
	}
	bool FInstalledEnvironment::HasCommandLineModules() const
	{
		for (const auto& P : Impl->Packages)
		{
			if (!P.Enabled)
			{
				continue;
			}

			const auto M = Parse(P.ManifestJson, {});
			for (const auto& N : M.value("entries", J::object()).value("native", J::array()))
			{
				for (const auto& R : N.at("roles"))
				{
					if (R == "cli") return true;
				}
			}
		}
		return false;
	}
	std::vector<FPackageCommandLineEntry> FInstalledEnvironment::GetCommandLineEntries() const
	{
		std::vector<FPackageCommandLineEntry> Result;
		for (const auto& Package : Impl->Packages)
		{
			if (!Package.Enabled) continue;
			const auto Entries = Parse(Package.ManifestJson, {}).value("entries", J::object());
			for (const auto& Native : Entries.value("native", J::array()))
			{
				const auto& Roles = Native.at("roles");
				if (std::find(Roles.begin(), Roles.end(), "cli") == Roles.end()) continue;
				auto& Entry = Result.emplace_back();
				Entry.Package = Package.Name;
				Entry.Entry = Native.at("id");
				if (const auto Cli = Native.find("commandLine"); Cli != Native.end())
				{
					Entry.Commands = Cli->value("commands", std::vector<std::string>{});
					Entry.Options = Cli->value("options", std::map<std::string, bool>{});
					Entry.Declared = true;
				Entry.CompileOnlyCommands = Cli->value("compileOnly", std::vector<std::string>{});
				}
			}
		}
		return Result;
	}

	void Detail::AddBackendOptions(const J& Manifest, std::map<std::string, std::string>& Options)
	{
		const auto Add = [&](const std::string& Name, const std::string& Service)
		{
			const auto Found = Options.emplace(Name, Service);
			if (!Found.second && Found.first->second != Service)
			{
				Fail("backend-option", "conflicting service declarations for --" + Name);
			}
		};
		const auto Entries = Manifest.value("entries", J::object());
		for (const auto& Backend : Entries.value("backends", J::array()))
		{
			const auto& Service = Backend.at("service").get_ref<const std::string&>();
			Add(Service + "-backend", Service);
		}
		const auto Aliases = Entries.value("backendOptions", J::object());
		for (auto I = Aliases.begin(); I != Aliases.end(); ++I)
		{
			Add(I.key(), I->get_ref<const std::string&>());
		}
	}

	bool FInstalledEnvironment::GetBackendOptions(std::map<std::string, std::string>& Out, FDiagnostic& E,
	    bool RuntimeOnly) const
	{
		Out.clear();
		try
		{
			std::map<std::string, std::string> Options;
			for (const auto& Package : Impl->Packages)
			{
				if (!Package.Enabled || (RuntimeOnly &&
				        std::find(Package.Usage.begin(), Package.Usage.end(), "runtime") == Package.Usage.end()))
				{
					continue;
				}
				AddBackendOptions(Parse(Package.ManifestJson, {}), Options);
			}
			Out = std::move(Options);
			E = {};
			return true;
		}
		catch (const FFailure& Failure)
		{
			E = Failure.Diagnostic;
			return false;
		}
	}

	bool FInstalledEnvironment::BuildCoreEnvironment(const FCoreEnvironmentOptions& O,
	    std::shared_ptr<const FModuleEnvironment>& Out,
	    FDiagnostic& E,
	    std::vector<FNativeServiceProviderDesc>* Providers) const
	{
		try
		{
			E = {};
			Out.reset();
			if (Providers)
			{
				Providers->clear();
			}
			FClientOptions Policy;
			Policy.CheckCancelled = [&O]()
			{
				if (O.CheckBuildCancelled) O.CheckBuildCancelled();
				if (O.CheckCancelled) O.CheckCancelled();
			};
			FWork W{Policy};
			W.Check();
			FModuleEnvironmentDesc D;
			D.ScriptCompileExtensions = O.ScriptCompileExtensions;
			D.ScriptCompileExtensions.Roots.clear(); // Installed entries define the package roots.
			D.Owners.push_back(Impl);
			D.EntryOwnerId = O.EntryOwnerId;
			D.bStrictSources = true;
			D.bAllowAmbientSearch = false;
			std::map<std::string, const FInstalledPackage*> Active;
			for (const auto& P : Impl->Packages)
			{
				if (P.Enabled &&
				    (!O.RuntimeOnly || std::find(P.Usage.begin(), P.Usage.end(), "runtime") != P.Usage.end()))
				{
					Active[P.Name] = &P;
				}
			}
			std::map<std::string, std::map<std::string, std::string>> ProviderIds;
			std::map<std::string, std::vector<std::string>> ScopeIds;
			for (const auto& N : Active)
			{
				ProviderIds[N.first] =
				    NativeProviders(*N.second, Impl->Profile.at("packages").at(N.first).at("inventory"));
				ScopeIds[N.first] = {};
				for (const auto& P : ProviderIds[N.first])
				{
					ScopeIds[N.first].push_back(P.second);
				}
			}
			std::map<std::string, std::string> Choices = O.SelectedBackends;
			auto Configured = Impl->Project.value("services", J::object());
			for (auto I = Configured.begin(); I != Configured.end(); ++I)
			{
				if (!Choices.count(I.key()) && I.value().contains("backend"))
				{
					Choices[I.key()] = I.value()["backend"];
				}
			}
			for (const auto& C : Choices)
			{
				if (C.second.empty() || C.second == AutomaticBackend || C.second == DisabledBackend)
				{
					continue;
				}
				std::string File;
				FDiagnostic Error;
				if (!ResolveBackend(C.first, C.second, File, Error) && Error.Code != "backend-static")
				{
					throw FFailure(Error.Code, Error.Message);
				}
			}
			std::vector<std::string> RootDependencies;
			std::set<std::string> EffectiveRoots;
			const auto Roots = Impl->Project.value("dependencies", J::object());
			for (auto I = Roots.begin(); I != Roots.end(); ++I)
			{
				auto Usage = I.value().value("usage", std::vector<std::string>{"runtime"});
				if (Active.count(I.key()) &&
				    DependencyApplies(I.value(), Impl->Project, I.key(), Impl->Layout.Target,
				        Impl->Lock.value("development", false)) &&
				    (!O.RuntimeOnly || std::find(Usage.begin(), Usage.end(), "runtime") != Usage.end()))
				{
					EffectiveRoots.insert(I.key());
					RootDependencies.push_back(Active.at(I.key())->TextDomain);
					auto Ns = ScopeIds.at(I.key());
					RootDependencies.insert(RootDependencies.end(), Ns.begin(), Ns.end());
				}
			}
			D.Scopes.push_back({O.EntryOwnerId, RootDependencies});
			if (!O.EntryRoot.empty())
			{
				D.SourceRoots.push_back({NativePathText(Absolute(O.EntryRoot, {})), O.EntryOwnerId});
			}
			if (!O.StdlibSearchPaths.empty())
			{
				D.Scopes.push_back({"package.stdlib", {}, true});
				std::set<std::string> StdlibRoots;
				for (const auto& S : O.StdlibSearchPaths)
				{
					auto Path = NativePathText(Absolute(S, {}));
					// Defaults and explicit search paths may name the same directory.
					// Deduplicate this owner only; conflicting source ownership remains invalid.
					if (!StdlibRoots.insert(PathUtil::IdentityKey(Path)).second)
					{
						continue;
					}
					D.SourceRoots.push_back({Path, "package.stdlib"});
					D.StdlibSearchPaths.push_back(Path);
				}
			}
			std::set<std::string> PackageCatalogPaths;
			J CompileIdentity = J::array();
			std::vector<FInstalledPackage> DisplayPackages;
			for (const auto& Pair : Active)
			{
				const auto& P = *Pair.second;
				W.Check();
				const auto& Receipt = Impl->Profile.at("packages").at(P.Name);
				VerifyInventory(U8Path(P.Path), Receipt.at("inventory"), W);
				VerifyInventory(U8Path(P.GeneratedPath), Receipt.at("generatedInventory"), W);
				auto M = Manifest(Parse(P.ManifestJson, {}));
				if (O.AnalysisOnly && !O.BaseBindingCatalogPaths.empty())
				{
					for (const auto& Native : M.value("entries", J::object()).value("native", J::array()))
					{
						if (Native.contains("catalog"))
						{
							const auto Roles = Native.at("roles").get<std::vector<std::string>>();
							if (std::find(Roles.begin(), Roles.end(), "bindings") != Roles.end() ||
							    std::find(Roles.begin(), Roles.end(), "compiler") != Roles.end())
							{
								PackageCatalogPaths.insert(PathUtil::IdentityKey(NativePathText(
								    U8Path(P.Path) / U8Path(Native.at("catalog").get<std::string>()))));
							}
						}
					}
				}
				auto Natives = ScopeIds[P.Name];
				std::vector<std::string> Dependencies = Natives;
				for (const auto& N : O.RuntimeOnly ? P.RuntimeDependencies : P.Dependencies)
				{
					if (!Active.count(N))
					{
						Fail("runtime-domain",
						    "active package execution domain omits its required dependency", N);
					}
					Dependencies.push_back(Active.at(N)->TextDomain);
					auto Ns = ScopeIds.at(N);
					Dependencies.insert(Dependencies.end(), Ns.begin(), Ns.end());
				}
				D.Scopes.push_back({P.TextDomain, Dependencies});
				D.SourceRoots.push_back({P.Path, P.TextDomain});
				D.SourceRoots.push_back({P.GeneratedPath, P.TextDomain});
				for (const auto& N : Natives)
				{
					auto NativeDependencies = Dependencies;
					NativeDependencies.erase(
					    std::remove(NativeDependencies.begin(), NativeDependencies.end(), N),
					    NativeDependencies.end());
					NativeDependencies.push_back(P.TextDomain);
					D.Scopes.push_back({N, NativeDependencies});
				}
				auto Modules = M.value("entries", J::object()).value("modules", J::object());
				for (auto I = Modules.begin(); I != Modules.end(); ++I)
				{
					auto Path = U8Path(P.Path) / U8Path(I.value().get<std::string>());
					D.Modules.push_back({I.key(), P.TextDomain + ":" + I.key(), NativePathText(Path), P.TextDomain,
					    HashFile(Path, W, W.Options.Limits.MaxFileBytes)});
				}
				auto Resources = std::make_shared<FPackageResources>();
				Resources->Owner = Impl;
				Resources->Root = U8Path(P.Path);
				Resources->Generated = U8Path(P.GeneratedPath);
				Resources->Groups = M.value("resources", J::object());
				Resources->Files = Impl->Profile.at("packages").at(P.Name).at("inventory");
				Resources->GeneratedFiles = Impl->Profile.at("packages").at(P.Name).at("generatedInventory");
				FResourceProviderBinding Binding;
				Binding.Owner = Impl;
				Binding.Provider = Resources;
				Binding.Id = P.TextDomain;
				Binding.OwnerId = P.TextDomain;
				Binding.ContractIdentity = "veroscript.package-resources:0.1.1";
				Binding.ModuleIds = {P.TextDomain};
				D.Resources.push_back(std::move(Binding));
				DisplayPackages.push_back(P);
				if (!O.RuntimeOnly)
				{
					for (const auto& C : M.value("entries", J::object()).value("compiler", J::array()))
					{
						D.ScriptCompileExtensions.Roots.push_back(
						    {NativePathText(U8Path(P.Path) / U8Path(C.at("path").get<std::string>())),
						        C.value("registrationEntry", "register_extension")});
					}
				}
				CompileIdentity.push_back({{"owner", P.TextDomain},
				    {"configuration", Parse(P.ConfigurationJson, {})},
				    {"generated", Resources->GeneratedFiles}});
			}
			D.CompileConfiguration = Id(CompileIdentity);
			D.SelectedBackends = Choices;
			D.ExecutionConfiguration =
			    Id(J{{"configuration", CompileIdentity}, {"services", Configured}, {"selected", Choices}});
			if (!O.AnalysisOnly)
			{
				auto Snapshot = Impl;
				if (O.RuntimeOnly)
				{
					Snapshot = std::make_shared<FImpl>(*Impl);
					for (auto& Package : Snapshot->Packages)
					{
						Package.Enabled = Active.count(Package.Name) != 0;
					}
				}
				auto Installed = std::shared_ptr<const FInstalledEnvironment>(new FInstalledEnvironment(std::move(Snapshot)));
				D.ExecutionBackends.Identity = GetFingerprint() + ':' + D.ExecutionConfiguration;
				D.ExecutionBackends.Vm = [Installed, Choices](const std::string_view Request, auto& Factory, std::string& Failure)
				{
					FDiagnostic Diagnostic;
					const bool Success = Installed->LoadVmBackend(ResolveBackendSelection("vm", Request, Choices), Factory, Diagnostic);
					Failure = Diagnostic.Message;
					return Success;
				};
				D.ExecutionBackends.Jit = [Installed, Choices](const std::string_view Request, auto& Factory, std::string& Failure)
				{
					FDiagnostic Diagnostic;
					const bool Success = Installed->LoadJitBackend(ResolveBackendSelection("jit", Request, Choices), Factory, Diagnostic);
					Failure = Diagnostic.Message;
					return Success;
				};
			}
			D.I18nServices = DisplayServices(DisplayPackages, W);
			D.CompileProcessing.CheckCancelled = O.CheckCancelled;
			D.ArtifactDecoder = O.ArtifactDecoder;
			std::string Error;
			auto ResourceEnvironment = FModuleEnvironment::Create(D, Error);
			if (!ResourceEnvironment)
			{
				Fail("module-environment", Error);
			}
			auto Registry = std::make_shared<FNativeExtensionRegistry>(O.BaseBindings, O.BaseProcessors);
			auto AnalysisBindings = std::make_shared<FHostBindingRegistry>(
			    O.BaseBindings ? *O.BaseBindings : FHostBindingRegistry{});
			std::vector<FCompileProcessorDesc> AnalysisProcessors;
			if (O.AnalysisOnly)
			{
				for (const auto& Path : O.BaseBindingCatalogPaths)
				{
					W.Check();
					if (!PackageCatalogPaths.insert(PathUtil::IdentityKey(Path)).second) continue;
					if (!LoadBindingCatalogFile(Path, *AnalysisBindings, Error, false))
					{
						Fail("binding-catalog", Error, Path);
					}
				}
			}
			// Binding signatures may refer to host types supplied by dependencies.
			// Register both native modules and analysis catalogs in graph order.
			std::vector<const FInstalledPackage*> RegistrationOrder;
			std::set<std::string> RegistrationDone, Pending;
			std::function<void(const std::string&)> Visit = [&](const std::string& Name)
			{
				W.Check();
				if (RegistrationDone.count(Name))
				{
					return;
				}
				if (!Pending.insert(Name).second)
				{
					Fail("dependency-cycle", "native registration dependency cycle", Name);
				}
				if (Pending.size() > 256)
				{
					Fail("dependency-depth", "native registration exceeds safe nesting", Name);
				}
				const auto& Package = *Active.at(Name);
				for (const auto& Dependency : O.RuntimeOnly ? Package.RuntimeDependencies : Package.Dependencies)
				{
					Visit(Dependency);
				}
				Pending.erase(Name);
				RegistrationDone.insert(Name);
				RegistrationOrder.push_back(&Package);
			};
			for (const auto& Pair : Active)
			{
				Visit(Pair.first);
			}
			if (O.AnalysisOnly)
			{
				FAnalysisFormatClaims Claims;
				for (const auto* Package : RegistrationOrder)
				{
					W.Check();
					const auto Entries = Parse(Package->ManifestJson, {}).value("entries", J::object());
					for (const auto& Entry : Entries.value("native", J::array()))
						if (const auto Formats = Entry.find("sourceExtensions"); Formats != Entry.end())
							ClaimAnalysisFormats(Claims, *Package, *Formats, *ResourceEnvironment);
				}
			}
			auto SelectedCli = O.CommandLineEntries;
			const auto HostCli = std::find_if(O.Services.begin(), O.Services.end(), [](const auto& Service)
			{
				return Service.Id == CommandLineServiceId && Service.Version == CommandLineServiceVersion;
			});
			const auto Cli = HostCli == O.Services.end() ? nullptr :
			    std::dynamic_pointer_cast<const ICommandLineExtensionService>(HostCli->Service);
			struct FRegisteredEntry
			{
				bool CliActive;
				std::shared_ptr<FDeferredCommandLineRegistration> Deferred;
			};
			std::map<FPackageCommandLineSelection::value_type, FRegisteredEntry> RegisteredEntries;
			const auto ActivateCli = [&](const FInstalledPackage& Package,
			    const std::shared_ptr<FDeferredCommandLineRegistration>& Deferred)
			{
				std::string Failure;
				if (!Deferred || !Deferred->HasRegistrar() || !Cli)
				{
					Fail("command-line-role", "mixed-role extension must publish a deferred CLI registrar", Package.Name);
				}
				if (!Deferred->Activate(*Cli, Failure))
				{
					Fail("native-registration", Failure.empty() ? "deferred CLI registration failed" : Failure, Package.Name);
				}
			};
			std::set<std::string> InstalledLoadersChecked;
			const auto RegisterPackage = [&](const FInstalledPackage& P)
			{
				auto M = Parse(P.ManifestJson, {});
				auto Entries = M.value("entries", J::object());
				auto Loaders = Parse(P.LoadersJson, {});
				if (!O.ContinueCommandLine || InstalledLoadersChecked.insert(P.Name).second)
					VerifyLoaders(U8Path(P.GeneratedPath), Loaders, W);
				for (const auto& N : Entries.value("native", J::array()))
				{
					W.Check();
					bool Load = false;
					const auto Entry = std::make_pair(P.Name, N.at("id").get<std::string>());
					const bool SelectCli = !SelectedCli || SelectedCli->count(Entry) != 0;
					const auto Existing = RegisteredEntries.find(Entry);
					if (Existing != RegisteredEntries.end())
					{
						if (SelectCli && !Existing->second.CliActive &&
						    std::find(N.at("roles").begin(), N.at("roles").end(), "cli") != N.at("roles").end())
						{
							ActivateCli(P, Existing->second.Deferred);
							Existing->second.CliActive = true;
						}
						continue;
					}
					std::uint32_t Roles = 0;
					for (const auto& R : N.at("roles"))
					{
						if (R == "bindings")
						{
							Roles |= 1;
							Load = true;
						}
						if (R == "compiler")
						{
							Roles |= 2;
							Load = Load || !O.RuntimeOnly;
						}
						if (R == "provider")
						{
							Roles |= 4;
						}
						if (R == "cli")
						{
							Roles |= 8;
							Load = Load || (SelectCli && !O.AnalysisOnly && !O.RuntimeOnly && std::any_of(O.Services.begin(), O.Services.end(), [](const auto& S)
							{
								return S.Id == CommandLineServiceId;
							}));
						}
					}
					bool bAutomaticProvider = false, bExplicitProvider = false;
					for (const auto& B : Entries.value("backends", J::array()))
					{
						if (B.contains("module") && B["module"] == N["id"])
						{
							const auto& Service = B.at("service").get_ref<const std::string&>();
							// Registration exposes factories; devices/windows are created only
							// by the consuming service. Automatic selection needs all candidates.
							const auto Choice = ResolveBackendSelection(Service, {}, Choices);
							bAutomaticProvider |= Choice == AutomaticBackend;
							bExplicitProvider |= Choice == B.at("id").get_ref<const std::string&>();
							Load = Load || bAutomaticProvider || bExplicitProvider;
						}
					}
					if (!Load || (O.AnalysisOnly && !(Roles & 3u)))
					{
						continue;
					}
					// Only optional provider registrations may be skipped. Bindings, compiler
					// extensions and explicitly selected providers remain required.
					const bool bOptionalProvider = Roles == NativeExtensionRole(ENativeExtensionRole::Provider) && bAutomaticProvider && !bExplicitProvider;
					const auto RejectProvider = [&](const std::string& Failure)
					{
						for (const auto& Backend : Entries.value("backends", J::array()))
						{
							if (Backend.contains("module") && Backend["module"] == N["id"])
							{
								D.BackendDiagnostics[Backend.at("service").get<std::string>()].push_back(
								    {Backend.at("id").get<std::string>(), Failure});
							}
						}
					};
					auto Provider = ProviderIds.at(P.Name).at(N.at("id").get<std::string>());
					auto Key = "native:" + N.at("id").get<std::string>();
					const auto& Target = M.at("target");
					const auto& Abis = Target.at("abis");
					const auto Compatibility = Abis.find(NativeExtensionCompatibilityAbiKey);
					FNativeExtensionArtifactContract Contract;
					Contract.Abi = Compatibility == Abis.end() ? Abis.at("native-extension") : *Compatibility;
					Contract.CoreBuild = Compatibility == Abis.end() ? Target.at("coreBuild") : N.at("coreBuild");
					if (O.AnalysisOnly)
					{
						if (!N.contains("catalog") || !N.contains("componentVersion"))
						{
							Fail("native-catalog",
							    "analysis requires catalog and componentVersion for each native binding "
							    "module",
							    P.Name);
						}
						auto Catalog = Parse(Read(U8Path(P.Path) / U8Path(N["catalog"].get<std::string>()),
						                         W.Options.Limits.MaxManifestBytes, &W),
						    W.Options.Limits);
						for (auto* List : {"functions", "types", "typeAliases", "genericTypeTemplates"})
						{
							if (Catalog.contains(List))
							{
								for (auto& Declaration : Catalog[List])
								{
									Declaration["origin"] = {
									    {"providerId", Provider}, {"modulePath", ""}, {"exported", true}};
								}
							}
						}
						if (!ImportBindingCatalogJson(Catalog.dump(), *AnalysisBindings, Error, false))
						{
							Fail("native-catalog", Error, NativePathText(U8Path(P.Path) / U8Path(N["catalog"].get<std::string>())));
						}
						auto Source = U8Path(P.Path) / U8Path(N["path"].get<std::string>());
						auto Static = O.StaticExtensions.find(P.Name + ":" + N.at("id").get<std::string>());
						auto ContentIdentity = N.at("linkage") == "static" &&
						        Static != O.StaticExtensions.end() &&
						        !Static->second.ContentIdentity.empty()
						    ? Static->second.ContentIdentity
						    : NativeIdentity(Source, W);
						D.AvailableDependencies.push_back({Provider, N["componentVersion"],
						    Contract.Abi, Contract.CoreBuild,
						    std::move(ContentIdentity)});
						std::string Failure;
						const auto HostCompiler = O.AnalysisCompilers.find(Entry);
						if (N.value("analysisSafe", false))
						{
							if (!EffectiveRoots.count(P.Name))
								Failure = "Enable this package directly in the project to use its host compiler.";
							else if (HostCompiler == O.AnalysisCompilers.end() || !HostCompiler->second.Describe)
								Failure = "This host has no approved compiler for that package entry.";
							else if (DescribeAnalysisCompiler(HostCompiler->second, P, N, Provider,
							             ResourceEnvironment, AnalysisProcessors, Failure, W))
								continue;
						}
						if (N.contains("sourceExtensions") && HostCompiler != O.AnalysisCompilers.end() &&
						    HostCompiler->second.DescribeFramework)
						{
							std::string FrameworkFailure;
							if (!DescribeAnalysisCompiler(HostCompiler->second, P, N, Provider,
							        ResourceEnvironment, AnalysisProcessors, FrameworkFailure, W, true) && Failure.empty())
								Failure = std::move(FrameworkFailure);
						}
						if (N.contains("sourceExtensions") || N.contains("analysisImports"))
							AnalysisProcessors.push_back(MakeAnalysisSourceProcessor(
							    Provider, P, N, ResourceEnvironment, std::move(Failure)));
						continue;
					}
					std::shared_ptr<const FLoadedNativeExtension> Module;
					try
					{
						if (TargetJson(Impl->Layout.Target) != TargetJson(Impl->Layout.Host))
						{
							Fail("cross-target-load",
							    "target native modules cannot execute in the package-manager host");
						}
						auto Files = std::make_shared<FNativeFiles>();
						Files->Snapshot = Impl;
						FNativeExtensionLoadOptions Options;
						Options.FileLease = Files;
						Options.ExpectedId = N["id"];
						Options.ExpectedVersion = N.value("componentVersion", "");
						Options.ExpectedRoles = Roles;
						Options.ArtifactContract = std::move(Contract);
						Options.CheckCancelled = [&W] { W.Check(); };
						if (N.at("linkage") == "static")
						{
							auto I = O.StaticExtensions.find(P.Name + ":" + N.at("id").get<std::string>());
							if (I == O.StaticExtensions.end())
							{
								Fail("static-registration",
								    "static package needs an explicitly linked query registration", P.Name);
							}
							Options.ContentIdentity = I->second.ContentIdentity.empty()
							    ? NativeIdentity(U8Path(P.Path) / U8Path(N.at("path").get<std::string>()), W)
							    : I->second.ContentIdentity;
							Module = QueryNativeExtension(I->second.Query, I->second.Owner, Error, Options);
						}
						else
						{
							if (!Loaders.contains(Key))
							{
								Fail("loader-missing", "native loader view is absent; rerun install");
							}
							for (const auto& L : Loaders[Key].at("libraries"))
							{
								W.Check();
								Files->Libraries.push_back(
								    LoadAuxiliary(LoaderPath(P.GeneratedPath, L.get<std::string>()), Impl));
							}
							auto Path = LoaderPath(P.GeneratedPath, Loaders[Key].at("path"));
							Module = LoadNativeExtension(NativePathText(Path), Error, Options);
						}
						W.Check();
						if (!Module)
						{
							Fail("native-load", Error, P.Name);
						}
					}
					catch (const FFailure& Failure)
					{
						W.Check();
						const auto& Code = Failure.Diagnostic.Code;
						if (!bOptionalProvider || (Code != "native-load" && Code != "native-library" && Code != "static-registration" && Code != "cross-target-load"))
						{
							throw;
						}
						RejectProvider(Code + ": " + Failure.Diagnostic.Message);
						continue;
					}
					FNativeExtensionRegistrationOptions Registration;
					Registration.Origin.ProviderId = Provider;
					Registration.ResourceEnvironment = ResourceEnvironment;
					Registration.Services = O.Services;
					if (!SelectCli || O.RuntimeOnly || !(Roles & NativeExtensionRole(ENativeExtensionRole::CommandLine)))
					{
						Registration.Services.erase(std::remove_if(Registration.Services.begin(), Registration.Services.end(),
						                                [](const auto& Service)
						{
							return Service.Id == CommandLineServiceId;
						}),
						    Registration.Services.end());
					}
					std::shared_ptr<FDeferredCommandLineRegistration> Deferred;
					const auto CliRole = NativeExtensionRole(ENativeExtensionRole::CommandLine);
					if (Cli && !O.AnalysisOnly && !O.RuntimeOnly && N.contains("commandLine") && (Roles & CliRole) && Roles != CliRole)
					{
						Deferred = std::make_shared<FDeferredCommandLineRegistration>();
						Registration.Services.push_back({{}, Deferred, DeferredCommandLineServiceId, DeferredCommandLineServiceVersion, {}, false});
					}
					Registration.ConfigurationKey = Hash(P.ConfigurationJson);
					auto Before = Registry->GetProviders().size();
					auto Config = Parse(P.ConfigurationJson, {});
					for (auto I = Config.begin(); I != Config.end(); ++I)
					{
						Registration.Configuration[I.key()] =
						    I.value().is_string() ? I.value().get<std::string>() : I.value().dump();
					}
					J PackageContext = {{"name", P.Name},
					    {"version", P.Version},
					    {"resourceProviderId", P.TextDomain},
					    {"moduleId", P.TextDomain},
					    {"textDomain", P.TextDomain},
					    {"dependencies", J::object()}};
					for (const auto& DependencyName : P.Dependencies)
					{
						if (Active.count(DependencyName))
						{
							const auto& Dep = *Active.at(DependencyName);
							PackageContext["dependencies"][DependencyName] = {{"version", Dep.Version},
							    {"resourceProviderId", Dep.TextDomain},
							    {"moduleId", Dep.TextDomain},
							    {"textDomain", Dep.TextDomain}};
						}
					}
					if (Registration.Configuration.count("veroscript.package"))
					{
						Fail("reserved-configuration",
						    "veroscript.package is installer-owned native context");
					}
					Registration.Configuration["veroscript.package"] = PackageContext.dump();
					const bool Added = Registry->Add(std::move(Module), std::move(Registration), Error);
					if (Deferred) Deferred->Close();
					if (!Added)
					{
						W.Check();
						if (bOptionalProvider)
						{
							RejectProvider("native-registration: " + Error);
							continue;
						}
						Fail(Error.find("parallel") != std::string::npos ? "restart-required"
						                                                 : "native-registration",
						    Error, P.Name);
					}
					auto Actual = Registry->GetProviders();
					std::set<std::string> Expected, Registered;
					for (const auto& B : Entries.value("backends", J::array()))
					{
						if (B.contains("module") && B["module"] == N["id"])
						{
							Expected.insert(B.at("service").get<std::string>() + ":" +
							    B.at("id").get<std::string>());
						}
					}
					for (std::size_t I = Before; I < Actual.size(); ++I)
					{
						Registered.insert(Actual[I].ServiceId + ":" + Actual[I].BackendId);
					}
					if (Expected != Registered)
					{
						Fail("provider-mismatch",
						    "native provider IDs do not match the declaring module's backend entries",
						    P.Name);
					}
					if (SelectCli && Deferred && Deferred->HasRegistrar()) ActivateCli(P, Deferred);
					if (O.ContinueCommandLine)
						RegisteredEntries.emplace(Entry, FRegisteredEntry{SelectCli, std::move(Deferred)});
				}
			};
			if (O.ContinueCommandLine && SelectedCli && !O.AnalysisOnly && !O.RuntimeOnly)
			{
				const FActivatePackageCommandLine Activate = [&](const FPackageCommandLineSelection& Requested)
				{
					SelectedCli->insert(Requested.begin(), Requested.end());
					std::set<std::string> RequiredPackages;
					const auto Include = [&](const std::string& Name, const auto& VisitDependency) -> void
					{
						if (!RequiredPackages.insert(Name).second) return;
						for (const auto& Dependency : Active.at(Name)->Dependencies)
							VisitDependency(Dependency, VisitDependency);
					};
					for (const auto& Entry : Requested) Include(Entry.first, Include);
					for (const auto* Package : RegistrationOrder)
					{
						if (RequiredPackages.count(Package->Name)) RegisterPackage(*Package);
					}
				};
				const auto Initial = *SelectedCli;
				Activate(Initial);
				if (!O.ContinueCommandLine(Activate))
					Fail("command-line-cancelled", "command-line parsing ended before publishing an environment");
			}
			for (const auto* Package : RegistrationOrder)
			{
				RegisterPackage(*Package);
			}
			D.CompileProcessing.Registry = Registry->GetProcessors();
			D.ServiceProviders = Registry->GetProviders();
			if (!D.ServiceProviders.empty())
			{
				D.ServiceResources = ResourceEnvironment;
				for (const auto& Provider : D.ServiceProviders)
				{
					const auto Service = Configured.find(Provider.ServiceId);
					if (Service == Configured.end() || D.ServiceConfiguration.count(Provider.ServiceId))
					{
						continue;
					}
					const auto Configuration = Service->find("configuration");
					if (Configuration == Service->end())
					{
						continue;
					}
					if (!Configuration->is_object())
					{
						Fail("manifest-type", "services." + Provider.ServiceId + ".configuration must be an object");
					}
					auto& Settings = D.ServiceConfiguration[Provider.ServiceId];
					for (auto Item = Configuration->begin(); Item != Configuration->end(); ++Item)
					{
						Settings[Item.key()] = Item.value().is_string()
						    ? Item.value().get<std::string>()
						    : Item.value().dump();
					}
				}
			}
			if (O.AnalysisOnly)
			{
				D.Bindings = AnalysisBindings;
				if (!AnalysisProcessors.empty())
				{
					auto Processors = std::make_shared<FCompileProcessorRegistry>();
					for (const auto& Processor : D.CompileProcessing.Registry->GetProcessors())
					{
						if (!Processors->Register(Processor, Error)) Fail("native-catalog", Error);
					}
					for (auto& Processor : AnalysisProcessors)
					{
						if (!Processors->Register(std::move(Processor), Error)) Fail("native-catalog", Error);
					}
					Processors->Freeze();
					D.CompileProcessing.Registry = std::move(Processors);
				}
			}
			else
			{
				D.Bindings = Registry->GetBindings();
				D.CompileProcessing.Registry = Registry->GetProcessors();
				auto Contracts = Registry->GetDependencies();
				D.AvailableDependencies.insert(D.AvailableDependencies.end(), Contracts.begin(),
				    Contracts.end());
				auto Owners = Registry->GetOwners();
				D.Owners.insert(D.Owners.end(), Owners.begin(), Owners.end());
			}
			if (O.PrepareBindings)
			{
				auto Prepared = std::make_shared<FHostBindingRegistry>(
				    O.AnalysisOnly ? *AnalysisBindings : *Registry->GetBindings());
				if (!O.PrepareBindings(*Prepared, Error))
				{
					Fail("binding-preparation", Error);
				}
				D.Bindings = std::move(Prepared);
			}
			// Script/resource-only environments have no host catalog. Keeping an
			// artificial empty catalog changes prepared-program host identity and
			// prevents standalone exporters from reusing ordinary script programs.
			if (!O.BaseBindings && O.BaseBindingCatalogPaths.empty() && !O.PrepareBindings && D.AvailableDependencies.empty() &&
			    Registry->GetDependencies().empty())
			{
				D.Bindings.reset();
			}
			if (Providers && !O.AnalysisOnly)
			{
				*Providers = Registry->GetProviders();
			}
			Out = FModuleEnvironment::Create(std::move(D), Error);
			if (!Out)
			{
				Fail("module-environment", Error);
			}
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Out.reset();
			if (Providers)
			{
				Providers->clear();
			}
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "environment-build";
			E.Message = X.what();
			Out.reset();
			if (Providers)
			{
				Providers->clear();
			}
			return false;
		}
	}
	bool FInstalledEnvironment::ResolveBackend(const std::string& Service, const std::string& Backend,
	    std::string& Path, FDiagnostic& E) const
	{
		try
		{
			const auto RequestedService = Service;
			const auto RequestedBackend = Backend;
			E = {};
			Path.clear();
			unsigned Count = 0;
			for (const auto& P : Impl->Packages)
			{
				if (P.Enabled)
				{
					auto M = Manifest(Parse(P.ManifestJson, {}));
					for (const auto& B : M.value("entries", J::object()).value("backends", J::array()))
					{
						if (B.at("service") == RequestedService && B.at("id") == RequestedBackend)
						{
							++Count;
							auto Loaders = Parse(P.LoadersJson, {});
							auto Key = B.contains("module") ? "native:" + B["module"].get<std::string>()
							                                : "backends:" + RequestedService + ":" + RequestedBackend;
							if (!Loaders.contains(Key))
							{
								Fail("backend-static", "backend requires explicit static host registration");
							}
							Path = NativePathText(LoaderPath(P.GeneratedPath, Loaders[Key].at("path")));
							NoLinks(U8Path(Path));
						}
					}
				}
			}
			if (!Count)
			{
				Fail("backend-unavailable", "backend ID is not present in the active environment",
				    RequestedService + ":" + RequestedBackend);
			}
			if (Count != 1)
			{
				Fail("backend-conflict", "backend ID has multiple active providers");
			}
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Path.clear();
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "backend-error";
			E.Message = X.what();
			Path.clear();
			return false;
		}
	}
	bool FInstalledEnvironment::LoadJitBackend(const std::string& Id,
	    std::shared_ptr<const IJitBackendFactory>& Out,
	    FDiagnostic& E, FBackendSelectionResult* Selection) const
	{
		const auto SelectionId = Id;
		if (SelectionId.empty() || SelectionId == AutomaticBackend || SelectionId == DisabledBackend)
		{
			Out.reset();
			E = {};
			const auto Request = SelectionId.empty() ? GetSelectedBackend("jit") : SelectionId;
			auto Result = SelectServiceBackend("jit", Request, GetBackendCandidates("jit"),
			    [&](const std::string_view Candidate, std::string& Error)
			{
				FDiagnostic Failure;
				const bool Loaded = LoadJitBackend(std::string(Candidate), Out, Failure);
				Error = Failure.Code + ": " + Failure.Message;
				return Loaded;
			});
			const bool Success = Result.State != EBackendSelectionState::Failed;
			if (!Success)
			{
				E.Code = "backend-selection";
				E.Message = Result.Error;
			}
			if (Selection)
			{
				*Selection = std::move(Result);
			}
			return Success;
		}
		if (Selection)
		{
			*Selection = {};
			Selection->State = EBackendSelectionState::Failed;
		}
		try
		{
			const auto RequestedId = SelectionId;
			Out.reset();
			E = {};
			std::string Path;
			if (!ResolveBackend("jit", RequestedId, Path, E))
			{
				if (Selection)
				{
					Selection->Error = E.Message;
				}
				return false;
			}
			if (TargetJson(Impl->Layout.Target) != TargetJson(Impl->Layout.Host))
			{
				Fail("cross-target-load", "target JIT libraries cannot execute in the package-manager host");
			}
			FClientOptions Options;
			FWork W{Options};
			auto Files = std::make_shared<FNativeFiles>();
			Files->Snapshot = Impl;
			for (const auto& P : Impl->Packages)
			{
				if (P.Enabled)
				{
					auto Loaders = Parse(P.LoadersJson, {});
					VerifyLoaders(U8Path(P.GeneratedPath), Loaders, W);
					auto Key = "backends:jit:" + RequestedId;
					if (Loaders.contains(Key) &&
					    NativePathText(LoaderPath(P.GeneratedPath, Loaders[Key].at("path"))) == Path)
					{
						VerifyInventory(U8Path(P.GeneratedPath),
						    Impl->Profile.at("packages").at(P.Name).at("generatedInventory"), W);
						for (const auto& L : Loaders[Key].at("libraries"))
						{
							Files->Libraries.push_back(
							    LoadAuxiliary(LoaderPath(P.GeneratedPath, L.get<std::string>()), Impl));
						}
					}
				}
			}
			std::string Error;
			auto Factory = VeroScript::LoadJitBackend(Path, Error);
			if (!Factory)
			{
				Fail("jit-load", Error);
			}
			if (Factory->GetDescription().Id != RequestedId)
			{
				Fail("jit-identity", "loaded JIT backend ID differs from the installed manifest");
			}
			struct FLease
			{
				std::shared_ptr<FNativeFiles> Files;
				std::shared_ptr<const IJitBackendFactory> Factory;
			};
			auto Lease = std::make_shared<FLease>();
			Lease->Files = std::move(Files);
			Lease->Factory = std::move(Factory);
			Out = std::shared_ptr<const IJitBackendFactory>(Lease, Lease->Factory.get());
			if (Selection)
			{
				*Selection = {};
				Selection->State = EBackendSelectionState::Selected;
				Selection->BackendId = RequestedId;
			}
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Out.reset();
			if (Selection)
			{
				Selection->Error = E.Message;
			}
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "jit-load";
			E.Message = X.what();
			Out.reset();
			if (Selection)
			{
				Selection->Error = E.Message;
			}
			return false;
		}
	}
	bool FInstalledEnvironment::LoadVmBackend(const std::string& Id,
	    std::shared_ptr<const IVmBackendFactory>& Out,
	    FDiagnostic& E, FBackendSelectionResult* Selection) const
	{
		const auto SelectionId = Id;
		if (SelectionId.empty() || SelectionId == AutomaticBackend || SelectionId == DisabledBackend)
		{
			Out.reset();
			E = {};
			const auto Request = SelectionId.empty() ? GetSelectedBackend("vm") : SelectionId;
			auto Result = SelectServiceBackend("vm", Request, GetBackendCandidates("vm"),
			    [&](const std::string_view Candidate, std::string& Error)
			{
				FDiagnostic Failure;
				const bool Loaded = LoadVmBackend(std::string(Candidate), Out, Failure);
				Error = Failure.Code + ": " + Failure.Message;
				return Loaded;
			});
			const bool Success = Result.State != EBackendSelectionState::Failed;
			if (!Success)
			{
				E.Code = "backend-selection";
				E.Message = Result.Error;
			}
			if (Selection)
			{
				*Selection = std::move(Result);
			}
			return Success;
		}
		if (Selection)
		{
			*Selection = {};
			Selection->State = EBackendSelectionState::Failed;
		}
		try
		{
			const auto RequestedId = SelectionId;
			Out.reset();
			E = {};
			std::string Path;
			if (!ResolveBackend("vm", RequestedId, Path, E))
			{
				if (Selection)
				{
					Selection->Error = E.Message;
				}
				return false;
			}
			if (TargetJson(Impl->Layout.Target) != TargetJson(Impl->Layout.Host))
			{
				Fail("cross-target-load", "target VM libraries cannot execute in the package-manager host");
			}
			FClientOptions Options;
			FWork W{Options};
			auto Files = std::make_shared<FNativeFiles>();
			Files->Snapshot = Impl;
			for (const auto& P : Impl->Packages)
			{
				if (P.Enabled)
				{
					auto Loaders = Parse(P.LoadersJson, {});
					VerifyLoaders(U8Path(P.GeneratedPath), Loaders, W);
					auto Key = "backends:vm:" + RequestedId;
					if (Loaders.contains(Key) &&
					    NativePathText(LoaderPath(P.GeneratedPath, Loaders[Key].at("path"))) == Path)
					{
						VerifyInventory(U8Path(P.GeneratedPath),
						    Impl->Profile.at("packages").at(P.Name).at("generatedInventory"), W);
						for (const auto& L : Loaders[Key].at("libraries"))
						{
							Files->Libraries.push_back(
							    LoadAuxiliary(LoaderPath(P.GeneratedPath, L.get<std::string>()), Impl));
						}
					}
				}
			}
			std::string Error;
			auto Factory = VeroScript::LoadVmBackend(Path, Error);
			if (!Factory)
			{
				Fail("vm-load", Error);
			}
			if (Factory->GetDescription().Id != RequestedId)
			{
				Fail("vm-identity", "loaded VM backend ID differs from the installed manifest");
			}
			struct FLease
			{
				std::shared_ptr<FNativeFiles> Files;
				std::shared_ptr<const IVmBackendFactory> Factory;
			};
			auto Lease = std::make_shared<FLease>();
			Lease->Files = std::move(Files);
			Lease->Factory = std::move(Factory);
			Out = std::shared_ptr<const IVmBackendFactory>(Lease, Lease->Factory.get());
			if (Selection)
			{
				*Selection = {};
				Selection->State = EBackendSelectionState::Selected;
				Selection->BackendId = RequestedId;
			}
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Out.reset();
			if (Selection)
			{
				Selection->Error = E.Message;
			}
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "vm-load";
			E.Message = X.what();
			Out.reset();
			if (Selection)
			{
				Selection->Error = E.Message;
			}
			return false;
		}
	}
	bool FInstalledEnvironment::DisplaySnapshot(const I18n::FI18nConfiguration& In, I18n::FI18nSnapshot& Out,
	    FDiagnostic& E) const
	{
		try
		{
			E = {};
			FClientOptions O;
			O.DisplayConfiguration = In;
			FWork W{O};
			auto Services = DisplayServices(Impl->Packages, W);
			auto Config = In;
			Config.FallbackLanguages.erase(
			    std::remove(Config.FallbackLanguages.begin(), Config.FallbackLanguages.end(), "en-US"),
			    Config.FallbackLanguages.end());
			Config.FallbackLanguages.push_back("en-US");
			std::shared_ptr<I18n::FI18nContext> Context;
			I18n::FI18nError Error;
			if (!I18n::CreateContext(Config, Services, Context, Error))
			{
				Fail("display-context", Error.Diagnostic.Message);
			}
			Out = Context->CaptureSnapshot();
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Out = {};
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "display-error";
			E.Message = X.what();
			Out = {};
			return false;
		}
	}
	FInstalledEnvironment::FInstalledEnvironment(std::shared_ptr<FImpl> P) : Impl(std::move(P))
	{
	}
} // namespace VeroScript::Packages
