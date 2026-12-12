// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptApplication.h"
#include "VeroScriptApplicationOptions.h"
#include "VeroScriptExecutable.h"
#include "VeroScriptProcess.h"
#include "VeroScriptHost.h"
#include "VeroScriptLocale.h"
#include "VeroScriptSession.h"
#include "VeroScriptPath.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptBytecodeVmAssembly.h"
#if defined(VEROSCRIPT_APPLICATION_PACKAGE_INSTALLER)
#include "VeroScriptApplicationPackageInstaller.h"
#elif defined(VEROSCRIPT_APPLICATION_PACKAGES)
#include "VeroScriptApplicationPackages.h"
#endif
#include <filesystem>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cctype>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if defined(VEROSCRIPT_APPLICATION_BOOTSTRAP)
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif
#elif defined(__linux__)
#include <unistd.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Application;
	namespace fs = std::filesystem;
	std::string SelfPath()
	{
		#if defined(_WIN32)
		std::wstring W(32768, L'\0');
		const auto N = GetModuleFileNameW(nullptr, W.data(), static_cast<DWORD>(W.size()));
		if (!N || N >= W.size()) return {};
		W.resize(N);
		return PathUtil::ToUtf8(fs::path(W));
		#elif defined(__linux__)
		std::string S(65536, '\0');
		const auto N = ::readlink("/proc/self/exe", S.data(), S.size());
		if (N <= 0 || static_cast<std::size_t>(N) >= S.size()) return {};
		S.resize(static_cast<std::size_t>(N));
		return S;
		#elif defined(__APPLE__)
		std::uint32_t N = 0;
		_NSGetExecutablePath(nullptr, &N);
		std::string S(N, '\0');
		if (_NSGetExecutablePath(S.data(), &N) != 0) return {};
		S.resize(std::char_traits<char>::length(S.c_str()));
		return PathUtil::ToUtf8(fs::absolute(PathUtil::FromUtf8(S)).lexically_normal());
		#else
		return {};
		#endif
	}
	std::string AbsolutePath(std::string_view Path)
	{
		return Path.empty() ? std::string{} : PathUtil::ToUtf8(fs::absolute(PathUtil::FromUtf8(Path)).lexically_normal());
	}

	std::shared_ptr<const FProtection> ApplicationProtection(std::string_view Crypto, std::string_view Keyring,
	    bool RequireSignature)
	{
		if (Crypto.empty() && Keyring.empty() && !RequireSignature) return {};
		if (Crypto.empty() || Keyring.empty())
			throw std::runtime_error(Locale::FormatDiagnosticMessage(
			    "app.protection_requires_crypto_and_keyring", {},
			    "protection requires an explicit crypto library and trusted keyring"));
		FDiagnostic Error;
		auto Provider = LoadSodiumCrypto(AbsolutePath(Crypto), Error);
		if (!Provider) throw std::runtime_error(Error.Message);
		auto Keys = LoadProtectionKeys(AbsolutePath(Keyring), Error);
		if (!Keys) throw std::runtime_error(Error.Message);
		FTrustPolicy Policy;
		Policy.RequireSignature = RequireSignature;
		return std::make_shared<FProtection>(std::move(Provider), std::move(Keys), std::move(Policy));
	}

	std::shared_ptr<const FApplication> OpenApplication(std::string& File, const FApplicationServices& Services,
	    FDiagnostic& Error)
	{
		const auto P = PathUtil::FromUtf8(File);
		auto Extension = PathUtil::ToUtf8(P.extension());
		std::transform(Extension.begin(), Extension.end(), Extension.begin(), [](unsigned char C)
		{
			return static_cast<char>(std::tolower(C));
		});
		if (Extension == ".vsapp" || Extension == ".zip" || fs::is_directory(P) || P.filename() == "veroscript-app.json")
		{
			return FApplication::Open(P.filename() == "veroscript-app.json" ? PathUtil::ToUtf8(P.parent_path()) : File,
			    Services, Error);
		}
		std::vector<std::uint8_t> Bytes;
		if (ReadExecutableApplication(File, Bytes, Error))
			return FApplication::Open(std::move(Bytes), Services, Error);
		#if defined(VEROSCRIPT_APPLICATION_BOOTSTRAP)
		if (fs::exists(P.parent_path() / "veroscript-app.json"))
		{
			File = PathUtil::ToUtf8(P.parent_path());
			return FApplication::Open(File, Services, Error);
		}
		const auto BundleApp = P.parent_path().parent_path() / "Resources" / "VeroScriptApp";
		if (P.parent_path().filename() == "MacOS" && fs::exists(BundleApp / "veroscript-app.json"))
		{
			File = PathUtil::ToUtf8(BundleApp);
			return FApplication::Open(File, Services, Error);
		}
		#endif
		return {};
	}

	#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
	using Application::Detail::FApplicationArguments;
	std::string EffectiveApplicationFile(const FApplicationArguments& Arguments, const std::string& DefaultFile)
	{
		return Arguments.File.empty() ? DefaultFile : AbsolutePath(Arguments.File);
	}

	bool SameApplicationTrust(const FApplicationArguments& A, const FApplicationArguments& B)
	{
		return A.Get("--crypto-library") == B.Get("--crypto-library") && A.Get("--keyring") == B.Get("--keyring") &&
		    A.Get("--require-signature") == B.Get("--require-signature");
	}

	bool SameApplicationMetadataSources(const FApplicationArguments& A, const FApplicationArguments& B)
	{
		return A.File == B.File && A.Get("--path") == B.Get("--path") && SameApplicationTrust(A, B);
	}

	void ValidateApplicationAliases(const std::map<std::string, std::string>& Aliases)
	{
		for (const auto& [Name, Role] : Aliases)
		{
			const auto Option = "--" + Name;
			const auto Canonical = Application::Detail::BackendOptionService(Option, {});
			if (Application::Detail::ApplicationValueOption(Option) || Application::Detail::ApplicationFlagOption(Option) ||
			    Option == "--component-info" || Option == "--runtime-capabilities" || ((Canonical == "vm" || Canonical == "jit") && Canonical != Role))
			{
				throw std::runtime_error("module backend option conflicts with " + Option);
			}
		}
	}

	struct FApplicationAliasMetadata
	{
		std::map<std::string, std::string> Options;
		std::shared_ptr<const Packages::FInstalledEnvironment> Installed;
		std::string Identity;
	};

	FApplicationAliasMetadata ReadApplicationAliasMetadata(const FApplicationArguments& Arguments,
	    const std::string& DefaultFile, const std::string& Executable,
	    const std::shared_ptr<const FProtection>& Protection)
	{
		FApplicationAliasMetadata Metadata;
		auto File = EffectiveApplicationFile(Arguments, DefaultFile);
		if (File.empty()) return Metadata;
		auto Services = CreateApplicationServices();
		Services.Protection = Protection;
		FDiagnostic Error;
		const auto App = OpenApplication(File, Services, Error);
		if (!App) throw std::runtime_error(Error.Code + ": " + Error.Message);
		Metadata.Identity = App->GetIdentity();
		bool Bundled = false;
		std::string Failure;
		if (!InspectBundledApplicationBackendOptions(*App, Bundled, Metadata.Options, Failure))
			throw std::runtime_error(Failure);
		if (!Bundled)
		{
			bool LockedProvisioned = false;
			if (!InspectLockedApplicationBackendOptions(*App, LockedProvisioned, Metadata.Options, Failure))
				throw std::runtime_error(Failure);
			if (LockedProvisioned)
			{
				return Metadata;
			}
			Packages::FRunEnvironmentRequest Request;
			Request.Executable = Executable;
			Request.StartupDirectory = PathUtil::ToUtf8(fs::current_path());
			Request.Selection.Path = AbsolutePath(Arguments.Get("--path"));
			const auto Path = PathUtil::FromUtf8(File);
			Request.EntryFile = fs::is_directory(Path) ? PathUtil::ToUtf8(Path / "veroscript-app.json") : File;
			Packages::FDiagnostic PackageError;
			// Explicit selection follows the same strict path as normal application execution.
			if (!Request.Selection.Path.empty())
			{
				Packages::FEnvironmentInput Input;
				Input.Root = Request.Selection.Path;
				if (!Packages::FPackageManager().Load(Input, Metadata.Installed, PackageError))
					throw std::runtime_error(PackageError.Code + ": " + PackageError.Message);
			}
			else if (!Packages::ResolveRunEnvironment(Request, Metadata.Installed, PackageError))
				throw std::runtime_error(PackageError.Code + ": " + PackageError.Message);
			if (Metadata.Installed &&
			    !Metadata.Installed->GetBackendOptions(Metadata.Options, PackageError, !App->IsSourceEntry()))
			{
				throw std::runtime_error(PackageError.Code + ": " + PackageError.Message);
			}
		}
		return Metadata;
	}
	#endif

	int Main(const std::vector<std::string>& Args)
	{
		try
		{
			if (Args.size() == 2 && Args[1] == "--component-info")
			{
				std::cout << HostApplicationTargetJson() << '\n';
				return 0;
			}
			if (Args.size() == 2 && Args[1] == "--runtime-capabilities")
			{
				#if defined(VEROSCRIPT_APPLICATION_PACKAGE_INSTALLER)
				std::cout << "{\"lockedProvisioning\":{\"formatVersion\":\"0.1.1\",\"supported\":true}}\n";
				#else
				std::cout << "{\"lockedProvisioning\":{\"formatVersion\":\"0.1.1\",\"supported\":false}}\n";
				#endif
				return 0;
			}
			const auto Executable = SelfPath();
			#if defined(VEROSCRIPT_APPLICATION_BOOTSTRAP)
			constexpr bool Bootstrap = true;
			const auto& DefaultFile = Executable;
			#else
			constexpr bool Bootstrap = false;
			const std::string DefaultFile;
			#endif
			auto Services = CreateApplicationServices();
			using Application::Detail::ScanApplicationArguments;
			auto Arguments = ScanApplicationArguments(Args, Bootstrap);
			#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
			std::shared_ptr<const Packages::FInstalledEnvironment> Installed;
			std::string ProbedApplicationIdentity;
			if (Arguments.UnresolvedAlias)
			{
				const auto Trial = ScanApplicationArguments(Args, Bootstrap, {}, true);
				const auto Crypto = Arguments.Get("--crypto-library");
				const auto Keyring = Arguments.Get("--keyring");
				const bool RequireSignature = !Arguments.Get("--require-signature").empty();
				// Only the confirmed prefix may select a native protection library.
				if (Crypto.empty() == Keyring.empty())
				{
					Services.Protection = ApplicationProtection(Crypto, Keyring, RequireSignature);
					const auto Try = [&](const FApplicationArguments& Candidate)
					{
						if (!SameApplicationTrust(Candidate, Arguments)) return false;
						FApplicationAliasMetadata Metadata;
						try
						{
							Metadata = ReadApplicationAliasMetadata(Candidate, DefaultFile, Executable, Services.Protection);
						}
						catch (const std::exception&)
						{
							// A trial can include host-shaped tokens that belong to the script.
							return false;
						}
						if (Metadata.Options.empty()) return false;
						auto Resolved = ScanApplicationArguments(Args, Bootstrap, Metadata.Options);
						if (!Resolved.UsedAlias || !SameApplicationMetadataSources(Candidate, Resolved)) return false;
						ValidateApplicationAliases(Metadata.Options);
						Installed = std::move(Metadata.Installed);
						ProbedApplicationIdentity = std::move(Metadata.Identity);
						Arguments = std::move(Resolved);
						return true;
					};
					if (!Try(Trial) && !SameApplicationMetadataSources(Trial, Arguments)) Try(Arguments);
				}
			}
			#endif
			if (!Arguments.Error.empty()) throw std::runtime_error(Arguments.Error);
			std::string File = Arguments.File.empty() ? DefaultFile : AbsolutePath(Arguments.File);
			if (File.empty())
				throw std::runtime_error("usage: veroscript-runtime [options] application.vsapp [-- args...]");
			const auto Environment = AbsolutePath(Arguments.Get("--path"));
			const auto Runtime = AbsolutePath(Arguments.Get("--runtime"));
			const auto Crypto = AbsolutePath(Arguments.Get("--crypto-library"));
			const auto Keyring = AbsolutePath(Arguments.Get("--keyring"));
			const bool RequireSignature = !Arguments.Get("--require-signature").empty();
			if (!Services.Protection) Services.Protection = ApplicationProtection(Crypto, Keyring, RequireSignature);
			if (const auto Cache = Arguments.Get("--application-cache"); !Cache.empty())
				Services.CacheRoot = AbsolutePath(Cache);
			if (const auto DataRoot = Arguments.Get("--application-data-root"); !DataRoot.empty())
				Services.DataRoot = AbsolutePath(DataRoot);
			const auto ExportDependenciesDir = AbsolutePath(Arguments.Get("--export-dependencies"));
			const bool Check = !Arguments.Get("--check").empty();
			const bool Offline = !Arguments.Get("--offline").empty();
			const bool NoInstall = !Arguments.Get("--no-install").empty();
			bool Delegated = false, VmExplicit = false;
			std::string ExpectedApplicationIdentity;
			std::map<std::string, std::string> Backends;
			std::string JitPath, VmPath;
			#if VEROSCRIPT_RUNTIME_HAS_VM && !defined(VEROSCRIPT_APPLICATION_BOOTSTRAP)
			VmPath = BytecodeVm::RuntimeLibraryPath(Executable);
			#endif
			const auto ProductVmPath = VmPath;
			for (const auto& Option : Arguments.Host)
			{
				if (Option.Name == "--application-delegated")
				{
					if (Delegated) throw std::runtime_error("duplicate delegation marker");
					Delegated = true;
				}
				else if (Option.Name == "--application-expected-identity")
				{
					if (!ExpectedApplicationIdentity.empty()) throw std::runtime_error("duplicate expected application identity");
					ExpectedApplicationIdentity = std::string(Option.Value);
				}
				else if (Option.Name == "--stdlib-path")
					Services.StandardLibraryPaths.push_back(AbsolutePath(Option.Value));
				const auto& Service = Option.Service;
				const auto Choice = Option.Value;
				if (Service.empty()) continue;
				if (Service != "vm" && Service != "jit")
				{
					Backends[Service] = Choice;
					continue;
				}
				if (Service == "vm" && Choice == "vs-bytecode")
				{
					VmExplicit = !ProductVmPath.empty();
					VmPath = ProductVmPath;
					Backends["vm"] = VmExplicit ? "" : std::string(Choice);
					continue;
				}
				const bool IsPath = Choice.find_first_of("/\\.") != std::string_view::npos;
				Backends[Service] = IsPath ? std::string{} : std::string(Choice);
				const auto Path = IsPath ? AbsolutePath(Choice) : std::string{};
				if (Service == "vm")
				{
					VmExplicit = IsPath;
					VmPath = IsPath ? Path : ProductVmPath;
				}
				else JitPath = Path;
			}
			const std::vector<std::string> ScriptArgs(Args.begin() + Arguments.ScriptStart, Args.end());
			std::shared_ptr<const IJitBackendFactory> Jit;
			#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
			if (!Environment.empty() && !Installed)
			{
				Packages::FEnvironmentInput Input;
				Input.Root = Environment;
				Packages::FDiagnostic Error;
				if (!Packages::FPackageManager().Load(Input, Installed, Error))
					throw std::runtime_error(Error.Code + ": " + Error.Message);
				std::map<std::string, std::string> Options;
				if (!Installed->GetBackendOptions(Options, Error))
					throw std::runtime_error(Error.Code + ": " + Error.Message);
				ValidateApplicationAliases(Options);
			}
			#endif
			Services.AnalysisOnly = Check;
			#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
			auto ExternalSlot = std::make_shared<std::shared_ptr<const Packages::FInstalledEnvironment>>(Installed);
			Packages::FCoreEnvironmentOptions Options;
			Options.SelectedBackends = Backends;
			ConfigurePackageApplicationServices(Services, Installed, Options);
			#elif !defined(VEROSCRIPT_APPLICATION_BOOTSTRAP)
			if (!Environment.empty())
			{
				throw std::runtime_error("this host has no package runtime adapter");
			}
			#endif
			FDiagnostic E;
			auto App = OpenApplication(File, Services, E);
			if (!App) throw std::runtime_error(E.Code + ": " + E.Message);
			if (!ExpectedApplicationIdentity.empty() && App->GetIdentity() != ExpectedApplicationIdentity)
				throw std::runtime_error("application-identity-changed: application changed during runtime handoff; retry the launch");
			#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
			if (!ProbedApplicationIdentity.empty() && ProbedApplicationIdentity != App->GetIdentity())
				throw std::runtime_error("application changed while resolving backend options");
			#endif
			const std::string OpenedApplicationIdentity = App->GetIdentity();
			if (!ExportDependenciesDir.empty())
			{
				if (!App->ExportDependencies(ExportDependenciesDir, E))
					throw std::runtime_error(E.Code + ": " + E.Message);
				return 0;
			}
			std::string RuntimeExe;
			std::shared_ptr<const void> RuntimeLease;
			#if defined(VEROSCRIPT_APPLICATION_BOOTSTRAP)
			std::vector<std::string> RuntimeStdlib;
			if (!App->ResolveRuntime(Runtime, RuntimeExe, RuntimeLease, E, &RuntimeStdlib))
			{
				throw std::runtime_error(E.Code + ": " + E.Message);
			}
			if (RuntimeExe.empty())
			{
				throw std::runtime_error("external Runtime requires --runtime <component-directory>");
			}
			if (Delegated)
			{
				throw std::runtime_error("a bootstrap cannot delegate twice");
			}
			FProcessRequest Process;
			Process.Executable = RuntimeExe;
			Process.WorkingDirectory = PathUtil::ToUtf8(fs::current_path());
			Process.Arguments = {"--application-file", File, "--application-delegated",
			    "--application-expected-identity", OpenedApplicationIdentity};
			if (Check)
			{
				Process.Arguments.push_back("--check");
			}
			if (Offline)
			{
				Process.Arguments.push_back("--offline");
			}
			if (NoInstall)
			{
				Process.Arguments.push_back("--no-install");
			}
			if (!Services.DataRoot.empty())
			{
				Process.Arguments.insert(Process.Arguments.end(), {"--application-data-root", Services.DataRoot});
			}
			if (!Crypto.empty())
			{
				Process.Arguments.insert(Process.Arguments.end(), {"--crypto-library", Crypto, "--keyring", Keyring});
			}
			if (RequireSignature)
			{
				Process.Arguments.push_back("--require-signature");
			}
			if (!Environment.empty())
				Process.Arguments.insert(Process.Arguments.end(), {"--path", Environment});
			#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
			else if (Installed)
				Process.Arguments.insert(Process.Arguments.end(), {"--path", Installed->GetLayout().Root});
			#endif
			for (const auto& Backend : Backends)
			{
				if (Backend.second.empty())
				{
					continue;
				}
				Process.Arguments.insert(Process.Arguments.end(), {"--" + Backend.first + "-backend", Backend.second});
			}
			for (const auto& Root : Services.StandardLibraryPaths)
				Process.Arguments.insert(Process.Arguments.end(), {"--stdlib-path", Root});
			for (const auto& Root : RuntimeStdlib)
			{
				Process.Arguments.insert(Process.Arguments.end(), {"--stdlib-path", Root});
			}
			if (!VmPath.empty())
			{
				Process.Arguments.insert(Process.Arguments.end(), {"--vm-backend", VmPath});
			}
			if (!JitPath.empty())
			{
				Process.Arguments.insert(Process.Arguments.end(), {"--jit-backend", JitPath});
			}
			Process.Arguments.insert(Process.Arguments.end(), {"--application-cache", Services.CacheRoot, "--"});
			Process.Arguments.insert(Process.Arguments.end(), ScriptArgs.begin(), ScriptArgs.end());
			Process.InheritEnvironment = true;
			Process.TimeoutMilliseconds = 0;
			Process.MaxOutputBytes = 0;
			#if defined(_WIN32)
			// The child pipes already contain the Runtime's output bytes.
			for (auto* Stream : {stdout, stderr})
			{
				const int Descriptor = _fileno(Stream);
				if (Descriptor >= 0 && _setmode(Descriptor, _O_BINARY) == -1)
					throw std::runtime_error("cannot set binary mode for Runtime output forwarding");
			}
			#endif
			Process.Output = [](std::string_view Text, bool Error)
			{
				auto& Stream = Error ? std::cerr : std::cout;
				Stream.write(Text.data(), static_cast<std::streamsize>(Text.size()));
				Stream.flush();
			};
			int Code;
			if (!RunProcess(Process, Code, E))
			{
				throw std::runtime_error(E.Code + ": " + E.Message);
			}
			return Code;
			#else
			(void)Delegated;
			(void)Runtime;
			#if defined(VEROSCRIPT_APPLICATION_PACKAGES)
			if (App->HasLockedProvisioning())
			{
				Packages::FClientOptions PackageOptions;
				PackageOptions.Offline = Offline;
				PackageOptions.ArtifactDecoder = Services.Protection;
				PackageOptions.VmBackendPath = VmPath;
				if (!Environment.empty())
				{
					std::string VerifyError;
					if (!Installed || !VerifyExternalEnvironmentForLockedApplication(*App, *Installed, VerifyError, PackageOptions))
					{
						throw std::runtime_error(VerifyError.empty()
						    ? Locale::FormatDiagnosticMessage(
						          "app.external_environment_mismatch", {},
						          "external environment does not match locked application; run veroscript install --path <dir> --locked")
						    : VerifyError);
					}
				}
				else if (Check)
				{
					bool NeedsProvisioning = false;
					std::string WarmError;
					if (!TryLoadWarmLockedEnvironment(*App, Services.DataRoot, Installed, NeedsProvisioning, WarmError, PackageOptions))
					{
						if (NeedsProvisioning)
						{
							throw std::runtime_error("locked-check-unprovisioned: " + Locale::FormatDiagnosticMessage(
							    "app.locked_check_unprovisioned", {},
							    "locked application environment is not installed (--check is read-only and will not install or download)"));
						}
						throw std::runtime_error(WarmError);
					}
					ConfigurePackageApplicationServices(Services, Installed, Options);
					App = OpenApplication(File, Services, E);
					if (!App) throw std::runtime_error(E.Code + ": " + E.Message);
					if (App->GetIdentity() != OpenedApplicationIdentity)
						throw std::runtime_error("application-identity-changed: " + Locale::FormatDiagnosticMessage(
						    "app.identity_changed_during_provisioning", {},
						    "application changed while preparing locked environment; retry the launch"));
				}
				else
				{
					#if defined(VEROSCRIPT_APPLICATION_PACKAGE_INSTALLER)
					FLockedProvisioningPolicy Policy;
					Policy.DataRoot = Services.DataRoot;
					Policy.AllowInstall = !NoInstall;
					Policy.PackageOptions = PackageOptions;
					FLockedProvisioningResult Provisioned;
					std::string ProvisionError;
					if (!ProvisionOrLoadLockedApplicationEnvironment(*App, Policy, Provisioned, ProvisionError))
					{
						throw std::runtime_error(ProvisionError);
					}
					Installed = Provisioned.Environment;
					#else
					bool NeedsProvisioning = false;
					std::string WarmError;
					if (!TryLoadWarmLockedEnvironment(*App, Services.DataRoot, Installed, NeedsProvisioning, WarmError, PackageOptions))
					{
						if (NeedsProvisioning)
						{
							throw std::runtime_error("locked-installer-unavailable: " + Locale::FormatDiagnosticMessage(
							    "app.locked_installer_unavailable", {},
							    "this pure-consumer Runtime cannot provision locked dependencies; export dependencies and run veroscript install --path <dir> --locked, then pass --path <dir>"));
						}
						throw std::runtime_error(WarmError);
					}
					#endif
					ConfigurePackageApplicationServices(Services, Installed, Options);
					App = OpenApplication(File, Services, E);
					if (!App) throw std::runtime_error(E.Code + ": " + E.Message);
					if (App->GetIdentity() != OpenedApplicationIdentity)
						throw std::runtime_error("application-identity-changed: " + Locale::FormatDiagnosticMessage(
						    "app.identity_changed_during_provisioning", {},
						    "application changed while preparing locked environment; retry the launch"));
				}
			}
			(void)ExternalSlot;
			#else
			(void)Offline;
			(void)NoInstall;
			if (App->HasLockedProvisioning())
			{
				throw std::runtime_error(Locale::FormatDiagnosticMessage(
				    "app.no_package_runtime_adapter", {},
				    "this host has no package runtime adapter for locked provisioning"));
			}
			#endif
			FStreamEngineHost Host(std::cout, std::cerr);
			VeroScriptSession Session(Host);
			FEngineConfig Config;
			if (VmExplicit)
			{
				Config.VmBackendPath = VmPath;
			}
			else
			{
				Config.FallbackVmBackendPath = VmPath;
			}
			Config.bClearVmBackend = Backends.count("vm") && Backends.at("vm") == DisabledBackend;
			Config.bDisableJitBackend = Backends.count("jit") && Backends.at("jit") == DisabledBackend;
			std::vector<std::string_view> Views;
			if (!JitPath.empty())
			{
				std::string Error;
				Jit = LoadJitBackend(JitPath, Error);
				if (!Jit)
				{
					throw std::runtime_error(Error);
				}
				Config.JitBackendFactory = Jit;
			}
			for (const auto& A : ScriptArgs)
			{
				Views.emplace_back(A);
			}
			Config.ScriptArgs = Views;
			Config.ModuleEnvironment = Services.Environment;
			Session.ApplyConfig(Config);
			const auto Loaded = Session.LoadApplication(App);
			if (!Loaded.bSuccess)
			{
				throw std::runtime_error(Loaded.Error.Message);
			}
			for (const auto* Role : {"vm", "jit"})
			{
				const auto Found = Backends.find(Role);
				if (Found == Backends.end() || Found->second.empty() || Found->second == AutomaticBackend || Found->second == DisabledBackend)
				{
					continue;
				}
				const auto Environment = Session.GetModuleEnvironment();
				if (!Environment || (std::string_view(Role) == "vm" ? !Environment->GetDescription().ExecutionBackends.Vm : !Environment->GetDescription().ExecutionBackends.Jit))
				{
					throw std::runtime_error(Locale::FormatDiagnosticMessage(
					    "app.backend_id_requires_package_environment", {Found->second},
					    "backend ID requires an available package environment: " + Found->second));
				}
				std::string Error;
				if (!(std::string_view(Role) == "vm" ? Session.SetVmBackendPath(Found->second, Error)
				                                     : Session.SetJitBackendPath(Found->second, Error)))
				{
					throw std::runtime_error(Error);
				}
			}
			for (const auto& [Role, Choice] : Backends)
			{
				if (Role == "vm" || Role == "jit" || Choice == DisabledBackend || Choice.empty()) continue;
				const auto Environment = Session.GetModuleEnvironment();
				if (Check && Environment && Environment->GetDescription().SelectedBackends.count(Role))
				{
					// Package assembly already checked explicit IDs. Analysis does not register providers.
					continue;
				}
				if (!Environment || std::none_of(Environment->GetDescription().ServiceProviders.begin(),
				        Environment->GetDescription().ServiceProviders.end(), [&](const auto& Provider)
				{
					return Provider.ServiceId == Role && (Choice == AutomaticBackend || Provider.BackendId == Choice);
				}))
				{
					throw std::runtime_error(Locale::FormatDiagnosticMessage(
					    "app.backend_unavailable", {Role, Choice},
					    "application backend is unavailable: " + Role + "=" + Choice));
				}
			}
			return Check ? 0 : Session.Run().ExitCode;
			#endif
		}
		catch (const std::exception& E)
		{
			std::cerr << "VeroScript application: " << E.what() << '\n';
			return 2;
		}
	}
}

#if defined(_WIN32)
int wmain(int Count, wchar_t** Values)
{
	std::vector<std::string> Args;
	for (int I = 0; I < Count; ++I)
	{
		const int N = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Values[I], -1, nullptr, 0, nullptr, nullptr);
		if (N <= 0) return 2;
		std::string A(static_cast<std::size_t>(N), '\0');
		WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Values[I], -1, A.data(), N, nullptr, nullptr);
		A.pop_back();
		Args.push_back(std::move(A));
	}
	return Main(Args);
}
#else
int main(int Count, char** Values)
{
	return Main({Values, Values + Count});
}
#endif
