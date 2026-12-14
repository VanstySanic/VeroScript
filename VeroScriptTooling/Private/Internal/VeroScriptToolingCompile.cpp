// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptToolingCompile.h"
#include "ModuleSupport/VeroScriptCompileInputTracking.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptOverlayUtil.h"
#include "VeroScriptPackagePath.h"
#include "VeroScriptPreparedQuerySession.h"
#include "VeroScriptProcessingSourceMap.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <unordered_set>

namespace VeroScript::Tooling::Detail
{
	namespace
	{
		bool ComputeDiskFileDigest(
			const std::string& Path,
			std::uintmax_t ExpectedSize,
			std::string& OutDigest);

		class FObservedCompileProcessor final : public ICompileProcessor
		{
		public:
			explicit FObservedCompileProcessor(std::unique_ptr<ICompileProcessor> InProcessor)
			    : Processor(std::move(InProcessor)) {}

			void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
			{
				auto Observed = Context;
				if (Context.ReadDependency)
				{
					Observed.ReadDependency = [&](std::string_view Path, std::string& Content)
					{
						const bool bExists = Context.ReadDependency(Path, Content);
						std::string Resolved(Path);
						if (!IsResourceDependencyId(Resolved))
						{
							const auto Local = PathUtil::FromUtf8(Resolved);
							if (!Local.is_absolute() && !Context.ModuleId.empty() && Context.ModuleId.front() != '<')
							{
								Resolved = PathUtil::ToUtf8(PathUtil::FromUtf8(Context.ModuleId).parent_path() / Local);
							}
							Resolved = PathUtil::Normalize(std::move(Resolved));
						}
						FToolingCompileFileObservation::RecordRead(std::move(Resolved), bExists, Content);
						return bExists;
					};
				}
				if (Context.ReadResource)
				{
					Observed.ReadResource = [&](const FResourceRequest& Request, FResourceData& Data)
					{
						const bool bExists = Context.ReadResource(Request, Data);
						FToolingCompileFileObservation::RecordResource(Request, Context.ResourceRequester, Data);
						return bExists;
					};
				}
				Processor->Process(Observed, Output);
			}

		private:
			std::unique_ptr<ICompileProcessor> Processor;
		};

		void SetFailure(FCompileResult& Result, std::vector<FScriptError> Diagnostics)
		{
			if (Diagnostics.empty())
			{
				Diagnostics.push_back(MakeDiagnostic("diag.compile_failed"));
			}

			const auto Primary = std::find_if(Diagnostics.begin(), Diagnostics.end(),
				[](const auto& Error)
				{
					return Error.Severity == ECompileDiagnosticSeverity::Error;
				});
			Result.Error = Primary == Diagnostics.end() ? Diagnostics.front() : *Primary;
			Result.Diagnostics = std::move(Diagnostics);
		}

		void RecordUnresolvedLocalImports(FCompileResult& Result, const VeroScriptModuleLoader& Loader,
			std::string_view Entry, const FCompileOptions& Options)
		{
			for (const auto& Diagnostic : Result.Diagnostics)
			{
				if (Diagnostic.MessageId != "diag.cannot_resolve_import" || Diagnostic.MessageArgs.empty()) continue;
				const auto& Import = Diagnostic.MessageArgs.front();
				if (Import.empty() || Import.find('\0') != std::string::npos) continue;
				const std::string Importer = Diagnostic.Location.FileLabel.empty()
				    ? std::string(Entry) : Diagnostic.Location.FileLabel;
				if (Importer.empty() || Importer.find('\0') != std::string::npos) continue;
				const auto Origin = PathUtil::FromUtf8(Importer);
				if (!Origin.is_absolute()) continue;
				const auto Requested = PathUtil::FromUtf8(Import);
				if (Requested.has_root_path() && !Requested.is_absolute()) continue;
			const auto Local = Requested.is_absolute() ? Requested : Origin.parent_path() / Requested;
			auto Candidate = PathUtil::Normalize(PathUtil::ToUtf8(Local));
				if (Loader.GetLoadedModulePaths().count(Candidate)) continue;
				std::string Denial;
				if (Options.ModuleEnvironment &&
				    !Options.ModuleEnvironment->AuthorizeSource(Candidate, Importer, Denial)) continue;
				Result.LoadedModulePaths.push_back(std::move(Candidate));
			}
		}

