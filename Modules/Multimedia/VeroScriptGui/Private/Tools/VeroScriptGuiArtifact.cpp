// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiArtifact.h"
#include "VeroScriptGuiArtifactManifest.h"
#include "Bindings/VeroScriptGuiScriptLibrary.h"
#include "VeroScriptPath.h"
#include "VeroScriptResources.h"
#if defined(VEROSCRIPT_GUI_NATIVE_ADAPTER)
#include "VeroScriptGuiNativeCore.h"
#endif
#if defined(VEROSCRIPT_WITH_APPLICATION)
#include "VeroScriptApplication.h"
#endif
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <stdexcept>

namespace VeroScript::Gui
{
	using Artifact::FManifest;
	using Artifact::FModuleBase;
	using Artifact::ManifestKey;

	namespace
	{
		struct FGuiArtifactWorkloadCounterState
		{
			std::atomic<std::uint64_t> ModuleDeepCopies{0};
			std::atomic<std::uint64_t> ModuleDeepCopyBytes{0};
			std::atomic<std::uint64_t> PortablePreparations{0};
			std::atomic<std::uint64_t> IntermediatePackageEncodes{0};
			std::atomic<std::uint64_t> IntermediatePackageDecodes{0};
			std::atomic<std::uint64_t> FinalPackageEncodes{0};
			std::atomic<std::uint64_t> LegacyFallbackBuilds{0};
		};

		FGuiArtifactWorkloadCounterState& GuiWorkloadCounters() noexcept
		{
			static FGuiArtifactWorkloadCounterState State;
			return State;
		}

		struct FPackagePreparationDispatch
		{
			decltype(&VeroScript::PreparePackageForEncoding) PreparePackageForEncoding = nullptr;
			decltype(&VeroScript::PrepareOwnedPackageForEncoding) PrepareOwnedPackageForEncoding = nullptr;
			decltype(&VeroScript::EncodePreparedPackage) EncodePreparedPackage = nullptr;
			decltype(&VeroScript::GetPreparedPackageModule) GetPreparedPackageModule = nullptr;
			decltype(&VeroScript::GetPreparedPackagePathProjection) GetPreparedPackagePathProjection = nullptr;
			decltype(&VeroScript::GetPackageWorkloadCounters) GetPackageWorkloadCounters = nullptr;
			decltype(&VeroScript::EstimateBytecodeModuleBytes) EstimateBytecodeModuleBytes = nullptr;
		};

		bool ResolvePackagePreparationDispatch(FPackagePreparationDispatch& OutDispatch) noexcept
		{
#if defined(VEROSCRIPT_GUI_NATIVE_ADAPTER)
			const auto* Services = GetNativePackagePreparationServices();
			if (!Services || !Services->PreparePackageForEncoding || !Services->PrepareOwnedPackageForEncoding ||
			    !Services->EncodePreparedPackage || !Services->GetPreparedPackageModule ||
			    !Services->GetPreparedPackagePathProjection)
			{
				return false;
			}
			OutDispatch.PreparePackageForEncoding = Services->PreparePackageForEncoding;
			OutDispatch.PrepareOwnedPackageForEncoding = Services->PrepareOwnedPackageForEncoding;
			OutDispatch.EncodePreparedPackage = Services->EncodePreparedPackage;
			OutDispatch.GetPreparedPackageModule = Services->GetPreparedPackageModule;
			OutDispatch.GetPreparedPackagePathProjection = Services->GetPreparedPackagePathProjection;
			OutDispatch.GetPackageWorkloadCounters = Services->GetPackageWorkloadCounters;
			OutDispatch.EstimateBytecodeModuleBytes = Services->EstimateBytecodeModuleBytes;
			return true;
#else
			OutDispatch.PreparePackageForEncoding = &VeroScript::PreparePackageForEncoding;
			OutDispatch.PrepareOwnedPackageForEncoding = &VeroScript::PrepareOwnedPackageForEncoding;
			OutDispatch.EncodePreparedPackage = &VeroScript::EncodePreparedPackage;
			OutDispatch.GetPreparedPackageModule = &VeroScript::GetPreparedPackageModule;
			OutDispatch.GetPreparedPackagePathProjection = &VeroScript::GetPreparedPackagePathProjection;
			OutDispatch.GetPackageWorkloadCounters = &VeroScript::GetPackageWorkloadCounters;
			OutDispatch.EstimateBytecodeModuleBytes = &VeroScript::EstimateBytecodeModuleBytes;
			return true;
#endif
		}

