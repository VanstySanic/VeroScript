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
		if (ProofVersion != CompileInputProofVersion || !bIncludesGenerationPhases ||
		    !bComplete || !bCacheable || Files.empty() || !ReuseFailures.empty() || !AreResolutionsCurrent())
		{
			return false;
		}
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

		bool ArePhysicalInputsCurrent(const FCompileInputSnapshot& Physical)
		{
			if (Physical.ProofVersion != CompileInputProofVersion || !Physical.AreResolutionsCurrent())
			{
				return false;
			}
			for (const auto& File : Physical.Files)
			{
				CheckAnalysisCancellation();
				FArtifactData Data;
				std::string Error;
				if (!ReadArtifactFile({File.PhysicalPath, {}, {}}, {File.Size, CheckAnalysisCancellation}, Data, Error) ||
				    Data.Bytes.size() != File.Size ||
				    InputDigest({reinterpret_cast<const char*>(Data.Bytes.data()), Data.Bytes.size()}) != File.Sha256)
				{
					return false;
				}
			}
			return true;
		}

		FCompileInputSnapshot FTrackingScope::SnapshotView(
		    bool Success, std::uint64_t ResolutionFingerprint, bool bIncludesGenerationPhases) const
		{
			FCompileInputSnapshot Copy = Snapshot;
			Copy.ModuleResolutionFingerprint = ResolutionFingerprint;
			Copy.ProofVersion = CompileInputProofVersion;
			Copy.bIncludesGenerationPhases = bIncludesGenerationPhases;
			Copy.bCacheable = Success && Copy.bComplete && Copy.bIncludesGenerationPhases &&
			    !Copy.Files.empty() && Copy.ReuseFailures.empty();
			return Copy;
		}

		FSessionInputProof FTrackingScope::SessionProofView(
		    bool Success, std::uint64_t ResolutionFingerprint, bool bIncludesGenerationPhases) const
		{
			FSessionInputProof Copy = SessionProof;
			Copy.ModuleResolutionFingerprint = ResolutionFingerprint;
			Copy.ProofVersion = CompileInputProofVersion;
			Copy.bIncludesGenerationPhases = bIncludesGenerationPhases;
			if (!Success)
			{
				Copy.bSessionComplete = false;
			}
			return Copy;
		}

		std::optional<FCompileInputSnapshot> FTrackingScope::Finish(
		    bool Success, std::uint64_t ResolutionFingerprint, bool bIncludesGenerationPhases)
		{
			if (!OwnsRequest) return std::nullopt;
			Snapshot.ModuleResolutionFingerprint = ResolutionFingerprint;
			Snapshot.ProofVersion = CompileInputProofVersion;
			Snapshot.bIncludesGenerationPhases = bIncludesGenerationPhases;
			Snapshot.bCacheable = Success && Snapshot.bComplete && Snapshot.bIncludesGenerationPhases &&
			    !Snapshot.Files.empty() && Snapshot.ReuseFailures.empty();
			Active = nullptr;
			OwnsRequest = false;
			return std::move(Snapshot);
		}

		void FTrackingScope::PhysicalIncomplete(std::string Reason)
		{
			Snapshot.bComplete = false;
			if (std::find(Snapshot.ReuseFailures.begin(), Snapshot.ReuseFailures.end(), Reason) == Snapshot.ReuseFailures.end())
			{
				Snapshot.ReuseFailures.push_back(std::move(Reason));
			}
		}

		void FTrackingScope::Incomplete(std::string Reason)
		{
			PhysicalIncomplete(Reason);
			SessionProof.bSessionComplete = false;
			if (std::find(SessionProof.IncompleteReasons.begin(), SessionProof.IncompleteReasons.end(), Reason) ==
			    SessionProof.IncompleteReasons.end())
			{
				SessionProof.IncompleteReasons.push_back(std::move(Reason));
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

		void FTrackingScope::Read(std::string_view Path, std::string_view Bytes, ECompileInputPurpose Purpose)
		{
			const auto* PhysicalPath = Resolve(Path, true);
			if (!PhysicalPath) return;
			// Hashing can poll a host callback that synchronously reads another input.
			auto Canonical = *PhysicalPath;
			auto Hash = InputDigest(Bytes);
			const std::uint32_t Mask = CompileInputPurposeMask(Purpose);
			const auto Entry = Files.emplace(PathUtil::IdentityKey(Canonical), Snapshot.Files.size());
			if (Entry.second)
			{
				Snapshot.Files.push_back({std::move(Canonical), std::move(Hash), Bytes.size(), Mask});
			}
			else if (Snapshot.Files[Entry.first->second].Sha256 != Hash ||
			         Snapshot.Files[Entry.first->second].Size != Bytes.size())
			{
				throw FInputChanged("compile input bytes changed during compilation: " + Canonical);
			}
			else
			{
				Snapshot.Files[Entry.first->second].PurposeMask |= Mask;
			}
		}

		void FTrackingScope::Merge(const FCompileInputSnapshot& Other)
		{
			if (Other.ProofVersion != CompileInputProofVersion || !Other.bIncludesGenerationPhases || !Other.bComplete)
			{
				Incomplete("cached prepared input proof is incomplete or legacy");
				return;
			}
			for (const auto& Failure : Other.ReuseFailures)
			{
				Incomplete(Failure);
			}
			for (const auto& Res : Other.Resolutions)
			{
				const auto Entry = Resolutions.emplace(PathUtil::IdentityKey(Res.RequestedPath), Snapshot.Resolutions.size());
				if (Entry.second)
				{
					Snapshot.Resolutions.push_back(Res);
				}
				else if (!PathUtil::Equal(Snapshot.Resolutions[Entry.first->second].PhysicalPath, Res.PhysicalPath))
				{
					throw FInputChanged("compile input resolution changed during compilation: " + Res.RequestedPath);
				}
			}
			for (const auto& File : Other.Files)
			{
				const auto Entry = Files.emplace(PathUtil::IdentityKey(File.PhysicalPath), Snapshot.Files.size());
				if (Entry.second)
				{
					Snapshot.Files.push_back(File);
				}
				else if (Snapshot.Files[Entry.first->second].Sha256 != File.Sha256 ||
				         Snapshot.Files[Entry.first->second].Size != File.Size)
				{
					throw FInputChanged("compile input bytes changed during compilation: " + File.PhysicalPath);
				}
				else
				{
					Snapshot.Files[Entry.first->second].PurposeMask |= File.PurposeMask;
				}
			}
		}

		void FTrackingScope::MergeSession(const FCompileInputSnapshot& PhysicalOther, const FSessionInputProof& SessionOther)
		{
			if (PhysicalOther.ProofVersion != CompileInputProofVersion ||
			    SessionOther.ProofVersion != CompileInputProofVersion ||
			    !SessionOther.bIncludesGenerationPhases || !SessionOther.bSessionComplete)
			{
				Incomplete("cached prepared session input proof is incomplete or legacy");
				return;
			}
			if (!PhysicalOther.bComplete)
			{
				for (const auto& Failure : PhysicalOther.ReuseFailures)
				{
					PhysicalIncomplete(Failure);
				}
				if (PhysicalOther.ReuseFailures.empty())
				{
					PhysicalIncomplete("source overlay or memory input");
				}
			}
			for (const auto& Res : PhysicalOther.Resolutions)
			{
				const auto Entry = Resolutions.emplace(PathUtil::IdentityKey(Res.RequestedPath), Snapshot.Resolutions.size());
				if (Entry.second)
				{
					Snapshot.Resolutions.push_back(Res);
				}
				else if (!PathUtil::Equal(Snapshot.Resolutions[Entry.first->second].PhysicalPath, Res.PhysicalPath))
				{
					throw FInputChanged("compile input resolution changed during compilation: " + Res.RequestedPath);
				}
			}
			for (const auto& File : PhysicalOther.Files)
			{
				const auto Entry = Files.emplace(PathUtil::IdentityKey(File.PhysicalPath), Snapshot.Files.size());
				if (Entry.second)
				{
					Snapshot.Files.push_back(File);
				}
				else if (Snapshot.Files[Entry.first->second].Sha256 != File.Sha256 ||
				         Snapshot.Files[Entry.first->second].Size != File.Size)
				{
					throw FInputChanged("compile input bytes changed during compilation: " + File.PhysicalPath);
				}
				else
				{
					Snapshot.Files[Entry.first->second].PurposeMask |= File.PurposeMask;
				}
			}
			for (const auto& SuppliedEntry : SessionOther.Supplied)
			{
				const auto Key = PathUtil::IdentityKey(SuppliedEntry.LogicalPath);
				const auto Entry = SuppliedIndex.emplace(Key, SessionProof.Supplied.size());
				if (Entry.second)
				{
					SessionProof.Supplied.push_back(SuppliedEntry);
				}
				else if (SessionProof.Supplied[Entry.first->second].Sha256 != SuppliedEntry.Sha256 ||
				         SessionProof.Supplied[Entry.first->second].Size != SuppliedEntry.Size)
				{
					throw FInputChanged("compile supplied input changed during compilation: " + SuppliedEntry.LogicalPath);
				}
			}
		}

		FTrackingSuspendScope::FTrackingSuspendScope() noexcept : Previous(Active)
		{
			Active = nullptr;
		}

		FTrackingSuspendScope::~FTrackingSuspendScope() noexcept
		{
			Active = Previous;
		}

		void FTrackingScope::Supplied(std::string_view Path, std::string_view Bytes)
		{
			auto Hash = InputDigest(Bytes);
			std::error_code Error;
			const auto Canonical = Physical(PathUtil::FromUtf8(Path), Error);
			const auto File = Files.find(PathUtil::IdentityKey(Canonical));
			if (!Error && File != Files.end() &&
			    Snapshot.Files[File->second].Sha256 == Hash &&
			    Snapshot.Files[File->second].Size == Bytes.size())
			{
				// Identical to an already-tracked physical read; proven by Snapshot.Files.
				return;
			}

			PhysicalIncomplete("source overlay or memory input");
			const std::string LogicalPath = PathUtil::Normalize(std::string(Path));
			const std::string LogicalKey = PathUtil::IdentityKey(LogicalPath);
			const auto SuppliedSlot = SuppliedIndex.emplace(LogicalKey, SessionProof.Supplied.size());
			if (SuppliedSlot.second)
			{
				SessionProof.Supplied.push_back({LogicalPath, std::move(Hash), Bytes.size()});
			}
			else if (SessionProof.Supplied[SuppliedSlot.first->second].Sha256 != Hash ||
			         SessionProof.Supplied[SuppliedSlot.first->second].Size != Bytes.size())
			{
				throw FInputChanged("compile supplied input changed during compilation: " + LogicalPath);
			}
		}
	}
}
