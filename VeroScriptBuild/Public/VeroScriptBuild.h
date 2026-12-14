// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptApplication.h"
#include "VeroScriptCompile.h"
#include <map>
#include <set>

namespace VeroScript::Build
{
	namespace Detail
	{
		struct FPlanAccess;
	}
	struct FDiagnostic
	{
		std::string Code, Message, Target, Path, Stage;
	};
	struct FLimits
	{
		Application::FLimits Content;
		std::size_t MaxTargets = 4096, MaxDepth = 256;
		std::uint64_t TimeoutMilliseconds = 300000, StepTimeoutMilliseconds = 60000;
		std::uint64_t ScriptInstructions = 10000000, MaxLogBytes = 16ull << 20;
	};
	struct FArtifact
	{
		std::string Target, Output, Path, Type, Kind, Identity, Platform;
		std::string SignaturePath;
		std::shared_ptr<const void> Owner;
	};
	struct FStepContext
	{
		std::string Target, ProjectRoot, StagingRoot, PlatformJson, OptionsJson;
		std::map<std::string, FArtifact> Inputs, Outputs;
		std::vector<std::string> StandardLibraryPaths;
		FLimits Limits;
		std::function<void()> CheckCancelled;
		std::function<void(const std::string&)> Log;
		// Providers report additional physical inputs before returning success.
		std::function<void(const std::string& AbsolutePath)> TrackInput;
	};
	class IBuildStepProvider
	{
	public:
		virtual ~IBuildStepProvider() = default;
		virtual std::string GetIdentity() const = 0;
		virtual std::string GetVersion() const = 0;
		// Planning must not execute processors, native factories or external tools.
		virtual bool Plan(const std::string& OptionsJson, const std::string& PlatformJson, FDiagnostic&) const = 0;
		virtual bool IsDeterministic() const noexcept
		{
			return false;
		}
		virtual bool Execute(const FStepContext&, FDiagnostic&) const = 0;
	};
	struct FModulePackageWriteContext
	{
		const FBytecodeModule& Module;
		const FPackageBuildOptions& Options;
		const std::string& Target;
		const std::string& OutputPath;
		const FLimits& Limits;
		const std::function<void()>& CheckCancelled;
		// Report additional inputs before reading them. Only OutputPath is writable.
		const std::function<void(const std::string& AbsolutePath)>& TrackInput;
	};
	struct FLockedDependencyInput
	{
		std::string RelativePath;
		std::string Sha256;
		bool OptionalSignature = false;
	};
	struct FLockedDependencyValidation
	{
		std::vector<FLockedDependencyInput> VendorFiles;
		std::string Identity;
	};
	struct FServices
	{
		FCompileOptions Compile;
		// Retain host catalogs and callback state through planning, execution and results.
		std::vector<std::shared_ptr<const void>> Owners;
		// Explicit frozen environment, toolchain and processor configuration identity.
		std::string Identity;
		std::string HostPlatformJson;
		Application::FApplicationServices Application;
		std::shared_ptr<const Application::FProtection> Protection;
		std::map<std::string, std::shared_ptr<const IBuildStepProvider>> Providers;
		std::function<bool(const std::string& Source, const std::string& Output, FDiagnostic&)> Pack;
		std::function<bool(const std::vector<std::string>& Usage, const std::vector<std::string>& Roots,
		    const std::string& Output, FDiagnostic&)>
		    Deploy;
		std::function<std::shared_ptr<const void>(const std::string& Directory, FDiagnostic&)> LeaseDeployment;
		// Read-only validation of release project manifest and exact lock for external locked provisioning.
		std::function<bool(const std::string& ProjectRoot, const std::string& TargetJson,
		    bool SourceEntry, FLockedDependencyValidation&, FDiagnostic&)>
		    ValidateLockedDependencies;
		// Explicit compatible prebuilt bootstrap, never inferred from PATH.
		std::string LauncherTemplate;
		// Optional target-keyed launcher templates ("<os>-<arch>-<env>" or "<os>-<arch>").
		std::map<std::string, std::string> LauncherTemplates;
		bool AllowProcess = false, AllowScript = false;
		std::function<void(const std::string& Target, const std::string& Text)> Log;
		// Write a standard Core image. Build validates it before protection and publication.
		// Keep callback state in Owners. Deterministic writers must supply a stable Identity.
		std::function<bool(const FModulePackageWriteContext&, FDiagnostic&)> WriteModulePackage;
		bool bModulePackageWriterDeterministic = false;
		// Optional explicit in-process compile reuse session shared across InspectApplication and Execute.
		std::shared_ptr<FCompileReuseSession> ReuseSession;
	};
	struct FBuildRequest
	{
		// All service-boundary paths are absolute and frozen. No process chdir.
		std::string ProjectRoot, BuildFile, OutputDirectory;
		std::string Profile = "release";
		std::vector<std::string> Targets;
		FLimits Limits;
		std::function<void()> CheckCancelled;
		std::vector<std::string> SourceScanExcludedDirectories;
		std::vector<std::string> AdditionalSourceExtensions;
	};
	class FBuildPlan final
	{
	public:
		struct FImpl;
		std::string ToJson() const;
		const std::vector<std::string>& GetOrder() const;
		const std::string& GetIdentity() const;