		FCompileResult CompileEffective(std::string_view Source, std::string_view Path,
			const FCompileOptions& Options, bool FromFile, FSourceColumnMaps* SourceColumns, FVirtualSourceMap* VirtualSources)
		{
			if (SourceColumns)
			{
				SourceColumns->clear();
			}

			if (VirtualSources)
			{
				VirtualSources->clear();
			}

			VeroScriptModuleLoader Loader(FromFile ? Path : std::string_view{}, Options.ModuleEnvironment);
			ApplyModuleLoadingOptions(Loader, Options,
				FToolingCompileFileObservation::ObserveProcessorReads(Options.CompileProcessing));
			ApplyEngineOverlays(Loader, Options.SourceOverlays);
			ApplyDefines(Loader, Options.Defines);
			ApplyPredefinedMacros(Loader, Options.PredefinedMacros);
			ApplyHostTypeNames(Loader, Options.Bindings);
			std::unique_ptr<FProgram> Program;
			{
				const FAnalysisStage LoadStage("compile.load");
				Program = FromFile ? Loader.LoadMainModule() : Loader.LoadSourceModule(Source, Path);
			}
			FToolingCompileFileObservation::Capture(Loader, Options.ModuleEnvironment.get());
			FCompileResult Result;
			const auto& LoadedPaths = Loader.GetLoadedModulePaths();
			Result.LoadedModulePaths.assign(LoadedPaths.begin(), LoadedPaths.end());
			if (Program)
			{
				const auto InlineEntry = FromFile ? std::string{} : PathUtil::IdentityKey(std::string(Path));
				std::unordered_set<std::string> OverlayPaths;
				if (VirtualSources)
				{
					for (const auto& Overlay : Options.SourceOverlays)
					{
						OverlayPaths.insert(PathUtil::IdentityKey(Overlay.Path));
					}
				}

				Result.PreprocessLineMaps = Program->PreprocessLineMaps;
				// Source editing is complete before declaration preparation. Capture the
				// projection here: a failed preparation need not return a prepared program.
				ApplyProcessingSourceMaps(Program->SourceMetadata.get(), Result.PreprocessLineMaps);
				if (Program->SourceMetadata)
				{
					for (const auto& Document : Program->SourceMetadata->Documents)
					{
						if (Document.Id == Document.ModuleId + ":raw")
						{
							const auto Key = PathUtil::IdentityKey(Document.ModuleId);
							if (SourceColumns)
							{
								SourceColumns->emplace(Key, FSourceColumns::Capture(Document.Text));
							}

							if (VirtualSources)
							{
								const auto* Module = Options.ModuleEnvironment ? Options.ModuleEnvironment->FindSource(Document.ModuleId) : nullptr;
								// Identical source is already owned by the frozen environment.
								// LoadSource can supply an unsaved main buffer with a physical
								// label too. Its disk contents are not the compiled program.
								if (((!FromFile && Key == InlineEntry) ||
										Document.ModuleId.rfind("veroscript-module:/", 0) == 0 ||
										OverlayPaths.count(Key) || (Module && Module->Source)) &&
									(!Module || !Module->Source || *Module->Source != Document.Text))
								{
									VirtualSources->emplace(Key, Document.Text);
								}
							}
						}
					}
				}

				if (SourceColumns && !FromFile)
				{
					const std::string Key = PathUtil::IdentityKey(std::string(Path));
					if (SourceColumns->find(Key) == SourceColumns->end())
					{
						SourceColumns->emplace(Key, FSourceColumns::Capture(Source));
					}
				}
			}
			else
			{
				for (const auto& LoadedPath : LoadedPaths)
				{
					if (const auto Map = Loader.GetPreprocessLineMap(LoadedPath))
					{
						Result.PreprocessLineMaps.emplace(PathUtil::IdentityKey(LoadedPath), *Map);
					}
				}

				if (const auto Map = Loader.GetPreprocessLineMap(Path))
				{
					Result.PreprocessLineMaps.emplace(PathUtil::IdentityKey(std::string(Path)), *Map);
				}
			}
			if (Loader.HasError() || !Program)
			{
				auto Diagnostics = Loader.GetDiagnostics();
				if (Diagnostics.empty())
				{
					Diagnostics.push_back(Loader.HasError()
							? Loader.GetError()
							: MakeDiagnostic(FromFile ? "diag.failed_to_load_module"
													  : "diag.failed_to_load_source_module"));
				}

				SetFailure(Result, std::move(Diagnostics));
				// Some failure paths stop before the loader records the local
				// candidate. Keep the exact path from its structured import error.
				RecordUnresolvedLocalImports(Result, Loader, Path, Options);
				return Result;
			}
			const auto Natives = Options.Bindings ? &Options.Bindings->GetNativeFunctions() : Options.Natives;
			if (Natives)
			{
				for (const auto& Native : *Natives)
				{
					const auto Invalid = !NativeParamFlagsAreValid(Native) ? "diag.invalid_native_parameter_flags"
						: !NativeFunctionContainerMetadataIsValid(Native) ? "diag.invalid_native_container_metadata" : "";
					if (*Invalid)
					{
						SetFailure(Result, {MakeDiagnostic(Invalid, {}, {Native.Name})});
						return Result;
					}
				}
			}

			// Use the same preparation entry point as VeroScriptCompile, including its
			// legacy annotation adapter and the loader's general processing session.
			// When a validated FPreparedQuerySession is active and no live processor read
			// observation is required, share in-flight/completed preparation results while
			// preserving full downstream compiler diagnostics.
			const bool bHasLiveCompileTask = !!Program->ScriptCompileExtensionTask;
			const bool bBlockedByReadObservation = FToolingCompileFileObservation::IsActive() &&
				(Options.CompileProcessing.Registry || Options.AnnotationProcessing.Registry ||
					bHasLiveCompileTask);
			const bool bCanSharePrepared = !FromFile && !Options.Natives && !bBlockedByReadObservation;
			if (!bCanSharePrepared)
			{
				const EPreparedQuerySkipReason Reason = FromFile
					? EPreparedQuerySkipReason::NotEnteredFileCompile
					: (Options.Natives
						? EPreparedQuerySkipReason::NotEnteredNativeFunctions
						: EPreparedQuerySkipReason::NotEnteredProcessorReadObservation);
				FPreparedQueryScope::RecordNotEntered(Reason);
			}
			FProgramPreparationResult Preparation;
			{
				const FAnalysisStage PrepareStage("compile.prepare");
				auto SharedPreparation = bCanSharePrepared
					? FPreparedQueryScope::TryPrepare(
						Program, Options.AnnotationProcessing, Options.CompileProcessing,
						Options.Defines, Options.PredefinedMacros, Options.Bindings)
					: std::nullopt;
				if (SharedPreparation)
				{
					Preparation = std::move(*SharedPreparation);
				}
				else
				{
					try
					{
						Preparation = VeroScriptProgramPreparation::Prepare(std::move(Program),
							Options.AnnotationProcessing, Natives, Options.Bindings);
					}
					catch (const FAnalysisCancelled&)
					{
						FPreparedQueryScope::RecordTerminal(FPreparedQueryScope::IsCurrentSessionRetired()
							? EPreparedQueryTerminalOutcome::Retired
							: EPreparedQueryTerminalOutcome::Cancelled);
						throw;
					}
					FPreparedQueryScope::RecordTerminal(EPreparedQueryTerminalOutcome::FallbackFullPrepare);
				}
			}
			if (!Preparation.Succeeded())
			{
				SetFailure(Result, std::move(Preparation.Diagnostics));
				return Result;
			}
			Result.PreparedProgram = std::move(Preparation.Prepared);
			if (!FromFile && !bHasLiveCompileTask) FToolingCompileFileObservation::CapturePrepared(Result, Source, Options);
			VeroScriptCompiler Compiler;
			Compiler.SetEmitCoroutineBytecode(Options.bEmitCoroutineBytecode);
			{
				const FAnalysisStage CompileStage("compile.prepared");
				Result.Module = Compiler.CompilePrepared(*Result.PreparedProgram, Natives, Options.Bindings);
			}
			if (Compiler.HasError() || !Result.Module)
			{
				auto Diagnostics = Compiler.GetDiagnostics();
				if (Diagnostics.empty())
				{
					Diagnostics.push_back(Compiler.GetError());
				}

				Diagnostics.insert(
					Diagnostics.begin(), Preparation.Diagnostics.begin(), Preparation.Diagnostics.end());
				SetFailure(Result, std::move(Diagnostics));
				Result.Module.reset();
				return Result;
			}
			Result.bSuccess = true;
			Result.Diagnostics = std::move(Preparation.Diagnostics);
			return Result;
		}

