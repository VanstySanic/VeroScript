// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "PackageInstalledInternal.h"
#include "PackageOperation.h"
#include "PackageSources.h"
#include <algorithm>

namespace VeroScript::Packages::Detail
{
	FEnvironmentInput SelectEnvironment(const FEnvironmentSelection& Selection,
	    const std::string& Startup, const std::string& Executable)
	{
		FEnvironmentInput Selected;
		Selected.WorkingDirectory = NativePathText(Absolute(Startup, {}));
		Selected.Root = Selection.Path.empty()
		    ? Selected.WorkingDirectory
		    : NativePathText(Absolute(Selection.Path, Selected.WorkingDirectory));
		if (Selection.ComponentRoot)
		{
			FDiagnostic E;
			bool Found = false;
			auto ComponentPath = Selected.Root;
			bool Ok = Selection.Path.empty() ? DiscoverComponent(Executable, Selected, Found, E)
			                                 : DiscoverComponentRoot(ComponentPath, Selected, Found, E);
			if (!Ok)
			{
				throw FFailure(E.Code, E.Message, E.Field);
			}
			if (!Found)
			{
				Fail("component-missing", "--root requires a verified Runtime or SDK component");
			}
			Selected.WorkingDirectory = NativePathText(Absolute(Startup, {}));
		}
		return Selected;
	}
}

namespace VeroScript::Packages
{
	using namespace Detail;

	bool ParseEnvironmentOption(std::string_view Option, std::string_view Next,
	    FEnvironmentSelection& Selection, unsigned& Consumed, FDiagnostic& E)
	{
		Consumed = 0;
		E = {};
		try
		{
			if (Option == "--root" || Option.rfind("--root=", 0) == 0)
			{
				if (Option != "--root")
				{
					Fail("option-value", "--root accepts no value; use --path for a directory");
				}
				if (Selection.ComponentRoot)
				{
					Fail("environment-selector", "duplicate --root selector");
				}
				Selection.ComponentRoot = true;
				Consumed = 1;
			}
			else if (Option == "--path" || Option.rfind("--path=", 0) == 0)
			{
				if (!Selection.Path.empty())
				{
					Fail("environment-selector", "duplicate --path selector");
				}
				auto Path = Option == "--path" ? Next : Option.substr(7);
				if (Path.empty() || (Option == "--path" && Path.front() == '-'))
				{
					Fail("option-value", "--path requires a directory");
				}
				Selection.Path = std::string(Path);
				Consumed = Option == "--path" ? 2 : 1;
			}
			else if (Option == "--project" || Option.rfind("--project=", 0) == 0 || Option == "--user" ||
			    Option.rfind("--user=", 0) == 0)
			{
				Fail("unknown-option", "unknown environment option", std::string(Option));
			}
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			return false;
		}
	}
	bool LocateRunEnvironment(const FRunEnvironmentRequest& R, FRunEnvironmentLocation& Location,
	    FDiagnostic& E)
	{
		Location = {};
		E = {};
		std::string CandidateRoot;
		const auto Observe = [&](const std::string& Path)
		{
			if (R.ObserveDiscoveryInput) R.ObserveDiscoveryInput(Path);
			Location.DiscoveryInputs.push_back(Path);
		};
		try
		{
			FWork W{R.Options};
			W.Check();
			const auto Startup = Absolute(R.StartupDirectory, {});
			auto& Selected = Location.Input;
			if (R.Selection.ComponentRoot || !R.Selection.Path.empty())
			{
				CandidateRoot = R.Selection.Path.empty() ? NativePathText(Startup) :
				    NativePathText(Absolute(R.Selection.Path, NativePathText(Startup)));
				if (R.Selection.ComponentRoot && !R.Selection.Path.empty())
				{
					Observe(NativePathText(U8Path(CandidateRoot) / "veroscript-component.json"));
					Observe(NativePathText(U8Path(CandidateRoot) / "bin" / "veroscript-component.json"));
				}
				if (R.Selection.ComponentRoot && R.Selection.Path.empty())
				{
					Observe(NativePathText(Absolute(R.Executable, {}).parent_path() / "veroscript-component.json"));
				}
				Selected = SelectEnvironment(R.Selection, R.StartupDirectory, R.Executable);
			}
			else
			{
				auto Directory = R.EntryFile.empty() ? Startup :
				    Absolute(R.EntryFile, NativePathText(Startup)).parent_path();
				Selected.Root = FindProjectRoot(Directory, R.WorkspaceBoundary, &W,
				    Observe, &CandidateRoot);
				if (Selected.Root.empty())
				{
					const auto Descriptor = Absolute(R.Executable, {}).parent_path() / "veroscript-component.json";
					Observe(NativePathText(Descriptor));
					bool Found = false;
					if (!DiscoverComponent(R.Executable, Selected, Found, E))
					{
						E.Source = NativePathText(Descriptor);
						return false;
					}
					if (!Found) return true;
				}
			}
			Selected.WorkingDirectory = NativePathText(Startup);
			W.Check();
			const bool Resolved = ResolveEnvironment(Selected, Location.Layout, E);
			if (!Resolved && E.Source.empty()) E.Source = Selected.Root;
			return Resolved;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
		}
		catch (const std::exception& X)
		{
			E.Code = "environment-selection";
			E.Message = X.what();
		}
		if (E.Source.empty()) E.Source = std::move(CandidateRoot);
		return false;
	}