		std::uint64_t EstimateModuleBytesFallback(const FBytecodeModule& Module) noexcept
		{
			std::uint64_t Bytes = sizeof(FBytecodeModule) + Module.EntryModulePath.size();
			for (const auto& Text : Module.StringPool)
			{
				Bytes += sizeof(std::string) + Text.size();
			}
			for (const auto& Function : Module.Functions)
			{
				Bytes += sizeof(FBytecodeFunction) + Function.Name.size() + Function.ModulePath.size() +
				    Function.Code.size();
			}
			Bytes += Module.InitCode.size();
			return Bytes;
		}

		std::filesystem::path ArtifactComparisonPath(const std::filesystem::path& Path)
		{
#if defined(_WIN32)
			// Keep extended prefixes for file access. For lexical comparisons, use
			// the public spelling, which preserves verbatim-only Windows names.
			const auto Text = PathUtil::ToUtf8(Path);
#if defined(__cpp_char8_t) && __cpp_char8_t >= 201811L
			return std::filesystem::path(std::u8string(Text.begin(), Text.end()));
#else
			return std::filesystem::u8path(Text);
#endif
#else
			return Path;
#endif
		}

		void Write(std::vector<std::uint8_t>& Bytes, const std::string& Text)
		{
			if (Text.size() > UINT32_MAX)
			{
				throw std::runtime_error("gui.artifact.identity_limit");
			}
			const auto Length = static_cast<std::uint32_t>(Text.size());
			for (unsigned I = 0; I < 4; ++I)
			{
				Bytes.push_back(static_cast<std::uint8_t>(Length >> (I * 8)));
			}
			Bytes.insert(Bytes.end(), Text.begin(), Text.end());
		}

		bool AddModuleBase(
		    FManifest& Manifest,
		    const std::filesystem::path& FrameworkRoot,
		    const std::filesystem::path& Root,
		    const std::string& Original,
		    const std::string& Packaged,
		    std::string& Error)
		{
			if (Original.empty() && Packaged.empty())
			{
				return true;
			}
			if (Original.empty() || Packaged.empty())
			{
				Error = "gui.artifact.module_mapping_mismatch";
				return false;
			}
			const auto OriginalPath = PathUtil::FromUtf8(Original);
			const auto Parent = ArtifactComparisonPath(OriginalPath.parent_path());
			const bool Framework = Parent == FrameworkRoot || Parent == FrameworkRoot / "Gui" ||
								   Original == "veroscript.gui.framework" ||
								   Original.rfind("veroscript.gui.framework/", 0) == 0;
			if (Original.front() == '<' && !Framework)
			{
				return true;
			}
			// Libraries on another volume need no GUI base unless they define a baked
			// GUI resource (validated above). Do not reject an unrelated stdlib SDK.
			const auto Base = Framework ? std::filesystem::path{}
			    : ArtifactComparisonPath(std::filesystem::absolute(OriginalPath).lexically_normal()).lexically_relative(Root);
			if (!Framework && (Base.empty() || Base.is_absolute()))
			{
				return true;
			}
			const FModuleBase Candidate{PathUtil::ToUtf8(Base), Framework};
			const auto Existing = Manifest.Modules.find(Packaged);
			if (Existing != Manifest.Modules.end())
			{
				if (Existing->second.Path != Candidate.Path || Existing->second.bFramework != Candidate.bFramework)
				{
					Error = "gui.artifact.module_base_conflict: " + Packaged;
					return false;
				}
				return true;
			}
			Manifest.Modules.emplace(Packaged, Candidate);
			return true;
		}