		FCompileResult Compile(std::string_view Source, std::string_view Path,
			const FCompileOptions& Options, bool FromFile, FSourceColumnMaps* SourceColumns, FVirtualSourceMap* VirtualSources)
		{
			if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
			{
				auto Effective = Options;
				std::string Failure;
				if (!Options.ModuleEnvironment->Apply(Effective, Failure))
				{
					FCompileResult Result;
					FScriptError Error;
					Error.Message = Failure;
					SetFailure(Result, {std::move(Error)});
					return Result;
				}
				return Compile(Source, Path, Effective, FromFile, SourceColumns, VirtualSources);
			}
			auto Result = CompileEffective(Source, Path, Options, FromFile, SourceColumns, VirtualSources);
			FToolingCompileFileObservation::VerifyProcessorReads(Options.CompileProcessing);
			return Result;
		}
	}

	std::shared_ptr<const FCompileProcessorRegistry> FToolingCompileFileObservation::ObserveProcessorReads(
		const FCompileProcessingOptions& Options)
	{
		if (!Current || !Options.ReadDependency || !Options.Registry || !Options.Registry->IsFrozen()) return {};
		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		const auto& Processors = Options.Registry->GetProcessors();
		for (std::size_t Index = 0; Index < Processors.size(); ++Index)
		{
			auto Desc = Processors[Index];
			Desc.Factory = [Original = Options.Registry, Index]() -> std::unique_ptr<ICompileProcessor>
			{
				auto Processor = Original->GetProcessors()[Index].Factory();
				if (!Processor) return {};
				return std::make_unique<FObservedCompileProcessor>(std::move(Processor));
			};
			std::string Error;
			if (!Registry->Register(std::move(Desc), Error)) throw std::runtime_error(Error);
		}
		Registry->Freeze();
		return Registry;
	}

