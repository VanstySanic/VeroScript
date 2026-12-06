// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiPackageCommands.h"
#include "VeroScriptGuiArtifact.h"
#include "Compilation/VeroScriptGuiSource.h"
#include "VeroScriptPath.h"
#include <fstream>
#include <ostream>

namespace VeroScript::Gui
{
	bool FGuiPackageCommands::Register(const ICommandLineExtensionService& Cli, std::string& Error)
	{
		const auto* Host = dynamic_cast<const ICommandLineProgramHost*>(&Cli);
		Programs = Host ? Host->GetProgramService() : nullptr;
		if (!Programs)
		{
			Error = "gui.tool.program_service_unavailable";
			return false;
		}
		FCommandLineModule Module;
		Module.Id = "veroscript-gui-tools";
		Module.Description = "GUI compilation and preview";
		Module.UserData = this;
		for (const auto* Name : {"platform-backend", "graphics-backend", "gui-backend", "image-backend",
		         "font-backend", "text-layout-backend"})
		{
			Module.Options.push_back({Name, "Select the GUI application service backend", "id", true, false});
		}
		Module.Configure = [](const FCommandLineContext&, const FCommandLineValues& Values, void* State,
		                       std::string& Failure)
		{
			std::map<std::string, std::string> Next;
			for (const auto& [Name, Items] : Values)
			{
				if (Items.size() != 1 || Items.front().empty())
				{
					Failure = "invalid GUI backend option: " + Name;
					return false;
				}
				Next.emplace(Name, Items.front());
			}
			static_cast<FGuiPackageCommands*>(State)->Backends = std::move(Next);
			return true;
		};
		Module.Commands = {
		    {"gui-check", "Check GUI sources without running scripts", "gui-check INPUT", Check, this},
		    {"gui-compile", "Bake a GUI application", "gui-compile INPUT --output FILE [--name NAME] [--asset FILE]...",
		        Compile, this},
		    {"gui-preview", "Run a GUI application", "gui-preview INPUT [--frames N] [-- SCRIPT_ARGS]", Preview, this}};
		return Cli.Register(std::move(Module), Error);
	}

	int FGuiPackageCommands::Check(const FCommandLineContext& Context, const std::vector<std::string>& Input, void* State)
	{
		return static_cast<FGuiPackageCommands*>(State)->Run(ETask::Check, Context, Input);
	}
	int FGuiPackageCommands::Compile(const FCommandLineContext& Context, const std::vector<std::string>& Input, void* State)
	{
		return static_cast<FGuiPackageCommands*>(State)->Run(ETask::Compile, Context, Input);
	}
	int FGuiPackageCommands::Preview(const FCommandLineContext& Context, const std::vector<std::string>& Input, void* State)
	{
		return static_cast<FGuiPackageCommands*>(State)->Run(ETask::Preview, Context, Input);
	}

	int FGuiPackageCommands::Run(ETask Task, const FCommandLineContext& Context,
	    const std::vector<std::string>& Input) const
	try
	{
		using namespace CommandLine;
		const auto Fail = [&](int Status, const std::string& Error)
		{
			if (Context.Errors) *Context.Errors << Error << '\n';
			return Status;
		};
		std::string Error;
		FArguments Args;
		if (!Parse(Input, Task, Args, Error)) return Fail(2, Error);
		if (!Context.Environment || Framework.empty()) return Fail(2, "gui.tool.package_environment_required");
		const auto Resolve = [&](const std::string& Path)
		{
			auto Native = PathUtil::FromUtf8(Path);
			if (!Native.is_absolute()) Native = PathUtil::FromUtf8(Context.WorkingDirectory) / Native;
			return PathUtil::ToUtf8(Native.lexically_normal());
		};
		const auto Path = Resolve(Args.Input);
		const auto Extension = PathUtil::FromUtf8(Path).extension();
		const bool Markup = Extension == ".vswml";
		const bool Artifact = Extension == ".vsapp";
		if (!Markup && !Artifact && Extension != ".vs") return Fail(2, "expected .vs, .vswml or .vsapp input");
		if (Task == ETask::Compile && (Artifact || PathUtil::FromUtf8(Args.Output).extension() != ".vsapp"))
			return Fail(2, "gui-compile requires source input and a .vsapp output");
		if (!Markup && Args.Frames > 0) return Fail(2, "--frames is available for ML preview entries only");
		auto Engine = Programs->GetEngineConfig();
		Engine.ModuleEnvironment = Context.Environment;
		Engine.InputStream = Context.Input;
		Engine.ScriptArgs.assign(Args.Script.begin(), Args.Script.end());
		const auto Label = Markup ? Path + ".gui.vs" : Path;
		std::string Source;
		FCommandLineProgramInput Program{Label, {}, Artifact};
		if (Markup)
		{
			Source = Task == ETask::Check ? "import " + GuiQuote(Path) + "; void main(){}" :
			    PreviewSource(Path, Args, Backends);
			Program.Source = Source;
		}
		if (Task == ETask::Preview)
		{
			const auto Result = Programs->Run(Program, Context, Engine);
			return Result.bSuccess ? Result.ExitCode : Fail(Result.ExitCode, Result.Error.Message);
		}
		if (Artifact)
		{
			FPackageData Package;
			FScriptServices Resources;
			return Programs->InspectApplication(Program, Engine, Package, Error) &&
			    ConfigureGuiArtifactServices(Package, Resources, Error) ? 0 : Fail(1, Error);
		}
		auto Result = Programs->Compile(Program, CompilerOptions(Engine));
		if (!Result.bSuccess || !Result.Module)
		{
			const auto& At = Result.Error.Location;
			return Fail(1, At.FileLabel + ':' + std::to_string(At.Line) + ':' + std::to_string(At.Column) +
			    ": " + Result.Error.Message);
		}
		if (Task == ETask::Check)
		{
			if (Context.Output) *Context.Output << "Checked " << Path << '\n';
			return 0;
		}
		FPackageBuildOptions Package;
		Package.PackageName = Args.Name;
		Package.bStripDebugInfo = true;
		FGuiAssetOptions Assets;
		for (const auto& Asset : Args.Assets) Assets.Resources.push_back(Resolve(Asset));
		std::vector<std::uint8_t> Image, Bytes;
		if (!BuildGuiArtifact(Result, std::move(Package), Image, Error, Assets, Framework) ||
		    !Programs->WrapApplication(std::move(Image), Version, Bytes, Error))
		{
			return Fail(1, Error);
		}
		const auto Output = PathUtil::FromUtf8(Resolve(Args.Output));
		std::filesystem::create_directories(Output.parent_path());
		const auto Temporary = PathUtil::MakeTemporarySiblingPath(Output);
		std::ofstream Stream(Temporary, std::ios::binary | std::ios::trunc);
		Stream.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
		Stream.close();
		std::error_code IoError;
		if (!Stream || !PathUtil::ReplaceFileAtomically(Temporary, Output, IoError))
		{
			std::error_code Ignored;
			std::filesystem::remove(Temporary, Ignored);
			return Fail(1, "gui.tool.output_write_failed: " + PathUtil::ToUtf8(Output) + ": " + IoError.message());
		}
		if (Context.Output) *Context.Output << PathUtil::ToUtf8(Output) << '\n';
		return 0;
	}
	catch (const std::exception& Failure)
	{
		if (Context.Errors) *Context.Errors << "gui.tool.exception: " << Failure.what() << '\n';
		return 1;
	}
}
