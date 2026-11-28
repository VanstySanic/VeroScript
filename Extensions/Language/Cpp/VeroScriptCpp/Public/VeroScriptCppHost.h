// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptNativeExtensionLoader.h"
#include "VeroScriptHost.h"
#include "VeroScriptRun.h"

#if defined(_WIN32)
	#if defined(VEROSCRIPT_CPP_HOST_EXPORTS)
		#define VEROSCRIPT_CPP_HOST_API __declspec(dllexport)
	#else
		#define VEROSCRIPT_CPP_HOST_API __declspec(dllimport)
	#endif
#else
	#define VEROSCRIPT_CPP_HOST_API __attribute__((visibility("default")))
#endif

namespace VeroScript
{
	struct FCppHostExtension
	{
		std::string Path;
		FNativeExtensionLoadOptions Load;
		FNativeExtensionRegistrationOptions Registration;
	};

	/** Shared C++ embedding boundary for hosts built against the matching SDK and C++ runtime.
	 * Use the session on its creation thread. Keep the supplied engine host and library
 * alive until the session and returned values are released. */
	class ICppHostSession
	{
	public:
		virtual void Release() noexcept = 0;
		virtual bool Configure(const FEngineConfig& Config, std::string& Error) = 0;
		virtual FRunResult LoadSource(std::string_view Source, std::string_view FileLabel) = 0;
		virtual FRunResult Run(ERunMode Mode = ERunMode::Script) = 0;
		virtual FRunResult CallFunction(std::string_view Name, const std::vector<FValue>& Arguments,
		    FValue* ReturnValue) = 0;
		virtual std::shared_ptr<const FModuleEnvironment> CreateEnvironment(FModuleEnvironmentDesc Desc,
		    const std::vector<FCppHostExtension>& Extensions, std::string& Error) const = 0;
		virtual std::shared_ptr<FNativeServiceInstance> CreateService(const FNativeServiceCreateContext& Context,
		    std::string_view Service, std::string_view Backend, std::string_view Contract,
		    std::string_view Version, std::string& Error) const = 0;

	protected:
		virtual ~ICppHostSession() = default;
	};

	extern "C" VEROSCRIPT_CPP_HOST_API ICppHostSession* VEROSCRIPT_EXTENSION_CALL
	    veroscript_cpp_host_create_session(const char* Abi, IEngineHost* Host) noexcept;

	#if defined(VEROSCRIPT_CPP_HOST_LAYOUT_ID)
	static inline std::string BuildCppHostAbi()
	{
		return BuildNativeExtensionAbi() + ':' + VEROSCRIPT_CPP_HOST_LAYOUT_ID;
	}

	// The factory checks the build identity before using the host pointer.
	static inline ICppHostSession* CreateCppHostSession(IEngineHost& Host)
	{
		return veroscript_cpp_host_create_session(BuildCppHostAbi().c_str(), &Host);
	}
	#endif
}

#undef VEROSCRIPT_CPP_HOST_API