	void FToolingCompileFileObservation::RecordRead(std::string Path, bool bExists, std::string_view Content,
		std::string_view PhysicalPath)
	{
		if (!Current) return;
		const auto Existing = Current->ProcessorReads.find(Path);
		if (Existing == Current->ProcessorReads.end())
		{
			Current->ProcessorReads.emplace(std::move(Path),
				FReadProof{bExists, CompileInputs::InputDigest(Content), std::string(PhysicalPath)});
		}
		else if (Existing->second.bConsistent && (Existing->second.bExists != bExists ||
		    Existing->second.Digest != CompileInputs::InputDigest(Content)))
		{
			Existing->second.bConsistent = false;
		}
	}

	void FToolingCompileFileObservation::RecordResource(const FResourceRequest& Request,
		const std::string& From, const FResourceData& Data)
	{
		if (!Current) return;
		auto Id = MakeResourceDependencyId(Request, From);
		if (!Current->ProcessorReads.count(Id))
		{
			RecordRead(std::move(Id), Data.bExists, ResourceDependencyContent(Data), Data.PhysicalPath);
		}
	}

	void FToolingCompileFileObservation::CapturePrepared(const FCompileResult& Result, std::string_view Source,
		const FCompileOptions& Options)
	{
		if (!Current || !Result.PreparedProgram->IsCacheable() ||
		    Result.PreparedProgram->GetGeneratedOperations().empty()) return;
		const auto& Dependencies = Result.PreparedProgram->GetDependencies();
		const auto& Environment = Options.ModuleEnvironment;
		if (!Dependencies.empty() && (Options.AnnotationProcessing.ReadDependency || !Environment ||
		    !Environment->ProvidesDependencyReader(Options.CompileProcessing))) return;
		for (const auto& Dependency : Dependencies)
		{
			// Foreground validation may reread normal files and overlays. Resource
			// and artifact providers can do arbitrary work and stay off this path.
			if (IsResourceDependencyId(Dependency.Path) || !PathUtil::FromUtf8(Dependency.Path).is_absolute() ||
			    VeroScript::Detail::IsLibraryPackagePath(Dependency.Path)) return;
			if (const auto* Module = Environment->FindSource(Dependency.Path); Module && Module->Binary) return;
			const auto Proof = Current->ProcessorReads.find(Dependency.Path);
			if (Proof == Current->ProcessorReads.end() || !Proof->second.bConsistent ||
			    Proof->second.bExists != Dependency.bExists ||
			    Proof->second.Digest != CompileInputs::InputDigest(Dependency.Content)) return;
		}
		// The worker revalidates these observations before exposing the prepared tree.
		Current->Prepared = Result.PreparedProgram;
		Current->PreparedSource.assign(Source);
		Current->LoadedModulePaths = Result.LoadedModulePaths;
	}

