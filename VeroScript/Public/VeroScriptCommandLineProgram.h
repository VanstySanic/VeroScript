// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCommandLine.h"
#include "VeroScriptCompile.h"
#include "VeroScriptPackage.h"
#include "VeroScriptRun.h"

namespace VeroScript
{
	struct FCommandLineProgramInput
	{
		std::string_view Path;
		std::optional<std::string_view> Source;
		bool bApplication = false;
	};

	// Available during command dispatch. Source and argument views are borrowed
	// for the call. The CLI owns the compiler, execution session and output streams.
	class ICommandLineProgramService : public INativeExtensionService
	{
	public:
		virtual FEngineConfig GetEngineConfig() const = 0;
		virtual FCompileResult Compile(const FCommandLineProgramInput&, const FCompileOptions&) const = 0;
		virtual FRunResult Run(const FCommandLineProgramInput&, const FCommandLineContext&,
		    const FEngineConfig&) const = 0;
		virtual bool InspectApplication(const FCommandLineProgramInput&, const FEngineConfig&,
		    FPackageData&, std::string& Error) const = 0;
		virtual bool WrapApplication(std::vector<std::uint8_t> Image, const std::string& ProductVersion,
		    std::vector<std::uint8_t>& Archive, std::string& Error) const = 0;
	};

	// The package manager forwards the same CLI service during deferred registration.
	// Keeping execution on a separate interface preserves the legacy CLI vtable.
	class ICommandLineProgramHost
	{
	public:
		virtual ~ICommandLineProgramHost() = default;
		virtual std::shared_ptr<const ICommandLineProgramService> GetProgramService() const = 0;
	};
}
