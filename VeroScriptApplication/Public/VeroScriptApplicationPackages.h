// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptApplication.h"
#include "VeroScriptPackageManager.h"

namespace VeroScript::Application
{
	// Inspect backend aliases from a bundled deployment without materializing or registering it.
	bool InspectBundledApplicationBackendOptions(const FApplication&, bool& Bundled,
	    std::map<std::string, std::string>&, std::string& Error);
	// Read-only inspection of backend aliases from a locked-provisioned application's dependencies/.
	bool InspectLockedApplicationBackendOptions(const FApplication&, bool& LockedProvisioned,
	    std::map<std::string, std::string>&, std::string& Error);
	// Read-only verification that an explicitly selected external environment matches a locked application.
	bool VerifyExternalEnvironmentForLockedApplication(const FApplication&,
	    const Packages::FInstalledEnvironment&, std::string& Error,
	    const Packages::FClientOptions& Options = {});
	// Compute relocation-safe private environment directory: <DataRoot>/<app-id-digest>/<locked-env-id>.
	bool ComputeLockedEnvironmentDirectory(const FApplication&, const std::string& DataRoot,
	    std::string& OutDirectory, std::string& Error, const Packages::FClientOptions& Options = {});
	// Strictly read-only warm load of a locked application's private environment.
	bool TryLoadWarmLockedEnvironment(const FApplication&, const std::string& DataRoot,
	    std::shared_ptr<const Packages::FInstalledEnvironment>& Out, bool& NeedsProvisioning,
	    std::string& Error, const Packages::FClientOptions& Options = {});
	using FApplicationBackendSelector = std::function<std::string(std::string_view)>;
	// Optional adapter target, linking Application and read-only PackageRuntime.
	// Does not solve, install, access HTTP or execute installation hooks.
	// ProvidersReady publishes factories and the effective backend choices after registration;
	// it must not create UI services. Choices follow host, application, then project precedence.
	void ConfigurePackageApplicationServices(FApplicationServices&,
		std::shared_ptr<const Packages::FInstalledEnvironment> External = {},
		Packages::FCoreEnvironmentOptions Options = {},
		std::function<void(std::vector<FNativeServiceProviderDesc>, std::shared_ptr<const FModuleEnvironment>,
			FApplicationBackendSelector)>
			ProvidersReady = {});
}
