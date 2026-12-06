// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCliProgramService.h"
#include "VeroScriptSession.h"
#if defined(VEROSCRIPT_WITH_APPLICATION)
#include "VeroScriptApplication.h"
#endif
#include <ostream>
#include <stdexcept>

namespace VeroScript::Cli
{
	namespace
	{
		class FCommandHost final : public IEngineHost
		{
		public:
			explicit FCommandHost(const FCommandLineContext& Context) : Context(Context) {}
			void OnPrintLine(std::string_view Text) override
			{
				if (Context.Output) *Context.Output << Text << '\n';
			}
			void OnDiagnosticLine(std::string_view Text) override
			{
				if (Context.Errors) *Context.Errors << Text << '\n';
			}

		private:
			const FCommandLineContext& Context;
		};

		FRunResult Failure(int Code, std::string Message)
		{
			FRunResult Result;
			Result.ExitCode = Code;
			Result.Error.Message = std::move(Message);
			return Result;
		}

#if defined(VEROSCRIPT_WITH_APPLICATION)
		std::shared_ptr<const Application::FApplication> OpenCompiledApplication(std::string_view Path,
		    const FEngineConfig& Engine, const FCommandLineProgramService::FConfigureApplication* Configure,
		    std::string& Error, bool bAnalysis)
		{
			auto Services = Application::CreateApplicationServices();
			Services.Environment = Engine.ModuleEnvironment;
			if (Configure && *Configure)
			{
				if (!(*Configure)(Services, bAnalysis, Error)) return {};
			}
			else
			{
				Services.AnalysisOnly = bAnalysis;
				for (const auto Root : Engine.StdlibSearchPaths) Services.StandardLibraryPaths.emplace_back(Root);
			}
			Application::FDiagnostic Diagnostic;
			auto App = Application::FApplication::Open(std::string(Path), Services, Diagnostic);
			if (!App || App->IsSourceEntry())
			{
				Error = App ? "expected a compiled application" : Diagnostic.Code + ": " + Diagnostic.Message;
				return {};
			}
			return App;
		}
#endif
	}

	FEngineConfig FCommandLineProgramService::GetEngineConfig() const
	{
		if (!Engine) throw std::logic_error("CLI program service is outside command dispatch");
		return *Engine;
	}

	FCompileResult FCommandLineProgramService::Compile(const FCommandLineProgramInput& Input,
	    const FCompileOptions& Options) const
	{
		return Input.Source ? VeroScriptCompile::CompileSource(*Input.Source, Input.Path, Options)
		                    : VeroScriptCompile::CompileFile(Input.Path, Options);
	}

	FRunResult FCommandLineProgramService::Run(const FCommandLineProgramInput& Input,
	    const FCommandLineContext& Context, const FEngineConfig& Options) const
	{
		FCommandHost Host(Context);
		VeroScriptSession Session(Host);
		std::string Error;
		auto Config = Options;
		if (Input.bApplication) Config.ModuleEnvironment.reset();
		if (!Session.ApplyConfig(Config, &Error)) return Failure(2, std::move(Error));
		FRunResult Loaded;
		if (Input.bApplication)
		{
#if defined(VEROSCRIPT_WITH_APPLICATION)
			auto App = OpenCompiledApplication(Input.Path, Options, ConfigureApplication, Error, false);
			if (!App) return Failure(1, std::move(Error));
			Loaded = Session.LoadApplication(std::move(App));
#else
			return Failure(2, "compiled application support is unavailable");
#endif
		}
		else
		{
			Loaded = Input.Source ? Session.LoadSource(*Input.Source, Input.Path) : Session.LoadFile(Input.Path);
		}
		return Loaded.bSuccess ? Session.Run() : Failure(1, std::move(Loaded.Error.Message));
	}

	bool FCommandLineProgramService::InspectApplication(const FCommandLineProgramInput& Input,
	    const FEngineConfig& Options, FPackageData& Package, std::string& Error) const
	{
#if defined(VEROSCRIPT_WITH_APPLICATION)
		auto App = OpenCompiledApplication(Input.Path, Options, ConfigureApplication, Error, true);
		if (!App) return false;
		Application::FDiagnostic Diagnostic;
		if (App->ReadEntryPackage(Package, Diagnostic)) return true;
		Error = Diagnostic.Code + ": " + Diagnostic.Message;
#else
		Error = "compiled application support is unavailable";
#endif
		return false;
	}

	bool FCommandLineProgramService::WrapApplication(std::vector<std::uint8_t> Image,
	    const std::string& Version, std::vector<std::uint8_t>& Archive, std::string& Error) const
	{
#if defined(VEROSCRIPT_WITH_APPLICATION)
		std::vector<Application::FContentFile> Files;
		Application::FDiagnostic Diagnostic;
		if (Application::BuildApplication(std::move(Image), Version, {}, Files, Diagnostic) &&
		    Application::WriteArchive(Files, Archive, Diagnostic))
		{
			return true;
		}
		Error = Diagnostic.Code + ": " + Diagnostic.Message;
#else
		Error = "compiled application support is unavailable";
#endif
		return false;
	}
}
