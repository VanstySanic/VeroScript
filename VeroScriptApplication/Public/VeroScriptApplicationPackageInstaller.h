// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptApplicationPackages.h"

namespace VeroScript::Application
{
	struct FLockedProvisioningPolicy
	{
		std::string DataRoot;
		bool AllowInstall = true;
		Packages::FClientOptions PackageOptions;
	};

	struct FLockedProvisioningResult
	{
		std::shared_ptr<const Packages::FInstalledEnvironment> Environment;
		bool InstalledNow = false;
		std::string EnvironmentDirectory;
	};

	// Optional installer adapter target linking ApplicationPackages and full PackageManager.
	// Warm startup is strictly read-only on a leased snapshot. Cold/recovery acquires an
	// app-private exclusive lock, drops any read lease, runs FPackageManager::Execute in
	// exact-lock non-interactive mode, re-opens read-only, and verifies backend declarations.
	bool ProvisionOrLoadLockedApplicationEnvironment(const FApplication& App,
		const FLockedProvisioningPolicy& Policy, FLockedProvisioningResult& Result,
		std::string& Error);
}
