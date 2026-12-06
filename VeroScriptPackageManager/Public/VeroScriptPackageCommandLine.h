// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCommandLine.h"

namespace VeroScript::Packages
{
	inline constexpr const char* DeferredCommandLineServiceId = "veroscript.cli.deferred";
	inline constexpr const char* DeferredCommandLineServiceVersion = "0.3.1";

	using FDeferredCommandLineRegister =
	    bool (*)(const ICommandLineExtensionService&, void* UserData, std::string& Error);

	// Mixed-role entries can publish a registrar during Create. The host calls
	// it at most once, only for an explicit CLI request and while the native
	// instance still owns UserData. It may register CLI descriptors only.
	class IDeferredCommandLineExtensionService : public INativeExtensionService
	{
	public:
		virtual bool Register(FDeferredCommandLineRegister, void* UserData, std::string& Error) const = 0;
	};
}