	bool LoadRunEnvironment(const FRunEnvironmentLocation& Location, const FClientOptions& O,
	    std::shared_ptr<const FInstalledEnvironment>& Out, FDiagnostic& E)
	{
		Out.reset();
		E = {};
		const auto& L = Location.Layout;
		if (L.Root.empty()) return true;
		try
		{
			FWork W{O};
			W.Check();
			if (!fs::exists(U8Path(L.State)))
			{
				if (fs::exists(U8Path(L.Management) / "transaction.json"))
				{
					Fail("recovery-required", "installation transaction needs writer recovery");
				}
				if (fs::exists(U8Path(L.Requirements)) &&
				    !Project(Parse(Read(U8Path(L.Requirements), O.Limits.MaxManifestBytes, &W), O.Limits))
				         .value("dependencies", J::object()).empty())
				{
					Fail("environment-uninstalled", "declared packages are not installed; run install explicitly");
				}
				return true;
			}
			return FPackageManager{}.Load(Location.Input, Out, E, O);
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
		}
		catch (const std::exception& X)
		{
			E.Code = "environment-load";
			E.Message = X.what();
		}
		return false;
	}

	bool ResolveRunEnvironment(const FRunEnvironmentRequest& R,
	    std::shared_ptr<const FInstalledEnvironment>& Out, FDiagnostic& E)
	{
		Out.reset();
		FRunEnvironmentLocation Location;
		return LocateRunEnvironment(R, Location, E) && LoadRunEnvironment(Location, R.Options, Out, E);
	}

	bool FPackageManager::Load(const FEnvironmentInput& I, std::shared_ptr<const FInstalledEnvironment>& Out,
							   FDiagnostic& E, const FClientOptions& O) const
	{
		try
		{
			E = {};
			Out.reset();
			FEnvironmentLayout L;
			if (!ResolveEnvironment(I, L, E))
			{
				return false;
			}
			FWork W{O};
			FOperationScope Scope(L.Management);
			FFileLock Guard(ManagementRoot(L) / "manager.lock", false, false, O.WaitForReadOnlyLock, &W);
			auto P = LoadRequirements(L, W, false), S = LoadState(L, W);
			ConfigureStorage(L, I, P, S);
			auto Data = ReadInstalled(L, W);
			Out = std::shared_ptr<const FInstalledEnvironment>(new FInstalledEnvironment(std::move(Data)));
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Out.reset();
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "environment-load";
			E.Message = X.what();
			Out.reset();
			return false;
		}
	}

	namespace
	{
		bool UrlHasUserinfo(std::string_view Url)
		{
			const auto SchemeEnd = Url.find("://");
			if (SchemeEnd == std::string_view::npos) return false;
			const auto AuthorityStart = SchemeEnd + 3;
			const auto AuthorityEnd = Url.find_first_of("/?#", AuthorityStart);
			const auto Authority = Url.substr(AuthorityStart,
			    AuthorityEnd == std::string_view::npos ? Url.size() - AuthorityStart : AuthorityEnd - AuthorityStart);
			return Authority.find('@') != std::string_view::npos;
		}
		void RejectCredentialsInJson(const J& Node, std::string_view Field)
		{
			if (Node.is_string())
			{
				const auto& S = Node.get_ref<const std::string&>();
				if (UrlHasUserinfo(S))
				{
					Fail("locked-credentials", "locked provisioning inputs must not embed URL credentials", std::string(Field));
				}
				return;
			}
			if (Node.is_object())
			{
				for (auto I = Node.begin(); I != Node.end(); ++I)
				{
					const auto& Key = I.key();
					if (Key == "token" || Key == "password" || Key == "secret" || Key == "authorization" ||
					    Key == "credentials" || Key == "credential")
					{
						Fail("locked-credentials", "locked provisioning inputs must not contain credentials", Key);
					}
					RejectCredentialsInJson(I.value(), Key);
				}
			}
			else if (Node.is_array())
			{
				for (const auto& Item : Node)
				{
					RejectCredentialsInJson(Item, Field);
				}
			}
		}
	}

