// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiArtifact.h"
#include "VeroScriptGuiArtifactManifest.h"
#include "Bindings/VeroScriptGuiScriptLibrary.h"
#include "VeroScriptPath.h"
#include "VeroScriptResources.h"
#if defined(VEROSCRIPT_WITH_APPLICATION)
#include "VeroScriptApplication.h"
#endif
#include <filesystem>
#include <stdexcept>

namespace VeroScript::Gui
{
	using Artifact::FManifest;
	using Artifact::FModuleBase;
	using Artifact::ManifestKey;

	namespace
	{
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

	} // namespace

	bool BuildGuiArtifact(const FCompileResult& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets,
						  const std::string& InstalledFramework)
	try
	{
		auto Module = *Compilation.Module;
		const auto Root = ArtifactComparisonPath(
		    std::filesystem::absolute(PathUtil::FromUtf8(Module.EntryModulePath)).lexically_normal().parent_path());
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
		for (auto& Text : Module.StringPool)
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
		std::vector<std::uint8_t> Intermediate;
		if (!BuildPackage(Module, Options, Intermediate, Error))
		{
			return false;
		}
		FPackageData Portable;
		if (!ReadPackage({Intermediate.data(), Intermediate.size()}, Portable, Error))
		{
			return false;
		}
		if (Portable.Module->Functions.size() != Module.Functions.size() ||
			Portable.Module->GlobalMetadata.size() != Module.GlobalMetadata.size())
		{
			Error = "gui.artifact.module_mapping_mismatch";
			return false;
		}
		const auto FrameworkRoot = ArtifactComparisonPath(PathUtil::FromUtf8(
		    InstalledFramework.empty() ? GetGuiScriptLibraryPath() : InstalledFramework).parent_path());
		const auto AddModule = [&](const std::string& Original, const std::string& Packaged)
		{
			if (Original.empty() || Packaged.empty() || Manifest.Modules.count(Packaged))
			{
				return;
			}
			const auto OriginalPath = PathUtil::FromUtf8(Original);
			const auto Parent = ArtifactComparisonPath(OriginalPath.parent_path());
			const bool Framework = Parent == FrameworkRoot || Parent == FrameworkRoot / "Gui" ||
								   Original == "veroscript.gui.framework" ||
								   Original.rfind("veroscript.gui.framework/", 0) == 0;
			if (Original.front() == '<' && !Framework)
			{
				return;
			}
			// Libraries on another volume need no GUI base unless they define a baked
			// GUI resource (validated above). Do not reject an unrelated stdlib SDK.
			const auto Base = Framework ? std::filesystem::path{}
			    : ArtifactComparisonPath(std::filesystem::absolute(OriginalPath).lexically_normal()).lexically_relative(Root);
			if (!Framework && (Base.empty() || Base.is_absolute()))
			{
				return;
			}
			Manifest.Modules.emplace(Packaged, FModuleBase{PathUtil::ToUtf8(Base), Framework});
		};
		AddModule(Module.EntryModulePath, Portable.Module->EntryModulePath);
		for (std::size_t I = 0; I < Module.Functions.size(); ++I)
		{
			AddModule(Module.Functions[I].ModulePath, Portable.Module->Functions[I].ModulePath);
		}
		for (std::size_t I = 0; I < Module.GlobalMetadata.size(); ++I)
		{
			AddModule(Module.GlobalMetadata[I].ModulePath, Portable.Module->GlobalMetadata[I].ModulePath);
		}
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
		return BuildPackage(Module, Options, Bytes, Error);
	}
	catch (const std::exception& Exception)
	{
		Error = std::string("gui.artifact.failure: ") + Exception.what();
		return false;
	}

} // namespace VeroScript::Gui