		bool ProjectGuiArtifactModules(
		    FManifest& Manifest,
		    const FBytecodeModule& PortableModule,
		    const FPackagePathProjection& Projection,
		    const std::size_t ExpectedFunctionCount,
		    const std::size_t ExpectedGlobalCount,
		    const std::filesystem::path& FrameworkRoot,
		    const std::filesystem::path& Root,
		    std::string& Error)
		{
			if (PortableModule.Functions.size() != ExpectedFunctionCount ||
			    PortableModule.GlobalMetadata.size() != ExpectedGlobalCount ||
			    Projection.Functions.size() != PortableModule.Functions.size() ||
			    Projection.Globals.size() != PortableModule.GlobalMetadata.size() ||
			    Projection.Entry.PackagedPath != PortableModule.EntryModulePath)
			{
				Error = "gui.artifact.module_mapping_mismatch";
				return false;
			}
			for (std::size_t I = 0; I < PortableModule.Functions.size(); ++I)
			{
				if (Projection.Functions[I].PackagedPath != PortableModule.Functions[I].ModulePath)
				{
					Error = "gui.artifact.module_mapping_mismatch";
					return false;
				}
			}
			for (std::size_t I = 0; I < PortableModule.GlobalMetadata.size(); ++I)
			{
				if (Projection.Globals[I].PackagedPath != PortableModule.GlobalMetadata[I].ModulePath)
				{
					Error = "gui.artifact.module_mapping_mismatch";
					return false;
				}
			}
			if (!AddModuleBase(Manifest, FrameworkRoot, Root,
			        Projection.Entry.OriginalPath, Projection.Entry.PackagedPath, Error))
			{
				return false;
			}
			for (const auto& Entry : Projection.Functions)
			{
				if (!AddModuleBase(Manifest, FrameworkRoot, Root,
				        Entry.OriginalPath, Entry.PackagedPath, Error))
				{
					return false;
				}
			}
			for (const auto& Entry : Projection.Globals)
			{
				if (!AddModuleBase(Manifest, FrameworkRoot, Root,
				        Entry.OriginalPath, Entry.PackagedPath, Error))
				{
					return false;
				}
			}
			return true;
		}

		void EncodeGuiArtifactMetadata(const FManifest& Manifest, FPackageBuildOptions& Options)
		{
			std::vector<std::uint8_t> Encoded;
			Write(Encoded, Artifact::ManifestFormat);
			Write(Encoded, Manifest.Scope);
			for (const auto& Entry : Manifest.Modules)
			{
				Write(Encoded, Entry.second.bFramework ? "framework" : "module");
				Write(Encoded, Entry.first);
				Write(Encoded, Entry.second.Path);
			}
			for (const auto& Entry : Manifest.Resources)
			{
				Write(Encoded, "resource");
				Write(Encoded, Entry);
			}
			for (const auto& Entry : Manifest.Assets)
			{
				Write(Encoded, "asset");
				Write(Encoded, Entry.first);
				Write(Encoded, Entry.second);
			}
			Options.HostMetadata[ManifestKey] = std::move(Encoded);
			const std::string Identity = std::string(ContractId) + ":" + ContractVersion;
			Options.HostMetadata[GuiArtifactContractKey] = {Identity.begin(), Identity.end()};
#if defined(VEROSCRIPT_WITH_APPLICATION)
			Options.HostMetadata[std::string(Application::ApplicationPreparationMetadataPrefix) + "gui"] = {
			    Application::ApplicationPreparationContractVersion.begin(),
			    Application::ApplicationPreparationContractVersion.end()};
#endif
		}

