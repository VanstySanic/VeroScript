// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptApplicationPackages.h"
#include "VeroScriptLocale.h"
#include "VeroScriptPath.h"
#include "json/json.hpp"
#include <algorithm>
#include <filesystem>

namespace VeroScript::Application
{
	bool InspectBundledApplicationBackendOptions(const FApplication& App, bool& Bundled,
	    std::map<std::string, std::string>& Out, std::string& Error)
	{
		Out.clear();
		Error.clear();
		const auto Descriptor = nlohmann::json::parse(App.GetDescriptorJson());
		const auto& Environment = Descriptor.at("environment");
		Bundled = Environment.at("mode") == "bundled";
		if (!Bundled) return true;
		const auto Root = Environment.at("path").get<std::string>();
		const Packages::FClientOptions Options;
		const auto Read = [&](const std::string& Path, std::string& Text, std::string& Failure)
		{
			FArtifactData Data;
			FDiagnostic Diagnostic;
			if (!App.ReadStored(Root + "/" + Path, Data, Diagnostic, {Options.Limits.MaxManifestBytes, {}}))
			{
				Failure = Diagnostic.Code + ": " + Diagnostic.Message;
				return false;
			}
			Text.assign(Data.Bytes.begin(), Data.Bytes.end());
			return true;
		};
		std::string Deployment;
		if (!Read("veroscript-deployment.json", Deployment, Error)) return false;
		Packages::FDiagnostic Diagnostic;
		if (Packages::FPackageManager().ReadDeploymentBackendOptions(Deployment, Read, !App.IsSourceEntry(), Out, Diagnostic, Options))
		{
			return true;
		}
		Error = Diagnostic.Code + ": " + Diagnostic.Message;
		return false;
	}

	namespace
	{
		bool ReadLockedProvisioningInput(const FApplication& App, Packages::FLockedProvisioningInput& Input,
		    std::string& Error, const Packages::FClientOptions& Options)
		{
			Input = {};
			const auto Descriptor = nlohmann::json::parse(App.GetDescriptorJson());
			if (!App.HasLockedProvisioning())
			{
				Error = Locale::FormatDiagnosticMessage(
				    "app.locked_provisioning_not_declared", {},
				    "application does not declare locked external provisioning");
				return false;
			}
			const auto ReadText = [&](const std::string& Path, std::uint64_t MaxBytes, std::string& Text)
			{
				FArtifactData Data;
				FDiagnostic Diagnostic;
				if (!App.ReadStored(Path, Data, Diagnostic, {MaxBytes, Options.CheckCancelled}))
				{
					Error = Diagnostic.Code + ": " + Diagnostic.Message;
					return false;
				}
				Text.assign(Data.Bytes.begin(), Data.Bytes.end());
				return true;
			};
			if (!ReadText("dependencies/veroscript-project.json", Options.Limits.MaxManifestBytes, Input.ProjectJson) ||
			    !ReadText("dependencies/veroscript.lock", Options.Limits.MaxStateBytes, Input.LockJson))
			{
				return false;
			}
			Input.TargetJson = Descriptor.at("platform").dump();
			Input.RequireCompileUsage = App.IsSourceEntry();
			return true;
		}
	}

	bool InspectLockedApplicationBackendOptions(const FApplication& App, bool& LockedProvisioned,
	    std::map<std::string, std::string>& Out, std::string& Error)
	{
		Out.clear();
		Error.clear();
		LockedProvisioned = App.HasLockedProvisioning();
		if (!LockedProvisioned) return true;
		const Packages::FClientOptions Options;
		Packages::FLockedProvisioningInput Input;
		if (!ReadLockedProvisioningInput(App, Input, Error, Options)) return false;
		Packages::FLockedProvisioningPlan Plan;
		Packages::FDiagnostic Diagnostic;
		if (!Packages::ValidateLockedProvisioning(Input, Plan, Diagnostic, Options))
		{
			Error = Diagnostic.Code + ": " + Diagnostic.Message;
			return false;
		}
		Out = std::move(Plan.BackendOptions);
		return true;
	}

	bool VerifyExternalEnvironmentForLockedApplication(const FApplication& App,
	    const Packages::FInstalledEnvironment& Env, std::string& Error,
	    const Packages::FClientOptions& Options)
	{
		Error.clear();
		Packages::FLockedProvisioningInput Input;
		if (!ReadLockedProvisioningInput(App, Input, Error, Options)) return false;
		Packages::FDiagnostic Diagnostic;
		if (!Packages::VerifyInstalledMatchesLockedProvisioning(Env, Input, Diagnostic, Options))
		{
			Error = Diagnostic.Code + ": " + Diagnostic.Message;
			return false;
		}
		return true;
	}

