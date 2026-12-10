// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCompile.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptSourceColumns.h"
#include <map>
#include <utility>

namespace VeroScript::Tooling::Detail
{
	using FVirtualSourceMap = std::unordered_map<std::string, std::string>;

	struct FVerifiedDiskFileStamp
	{
		VeroScriptModuleLoader::FLoadedFileStamp Stamp;
		std::string ContentDigest;
		bool bHasContentDigest = false;
		bool bCaptureFailed = false;
	};

	std::vector<FVerifiedDiskFileStamp> CaptureVerifiedDiskFileStamps(
		const std::vector<VeroScriptModuleLoader::FLoadedFileStamp>& Stamps,
		const FModuleEnvironment* Environment = nullptr);

	bool AreVerifiedDiskFileStampsCurrent(
		const std::vector<FVerifiedDiskFileStamp>& Stamps,
		const FModuleEnvironment* Environment = nullptr,
		bool bSkipInvalidStamps = false);

	// Keep source stamps and processor input proofs local to one background
	// diagnostic compilation, including compilations that fail to load.
	class FToolingCompileFileObservation
	{
	public:
		using FStamps = std::vector<FVerifiedDiskFileStamp>;

		FToolingCompileFileObservation(FStamps& Output, bool& bChanged, std::shared_ptr<const void> Owner)
		    : InputOwner(std::move(Owner)), Stamps(Output), bInputsChanged(bChanged),
		      Previous(std::exchange(Current, this)) {}
		~FToolingCompileFileObservation() { Current = Previous; }
		FToolingCompileFileObservation(const FToolingCompileFileObservation&) = delete;
		FToolingCompileFileObservation& operator=(const FToolingCompileFileObservation&) = delete;

		static bool IsActive()
		{
			return Current != nullptr;
		}
		static void Capture(const VeroScriptModuleLoader& Loader, const FModuleEnvironment* Environment = nullptr)
		{
			if (Current) Current->Stamps = CaptureVerifiedDiskFileStamps(Loader.GetLoadedFileStamps(), Environment);
		}
		static std::shared_ptr<const FCompileProcessorRegistry> ObserveProcessorReads(const FCompileProcessingOptions&);
		static void VerifyProcessorReads(const FCompileProcessingOptions&);
		static void RecordRead(std::string Path, bool bExists, std::string_view Content,
			std::string_view PhysicalPath = {});
		static void RecordResource(const FResourceRequest&, const std::string& From, const FResourceData&);
		static void CapturePrepared(const FCompileResult&, std::string_view Source, const FCompileOptions&);
		static const FToolingCompileFileObservation* PreparedQueryInput()
		{
			return Current && Current->Prepared && !Current->bInputsChanged ? Current : nullptr;
		}
		const std::shared_ptr<const FPreparedProgram>& PreparedProgram() const { return Prepared; }
		std::string_view Source() const { return PreparedSource; }
		const std::shared_ptr<const void>& Owner() const { return InputOwner; }
		const std::vector<std::string>& ModulePaths() const { return LoadedModulePaths; }
		const FStamps& FileStamps() const { return Stamps; }

	private:
		struct FReadProof
		{
			bool bExists;
			std::string Digest;
			std::string PhysicalPath;
			bool bConsistent = true;
		};
		std::shared_ptr<const void> InputOwner;
		std::shared_ptr<const FPreparedProgram> Prepared;
		std::string PreparedSource;
		std::vector<std::string> LoadedModulePaths;
		FStamps& Stamps;
		bool& bInputsChanged;
		std::map<std::string, FReadProof> ProcessorReads;
		inline static thread_local FToolingCompileFileObservation* Current = nullptr;
		FToolingCompileFileObservation* Previous;
	};
	// Retain the maps from this compilation, including semantic/preparation failures.
	// Rebuilding them would run potentially stateful source processors a second time.
	FCompileResult CompileToolingSource(std::string_view Source, std::string_view FileLabel,
		const FCompileOptions& Options, FSourceColumnMaps* SourceColumns = nullptr,
		FVirtualSourceMap* VirtualSources = nullptr);
	FCompileResult CompileToolingFile(std::string_view FilePath, const FCompileOptions& Options,
		FSourceColumnMaps* SourceColumns = nullptr, FVirtualSourceMap* VirtualSources = nullptr);
}