		bool BuildGuiArtifactImpl(
		    const FBytecodeModule* BorrowedModule,
		    std::unique_ptr<FBytecodeModule> OwnedModule,
		    FPackageBuildOptions Options,
		    std::vector<std::uint8_t>& Bytes,
		    std::string& Error,
		    const FGuiAssetOptions& Assets,
		    const std::string& InstalledFramework,
		    const bool bForceLegacy)
		try
		{
			Error.clear();
			const FBytecodeModule* SourceModule = OwnedModule ? OwnedModule.get() : BorrowedModule;
			if (!SourceModule)
			{
				Error = "gui.artifact.missing_module";
				return false;
			}

			const auto Root = ArtifactComparisonPath(
			    std::filesystem::absolute(PathUtil::FromUtf8(SourceModule->EntryModulePath)).lexically_normal().parent_path());
			const auto Relative = [&](const std::string& Source)
			{
				const auto Path = PathUtil::FromUtf8(Source);
				if (Source.empty() || Source.front() == '<')
				{
					throw std::runtime_error("gui.artifact.requires_module_resource_bases");
				}
				const auto Result =
				    ArtifactComparisonPath(std::filesystem::absolute(Path).lexically_normal()).lexically_relative(Root);
				if (Result.empty() || Result.is_absolute())
				{
					throw std::runtime_error("gui.artifact.nonportable_resource_base");
				}
				return PathUtil::ToUtf8(Result);
			};

			FManifest Manifest;
			std::uint64_t AssetBytes = 0;
			for (const auto& Source : Assets.Resources)
			{
				const auto Key = Relative(Source);
				if (!Manifest.Resources.insert(Key).second)
				{
					Error = "gui.artifact.duplicate_asset: " + Key;
					return false;
				}
				std::vector<std::uint8_t> Data;
				if (!(Assets.ReadResource ? Assets.ReadResource(Source, Data, Error)
										  : ReadGuiResourceFile(Source, Data, Error)))
				{
					return false;
				}
				AssetBytes += Data.size();
				if (Data.empty() || Data.size() > 64 * 1024 * 1024 || AssetBytes > 128 * 1024 * 1024)
				{
					Error = "gui.artifact.asset_limit";
					return false;
				}
				const auto Token = std::to_string(Manifest.Assets.size());
				Manifest.Assets.emplace(Key, Token);
				Options.HostMetadata[std::string("veroscript.gui.asset.") + Token] = std::move(Data);
			}
			Manifest.Scope = Options.PackageName + '@' + std::to_string(Options.PackageVersion);

			FPackagePreparationDispatch Dispatch;
			const bool bUseSinglePass = !bForceLegacy && ResolvePackagePreparationDispatch(Dispatch);

			const bool bNeedsStringPoolRewrite = std::any_of(
			    SourceModule->StringPool.begin(), SourceModule->StringPool.end(),
			    [](const std::string& Text)
			{
				return Text.rfind(GuiModuleMarker, 0) == 0 || Text.rfind(GuiSourceMarker, 0) == 0;
			});

			if (bNeedsStringPoolRewrite)
			{
				if (!OwnedModule)
				{
					const std::uint64_t CopyBytes = Dispatch.EstimateBytecodeModuleBytes
					    ? Dispatch.EstimateBytecodeModuleBytes(*BorrowedModule)
					    : EstimateModuleBytesFallback(*BorrowedModule);
					GuiWorkloadCounters().ModuleDeepCopies.fetch_add(1, std::memory_order_relaxed);
					GuiWorkloadCounters().ModuleDeepCopyBytes.fetch_add(CopyBytes, std::memory_order_relaxed);
					OwnedModule = std::make_unique<FBytecodeModule>(*BorrowedModule);
				}
				for (auto& Text : OwnedModule->StringPool)
				{
					if (Text.rfind(GuiModuleMarker, 0) == 0)
					{
						const auto Resource = Relative(Text.substr(std::char_traits<char>::length(GuiModuleMarker)));
						Manifest.Resources.insert(Resource);
						Text = std::string(GuiBakedMarker) + Manifest.Scope + '/' + Resource;
					}
					else if (Text.rfind(GuiSourceMarker, 0) == 0)
					{
						const auto Source = Text.substr(std::char_traits<char>::length(GuiSourceMarker));
						if (IsResourceDependencyId(Source))
						{
							FResourceRequest Request;
							std::string Requester;
							if (!ParseResourceDependencyId(Source, Request, Requester))
							{
								throw std::runtime_error("gui.artifact.invalid_resource_identity");
							}
							Text = "resource:" + Request.ProviderId + '/' + Request.ModuleId + '/' + Request.Group + '/' +
								   Request.Path;
						}
						else
						{
							Text = Manifest.Scope + '/' + Relative(Source);
						}
					}
				}
			}

			const FBytecodeModule& ActiveModule = OwnedModule ? *OwnedModule : *BorrowedModule;
			const std::size_t OriginalFunctionCount = ActiveModule.Functions.size();
			const std::size_t OriginalGlobalCount = ActiveModule.GlobalMetadata.size();
			const auto FrameworkRoot = ArtifactComparisonPath(PathUtil::FromUtf8(
			    InstalledFramework.empty() ? GetGuiScriptLibraryPath() : InstalledFramework).parent_path());

			if (bUseSinglePass)
			{
				const FPackageWorkloadCounters CoreBefore = Dispatch.GetPackageWorkloadCounters
				    ? Dispatch.GetPackageWorkloadCounters()
				    : FPackageWorkloadCounters{};

				FPreparedPackageHandle Prepared;
				const bool bPrepared = OwnedModule
				    ? Dispatch.PrepareOwnedPackageForEncoding(std::move(OwnedModule), Options, Prepared, Error)
				    : Dispatch.PreparePackageForEncoding(*BorrowedModule, Options, Prepared, Error);

				if (Dispatch.GetPackageWorkloadCounters)
				{
					const FPackageWorkloadCounters CoreAfter = Dispatch.GetPackageWorkloadCounters();
					if (CoreAfter.ModuleDeepCopies >= CoreBefore.ModuleDeepCopies)
					{
						GuiWorkloadCounters().ModuleDeepCopies.fetch_add(
						    CoreAfter.ModuleDeepCopies - CoreBefore.ModuleDeepCopies, std::memory_order_relaxed);
					}
					if (CoreAfter.ModuleDeepCopyBytes >= CoreBefore.ModuleDeepCopyBytes)
					{
						GuiWorkloadCounters().ModuleDeepCopyBytes.fetch_add(
						    CoreAfter.ModuleDeepCopyBytes - CoreBefore.ModuleDeepCopyBytes, std::memory_order_relaxed);
					}
					if (CoreAfter.PortablePreparations >= CoreBefore.PortablePreparations)
					{
						GuiWorkloadCounters().PortablePreparations.fetch_add(
						    CoreAfter.PortablePreparations - CoreBefore.PortablePreparations, std::memory_order_relaxed);
					}
				}

				if (!bPrepared || !Prepared)
				{
					return false;
				}

				const FBytecodeModule* PortableModule = Dispatch.GetPreparedPackageModule(*Prepared);
				const FPackagePathProjection* Projection = Dispatch.GetPreparedPackagePathProjection(*Prepared);
				if (!PortableModule || !Projection ||
				    !ProjectGuiArtifactModules(Manifest, *PortableModule, *Projection,
				        OriginalFunctionCount, OriginalGlobalCount, FrameworkRoot, Root, Error))
				{
					if (Error.empty())
					{
						Error = "gui.artifact.module_mapping_mismatch";
					}
					return false;
				}

				EncodeGuiArtifactMetadata(Manifest, Options);

				std::vector<std::uint8_t> OutputBytes;
				if (!Dispatch.EncodePreparedPackage(*Prepared, Options.HostMetadata, OutputBytes, Error))
				{
					return false;
				}
				GuiWorkloadCounters().FinalPackageEncodes.fetch_add(1, std::memory_order_relaxed);
				Bytes = std::move(OutputBytes);
				return true;
			}

			// Legacy 0.3.1 native script services fallback (BuildPackage + ReadPackage + BuildPackage).
			GuiWorkloadCounters().LegacyFallbackBuilds.fetch_add(1, std::memory_order_relaxed);
			std::vector<std::uint8_t> Intermediate;
			if (!BuildPackage(ActiveModule, Options, Intermediate, Error))
			{
				return false;
			}
			GuiWorkloadCounters().IntermediatePackageEncodes.fetch_add(1, std::memory_order_relaxed);
			FPackageData Portable;
			if (!ReadPackage({Intermediate.data(), Intermediate.size()}, Portable, Error))
			{
				return false;
			}
			GuiWorkloadCounters().IntermediatePackageDecodes.fetch_add(1, std::memory_order_relaxed);
			if (!Portable.Module ||
			    Portable.Module->Functions.size() != ActiveModule.Functions.size() ||
			    Portable.Module->GlobalMetadata.size() != ActiveModule.GlobalMetadata.size())
			{
				Error = "gui.artifact.module_mapping_mismatch";
				return false;
			}
			if (!AddModuleBase(Manifest, FrameworkRoot, Root,
			        ActiveModule.EntryModulePath, Portable.Module->EntryModulePath, Error))
			{
				return false;
			}
			for (std::size_t I = 0; I < ActiveModule.Functions.size(); ++I)
			{
				if (!AddModuleBase(Manifest, FrameworkRoot, Root,
				        ActiveModule.Functions[I].ModulePath, Portable.Module->Functions[I].ModulePath, Error))
				{
					return false;
				}
			}
			for (std::size_t I = 0; I < ActiveModule.GlobalMetadata.size(); ++I)
			{
				if (!AddModuleBase(Manifest, FrameworkRoot, Root,
				        ActiveModule.GlobalMetadata[I].ModulePath, Portable.Module->GlobalMetadata[I].ModulePath, Error))
				{
					return false;
				}
			}
			EncodeGuiArtifactMetadata(Manifest, Options);
			std::vector<std::uint8_t> OutputBytes;
			if (!BuildPackage(ActiveModule, Options, OutputBytes, Error))
			{
				return false;
			}
			GuiWorkloadCounters().FinalPackageEncodes.fetch_add(1, std::memory_order_relaxed);
			Bytes = std::move(OutputBytes);
			return true;
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.artifact.failure: ") + Exception.what();
			return false;
		}

	} // namespace