	void FToolingCompileFileObservation::VerifyProcessorReads(const FCompileProcessingOptions& Options)
	{
		if (!Current || Current->ProcessorReads.empty()) return;
		const FResourceWork Work{[&Options]()
		{
			CheckAnalysisCancellation();
			if (Options.CheckCancelled) Options.CheckCancelled();
		}, Options.MaxInputBytes};
		for (const auto& [Path, Proof] : Current->ProcessorReads)
		{
			CheckAnalysisCancellation();
			try
			{
				// Sample a provider-confirmed file before rereading it so the ordered
				// worker can verify the raw disk bytes against this snapshot.
				VeroScriptModuleLoader::FLoadedFileStamp Stamp;
				std::string DiskDigest;
				bool bHasDiskDigest = false;
				bool bDiskCaptureFailed = false;
				if (!Proof.PhysicalPath.empty())
				{
					const auto File = PathUtil::FromUtf8(Proof.PhysicalPath);
					std::error_code Error;
					Stamp.Modified = std::filesystem::last_write_time(File, Error);
					if (!Error)
					{
						Stamp.Size = std::filesystem::file_size(File, Error);
						Stamp.bValid = !Error;
					}
					if (Stamp.bValid)
					{
						Stamp.Path = Proof.PhysicalPath;
						bHasDiskDigest = ComputeDiskFileDigest(Stamp.Path, Stamp.Size, DiskDigest);
						bDiskCaptureFailed = !bHasDiskDigest;
					}
				}
				std::string Content;
				// Reuse the environment's resource reader with the active job's
				// cancellation scope. Ordinary paths retain the effective reader.
				const bool bExists = Options.ModuleEnvironment && IsResourceDependencyId(Path)
				    ? Options.ModuleEnvironment->ReadResourceDependency(Path, Work, Content)
				    : Options.ReadDependency(Path, Content);
				CheckAnalysisCancellation();
				if (bExists == Proof.bExists && CompileInputs::InputDigest(Content) == Proof.Digest)
				{
					if (Stamp.bValid)
					{
						Current->Stamps.push_back(FVerifiedDiskFileStamp{
						    std::move(Stamp), std::move(DiskDigest), bHasDiskDigest, bDiskCaptureFailed});
					}
					continue;
				}
			}
			catch (const FAnalysisCancelled&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				// A previously readable or missing dependency is no longer verifiable.
			}
			// Providers can convert cancellation into a failed read.
			CheckAnalysisCancellation();
			Current->bInputsChanged = true;
			return;
		}
	}
	FCompileResult CompileToolingSource(std::string_view Source, std::string_view FileLabel,
		const FCompileOptions& Options, FSourceColumnMaps* SourceColumns, FVirtualSourceMap* VirtualSources)
	{
		return Compile(Source, FileLabel, Options, false, SourceColumns, VirtualSources);
	}
	FCompileResult CompileToolingFile(std::string_view FilePath, const FCompileOptions& Options,
		FSourceColumnMaps* SourceColumns, FVirtualSourceMap* VirtualSources)
	{
		return Compile({}, FilePath, Options, true, SourceColumns, VirtualSources);
	}

	namespace
	{
		constexpr std::uintmax_t MaxVerifiedDiskFileBytes = 64u * 1024u * 1024u;