	private:
		friend class FBuilder;
		friend struct Detail::FPlanAccess;
		explicit FBuildPlan(std::shared_ptr<FImpl>);
		std::shared_ptr<FImpl> Impl;
	};
	struct FTargetResult
	{
		std::string Id;
		bool Cached = false;
		bool ReusedProgramEntry = false;
		std::uint64_t ProgramEmitCount = 0;
		std::string ProgramEntrySha256;
		std::string ReflectionProjectionDigest;
		std::vector<FArtifact> Artifacts;
		std::optional<FCompileInputSnapshot> InputSnapshot;
		FCompileReuseStatistics ReuseStatistics;
	};
	struct FBuildResult
	{
		std::vector<FTargetResult> Targets;
		std::vector<FDiagnostic> Diagnostics;
		std::string ToJson() const;
	};
	enum class EApplicationInspectionRoute
	{
		Declarations,
		StandardBuild,
	};
	struct FDeclarationDiscoverySessionInput
	{
		std::string LogicalPath;
		std::string ContentSha256;
		std::uint64_t Size = 0;
		std::uint32_t PurposeMask = 0;
	};
	struct FDeclarationDiscoveryCredential
	{
		std::uint32_t FormatVersion = 1;
		std::string Target;
		// Discovery environment identity (target, search order, processing config,
		// limits, host identity, providers — independent of body-only edits).
		std::string DiscoveryEnvironmentKey;
		// Canonical reflection projection digest from declaration inspection (never Prepared->GetFingerprint()).
		std::string DiscoveryReflectionDigest;
		// Location-sensitive reflection projection digest when locations participate in generation.
		std::string DiscoveryLocationReflectionDigest;
		// Formal build reflection projection digest and host binding contract bound to the same build.
		std::string FormalReflectionDigest;
		std::string FormalBindingContractDigest;
		// Current plan identity at issuance time.
		std::string InputIdentity;
		// Complete generation-phase physical input & resolution snapshot.
		std::optional<FCompileInputSnapshot> PhysicalInputs;
		// Separate session/overlay inputs (never persisted as physical files).
		std::vector<FDeclarationDiscoverySessionInput> SessionInputs;
		// All recorded incompleteness/ineligibility reasons (empty iff eligible).
		std::vector<std::string> IncompletenessReasons;
		bool bLocationSensitive = false;
		bool bEligible = false;
		// Baseline raw and preprocessed source snapshots for pure ScriptSource physical files.
		std::map<std::string, std::string> BaselineScriptSources;
		std::map<std::string, std::string> BaselinePreprocessedSources;