	FGuiArtifactWorkloadCounters GetGuiArtifactWorkloadCounters() noexcept
	{
		const auto& State = GuiWorkloadCounters();
		FGuiArtifactWorkloadCounters Snapshot;
		Snapshot.ModuleDeepCopies = State.ModuleDeepCopies.load(std::memory_order_relaxed);
		Snapshot.ModuleDeepCopyBytes = State.ModuleDeepCopyBytes.load(std::memory_order_relaxed);
		Snapshot.PortablePreparations = State.PortablePreparations.load(std::memory_order_relaxed);
		Snapshot.IntermediatePackageEncodes = State.IntermediatePackageEncodes.load(std::memory_order_relaxed);
		Snapshot.IntermediatePackageDecodes = State.IntermediatePackageDecodes.load(std::memory_order_relaxed);
		Snapshot.FinalPackageEncodes = State.FinalPackageEncodes.load(std::memory_order_relaxed);
		Snapshot.LegacyFallbackBuilds = State.LegacyFallbackBuilds.load(std::memory_order_relaxed);
		return Snapshot;
	}

	void ResetGuiArtifactWorkloadCounters() noexcept
	{
		auto& State = GuiWorkloadCounters();
		State.ModuleDeepCopies.store(0, std::memory_order_relaxed);
		State.ModuleDeepCopyBytes.store(0, std::memory_order_relaxed);
		State.PortablePreparations.store(0, std::memory_order_relaxed);
		State.IntermediatePackageEncodes.store(0, std::memory_order_relaxed);
		State.IntermediatePackageDecodes.store(0, std::memory_order_relaxed);
		State.FinalPackageEncodes.store(0, std::memory_order_relaxed);
		State.LegacyFallbackBuilds.store(0, std::memory_order_relaxed);
	}