		bool IsFrozenVirtualBinaryModule(
			const std::string& Path,
			const FModuleEnvironment* Environment)
		{
			if (!Environment || Path.rfind("veroscript-module:/", 0) != 0 ||
			    Environment->GetDescription().ArtifactDecoder)
			{
				return false;
			}
			const auto* Module = Environment->FindSource(Path);
			return Module && Module->Path == Path && Module->Binary;
		}

		bool ComputeDiskFileDigest(
			const std::string& Path,
			const std::uintmax_t ExpectedSize,
			std::string& OutDigest)
		{
			if (ExpectedSize > MaxVerifiedDiskFileBytes)
			{
				return false;
			}

			std::ifstream Input(PathUtil::FromUtf8(Path), std::ios::binary);
			if (!Input)
			{
				return false;
			}

			std::string Bytes;
			Bytes.reserve(static_cast<std::size_t>(ExpectedSize));
			std::array<char, 8192> Buffer{};
			while (Input)
			{
				CheckAnalysisCancellation();
				Input.read(Buffer.data(), Buffer.size());
				const auto Count = static_cast<std::size_t>(Input.gcount());
				if (Count > static_cast<std::size_t>(ExpectedSize) - Bytes.size())
				{
					return false;
				}
				Bytes.append(Buffer.data(), Count);
			}
			if (Input.bad() || Bytes.size() != static_cast<std::size_t>(ExpectedSize))
			{
				return false;
			}

			CheckAnalysisCancellation();
			OutDigest = CompileInputs::InputDigest(Bytes);
			return true;
		}
	}

	std::vector<FVerifiedDiskFileStamp> CaptureVerifiedDiskFileStamps(
		const std::vector<VeroScriptModuleLoader::FLoadedFileStamp>& Stamps,
		const FModuleEnvironment* Environment)
	{
		std::vector<FVerifiedDiskFileStamp> Result;
		Result.reserve(Stamps.size());
		for (const auto& Stamp : Stamps)
		{
			CheckAnalysisCancellation();
			FVerifiedDiskFileStamp Entry;
			Entry.Stamp = Stamp;
			if (IsFrozenVirtualBinaryModule(Stamp.Path, Environment))
			{
				Result.push_back(std::move(Entry));
				continue;
			}
			if (!Stamp.bValid)
			{
				Result.push_back(std::move(Entry));
				continue;
			}
			if (ComputeDiskFileDigest(Stamp.Path, Stamp.Size, Entry.ContentDigest))
			{
				Entry.bHasContentDigest = true;
			}
			else
			{
				// Reject snapshots whose disk dependency could not be fingerprinted
				// cleanly at capture time (for example, concurrent resize/removal).
				Entry.Stamp.bValid = false;
				Entry.bCaptureFailed = true;
			}
			Result.push_back(std::move(Entry));
		}
		return Result;
	}

	bool AreVerifiedDiskFileStampsCurrent(
		const std::vector<FVerifiedDiskFileStamp>& Stamps,
		const FModuleEnvironment* Environment,
		const bool bSkipInvalidStamps)
	{
		for (const auto& Entry : Stamps)
		{
			CheckAnalysisCancellation();
			if (IsFrozenVirtualBinaryModule(Entry.Stamp.Path, Environment))
			{
				continue;
			}
			if (Entry.bCaptureFailed)
			{
				return false;
			}
			if (!Entry.Stamp.bValid)
			{
				if (bSkipInvalidStamps)
				{
					continue;
				}
				return false;
			}
			if (!Entry.bHasContentDigest)
			{
				return false;
			}
			std::error_code Error;
			const auto Path = PathUtil::FromUtf8(Entry.Stamp.Path);
			const auto Modified = std::filesystem::last_write_time(Path, Error);
			if (Error || Modified != Entry.Stamp.Modified)
			{
				return false;
			}
			const auto Size = std::filesystem::file_size(Path, Error);
			if (Error || Size != Entry.Stamp.Size)
			{
				return false;
			}
			std::string CurrentDigest;
			if (!ComputeDiskFileDigest(Entry.Stamp.Path, Entry.Stamp.Size, CurrentDigest) ||
			    CurrentDigest != Entry.ContentDigest)
			{
				return false;
			}
		}
		return true;
	}
}