	bool ComputeLockedEnvironmentDirectory(const FApplication& App, const std::string& DataRoot,
	    std::string& OutDirectory, std::string& Error, const Packages::FClientOptions& Options)
	{
		OutDirectory.clear();
		Error.clear();
		if (DataRoot.empty())
		{
			Error = Locale::FormatDiagnosticMessage(
			    "app.locked_provisioning_requires_data_root", {},
			    "locked provisioning requires an explicit writable application data root");
			return false;
		}
		FDiagnostic PathDiag;
		if (!CheckPhysicalPath(DataRoot, true, PathDiag))
		{
			Error = PathDiag.Code + ": " + PathDiag.Message;
			return false;
		}
		Packages::FLockedProvisioningInput Input;
		if (!ReadLockedProvisioningInput(App, Input, Error, Options)) return false;
		Packages::FLockedProvisioningPlan Plan;
		Packages::FDiagnostic Diagnostic;
		if (!Packages::ValidateLockedProvisioning(Input, Plan, Diagnostic, Options))
		{
			Error = Diagnostic.Code + ": " + Diagnostic.Message;
			return false;
		}
		nlohmann::json VendorIdentity = nlohmann::json::array();
		for (const auto& Vendor : Plan.VendorFiles)
		{
			FArtifactData ArchiveData;
			FDiagnostic ReadDiag;
			const auto EntryPath = "dependencies/" + Vendor.RelativePath;
			if (!App.ReadStored(EntryPath, ArchiveData, ReadDiag, {Options.Limits.MaxArchiveBytes, Options.CheckCancelled}))
			{
				Error = ReadDiag.Code + ": " + ReadDiag.Message;
				return false;
			}
			const auto ActualSha = ContentSha256(ArchiveData.Bytes);
			if (ActualSha != Vendor.Sha256)
			{
				Error = "locked-vendor-digest: " + Locale::FormatDiagnosticMessage(
				    "app.locked_vendor_digest_mismatch", {Vendor.RelativePath},
				    "shipped vendor archive differs from veroscript.lock: " + Vendor.RelativePath);
				return false;
			}
			std::string SigSha;
			if (ArchiveData.SignatureRecords)
			{
				SigSha = ContentSha256(*ArchiveData.SignatureRecords);
			}
			VendorIdentity.push_back({{"path", Vendor.RelativePath}, {"sha256", ActualSha}, {"sigSha256", SigSha}});
		}
		const auto AppDigest = ContentSha256(App.GetId()).substr(0, 16);
		const auto EnvKey = ContentSha256(nlohmann::json{
		    {"format", "veroscript-locked-env"},
		    {"formatVersion", "0.1.1"},
		    {"appId", App.GetId()},
		    {"target", nlohmann::json::parse(Plan.TargetJson)},
		    {"projectSha256", Plan.ProjectSha256},
		    {"lockSha256", Plan.LockSha256},
		    {"vendor", VendorIdentity}}.dump()).substr(0, 32);
		const auto Dir = (PathUtil::FromUtf8(DataRoot) / AppDigest / EnvKey).lexically_normal();
		OutDirectory = PathUtil::ToUtf8(Dir);
		return true;
	}

	bool TryLoadWarmLockedEnvironment(const FApplication& App, const std::string& DataRoot,
	    std::shared_ptr<const Packages::FInstalledEnvironment>& Out, bool& NeedsProvisioning,
	    std::string& Error, const Packages::FClientOptions& Options)
	{
		Out.reset();
		NeedsProvisioning = false;
		Error.clear();
		std::string EnvDir;
		if (!ComputeLockedEnvironmentDirectory(App, DataRoot, EnvDir, Error, Options))
		{
			return false;
		}
		const auto DirPath = PathUtil::FromUtf8(EnvDir);
		if (!std::filesystem::exists(DirPath) || !std::filesystem::exists(DirPath / ".veroscript" / "state.json"))
		{
			NeedsProvisioning = true;
			return false;
		}
		Packages::FEnvironmentInput Input;
		Input.Root = EnvDir;
		Input.WorkingDirectory = EnvDir;
		Packages::FDiagnostic Diagnostic;
		std::shared_ptr<const Packages::FInstalledEnvironment> Loaded;
		if (!Packages::FPackageManager().Load(Input, Loaded, Diagnostic, Options))
		{
			if (Diagnostic.Code == "environment-uninstalled" || Diagnostic.Code == "requirements-missing" ||
			    Diagnostic.Code == "recovery-required")
			{
				NeedsProvisioning = true;
			}
			Error = Diagnostic.Code + ": " + Diagnostic.Message;
			return false;
		}
		if (!VerifyExternalEnvironmentForLockedApplication(App, *Loaded, Error, Options))
		{
			return false;
		}
		Out = std::move(Loaded);
		return true;
	}

