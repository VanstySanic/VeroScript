// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptBuild.h"
#include "VeroScriptPath.h"
#include "json/json.hpp"
#include <filesystem>
#include <stdexcept>

namespace VeroScript
{
	std::string ComputeCanonicalReflectionProjectionDigest(const FPreparedProgram& Prepared,
	    bool bIncludeLocations = false);
}

namespace VeroScript::Build::Detail
{
	using J = nlohmann::json;
	namespace fs = std::filesystem;

	// Preserve the native spellings included in frozen build plans.
	inline std::string NativePathText(const fs::path& Path)
	{
		#if defined(__cpp_char8_t)
		const auto Bytes = Path.u8string();
		return std::string(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
		#else
		return Path.u8string();
		#endif
	}

	struct FFailure : std::runtime_error
	{
		FFailure(std::string Code, std::string Message, std::string Path = {});
		FDiagnostic Diagnostic;
	};
	[[noreturn]] void Fail(const std::string&, const std::string&, const std::string& = {});
	void Require(bool, const Application::FDiagnostic&);
	J Parse(std::string_view, const FLimits&);
	void Keys(const J&, std::initializer_list<const char*>, const std::string&);
	void Id(const std::string&);
	void Safe(const std::string&);
	bool Under(const fs::path&, const fs::path&);
	std::string PhysicalIdentity(const fs::path&);
	fs::path TreePath(const fs::path&);
	void RemoveOwnedTree(const fs::path&, const fs::path& OwnedRoot);
	fs::path Absolute(const std::string&, const fs::path&);
	void Physical(const fs::path&, bool Missing = false);
	std::string Read(const fs::path&, const FLimits&);
	void Write(const fs::path&, std::string_view);
	std::string Fingerprint(const fs::path&, const FLimits&);
	void RecordInput(const fs::path&, const std::string& Hash, std::map<std::string, std::string>&, const FLimits&);
	void Snapshot(const fs::path&, std::map<std::string, std::string>&, const FLimits&);
	std::vector<Application::FContentFile> Tree(const fs::path&, const FLimits&);
	void Copy(const fs::path&, const fs::path&, const FLimits&);
	J ValidateConfiguration(std::string_view, const FBuildRequest&);
	std::vector<J> ArtifactReferences(const J& Target);
	std::set<std::string> References(const J&);
	Application::FProtectionOptions Protection(const J&, bool Content);
	std::string ResolveLauncherTemplate(const J& Platform, const FServices& Services);
	void RunBuiltinStep(const std::string&, const FStepContext&, const FServices&, std::optional<FCompileInputSnapshot>&);

	struct FPlanVerificationResult
	{
		enum class EStatus
		{
			Current,
			Stale,
			NeedsReplan,
		};
		EStatus Status = EStatus::NeedsReplan;
		std::string Reason;
	};

	struct FBuildPlanVerificationStatistics
	{
		std::uint64_t VerifyCalls = 0;
		std::uint64_t VerifyCurrentHits = 0;
		std::uint64_t VerifyStaleHits = 0;
		std::uint64_t VerifyReplanFallbacks = 0;
		std::uint64_t FullPlanCalls = 0;
	};

	struct FBuildExecutionStatistics
	{
		std::uint64_t DefaultModulePackageWrites = 0;
		std::uint64_t CustomModulePackageWrites = 0;
		std::uint64_t CustomWriterPackagePreValidations = 0;
		std::uint64_t ProgramEntryReuses = 0;
		std::uint64_t ArchiveAssemblies = 0;
		std::uint64_t ApplicationMemoryOpens = 0;
		std::uint64_t ApplicationMemoryPrepares = 0;
		std::uint64_t ApplicationFileOpens = 0;
		std::uint64_t ApplicationFilePrepares = 0;
	};

	struct FDeclarationDiscoveryStatistics
	{
		std::uint64_t FullDiscoveryCalls = 0;
		std::uint64_t DiscoverySkipChecks = 0;
		std::uint64_t DiscoverySkipHits = 0;
		std::uint64_t DiscoverySkipRejects = 0;
		std::uint64_t DiscoveryRetries = 0;
		std::uint64_t DiscoveryPreCommitMismatches = 0;
	};

	struct FNormalizedPlanInputs
	{
		std::string ProjectRoot;
		std::string BuildFile;
		bool bExplicitBuildFile = false;
		std::string ExplicitOutputDirectory;
		bool bExplicitOutputDirectory = false;
		std::string Profile;
		std::vector<std::string> RequestedTargets;
		bool bExplicitTargets = false;
		std::set<std::string> ExcludedDirectories;
		std::set<std::string> SourceExtensions;
		std::string LimitsDigest;
		std::string ServicesDigest;
		std::string LiveBindingProof;
		std::string CompileBindingsCatalogSha256;
	};

	bool operator==(const FNormalizedPlanInputs& Left, const FNormalizedPlanInputs& Right) noexcept;
	bool operator!=(const FNormalizedPlanInputs& Left, const FNormalizedPlanInputs& Right) noexcept;

	FNormalizedPlanInputs CollectNormalizedPlanInputs(const FBuildRequest& Request, const FServices& Services);
	std::string ComputeLiveHostBindingProof(const FServices& Services);
	FPlanVerificationResult VerifyPlanCurrent(const FBuildPlan::FImpl& Plan,
	    const FBuildRequest& Request, const FServices& Services);
	FPlanVerificationResult VerifyPlanCurrent(const FBuildPlan& Plan,
	    const FBuildRequest& Request, const FServices& Services);
	FBuildPlanVerificationStatistics GetBuildPlanVerificationStatistics() noexcept;
	FBuildExecutionStatistics GetBuildExecutionStatistics() noexcept;
	FDeclarationDiscoveryStatistics GetDeclarationDiscoveryStatistics() noexcept;
}
namespace VeroScript::Build
{
	struct FBuildPlan::FImpl
	{
		FBuildRequest Request;
		FServices Services;
		Detail::J Configuration, Targets, Platform;
		std::string PlatformId, OutputRoot, Identity, CompileEnvironmentKey, DiscoveryEnvironmentKey;
		std::vector<std::string> Order;
		std::map<std::string, std::string> Inputs;
		std::map<std::string, std::string> ProviderIdentities;
		std::map<std::string, std::string> ProviderVersions;
		std::map<std::string, std::map<std::string, FArtifact>> Outputs;
		std::vector<std::string> ImportPaths, StdlibPaths, Defines, ImplicitImports;
		Detail::FNormalizedPlanInputs NormalizedInputs;
		std::vector<std::string> SearchRoots;
		std::set<std::string> ScannedSourceFiles;
		std::set<std::string> MissingCandidates;
		bool bHasDynamicPlanChecks = false;
	};
}
