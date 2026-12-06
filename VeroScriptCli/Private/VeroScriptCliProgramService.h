// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCommandLineProgram.h"

namespace VeroScript::Application
{
	struct FApplicationServices;
}

namespace VeroScript::Cli
{
	class FCommandLineProgramService final : public ICommandLineProgramService
	{
	public:
		using FConfigureApplication = std::function<bool(Application::FApplicationServices&, bool, std::string&)>;
		FEngineConfig GetEngineConfig() const override;
		FCompileResult Compile(const FCommandLineProgramInput&, const FCompileOptions&) const override;
		FRunResult Run(const FCommandLineProgramInput&, const FCommandLineContext&, const FEngineConfig&) const override;
		bool InspectApplication(const FCommandLineProgramInput&, const FEngineConfig&, FPackageData&,
		    std::string& Error) const override;
		bool WrapApplication(std::vector<std::uint8_t>, const std::string&, std::vector<std::uint8_t>&,
		    std::string& Error) const override;
		class FInvocation final
		{
		public:
			FInvocation(FCommandLineProgramService& Service, const FEngineConfig& Config,
			    const FConfigureApplication& Configure)
			    : Service(Service), Previous(Service.Engine), PreviousConfigure(Service.ConfigureApplication)
			{
				Service.Engine = &Config;
				Service.ConfigureApplication = &Configure;
			}
			~FInvocation()
			{
				Service.Engine = Previous;
				Service.ConfigureApplication = PreviousConfigure;
			}
			FInvocation(const FInvocation&) = delete;
			FInvocation& operator=(const FInvocation&) = delete;

		private:
			FCommandLineProgramService& Service;
			const FEngineConfig* Previous;
			const FConfigureApplication* PreviousConfigure;
		};

	private:
		const FEngineConfig* Engine = nullptr;
		const FConfigureApplication* ConfigureApplication = nullptr;
	};
}