	bool BuildGuiArtifact(const FCompileResult& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets,
						  const std::string& InstalledFramework)
	{
		return BuildGuiArtifactImpl(Compilation.Module.get(), nullptr, std::move(Options), Bytes, Error, Assets,
		    InstalledFramework, false);
	}

	bool BuildGuiArtifact(FCompileResult&& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets,
						  const std::string& InstalledFramework)
	{
		return BuildGuiArtifactImpl(nullptr, std::move(Compilation.Module), std::move(Options), Bytes, Error, Assets,
		    InstalledFramework, false);
	}

	bool BuildGuiArtifactWithLegacyPackageService(const FCompileResult& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets,
						  const std::string& InstalledFramework)
	{
		return BuildGuiArtifactImpl(Compilation.Module.get(), nullptr, std::move(Options), Bytes, Error, Assets,
		    InstalledFramework, true);
	}

	bool ValidateGuiArtifactPathProjectionForTest(const FBytecodeModule& PortableModule,
						  const FPackagePathProjection& Projection, const std::string& EntryRootPath,
						  const std::string& InstalledFramework, std::string& Error)
	{
		Error.clear();
		FManifest Manifest;
		const auto Root = ArtifactComparisonPath(
		    std::filesystem::absolute(PathUtil::FromUtf8(EntryRootPath)).lexically_normal().parent_path());
		const auto FrameworkRoot = ArtifactComparisonPath(PathUtil::FromUtf8(
		    InstalledFramework.empty() ? GetGuiScriptLibraryPath() : InstalledFramework).parent_path());
		return ProjectGuiArtifactModules(Manifest, PortableModule, Projection,
		    PortableModule.Functions.size(), PortableModule.GlobalMetadata.size(),
		    FrameworkRoot, Root, Error);
	}

} // namespace VeroScript::Gui
