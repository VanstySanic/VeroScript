// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "PackageInstalledInternal.h"
#include "PackageOperation.h"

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
}