	void ConfigurePackageApplicationServices(FApplicationServices& S,
	    std::shared_ptr<const Packages::FInstalledEnvironment> External, Packages::FCoreEnvironmentOptions Base,
	    std::function<void(std::vector<FNativeServiceProviderDesc>, std::shared_ptr<const FModuleEnvironment>,
	        FApplicationBackendSelector)>
	        ProvidersReady)
	{
		if (!Base.ArtifactDecoder && S.Protection)
		{
			Base.ArtifactDecoder = S.Protection;
		}
		const auto Build = [Base, Analysis = S.AnalysisOnly, ProvidersReady = std::move(ProvidersReady)](std::shared_ptr<const Packages::FInstalledEnvironment> Installed,
		                       bool Compile, const std::string& Services, std::shared_ptr<const FModuleEnvironment>& Out, std::string& Error)
		{
			try
			{
				if (!Installed)
				{
					Error = Locale::FormatDiagnosticMessage(
					    "app.no_selected_package_environment", {},
					    "application has no explicitly selected package environment");
					return false;
				}
				auto Options = Base;
				Options.AnalysisOnly = Analysis;
				Options.RuntimeOnly = !Compile;
				const auto Selections = nlohmann::json::parse(Services);
				if (!Selections.is_object())
				{
					Error = Locale::FormatDiagnosticMessage(
					    "app.service_selections_must_be_object", {},
					    "application service selections must be an object");
					return false;
				}
				for (auto I = Selections.begin(); I != Selections.end(); ++I)
				{
					if (!I.value().is_string())
					{
						Error = Locale::FormatDiagnosticMessage(
						    "app.service_selection_must_be_backend_id", {},
						    "application service selection must be a backend identifier");
						return false;
					}
					if (!Options.SelectedBackends.count(I.key()))
					{
						Options.SelectedBackends.emplace(I.key(), I.value());
					}
				}
				if (Options.EntryRoot.empty())
				{
					Options.EntryRoot = Installed->GetLayout().Root;
				}
				Packages::FDiagnostic E;
				std::vector<FNativeServiceProviderDesc> Providers;
				if (!Installed->BuildCoreEnvironment(Options, Out, E, ProvidersReady ? &Providers : nullptr))
				{
					Error = E.Code + ": " + E.Message;
					return false;
				}
				if (ProvidersReady)
				{
					ProvidersReady(std::move(Providers), Out,
					    [Environment = Out](std::string_view Role)
					{
						return ResolveBackendSelection(Role, {}, Environment->GetDescription().SelectedBackends);
					});
				}
				return true;
			}
			catch (const std::exception& E)
			{
				Error = E.what();
				return false;
			}
		};
		S.LoadEnvironment = [Build](const std::string& Root, bool Compile, const std::string& Services,
		                        std::shared_ptr<const FModuleEnvironment>& Out, std::string& Error)
		{
			// ZIP content has no empty directories. Recreate only empty generated roots
			// explicitly declared by the deployment, inside the materialized cache.
			try
			{
				FArtifactData Record;
				if (!ReadArtifactFile({PathUtil::ToUtf8((PathUtil::FromUtf8(Root) / "veroscript-deployment.json")), "generic", {}}, {4ull << 20, {}}, Record, Error)) return false;
				const auto Descriptor = nlohmann::json::parse(Record.Bytes);
				if (Descriptor.at("format") != "veroscript-deployment" || Descriptor.at("formatVersion") != Packages::DeploymentFormatVersion ||
				    !Descriptor.at("packages").is_array() || Descriptor.at("packages").size() > 4096)
				{
					Error = Locale::FormatDiagnosticMessage(
					    "app.invalid_deployment_descriptor", {}, "invalid deployment descriptor");
					return false;
				}
				if (Compile)
				{
					const auto Usage = Descriptor.at("usage").get<std::vector<std::string>>();
					if (std::find(Usage.begin(), Usage.end(), "compile") == Usage.end())
					{
						Error = Locale::FormatDiagnosticMessage(
						    "app.source_app_requires_compile_deployment", {},
						    "source applications require a deployment retaining compile usage");
						return false;
					}
				}
				for (const auto& P : Descriptor.at("packages"))
				{
					if (!P.at("generatedInventory").is_array() || !P.at("generatedInventory").empty())
					{
						continue;
					}
					const auto Relative = P.at("generated").get<std::string>();
					if (!ValidateContentPath(Relative, Error)) return false;
					const auto Directory = PathUtil::FromUtf8(PathUtil::ToUtf8((PathUtil::FromUtf8(Root) / PathUtil::FromUtf8(Relative))));
					FDiagnostic E;
					if (!CheckPhysicalPath(PathUtil::ToUtf8(Directory), true, E))
					{
						Error = E.Message;
						return false;
					}
					std::filesystem::create_directories(Directory);
					if (!CheckPhysicalPath(PathUtil::ToUtf8(Directory), false, E))
					{
						Error = E.Message;
						return false;
					}
				}
			}
			catch (...)
			{
				Error = Locale::FormatDiagnosticMessage(
				    "app.cannot_prepare_deployment_directories", {},
				    "cannot prepare declared deployment directories");
				return false;
			}
			Packages::FDiagnostic E;
			std::shared_ptr<const Packages::FInstalledEnvironment> Installed;
			if (!Packages::FPackageManager().LoadDeployment(Root, Installed, E))
			{
				Error = E.Code + ": " + E.Message;
				return false;
			}
			return Build(std::move(Installed), Compile, Services, Out, Error);
		};
		if (External)
		{
			S.LoadExternalEnvironment = [Build, External = std::move(External)](bool Compile,
			                                const std::string& Services, std::shared_ptr<const FModuleEnvironment>& Out, std::string& Error)
			{
				return Build(External, Compile, Services, Out, Error);
			};
		}
	}
}
