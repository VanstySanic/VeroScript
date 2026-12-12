// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCompileInputs.h"

#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace VeroScript
{
	class VeroScriptModuleLoader;
	class IArtifactReader;
	class IArtifactDecoder;
	struct FArtifactRequest;
	struct FArtifactWork;
	struct FArtifactData;
	struct FCompileOptions;
	struct FCompileResult;
}

namespace VeroScript::CompileInputs
{
	std::string InputDigest(std::string_view Bytes);

	inline constexpr std::string_view ArtifactSignatureSuffix = ".sig.json";
	inline bool IsArtifactSignaturePath(std::string_view Path) noexcept
	{
		return Path.size() >= ArtifactSignatureSuffix.size() &&
		    Path.substr(Path.size() - ArtifactSignatureSuffix.size()) == ArtifactSignatureSuffix;
	}

	inline std::string ArtifactSignaturePath(std::string_view Path)
	{
		return std::string(Path).append(ArtifactSignatureSuffix);
	}

	struct FLibraryDecodeProof
	{
		std::uint64_t Size = 0;
		std::string Sha256, DecodeInputIdentity, OutputIdentity;
		bool bPlainFile = false;
		bool bObservedMissingSidecar = false;

		bool MatchesDecode(const FLibraryDecodeProof& Other) const noexcept
		{
			return Size == Other.Size && Sha256 == Other.Sha256 && bPlainFile == Other.bPlainFile &&
			    DecodeInputIdentity == Other.DecodeInputIdentity && OutputIdentity == Other.OutputIdentity;
		}
	};

	// Observes one loader's actual reads and successful decode results.
	class FLibraryReadScope
	{
	public:
		struct FObserver
		{
			std::function<void(const std::string&, std::string_view)> Read;
			std::function<void(const std::string&, FLibraryDecodeProof)> Decoded;
		};
		FLibraryReadScope(const VeroScriptModuleLoader&, const FObserver&);
		~FLibraryReadScope();
		FLibraryReadScope(const FLibraryReadScope&) = delete;
		FLibraryReadScope& operator=(const FLibraryReadScope&) = delete;

		static const FObserver* ForLoader(const VeroScriptModuleLoader&) noexcept;

	private:
		const VeroScriptModuleLoader& Loader;
		const FObserver& Observer;
		const FLibraryReadScope* Previous;
	};

	FCompileResult CompileSourceWithLibraryReads(std::string_view Source, std::string_view Path,
	    const FCompileOptions&, const FLibraryReadScope::FObserver&);

	bool ReadLibraryArtifact(const VeroScriptModuleLoader&, const FArtifactRequest&, const FArtifactWork&,
	    FArtifactData&, std::string& Error, const IArtifactReader*, const IArtifactDecoder*);

	bool DecodeLibraryArtifact(const VeroScriptModuleLoader&, const FArtifactRequest&, const FArtifactWork&,
	    FArtifactData&, std::string& Error, const IArtifactDecoder*);

	class FInputChanged final : public std::runtime_error
	{
	public:
		using std::runtime_error::runtime_error;
	};

	// A compile request includes its synchronous compiler-extension bootstrap.
	// This scope never retains an input buffer or an application's compiler options.
	class FTrackingScope
	{
	public:
		explicit FTrackingScope(bool Enabled);
		~FTrackingScope();
		FTrackingScope(const FTrackingScope&) = delete;
		FTrackingScope& operator=(const FTrackingScope&) = delete;

		static FTrackingScope* Current();
		FCompileInputSnapshot SnapshotView(bool Success, std::uint64_t ResolutionFingerprint, bool bIncludesGenerationPhases) const;
		std::optional<FCompileInputSnapshot> Finish(bool Success, std::uint64_t ResolutionFingerprint, bool bIncludesGenerationPhases = true);

		void Incomplete(std::string Reason);
		const std::string* Resolve(std::string_view Path, bool Found);
		void Read(std::string_view Path, std::string_view Bytes,
		    ECompileInputPurpose Purpose = ECompileInputPurpose::Unknown);
		void Supplied(std::string_view Path, std::string_view Bytes);
		void Merge(const FCompileInputSnapshot& Other);

	private:
		bool OwnsRequest;
		FCompileInputSnapshot Snapshot;
		std::unordered_map<std::string, std::size_t> Files;
		std::unordered_map<std::string, std::size_t> Resolutions;
	};

	// Temporarily suspends active input tracking (e.g. while validating cached entries).
	class FTrackingSuspendScope
	{
	public:
		FTrackingSuspendScope() noexcept;
		~FTrackingSuspendScope() noexcept;
		FTrackingSuspendScope(const FTrackingSuspendScope&) = delete;
		FTrackingSuspendScope& operator=(const FTrackingSuspendScope&) = delete;

	private:
		FTrackingScope* Previous;
	};
}
