// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompileInputTracking.h"
#include "VeroScriptAnalysisControl.h"
#include "ExecutionSupport/VeroScriptSha256.h"
#include "VeroScriptArtifact.h"
#include "VeroScriptPath.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>

namespace VeroScript
{
	namespace
	{
		thread_local CompileInputs::FTrackingScope* Active = nullptr;
		thread_local const CompileInputs::FLibraryReadScope* LibraryReads = nullptr;

		bool MissingInput(std::string_view Name, const std::filesystem::path& Path, std::error_code& Error)
		{
			const bool bSignature = CompileInputs::IsArtifactSignaturePath(Name);
			const bool bExists = bSignature ? std::filesystem::exists(std::filesystem::symlink_status(Path, Error))
			                               : std::filesystem::is_regular_file(Path, Error);
			return !bExists && (!Error || Error == std::errc::no_such_file_or_directory);
		}

		std::string Physical(const std::filesystem::path& Path, std::error_code& Error)
		{
			return PathUtil::ToUtf8(std::filesystem::canonical(Path, Error));
		}
	}

	std::string CompileInputs::InputDigest(std::string_view Bytes)
	{
		std::string Out;
		std::exception_ptr Failure;
		FExecutionCheck Check;
		if (ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel)
		{
			Check = {[](void* Context) noexcept
			{
				try
				{
					CheckAnalysisCancellation();
					return true;
				}
				catch (...)
				{
					*static_cast<std::exception_ptr*>(Context) = std::current_exception();
					return false;
				}
			}, &Failure};
		}
		if (!ExecutionSupport::Sha256(reinterpret_cast<const std::uint8_t*>(Bytes.data()), Bytes.size(), Out, Check))
		{
			if (Failure)
			{
				std::rethrow_exception(Failure);
			}
			throw std::runtime_error("compile input exceeds SHA-256 size limit");
		}
		return Out;
	}

	bool FCompileInputSnapshot::AreInputsCurrent() const
	{
		if (!bComplete || !bCacheable || Files.empty() || !ReuseFailures.empty() || !AreResolutionsCurrent()) return false;
		for (const auto& File : Files)
		{
			CheckAnalysisCancellation();
			FArtifactData Data;
			std::string Error;
			if (!ReadArtifactFile({File.PhysicalPath, {}, {}}, {File.Size, CheckAnalysisCancellation}, Data, Error) ||
			    Data.Bytes.size() != File.Size ||
			    CompileInputs::InputDigest({reinterpret_cast<const char*>(Data.Bytes.data()), Data.Bytes.size()}) != File.Sha256)
			{
				return false;
			}
		}
		return true;
	}

	bool FCompileInputSnapshot::AreResolutionsCurrent() const
	{
		for (const auto& Input : Resolutions)
		{
			CheckAnalysisCancellation();
			std::error_code Error;
			const auto Path = PathUtil::FromUtf8(Input.RequestedPath);
			if (Input.PhysicalPath.empty())
			{
				if (!MissingInput(Input.RequestedPath, Path, Error))
				{
					return false;
				}
			}
			else if (!PathUtil::Equal(Physical(Path, Error), Input.PhysicalPath) || Error)
			{
				return false;
			}
		}
		return true;
	}

	namespace CompileInputs
	{
		FLibraryReadScope::FLibraryReadScope(const VeroScriptModuleLoader& InLoader, const FObserver& InObserver)
		    : Loader(InLoader), Observer(InObserver), Previous(LibraryReads)
		{
			LibraryReads = this;
		}

		FLibraryReadScope::~FLibraryReadScope()
		{
			LibraryReads = Previous;
		}

		const FLibraryReadScope::FObserver* FLibraryReadScope::ForLoader(const VeroScriptModuleLoader& Loader) noexcept
		{
			return LibraryReads && &LibraryReads->Loader == &Loader ? &LibraryReads->Observer : nullptr;
		}