	bool ValidateLockedProvisioning(const FLockedProvisioningInput& Input, FLockedProvisioningPlan& Plan,
	    FDiagnostic& E, const FClientOptions& O)
	{
		Plan = {};
		E = {};
		try
		{
			FWork W{O};
			W.Check();
			const auto P = Project(Parse(Input.ProjectJson, O.Limits));
			const auto Lock = Parse(Input.LockJson, O.Limits);
			if (!Lock.is_object() || Lock.value("format", J{}) != "veroscript-lock" ||
			    Lock.value("formatVersion", J{}) != PackageLockFormatVersion)
			{
				Fail("lock-format", "expected veroscript-lock " + std::string(PackageLockFormatVersion));
			}
			const auto Settings = P.value("packageManager", J::object());
			if (Settings.contains("directory"))
			{
				Fail("locked-store-override", "locked provisioning project must not override packageManager.directory");
			}
			RejectCredentialsInJson(P, "project");
			RejectCredentialsInJson(Lock.value("sources", J::object()), "sources");

			const auto Target = ReadTarget(Lock.at("target"));
			if (!Input.TargetJson.empty())
			{
				const auto ExpectedTarget = Parse(Input.TargetJson, O.Limits);
				if (Lock.at("target") != ExpectedTarget)
				{
					Fail("locked-target", "lockfile target does not match the application target");
				}
			}
			FEnvironmentLayout SyntheticLayout;
			SyntheticLayout.Target = Target;
			auto EffectiveProject = P;
			EffectiveProject["_lockedSources"] = Lock.at("sources");
			const auto Registries = RegistrySettings(EffectiveProject, O);
			const auto Fingerprint = RequirementsFingerprint(P, SyntheticLayout, Registries,
			    Lock.value("development", false), Lock.at("packages"));
			if (Lock.at("requirementsFingerprint") != Fingerprint)
			{
				Fail("lock-stale", "locked provisioning project requirements differ from veroscript.lock");
			}
			const auto Graph = GraphFromLock(Lock, P, W, true);
			std::set<std::string> SeenVendor;
			for (const auto& Pair : Graph.Nodes)
			{
				W.Check();
				const auto& Name = Pair.first;
				const auto& Candidate = Pair.second;
				const auto Kind = Candidate.Source.at("kind").get<std::string>();
				if (Kind == "directory")
				{
					Fail("locked-local-directory", "locked provisioning does not allow local source directories", Name);
				}
				if (Kind == "archive" || Kind == "file")
				{
					const auto Location = Candidate.Source.at("location").get<std::string>();
					if (Location.empty() || Location.front() == '/' || Location.front() == '\\' ||
					    Location.find(':') != std::string::npos || Location.find('\\') != std::string::npos)
					{
						Fail("locked-vendor-path", "locked local archive must use a portable relative path", Location);
					}
					CheckPath(Location);
					if (SeenVendor.insert(Location).second)
					{
						Plan.VendorFiles.push_back({Location, Candidate.Artifact.at("sha256").get<std::string>(),
						    !Candidate.Artifact.contains("signatures")});
					}
				}
				else if (Kind == "url" || Kind == "registry")
				{
					if (Candidate.Source.contains("location"))
					{
						RejectCredentialsInJson(Candidate.Source.at("location"), "source.location");
					}
				}
				if (Graph.Active.count(Name))
				{
					const auto& Usage = Graph.Usage.at(Name);
					if (Input.RequireCompileUsage || Usage.count("runtime"))
					{
						AddBackendOptions(Candidate.Manifest, Plan.BackendOptions);
					}
				}
			}
			std::sort(Plan.VendorFiles.begin(), Plan.VendorFiles.end(), [](const auto& A, const auto& B)
			{
				return A.RelativePath < B.RelativePath;
			});
			Plan.TargetJson = Lock.at("target").dump();
			Plan.RequirementsFingerprint = Fingerprint;
			Plan.LockSha256 = Id(Lock);
			Plan.ProjectSha256 = Id(P);
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			Plan = {};
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "locked-provisioning";
			E.Message = X.what();
			Plan = {};
			return false;
		}
	}

	bool VerifyInstalledMatchesLockedProvisioning(const FInstalledEnvironment& Env,
	    const FLockedProvisioningInput& Input, FDiagnostic& E, const FClientOptions& O)
	{
		E = {};
		FLockedProvisioningPlan Plan;
		if (!ValidateLockedProvisioning(Input, Plan, E, O))
		{
			return false;
		}
		try
		{
			FWork W{O};
			W.Check();
			const auto& Layout = Env.GetLayout();
			if (TargetJson(Layout.Target) != Parse(Plan.TargetJson, O.Limits))
			{
				Fail("locked-mismatch", "installed environment target differs from the application lock; run veroscript install --path <dir> --locked");
			}
			const auto InstalledProject = Project(ReadRecord(U8Path(Layout.Requirements), W));
			const auto InstalledLock = LoadLock(Layout, W);
			if (Id(InstalledProject) != Plan.ProjectSha256 || Id(InstalledLock) != Plan.LockSha256)
			{
				Fail("locked-mismatch", "installed environment manifest or lock differs from the application dependencies; run veroscript install --path <dir> --locked");
			}
			std::map<std::string, std::string> InstalledBackends;
			if (!Env.GetBackendOptions(InstalledBackends, E, !Input.RequireCompileUsage))
			{
				return false;
			}
			if (InstalledBackends != Plan.BackendOptions)
			{
				Fail("locked-backend-mismatch", "installed environment backend declarations differ from the pre-checked lock");
			}
			return true;
		}
		catch (const FFailure& X)
		{
			E = X.Diagnostic;
			return false;
		}
		catch (const std::exception& X)
		{
			E.Code = "locked-mismatch";
			E.Message = X.what();
			return false;
		}
	}
}
