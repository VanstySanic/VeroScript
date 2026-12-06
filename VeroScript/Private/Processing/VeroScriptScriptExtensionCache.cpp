// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "ConstantEvaluation/VeroScriptConstantRequest.h"
#include "ModuleSupport/VeroScriptCompileInputTracking.h"
#include "ModuleSupport/VeroScriptModuleSupport.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptArtifact.h"
#include "VeroScriptAst.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptPath.h"
#include "VeroScriptScriptExtensionsInternal.h"
#include <deque>
#include <mutex>
#include <stdexcept>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace VeroScript::ScriptExtensions
{
	namespace
	{
		struct FLibraryInput
		{
			std::string Path, Sha256;
			std::uint64_t Size = 0;
		};

		struct FCacheEntry
		{
			std::string Key, OverlayBodies;
			FCompiledExtension Compiled;
			std::vector<FSourceOverlay> Sources;
			std::vector<FLibraryInput> Libraries;
			std::vector<FImportDecl> Imports;
			std::unordered_map<std::string, std::string> PathIdentities;
			std::unordered_set<std::string> ObservedSources;
			std::uint64_t ConstantWork = 0;
			std::size_t Bytes = 0;
		};
		std::mutex CacheMutex;
		std::deque<std::shared_ptr<const FCacheEntry>> Cache;
		std::size_t CacheBytes = 0;
		constexpr std::size_t MaxCacheEntries = 8, MaxCacheBytes = 64 * 1024 * 1024;
		void Append(std::string& Key, std::string_view Value)
		{
			Key += std::to_string(Value.size()) + ":";
			Key.append(Value);
		}
		std::string OverlayBodies(const std::vector<FSourceOverlay>& Overlays,
		    const std::unordered_set<std::string>& ObservedSources)
		{
			std::string Key;
			for (const auto& Overlay : Overlays)
			{
				if (ObservedSources.empty() || ObservedSources.count(PathUtil::IdentityKey(Overlay.Path)))
				{
					Append(Key, Overlay.Path);
					Append(Key, Overlay.Source);
				}
			}
			return Key;
		}
		std::string_view BytesOf(const FArtifactData& Data)
		{
			return {reinterpret_cast<const char*>(Data.Bytes.data()), Data.Bytes.size()};
		}
		std::string BootstrapPathIdentity(const std::string& Path)
		try
		{
			const auto Native = PathUtil::FromUtf8(PathUtil::Normalize(Path));
			std::error_code Error;
			const bool Exists = std::filesystem::exists(Native, Error);
			if (Error) return {};
			// Unsaved overlays can have stable lexical identities.
			if (!Exists) return PathUtil::LexicalIdentityKey(Path);
			const auto Physical = std::filesystem::weakly_canonical(Native, Error);
			return Error || Physical.empty() ? std::string{} :
			    PathUtil::LexicalIdentityKey(PathUtil::ToUtf8(Physical));
		}
		catch (const std::filesystem::filesystem_error&)
		{
			return {};
		}
	} // namespace
	FCompiledExtension CompileBootstrap(FTask& Task, const std::string& Path, const std::string& Source,
										const FCompileOptions& Options)
	{
		Task.Check();
		std::string Key, Catalog;
		if (!ExportBindingCatalogJson(Task.Bindings, Catalog))
		{
			throw std::runtime_error("cannot fingerprint compilation extension bindings");
		}

		Append(Key, Options.ModuleEnvironment ? Options.ModuleEnvironment->GetCompileFingerprint() : "");

		Append(Key, Path);
		Append(Key, Source);
		Append(Key, Catalog);
		Append(Key, GetScriptCompileServiceFingerprint());
		Append(Key, Task.Inputs.ScriptCompileExtensions.BindingConfiguration);
		Append(Key, std::to_string(Options.ImportPaths.size()));
		for (const auto Value : Options.ImportPaths)
		{
			Append(Key, Value);
		}

		Append(Key, "stdlib");
		Append(Key, std::to_string(Options.StdlibSearchPaths.size()));
		for (const auto Value : Options.StdlibSearchPaths)
		{
			Append(Key, Value);
		}

		Append(Key, "defines");
		Append(Key, std::to_string(Options.Defines.size()));
		for (const auto Value : Options.Defines)
		{
			Append(Key, Value);
		}

		Append(Key, std::to_string(Options.PredefinedMacros.size()));
		for (const auto& Macro : Options.PredefinedMacros)
		{
			Append(Key, Macro.Name);
			Append(Key, Macro.Body);
			Append(Key, Macro.bVariadic ? "1" : "0");
			Append(Key, Macro.SourceName);
			Append(Key, std::to_string(Macro.Parameters.size()));
			for (const auto& Param : Macro.Parameters)
			{
				Append(Key, Param);
			}
		}
		Append(Key, "overlays");
		Append(Key, std::to_string(Options.SourceOverlays.size()));
		for (const auto& Overlay : Options.SourceOverlays)
		{
			Append(Key, Overlay.Path);
		}
		Append(Key, Options.bAllowCircularImports ? "1" : "0");
		Append(Key, Options.bAllowProjectWideAccess ? "1" : "0");
		Append(Key, Options.bUseEnvironmentImplicitImports ? "1" : "0");
		Append(Key, Options.bBuildPreprocessLineMaps ? "1" : "0");
		Append(Key, Options.bEmitCoroutineBytecode ? "1" : "0");
		Append(Key, std::to_string(Options.ImplicitImportPaths.size()));
		for (const auto Import : Options.ImplicitImportPaths)
		{
			Append(Key, Import);
		}
		Append(Key, std::to_string(Options.CompileProcessing.MaxInputBytes));

		const FConstantEvaluationRequestScope ConstantRequest(Options.ConstantEvaluationLimits);
		const auto Request = CurrentConstantEvaluationRequest();
		const auto Limits = Request->Limits;
		const auto InitialWork = Request->Work;
		Append(Key, std::to_string(Limits.MaxWork));
		Append(Key, std::to_string(Limits.MaxCallDepth));
		Append(Key, std::to_string(Limits.MaxExpressionDepth));
		Append(Key, std::to_string(Limits.MaxMemoryBytes));
		Append(Key, std::to_string(Limits.MaxCacheBytes));
		Append(Key, std::to_string(InitialWork));
		const auto AtEvaluationBoundary = [&]
		{
			return Request->MemoryBytes == 0 && Request->CallDepth == 0 && Request->NativeDepth == 0;
		};
		const bool DeterministicBindings = !Task.Inputs.ScriptCompileExtensions.Bindings ||
			(Task.Inputs.ScriptCompileExtensions.bBindingsDeterministic &&
				Task.Inputs.ScriptCompileExtensions.Bindings->GetGenericTypeTemplates().empty() &&
				std::none_of(Task.Inputs.ScriptCompileExtensions.Bindings->GetFunctions().begin(),
					Task.Inputs.ScriptCompileExtensions.Bindings->GetFunctions().end(),
					[](const auto& F)
					{
						return !F.TypeParams.empty();
					}));
		const bool CanCache = DeterministicBindings && AtEvaluationBoundary() && InitialWork <= Limits.MaxWork;
		std::vector<std::shared_ptr<const FCacheEntry>> Candidates;
		if (CanCache)
		{
			std::lock_guard<std::mutex> Lock(CacheMutex);
			for (const auto& Entry : Cache)
			{
				if (Entry->Key == Key)
				{
					Candidates.push_back(Entry);
				}
			}
		}
		for (const auto& Entry : Candidates)
		{
			Task.Check();
			if (OverlayBodies(Options.SourceOverlays, Entry->ObservedSources) != Entry->OverlayBodies)
			{
				continue;
			}
			bool Matches = true;
			for (const auto& [Name, Identity] : Entry->PathIdentities)
			{
				Task.Check();
				if (BootstrapPathIdentity(Name) != Identity)
				{
					Matches = false;
					break;
				}
			}
			if (!Matches)
			{
				continue;
			}
			// A library can export macros controlling later imports. Validate its
			// bytes before inspecting edges selected by the old preprocess result.
			std::vector<FArtifactData> Libraries;
			Libraries.reserve(Entry->Libraries.size());
			for (const auto& Input : Entry->Libraries)
			{
				Task.Check();
				if (Options.ModuleEnvironment)
				{
					const auto& Environment = Options.ModuleEnvironment->GetDescription();
					const auto* Module = Options.ModuleEnvironment->FindSource(Input.Path);
					if (Environment.ArtifactReader || Environment.ArtifactDecoder || (Module && Module->Binary))
					{
						Matches = false;
						break;
					}
					// Establish permission to read the old path without resolving
					// imports that a changed macro could remove. The full graph is
					// checked again before accepting this entry.
					if (Environment.bStrictSources)
					{
						std::string Denial;
						const auto Authorized = [&](const FImportDecl& Import)
						{
							return PathUtil::Equal(Import.ResolvedPath, Input.Path) &&
							    Options.ModuleEnvironment->AuthorizeSource(Input.Path, Import.ImporterModulePath, Denial);
						};
						if (std::none_of(Entry->Imports.begin(), Entry->Imports.end(), Authorized))
						{
							Matches = false;
							break;
						}
					}
				}
				FArtifactData Data;
				std::string Error;
				// Use exactly the ordinary disk reader and decoder, including
				// their signature sidecar check. These bytes belong to this request.
				if (!ReadArtifact({Input.Path, "library", {}},
				        {Input.Size, [&Task] { Task.Check(); }}, Data, Error) ||
				    Data.Bytes.size() != Input.Size || CompileInputs::InputDigest(BytesOf(Data)) != Input.Sha256)
				{
					Matches = false;
					break;
				}
				Libraries.push_back(std::move(Data));
			}
			if (!Matches)
			{
				continue;
			}
			// A nearer file may shadow an unchanged dependency. A resolver error
			// here rejects the cached graph; cold preparation diagnoses its own.
			std::unique_ptr<VeroScriptModuleLoader> Resolver;
			for (const auto& Import : Entry->Imports)
			{
				Task.Check();
				if (Import.ResolvedPath.empty() || Import.ResolvedPath.front() == '<')
				{
					continue;
				}

				try
				{
					if (!Resolver)
					{
						Resolver = std::make_unique<VeroScriptModuleLoader>("", Options.ModuleEnvironment,
						    Options.bUseEnvironmentImplicitImports);
						for (const auto ImportPath : Options.ImportPaths)
							Resolver->AddImportPath(std::string(ImportPath));
						for (const auto StdlibPath : Options.StdlibSearchPaths)
							Resolver->AddStdlibSearchRoot(std::string(StdlibPath));
						for (const auto& Overlay : Options.SourceOverlays)
							Resolver->SetSourceOverlay(Overlay.Path, Overlay.Source);
					}
					auto Directory = PathUtil::ToUtf8(PathUtil::FromUtf8(Import.ImporterModulePath).parent_path());
					std::string Selected;
					if (Resolver->ResolveImportPath(Import.Path, Directory.empty() ? "." : Directory, Selected,
					        Import.ImporterModulePath) &&
					    (Entry->ObservedSources.empty() ? PathUtil::Equal(Selected, Import.ResolvedPath)
					                                    : Selected == Import.ResolvedPath))
					{
						continue;
					}
				}
				catch (const FEnvironmentLoadError&)
				{
				}
				Matches = false;
				break;
			}
			if (!Matches)
			{
				continue;
			}
			for (const auto& Input : Entry->Sources)
			{
				Task.Check();
				std::string Content;
				try
				{
					if (Task.ReadSource(Input.Path, Content) && Content == Input.Source)
					{
						continue;
					}
				}
				catch (const FSourceReadError&)
				{
					// Full preparation decides whether the current graph still needs the file.
				}
				Matches = false;
				break;
			}
			if (!Matches)
			{
				continue;
			}
			for (const auto& Input : Entry->Sources)
			{
				// Validate compiler-import policy in this task on a cache hit as well.
				auto SourceText = Input.Source;
				Task.Mask(Input.Path, SourceText);
				Task.RecordContent(Input.Path, Input.Source);
			}
			Task.Check();
			if (AtEvaluationBoundary() && Request->Work == InitialWork &&
				Entry->ConstantWork <= Limits.MaxWork - InitialWork)
			{
				for (std::size_t I = 0; I < Libraries.size(); ++I)
				{
					const auto& Input = Entry->Libraries[I];
					Task.RecordContent(Input.Path, BytesOf(Libraries[I]));
					Task.RecordLibraryDecode(Input.Path, {Input.Size, Input.Sha256, {}, {}, true,
					    PathUtil::FromUtf8(Input.Path).is_absolute()});
				}
				Request->Work += Entry->ConstantWork;
				return Entry->Compiled;
			}
		}
		auto Result = [&]
		{
			FAnalysisStage Stage("extension.compile");
			return CompileInputs::CompileSourceWithLibraryReads(Source, Path, Options, {
				[&](const std::string& LibraryPath, const std::string_view Bytes)
				{
					Task.RecordContent(LibraryPath, Bytes);
				},
				[&](const std::string& LibraryPath, CompileInputs::FLibraryDecodeProof Proof)
				{
					Task.RecordLibraryDecode(LibraryPath, std::move(Proof));
				}});
		}();
		if (!Result.bSuccess)
		{
			throw std::runtime_error("compiler extension " + Path + ":" +
				std::to_string(Result.Error.Location.Line) + ":" +
				std::to_string(Result.Error.Location.Column) + ": " + Result.Error.Message);
		}

		FCompiledExtension Compiled{std::move(Result.Module), std::move(Result.PreparedProgram)};
		Task.Cacheable = Task.Cacheable && Compiled.Prepared->IsCacheable();
		if (CanCache && Task.Cacheable && AtEvaluationBoundary() && Request->Work >= InitialWork &&
			Request->Work <= Limits.MaxWork)
		{
			auto Entry = std::make_shared<FCacheEntry>();
			Entry->Key = std::move(Key);
			Entry->Compiled = Compiled;
			Entry->Bytes = Entry->Key.size();
			Entry->ConstantWork = Request->Work - InitialWork;
			const auto RememberPath = [&](const std::string& Name)
			{
				if (Entry->PathIdentities.count(Name)) return true;
				auto Identity = BootstrapPathIdentity(Name);
				if (Identity.empty()) return false;
				Entry->Bytes += Name.size() + Identity.size();
				Entry->PathIdentities.emplace(Name, std::move(Identity));
				return true;
			};
			if (!RememberPath(Path)) return Compiled;
			const auto EntryIdentity = Entry->PathIdentities.at(Path);
			std::unordered_set<std::string> SourceIdentities{EntryIdentity};
			for (const auto& LoadedPath : Result.LoadedModulePaths)
			{
				Task.Check();
				if (!RememberPath(LoadedPath)) return Compiled;
				const auto& Identity = Entry->PathIdentities.at(LoadedPath);
				if (Identity == EntryIdentity) continue;
				const auto Actual = Task.Contents.find(Identity);
				if (Actual == Task.Contents.end())
				{
					Task.Cacheable = false;
					return Compiled;
				}
				if (const auto Library = Task.LibraryDecodes.find(Identity); Library != Task.LibraryDecodes.end())
				{
					// Opaque readers/decoders made this task uncacheable. The
					// plain dependency needs only its actual digest and size.
					Entry->Libraries.push_back({LoadedPath, Library->second.Sha256, Library->second.Size});
					Entry->Bytes += LoadedPath.size() + Library->second.Sha256.size();
					continue;
				}
				const auto& Content = Actual->second;
				if (Entry->Bytes > MaxCacheBytes || Content.size() > MaxCacheBytes - Entry->Bytes)
				{
					return Compiled;
				}
				Entry->Sources.push_back({LoadedPath, Content});
				SourceIdentities.insert(Identity);
				Entry->Bytes += Content.size();
			}

			for (const auto& Import : Compiled.Prepared->GetProgram().Imports)
			{
				// Imports baked into a library's template metadata are verified
				// by its payload digest. Replay source-to-source/package edges.
				const auto Importer = PathUtil::IdentityKey(Import.ImporterModulePath);
				if (SourceIdentities.count(Importer))
				{
					// An alias can be selected by an import even when it was
					// merged into a module already loaded through another path.
					if (!Import.ResolvedPath.empty() && Import.ResolvedPath.front() != '<' &&
					    !RememberPath(Import.ResolvedPath))
					{
						return Compiled;
					}
					Entry->Imports.push_back(Import);
				}
			}

			// Only omit unread overlay bodies for a fully observed source graph. Keep
			// exact overlay matching when any read or import is unaccounted for.
			if (Entry->Libraries.empty() &&
			    std::all_of(Task.Contents.begin(), Task.Contents.end(), [&](const auto& Content)
			    {
				    return SourceIdentities.count(Content.first) != 0;
			    }))
			{
				std::unordered_set<std::string> ResolvedSources{EntryIdentity};
				bool Complete = PathUtil::FromUtf8(Path).is_absolute();
				for (const auto& Import : Entry->Imports)
				{
					Complete = Complete && !Import.Path.empty() &&
					    PathUtil::FromUtf8(Import.ResolvedPath).is_absolute();
					if (!Complete) break;
					ResolvedSources.insert(Entry->PathIdentities.at(Import.ResolvedPath));
				}
				if (Complete && ResolvedSources == SourceIdentities)
				{
					Entry->ObservedSources = std::move(SourceIdentities);
				}
			}
			Entry->OverlayBodies = OverlayBodies(Options.SourceOverlays, Entry->ObservedSources);
			Entry->Bytes += Entry->OverlayBodies.size();
			if (Entry->Bytes <= MaxCacheBytes)
			{
				std::lock_guard<std::mutex> Lock(CacheMutex);
				while (!Cache.empty() && (Cache.size() >= MaxCacheEntries || CacheBytes > MaxCacheBytes - Entry->Bytes))
				{
					CacheBytes -= Cache.front()->Bytes;
					Cache.pop_front();
				}
				CacheBytes += Entry->Bytes;
				Cache.push_back(std::move(Entry));
			}
		}
		return Compiled;
	}
} // namespace VeroScript::ScriptExtensions
