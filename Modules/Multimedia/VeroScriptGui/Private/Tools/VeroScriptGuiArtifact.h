// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiTools.h"
#include "VeroScriptGuiScript.h"

#if defined(VEROSCRIPT_WITH_APPLICATION)
namespace VeroScript::Application
{
	class IApplicationPackagePreparation;
}
#endif

namespace VeroScript::Gui
{
	inline constexpr const char* GuiModuleMarker = "veroscript.gui.module:";
	inline constexpr const char* GuiSourceMarker = "veroscript.gui.source:";
	inline constexpr const char* GuiBakedMarker = "veroscript.gui.baked:";
	inline constexpr const char* GuiArtifactContractKey = "veroscript.gui.contract";
	bool BuildGuiArtifact(const FCompileResult& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets = {},
						  const std::string& InstalledFramework = {});
	bool BuildGuiArtifact(FCompileResult&& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets = {},
						  const std::string& InstalledFramework = {});
	bool BuildGuiArtifactWithLegacyPackageService(const FCompileResult& Compilation, FPackageBuildOptions Options,
						  std::vector<std::uint8_t>& Bytes, std::string& Error, const FGuiAssetOptions& Assets = {},
						  const std::string& InstalledFramework = {});
	bool ValidateGuiArtifactPathProjectionForTest(const FBytecodeModule& PortableModule,
						  const FPackagePathProjection& Projection, const std::string& EntryRootPath,
						  const std::string& InstalledFramework, std::string& Error);

#if defined(VEROSCRIPT_WITH_APPLICATION)
	bool RegisterGuiApplicationPreparation(INativeExtensionHost&, std::string& Error);
	// The caller retains the native service instance while using this view.
	const FScriptServices* GetPreparedGuiArtifactServices(const Application::IApplicationPackagePreparation&) noexcept;
#endif
} // namespace VeroScript::Gui
