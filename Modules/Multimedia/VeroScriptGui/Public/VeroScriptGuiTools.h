// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiCompilation.h"
#include "VeroScriptCompile.h"
#include "VeroScriptPackage.h"
#include "VeroScriptGuiScript.h"
#include "VeroScriptGuiCommandLine.h"

#if defined(VEROSCRIPT_WITH_APPLICATION)
namespace VeroScript::Application
{
	struct FApplicationServices;
}
#endif

namespace VeroScript::Gui
{
	struct FToolOptions
	{
		FEngineConfig Engine;
		FGuiCompilationConfiguration Compilation;
		FScriptServices Runtime;
		bool bHostOwnsCommandRegistration = false;
	};
	std::shared_ptr<const ICommandLineService> CreateCommandLineService(FToolOptions Options = {});
	/** Shared offline tasks. No script initializers, windows, devices or GUI objects are executed. */
	FCompileResult CompileGuiSource(std::string_view Source, std::string_view FileLabel,
									const FCompileOptions& Options = {},
									const FGuiCompilationConfiguration& Configuration = {});
	/** A .vswml entry is imported by a generated, inert main module; .vs uses its own entry point. */
	FCompileResult CompileGuiFile(const std::string& Path, const FCompileOptions& Options = {},
								  const FGuiCompilationConfiguration& Configuration = {});
	struct FGuiAssetOptions
	{
		// Absolute source file paths. References in VS/ML/CSS remain relative to their owning module.
		std::vector<std::string> Resources;
		FResourceReader ReadResource;
	};
	struct FGuiArtifactWorkloadCounters
	{
		std::uint64_t ModuleDeepCopies = 0;
		std::uint64_t ModuleDeepCopyBytes = 0;
		std::uint64_t PortablePreparations = 0;
		std::uint64_t IntermediatePackageEncodes = 0;
		std::uint64_t IntermediatePackageDecodes = 0;
		std::uint64_t FinalPackageEncodes = 0;
		std::uint64_t LegacyFallbackBuilds = 0;
	};
	FGuiArtifactWorkloadCounters GetGuiArtifactWorkloadCounters() noexcept;
	void ResetGuiArtifactWorkloadCounters() noexcept;

	/** Bake a Core application image for embedding. gui-compile wraps it in the standard .vsapp container.
	 * ML factories, code and styles are in bytecode. Listed images and fonts are embedded as bytes.
	 * For an installed Runtime, compile with VeroScriptCompile and the target project's package
	 * module environment so the image records its exact native providers. Standalone GUI compilation
	 * uses host-local bindings for an embedded consumer with matching registrations. */
	bool BakeGuiApplication(const FCompileResult& Compilation, FPackageBuildOptions Options,
							std::vector<std::uint8_t>& Bytes, std::string& Error);
	bool BakeGuiApplication(const FCompileResult& Compilation, FPackageBuildOptions Options,
							const FGuiAssetOptions& Assets, std::vector<std::uint8_t>& Bytes, std::string& Error);
	bool BakeGuiApplication(FCompileResult&& Compilation, FPackageBuildOptions Options,
							std::vector<std::uint8_t>& Bytes, std::string& Error);
	bool BakeGuiApplication(FCompileResult&& Compilation, FPackageBuildOptions Options,
							const FGuiAssetOptions& Assets, std::vector<std::uint8_t>& Bytes, std::string& Error);
	/** Reconstructs portable resource bases from the artifact, without original source files. */
	bool ConfigureGuiArtifactServices(const FPackageData& Package, FScriptServices& Services, std::string& Error);
	bool RegisterGuiArtifactBindings(FHostBindingRegistry& Registry, const FPackageData& Package,
									 FScriptServices Services, std::string& Error);
#if defined(VEROSCRIPT_WITH_APPLICATION)
	/** Provide the GUI application preparation service in a statically composed application host. */
	bool ConfigureGuiApplicationPreparation(Application::FApplicationServices&, std::string& Error);
#endif
} // namespace VeroScript::Gui