		bool IsValid() const noexcept
		{
			return FormatVersion == 1 && bEligible && IncompletenessReasons.empty() &&
			    !Target.empty() && !DiscoveryEnvironmentKey.empty() &&
			    !DiscoveryReflectionDigest.empty() && !InputIdentity.empty() &&
			    PhysicalInputs.has_value();
		}
	};
	enum class EDeclarationDiscoverySkipStatus : std::uint8_t
	{
		CanSkip,
		MustRediscover,
		Cancelled,
		Error,
	};
	struct FDeclarationDiscoverySkipDecision
	{
		EDeclarationDiscoverySkipStatus Status = EDeclarationDiscoverySkipStatus::MustRediscover;
		std::string Reason;
		std::string CurrentPlanIdentity;
		std::string CurrentDiscoveryEnvironmentKey;
		std::string ExpectedDiscoveryReflectionDigest;
		std::string ExpectedFormalReflectionDigest;
		std::string ExpectedFormalBindingContractDigest;
		bool bLocationSensitive = false;
		FDiagnostic Diagnostic;
	};
	struct FApplicationInspectionResult
	{
		std::shared_ptr<const void> Owner;
		EApplicationInspectionRoute Route = EApplicationInspectionRoute::Declarations;
		FDeclarationInspectionResult Declarations;
		FBuildResult Build;
		std::string PlanIdentity;
		// Issued only on Declarations route within CanInspectDeclarations; never on StandardBuild.
		std::optional<FDeclarationDiscoveryCredential> DiscoveryCredential;
	};
	struct FTwoPhaseDiscoveryBuildHooks
	{
		// Optional: invoked after full declaration discovery (initial or single retry) so the caller
		// can bind declarations and optionally supply a formal binding contract digest and updated plan.
		std::function<bool(const FApplicationInspectionResult& Inspection,
		    std::string& OutFormalBindingContractDigest,
		    std::shared_ptr<const FBuildPlan>& InOutFormalPlan,
		    FDiagnostic& OutError)>
		    OnFullDiscovery;
		// Required to allow skipping discovery: verifies the current formal build's canonical
		// reflection projection and binding contract BEFORE committing outputs. Returning false
		// revokes the candidate and triggers at most one full discovery + formal build retry.
		std::function<bool(const std::string& CurrentFormalReflectionDigest,
		    const std::string& ExpectedDiscoveryReflectionDigest,
		    const std::string& ExpectedFormalReflectionDigest,
		    const std::string& ExpectedFormalBindingContractDigest,
		    std::string& OutMismatchReason)>
		    VerifyFormalBindingBeforeCommit;
	};
	struct FTwoPhaseDiscoveryBuildResult
	{
		bool bSkippedDiscovery = false;
		bool bRetriedFullDiscovery = false;
		std::uint64_t FullDiscoveryCalls = 0;
		std::uint64_t FormalBuildCalls = 0;
		EDeclarationDiscoverySkipStatus SkipStatus = EDeclarationDiscoverySkipStatus::MustRediscover;
		std::string SkipReason;
		std::string RetryReason;
		std::optional<FApplicationInspectionResult> Inspection;
		FBuildResult Build;
		std::optional<FDeclarationDiscoveryCredential> UpdatedCredential;
	};
	class FBuilder final
	{
	public:
		static bool Plan(const FBuildRequest&, const FServices&, std::shared_ptr<const FBuildPlan>&, FDiagnostic&);
		static bool Execute(const FBuildPlan&, FBuildResult&, FDiagnostic&);
		// Inspect an explicit, unprotected compiled application. Other graphs use Execute.
		static bool InspectApplication(const FBuildPlan&, FApplicationInspectionResult&, FDiagnostic&);
		// Validate proof from a successful declaration inspection. The proof contains no AST.
		static bool CanReuseApplicationInspection(const FBuildPlan&, std::string_view PlanIdentity,
		    const FCompileInputSnapshot&);
		// Evaluate whether cross-edit declaration discovery can be safely skipped for this plan.
		static FDeclarationDiscoverySkipDecision CanSkipDeclarationDiscovery(
		    const FBuildPlan&,
		    const FDeclarationDiscoveryCredential&,
		    bool bCallerCanVerifyAndRevokeBeforeCommit = true);
		// Execute a revocable two-phase discovery + formal build with pre-commit reflection/binding
		// verification and at most one bounded retry on mismatch (never retrying on cancellation/errors).
		static bool ExecuteWithDeclarationDiscovery(
		    const FBuildPlan&,
		    const FDeclarationDiscoveryCredential* PreviousCredential,
		    const FTwoPhaseDiscoveryBuildHooks&,
		    FTwoPhaseDiscoveryBuildResult&,
		    FDiagnostic&);
	};
}
