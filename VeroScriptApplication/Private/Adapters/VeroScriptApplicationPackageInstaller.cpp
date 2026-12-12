// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptApplicationPackageInstaller.h"
#include "VeroScriptLocale.h"
#include "VeroScriptPath.h"
#include "json/json.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace VeroScript::Application
{
	namespace
	{
		namespace fs = std::filesystem;

		class FProvisionLock final
		{
		public:
			bool Acquire(const fs::path& LockFile, const std::function<void()>& CheckCancelled, std::string& Error)
			{
				FDiagnostic Diag;
				if (!CheckPhysicalPath(PathUtil::ToUtf8(LockFile), true, Diag))
				{
					Error = Diag.Code + ": " + Diag.Message;
					return false;
				}
				std::error_code Ec;
				fs::create_directories(LockFile.parent_path(), Ec);
				if (Ec)
				{
					const std::string EcMsg = Ec.message();
					Error = "provision-lock: " + Locale::FormatDiagnosticMessage(
					    "app.provision_lock_directory_failed", {EcMsg},
					    "cannot create lock directory: " + EcMsg);
					return false;
				}
				#if defined(_WIN32)
				Handle = CreateFileW(LockFile.c_str(), GENERIC_READ | GENERIC_WRITE,
				    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
				    FILE_ATTRIBUTE_NORMAL, nullptr);
				if (Handle == INVALID_HANDLE_VALUE)
				{
					Error = "provision-lock: " + Locale::FormatDiagnosticMessage(
					    "app.provision_lock_open_failed", {}, "cannot open provisioning lock");
					return false;
				}
				#else
				Handle = ::open(LockFile.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
				if (Handle < 0)
				{
					Error = "provision-lock: " + Locale::FormatDiagnosticMessage(
					    "app.provision_lock_open_failed", {}, "cannot open provisioning lock");
					return false;
				}
				#endif
				const auto Started = std::chrono::steady_clock::now();
				for (;;)
				{
					if (CheckCancelled) CheckCancelled();
					#if defined(_WIN32)
					OVERLAPPED Offset{};
					if (LockFileEx(Handle, LOCKFILE_FAIL_IMMEDIATELY | LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &Offset) != 0)
					{
						Held = true;
						return true;
					}
					#else
					if (::flock(Handle, LOCK_EX | LOCK_NB) == 0)
					{
						Held = true;
						return true;
					}
					#endif
					if (std::chrono::steady_clock::now() - Started > std::chrono::seconds(120))
					{
						Error = "provision-busy: " + Locale::FormatDiagnosticMessage(
						    "app.provision_lock_timeout", {},
						    "timed out waiting for application environment provisioning lock");
						return false;
					}
					std::this_thread::sleep_for(std::chrono::milliseconds(15));
				}
			}

			void Release()
			{
				if (Held)
				{
					#if defined(_WIN32)
					OVERLAPPED Offset{};
					UnlockFileEx(Handle, 0, 1, 0, &Offset);
					#else
					::flock(Handle, LOCK_UN);
					#endif
					Held = false;
				}
				#if defined(_WIN32)
				if (Handle != INVALID_HANDLE_VALUE)
				{
					CloseHandle(Handle);
					Handle = INVALID_HANDLE_VALUE;
				}
				#else
				if (Handle >= 0)
				{
					::close(Handle);
					Handle = -1;
				}
				#endif
			}

			~FProvisionLock()
			{
				Release();
			}

		private:
			#if defined(_WIN32)
			HANDLE Handle = INVALID_HANDLE_VALUE;
			#else
			int Handle = -1;
			#endif
			bool Held = false;
		};

		bool WriteFileChecked(const fs::path& Path, const std::vector<std::uint8_t>& Bytes,
		    const std::string& ExpectedSha256, std::string& Error)
		{
			FDiagnostic Diag;
			if (!CheckPhysicalPath(PathUtil::ToUtf8(Path), true, Diag))
			{
				Error = Diag.Code + ": " + Diag.Message;
				return false;
			}
			if (fs::is_regular_file(Path))
			{
				std::string ExistingHash;
				if (FileSha256(PathUtil::ToUtf8(Path), ExistingHash, Diag) && ExistingHash == ExpectedSha256)
				{
					return true;
				}
			}
			std::error_code Ec;
			fs::create_directories(Path.parent_path(), Ec);
			if (Ec)
			{
				const std::string EcMsg = Ec.message();
				Error = "provision-write: " + Locale::FormatDiagnosticMessage(
				    "app.provision_create_directory_failed", {EcMsg},
				    "cannot create directory: " + EcMsg);
				return false;
			}
			const auto Temp = PathUtil::MakeTemporarySiblingPath(Path);
			{
				std::ofstream Out(Temp, std::ios::binary | std::ios::trunc);
				if (!Out || (!Bytes.empty() && !Out.write(reinterpret_cast<const char*>(Bytes.data()),
				                                   static_cast<std::streamsize>(Bytes.size()))))
				{
					fs::remove(Temp, Ec);
					const std::string PathUtf8 = PathUtil::ToUtf8(Path);
					Error = "provision-write: " + Locale::FormatDiagnosticMessage(
					    "app.provision_write_file_failed", {PathUtf8},
					    "cannot write file " + PathUtf8);
					return false;
				}
			}
			fs::rename(Temp, Path, Ec);
			if (Ec)
			{
				fs::remove(Path, Ec);
				Ec.clear();
				fs::rename(Temp, Path, Ec);
			}
			if (Ec)
			{
				fs::remove(Temp, Ec);
				const std::string PathUtf8 = PathUtil::ToUtf8(Path);
				const std::string EcMsg = Ec.message();
				Error = "provision-write: " + Locale::FormatDiagnosticMessage(
				    "app.provision_publish_file_failed", {PathUtf8, EcMsg},
				    "cannot publish file " + PathUtf8 + ": " + EcMsg);
				return false;
			}
			return true;
		}
	}

	bool ProvisionOrLoadLockedApplicationEnvironment(const FApplication& App,
	    const FLockedProvisioningPolicy& Policy, FLockedProvisioningResult& Result,
	    std::string& Error)
	{
		Result = {};
		Error.clear();
		const auto DataRoot = Policy.DataRoot.empty() ? DefaultApplicationDataRoot() : Policy.DataRoot;
		if (!ComputeLockedEnvironmentDirectory(App, DataRoot, Result.EnvironmentDirectory, Error, Policy.PackageOptions))
		{
			return false;
		}

		// 1. Warm path: strictly read-only on leased snapshot.
		bool NeedsProvisioning = false;
		if (TryLoadWarmLockedEnvironment(App, DataRoot, Result.Environment, NeedsProvisioning, Error, Policy.PackageOptions))
		{
			Result.InstalledNow = false;
			return true;
		}
		if (!NeedsProvisioning)
		{
			return false;
		}
		if (!Policy.AllowInstall)
		{
			Error = "locked-install-disabled: " + Locale::FormatDiagnosticMessage(
			    "app.locked_install_disabled", {},
			    "locked application environment is not installed and installation is disabled by host policy; manually run veroscript install --path <dir> --locked and pass --path");
			return false;
		}

		// Ensure no read snapshot/lease is held before acquiring the provisioning lock.
		Result.Environment.reset();

		// 2. Cold / recovery path: acquire app-private exclusive provisioning lock.
		const auto EnvPath = PathUtil::FromUtf8(Result.EnvironmentDirectory);
		const auto LockPath = EnvPath.parent_path() / (EnvPath.filename().string() + ".provision.lock");
		FProvisionLock Guard;
		if (!Guard.Acquire(LockPath, Policy.PackageOptions.CheckCancelled, Error))
		{
			return false;
		}

		// Re-check warm state after acquiring the exclusive lock (handles concurrent cold launch).
		NeedsProvisioning = false;
		std::string WarmError;
		if (TryLoadWarmLockedEnvironment(App, DataRoot, Result.Environment, NeedsProvisioning, WarmError, Policy.PackageOptions))
		{
			Result.InstalledNow = false;
			return true;
		}
		if (!NeedsProvisioning)
		{
			Error = WarmError;
			return false;
		}
		Result.Environment.reset();

		// 3. Stage verified dependencies/ inputs into the private environment directory.
		std::error_code Ec;
		fs::create_directories(EnvPath, Ec);
		if (Ec)
		{
			const std::string EcMsg = Ec.message();
			Error = "provision-directory: " + Locale::FormatDiagnosticMessage(
			    "app.provision_private_env_directory_failed", {EcMsg},
			    "cannot create private environment directory: " + EcMsg);
			return false;
		}
		constexpr std::string_view Prefix = "dependencies/";
		for (const auto& Entry : App.GetEntries())
		{
			if (Policy.PackageOptions.CheckCancelled) Policy.PackageOptions.CheckCancelled();
			if (Entry.Path.rfind(Prefix, 0) != 0)
			{
				continue;
			}
			FArtifactData Data;
			FDiagnostic ReadDiag;
			if (!App.ReadStored(Entry.Path, Data, ReadDiag, {Policy.PackageOptions.Limits.MaxArchiveBytes, Policy.PackageOptions.CheckCancelled}))
			{
				Error = ReadDiag.Code + ": " + ReadDiag.Message;
				return false;
			}
			const auto Rel = Entry.Path.substr(Prefix.size());
			const auto Dest = EnvPath / PathUtil::FromUtf8(Rel);
			if (!WriteFileChecked(Dest, Data.Bytes, ContentSha256(Data.Bytes), Error))
			{
				return false;
			}
		}

		// 4. Execute PackageManager install in exact-lock, non-interactive mode.
		Packages::FRequest Request;
		Request.Operation = Packages::EOperation::Install;
		Request.Environment.Root = Result.EnvironmentDirectory;
		Request.Environment.WorkingDirectory = Result.EnvironmentDirectory;
		Request.Options = Policy.PackageOptions;
		Request.Options.Locked = true;
		Request.Options.NonInteractive = true;
		Request.Options.Upgrade = false;

		Packages::FResult InstallResult;
		Packages::FDiagnostic InstallDiag;
		if (!Packages::FPackageManager().Execute(Request, InstallResult, InstallDiag))
		{
			Error = InstallDiag.Code + ": " + InstallDiag.Message;
			return false;
		}
		// Drop writer-returned environment and re-open strictly read-only to verify committed snapshot.
		InstallResult.Environment.reset();

		// 5. Re-open read-only and verify manifest, lock, target, and backend declarations match pre-check.
		bool StillNeedsProvisioning = false;
		if (!TryLoadWarmLockedEnvironment(App, DataRoot, Result.Environment, StillNeedsProvisioning, Error, Policy.PackageOptions))
		{
			return false;
		}
		Result.InstalledNow = true;
		return true;
	}
}
