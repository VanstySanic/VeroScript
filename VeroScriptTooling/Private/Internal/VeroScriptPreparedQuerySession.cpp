// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptPreparedQuerySession.h"
#include "ConstantEvaluation/VeroScriptConstantRequest.h"
#include "Processing/VeroScriptProcessingSession.h"
#include "Processing/VeroScriptSourceMetadataIO.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptScriptCompileExtensions.h"
#include "VeroScriptStandardLibrary.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <system_error>
#include <thread>

namespace VeroScript::Tooling::Detail
{
	namespace
	{
		struct FPreparedQueryKey
		{
			std::string Inputs;
			const IHostBindingCatalog* Bindings = nullptr;
			std::uint64_t BindingRevision = 0;
			bool bThreadBound = false;

			bool operator==(const FPreparedQueryKey& Other) const
			{
				return Bindings == Other.Bindings && BindingRevision == Other.BindingRevision &&
				    bThreadBound == Other.bThreadBound && Inputs == Other.Inputs;
			}
		};

		bool HasProcessors(const std::shared_ptr<const FCompileProcessorRegistry>& Registry)
		{
			return Registry && (!Registry->IsFrozen() || !Registry->GetProcessors().empty());
		}

		// The loader has already checked current file contents, package selection,
		// and import shadowing. Record the exact ordered source graph and its raw
		// inputs so independently loaded requests can join the same preparation.
		std::optional<FPreparedQueryKey> MakeKey(const FProgram& Program,
			const FAnnotationProcessingOptions& Annotation,
			const FCompileProcessingOptions& Processing,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const IHostBindingCatalog* Bindings)
		{
			const auto& Environment = Program.ModuleEnvironment;
			const auto& Task = Program.ScriptCompileExtensionTask;
			const auto CanUseReader = [&](const FCompileProcessingOptions& Options)
			{
				return !Options.ReadDependency ||
				    (Environment && Environment->ProvidesDependencyReader(Options));
			};
			if (Program.bDeclarationsPrepared || !Program.SourceMetadata || !Program.CompileProcessingSession ||
			    !Program.PrecompiledPackageModules.empty() || !Program.AnnotationDependencies.empty() ||
			    !Program.CompileGeneratedOperations.empty() || CurrentConstantEvaluationRequest() ||
			    Annotation.Registry || Annotation.CheckCancelled || Annotation.ReadDependency ||
			    Processing.PrepareSource || Processing.CheckCancelled || !CanUseReader(Processing))
			{
				return std::nullopt;
			}

			const auto& SourcePreparation = *Program.CompileProcessingSession;
			const auto& Options = SourcePreparation.Options;
			const auto& Registry = Options.Registry;
			const bool bHasProcessors = HasProcessors(Registry);
			if (!SourcePreparation.Cacheable || Options.CheckCancelled ||
			    (!Task && !CanUseReader(Options)) || !SourcePreparation.Diagnostics.empty() ||
			    !SourcePreparation.ReplayOperations.empty() || Program.PackageSourceModules.empty() ||
			    Program.PreprocessLineMaps.size() != Program.PackageSourceModules.size())
			{
				return std::nullopt;
			}
			if (Task && (!Task->GetProcessingOptions().bCacheable ||
			        Task->GetProcessingOptions().ImplementationFingerprint.empty()))
			{
				return std::nullopt;
			}
			if (!Task && bHasProcessors &&
			    (!Registry->IsFrozen() || Options.ImplementationFingerprint.empty() ||
			        std::any_of(Registry->GetProcessors().begin(), Registry->GetProcessors().end(),
			            [](const auto& Desc) { return !Desc.Cacheable || Desc.Version.empty(); })))
			{
				return std::nullopt;
			}

			FPreparedQueryKey Key;
			Key.Bindings = Bindings;
			const bool bExternalBindings = Bindings && Bindings != &StandardLibrary::GetBindingCatalog();
			Key.BindingRevision = bExternalBindings ? Bindings->GetRevision() : 0;
			if (bExternalBindings && (!Bindings->IsRuntimeSnapshot() || !Key.BindingRevision))
			{
				return std::nullopt;
			}
			Key.bThreadBound = Task || bHasProcessors || bExternalBindings;
			if (!Key.bThreadBound && !SourcePreparation.Dependencies.empty())
			{
				return std::nullopt;
			}
			constexpr std::size_t MaxKeyBytes = 4u * 1024u * 1024u;
			bool bTooLarge = false;
			const auto Add = [&](const std::string_view Value)
			{
				if (bTooLarge || MaxKeyBytes - Key.Inputs.size() < 32 ||
				    Value.size() > MaxKeyBytes - Key.Inputs.size() - 32)
				{
					bTooLarge = true;
					return;
				}
				Key.Inputs += std::to_string(Value.size());
				Key.Inputs += ':';
				Key.Inputs.append(Value);
			};
			Add(Program.EntryModulePath);
			Add(Environment ? Environment->GetCompileFingerprint() : std::string_view{});
			Add(SourcePreparation.Fingerprint());
			Add(std::to_string(Defines.size()));
			for (const auto Define : Defines)
			{
				Add(Define);
			}
			Add(std::to_string(PredefinedMacros.size()));
			for (const auto& Macro : PredefinedMacros)
			{
				Add(Macro.Name);
				Add(Macro.Body);
				Add(Macro.SourceName);
				Add(Macro.bVariadic ? "variadic" : "fixed");
				Add(std::to_string(Macro.Parameters.size()));
				for (const auto& Parameter : Macro.Parameters)
				{
					Add(Parameter);
				}
			}
			Add(std::to_string(Annotation.MaxOperations));
			Add(std::to_string(Annotation.MaxSourceBytes));
			Add(std::to_string(Annotation.MaxProcessorsPerAnnotation));
			for (const auto Limit : {Program.ConstantEvaluationLimits.MaxWork,
				     static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxCallDepth),
				     static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxExpressionDepth),
				     static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxMemoryBytes),
				     static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxCacheBytes)})
			{
				Add(std::to_string(Limit));
			}
			Add(std::to_string(Program.PackageSourceModules.size()));
			for (const auto& Module : Program.PackageSourceModules)
			{
				CheckAnalysisCancellation();
				if (Module.bFromPackage || !Module.GeneratedOperations.empty() || !Module.CompileGeneratedOperations.empty())
				{
					return std::nullopt;
				}
				const auto* Document = Program.SourceMetadata->FindDocument(Module.ModulePath + ":raw");
				if (!Document)
				{
					return std::nullopt;
				}
				Add(Module.ModulePath);
				Add(Module.SourceOwnerId);
				Add(Document->Text);
				Add(Module.Source);
				Add(SourcePreparation.ReadOnlyModules.count(Module.ModulePath) ? "readonly" : "ordinary");
				Add(Program.ProjectVisibleModulePaths.count(Module.ModulePath) ? "project" : "local");
				Add(std::to_string(Module.Imports.size()));
				for (const auto& Import : Module.Imports)
				{
					Add(Import.Path);
					Add(Import.ResolvedPath);
					Add(Import.bReExport ? "reexport" : "import");
					Add(Import.bImplicit ? "implicit" : "explicit");
				}
				if (bTooLarge)
				{
					return std::nullopt;
				}
			}
			if (Task || bHasProcessors)
			{
				// Raw/active callbacks may change physical mappings even when they
				// emit the same script. Compare the entire pre-preparation snapshot.
				std::vector<std::uint8_t> Metadata;
				std::string Error;
				if (!EncodeSourceMetadata(*Program.SourceMetadata, Metadata, Error))
				{
					return std::nullopt;
				}
				Add(std::string_view(reinterpret_cast<const char*>(Metadata.data()), Metadata.size()));
				Add(std::to_string(SourcePreparation.Dependencies.size()));
				for (const auto& Dependency : SourcePreparation.Dependencies)
				{
					Add(Dependency.Path);
					Add(Dependency.bExists ? "exists" : "missing");
					Add(Dependency.Content);
				}
			}
			if (bTooLarge)
			{
				return std::nullopt;
			}
			return Key;
		}

		struct FPreparationJob
		{
			FPreparedQueryKey Key;
			std::unique_ptr<FProgram> Input;
			std::atomic<std::size_t> Waiters{0};
			std::atomic<bool> Done{false};
			std::atomic<bool> TraceTaken{false};
			std::mutex Mutex;
			std::condition_variable Ready;
			FProgramPreparationResult Result;
			std::exception_ptr Failure;
			std::map<std::string, double> Stages;
			bool bReusable = false;
		};

		void RunPreparation(const std::shared_ptr<FPreparationJob>& Job,
			const std::shared_ptr<const std::atomic<bool>>& Retired,
			FAnnotationProcessingOptions Options)
		{
			auto Program = std::move(Job->Input);
			FProgramPreparationResult Result;
			std::exception_ptr Failure;
			try
			{
				const FAnalysisControlScope Control(
				    [&]() { return Retired->load() || Job->Waiters.load() == 0; },
				    [&](std::string_view Name, double Milliseconds)
				    {
					    Job->Stages[std::string(Name)] += Milliseconds;
				    });
				const FAnalysisStage Stage("prepare.query");
				CheckAnalysisCancellation();
				const auto Processing = Program->CompileProcessingSession->Options;
				Result = VeroScriptProgramPreparation::Prepare(
				    std::move(Program), Options, nullptr, Job->Key.Bindings);
				Job->bReusable = Result.Prepared && Result.Prepared->IsCacheable() &&
				    Result.Prepared->MatchesHost(nullptr, Job->Key.Bindings) &&
				    Result.Prepared->MatchesProcessing(Processing) &&
				    Result.Prepared->MatchesDependencies(Processing);
				CheckAnalysisCancellation();
			}
			catch (...)
			{
				Failure = std::current_exception();
			}
			{
				const std::lock_guard Lock(Job->Mutex);
				Job->bReusable = Job->bReusable && !Failure && !Retired->load();
				Job->Failure = std::move(Failure);
				Job->Result = std::move(Result);
				Job->Done.store(true);
			}
			Job->Ready.notify_all();
		}
	}

	struct FPreparedQuerySession::FImpl
	{
		struct FThreadBoundResult
		{
			FPreparedQueryKey Key;
			FProgramPreparationResult Result;
		};

		FProgramPreparationResult PrepareOnCaller(FPreparedQueryKey, std::unique_ptr<FProgram>&,
			const FAnnotationProcessingOptions&);

		std::mutex Mutex;
		std::shared_ptr<std::atomic<bool>> Retired = std::make_shared<std::atomic<bool>>(false);
		std::shared_ptr<FPreparationJob> Job;
		std::shared_ptr<const FThreadBoundResult> ThreadBoundResult;
		std::thread Worker;
	};

	FProgramPreparationResult FPreparedQuerySession::FImpl::PrepareOnCaller(
		FPreparedQueryKey Key, std::unique_ptr<FProgram>& Program,
		const FAnnotationProcessingOptions& Annotation)
	{
		const auto Task = Program->ScriptCompileExtensionTask;
		const auto Processing = Program->CompileProcessingSession->Options;
		const auto CurrentHost = [&]()
		{
			return !Key.BindingRevision || Key.Bindings->GetRevision() == Key.BindingRevision;
		};
		const auto Validate = [&](const FPreparedProgram& Prepared)
		{
			if (!CurrentHost())
			{
				return false;
			}
			try
			{
				return Task ? Task->MatchesPreparedProgram(Prepared, Key.Bindings) :
				    Prepared.MatchesHost(nullptr, Key.Bindings) &&
				    Prepared.MatchesProcessing(Processing) && Prepared.MatchesDependencies(Processing);
			}
			catch (const FAnalysisCancelled&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				return false;
			}
		};
		std::shared_ptr<const FThreadBoundResult> Previous;
		{
			const std::lock_guard Lock(Mutex);
			Previous = ThreadBoundResult;
		}
		FPreparedQueryScope::CheckCurrent();
		if (Previous && Previous->Key == Key && Validate(*Previous->Result.Prepared))
		{
			FProgramPreparationResult Failed;
			if (Task && !Task->Close(Failed.Diagnostics))
			{
				return Failed;
			}
			const FAnalysisStage Stage("prepare.query.reused-validated");
			FPreparedQueryScope::CheckCurrent();
			return Previous->Result;
		}

		// A script task belongs to the thread that loaded it. Run live
		// callbacks here and share only the immutable result after cleanup.
		FAnalysisStage Stage("prepare.query.caller");
		auto Result = VeroScriptProgramPreparation::Prepare(
		    std::move(Program), Annotation, nullptr, Key.Bindings);
		FPreparedQueryScope::CheckCurrent();
		if (Result.Prepared && Result.Prepared->IsCacheable() &&
		    (Task ? CurrentHost() : Validate(*Result.Prepared)))
		{
			auto Ready = std::make_shared<FThreadBoundResult>(FThreadBoundResult{std::move(Key), Result});
			const std::lock_guard Lock(Mutex);
			if (Retired->load())
			{
				throw FAnalysisCancelled();
			}
			ThreadBoundResult = std::move(Ready);
		}
		return Result;
	}

	FPreparedQuerySession::FPreparedQuerySession() : Impl(std::make_unique<FImpl>())
	{
	}

	FPreparedQuerySession::~FPreparedQuerySession()
	{
		Retire();
		if (Impl->Worker.joinable())
		{
			Impl->Worker.join();
		}
	}

	void FPreparedQuerySession::Retire()
	{
		const std::lock_guard Lock(Impl->Mutex);
		Impl->Retired->store(true);
		if (Impl->Job)
		{
			Impl->Job->Ready.notify_all();
		}
	}

	thread_local const FPreparedQueryScope* FPreparedQueryScope::Current = nullptr;

	FPreparedQueryScope::FPreparedQueryScope(std::shared_ptr<FPreparedQuerySession> InSession)
		: Session(std::move(InSession)), Previous(Current)
	{
		Current = this;
	}

	FPreparedQueryScope::~FPreparedQueryScope()
	{
		Current = Previous;
	}

	void FPreparedQueryScope::CheckCurrent()
	{
		if (Current && Current->Session && Current->Session->Impl->Retired->load())
		{
			throw FAnalysisCancelled();
		}
		CheckAnalysisCancellation();
	}

	std::optional<FProgramPreparationResult> FPreparedQueryScope::TryPrepare(
		std::unique_ptr<FProgram>& Program,
		const FAnnotationProcessingOptions& Annotation,
		const FCompileProcessingOptions& Processing,
		const std::vector<std::string_view>& Defines,
		const std::vector<FPredefinedMacro>& PredefinedMacros,
		const IHostBindingCatalog* Bindings)
	{
		if (!Current || !Current->Session)
		{
			return std::nullopt;
		}
		auto& Session = *Current->Session->Impl;
		auto Key = MakeKey(*Program, Annotation, Processing, Defines, PredefinedMacros, Bindings);
		if (!Key)
		{
			return std::nullopt;
		}
		CheckAnalysisCancellation();
		if (Key->bThreadBound)
		{
			return Session.PrepareOnCaller(std::move(*Key), Program, Annotation);
		}
		std::shared_ptr<FPreparationJob> Job;
		bool bJoined = false;
		{
			const std::lock_guard Lock(Session.Mutex);
			if (Session.Retired->load())
			{
				throw FAnalysisCancelled();
			}
			const auto& Active = Session.Job;
			if (Active && Active->Key == *Key &&
			    (Active->Done.load() ? Active->bReusable : Active->Waiters.load() != 0))
			{
				Job = Active;
				++Job->Waiters;
				bJoined = true;
			}
			else
			{
				if (Active && !Active->Done.load())
				{
					// Keep one bounded worker per workspace version. Requests for
					// distinct preparations can still use the synchronous path.
					return std::nullopt;
				}
				if (Session.Worker.joinable())
				{
					Session.Worker.join();
				}
				Job = std::make_shared<FPreparationJob>();
				Job->Key = std::move(*Key);
				Job->Waiters.store(1);
				Job->Input = std::move(Program);
				try
				{
					Session.Worker = std::thread(RunPreparation, Job, Session.Retired, Annotation);
				}
				catch (const std::system_error&)
				{
					Program = std::move(Job->Input);
					return std::nullopt;
				}
				Session.Job = Job;
			}
		}
		struct FWaiter
		{
			FPreparationJob& Job;
			std::mutex& RegistrationMutex;
			~FWaiter()
			{
				const std::lock_guard Lock(RegistrationMutex);
				--Job.Waiters;
			}
		} Waiter{*Job, Session.Mutex};
		{
			const FAnalysisStage Stage(bJoined ? "prepare.query.joined" : "prepare.query.started");
		}
		{
			std::unique_lock Lock(Job->Mutex);
			while (!Job->Done.load() && !Session.Retired->load())
			{
				Job->Ready.wait_for(Lock, std::chrono::milliseconds(5));
				Lock.unlock();
				CheckAnalysisCancellation();
				Lock.lock();
			}
		}
		if (Session.Retired->load())
		{
			throw FAnalysisCancelled();
		}
		CheckAnalysisCancellation();
		if (Job->Failure)
		{
			std::rethrow_exception(Job->Failure);
		}
		if (ActiveAnalysisControl && ActiveAnalysisControl->RecordStage && !Job->TraceTaken.exchange(true))
		{
			for (const auto& [Name, Milliseconds] : Job->Stages)
			{
				try
				{
					ActiveAnalysisControl->RecordStage(Name, Milliseconds);
				}
				catch (...)
				{
				}
			}
		}
		CheckCurrent();
		return Job->Result;
	}
}