		FTrackingScope::FTrackingScope(bool Enabled) : OwnsRequest(Enabled && !Active)
		{
			if (OwnsRequest)
			{
				Active = this;
			}
		}

		FTrackingScope::~FTrackingScope()
		{
			if (OwnsRequest)
			{
				Active = nullptr;
			}
		}

		FTrackingScope* FTrackingScope::Current()
		{
			return Active;
		}

		std::optional<FCompileInputSnapshot> FTrackingScope::Finish(bool Success, std::uint64_t ResolutionFingerprint)
		{
			if (!OwnsRequest) return std::nullopt;
			Snapshot.ModuleResolutionFingerprint = ResolutionFingerprint;
			Snapshot.bCacheable = Success && Snapshot.bComplete && !Snapshot.Files.empty();
			Active = nullptr;
			OwnsRequest = false;
			return std::move(Snapshot);
		}

		void FTrackingScope::Incomplete(std::string Reason)
		{
			Snapshot.bComplete = false;
			if (std::find(Snapshot.ReuseFailures.begin(), Snapshot.ReuseFailures.end(), Reason) == Snapshot.ReuseFailures.end())
			{
				Snapshot.ReuseFailures.push_back(std::move(Reason));
			}
		}

		const std::string* FTrackingScope::Resolve(std::string_view Path, bool Found)
		{
			std::error_code Error;
			const auto Absolute = std::filesystem::absolute(PathUtil::FromUtf8(Path), Error).lexically_normal();
			if (Error || Absolute.empty())
			{
				Incomplete("file path could not be resolved");
				return nullptr;
			}
			std::string Canonical;
			if (Found)
			{
				Canonical = Physical(Absolute, Error);
				if (Error)
				{
					Incomplete("physical file could not be resolved");
					return nullptr;
				}
			}
			else if (!MissingInput(Path, Absolute, Error))
			{
				Incomplete("import candidate could not be inspected");
				return nullptr;
			}
			auto Requested = PathUtil::ToUtf8(Absolute);
			const auto Entry = Resolutions.emplace(PathUtil::IdentityKey(Requested), Snapshot.Resolutions.size());
			if (Entry.second)
			{
				Snapshot.Resolutions.push_back({std::move(Requested), std::move(Canonical)});
			}
			else if (!PathUtil::Equal(Snapshot.Resolutions[Entry.first->second].PhysicalPath, Canonical))
			{
				throw FInputChanged("compile input resolution changed during compilation: " + Requested);
			}
			return &Snapshot.Resolutions[Entry.first->second].PhysicalPath;
		}

		void FTrackingScope::Read(std::string_view Path, std::string_view Bytes)
		{
			const auto* PhysicalPath = Resolve(Path, true);
			if (!PhysicalPath) return;
			// Hashing can poll a host callback that synchronously reads another input.
			auto Canonical = *PhysicalPath;
			auto Hash = InputDigest(Bytes);
			const auto Entry = Files.emplace(PathUtil::IdentityKey(Canonical), Snapshot.Files.size());
			if (Entry.second)
			{
				Snapshot.Files.push_back({std::move(Canonical), std::move(Hash), Bytes.size()});
			}
			else if (Snapshot.Files[Entry.first->second].Sha256 != Hash)
			{
				throw FInputChanged("compile input bytes changed during compilation: " + Canonical);
			}
		}

		void FTrackingScope::Supplied(std::string_view Path, std::string_view Bytes)
		{
			std::error_code Error;
			const auto Canonical = Physical(PathUtil::FromUtf8(Path), Error);
			const auto File = Files.find(PathUtil::IdentityKey(Canonical));
			if (Error || File == Files.end())
			{
				Incomplete("source overlay or memory input");
				return;
			}
			const auto Index = File->second;
			const auto Hash = InputDigest(Bytes);
			if (Snapshot.Files[Index].Sha256 != Hash)
			{
				Incomplete("source overlay or memory input");
			}
		}
	}
}
