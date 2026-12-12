// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiCommandInput.h"
#include "Compilation/VeroScriptGuiSource.h"
#include "VeroScriptPath.h"
#include <charconv>
#include <set>

namespace VeroScript::Gui::CommandLine
{
	bool Parse(const std::vector<std::string> &Input, ETask Task, FArguments &Result, std::string &Error)
	{
		std::set<std::string> Seen;
		for (std::size_t I = 0; I < Input.size(); ++I)
		{
			const auto &Item = Input[I];
			if (Item == "--" && Task == ETask::Preview)
			{
				Result.Script.assign(Input.begin() + I + 1, Input.end());
				break;
			}
			if (Item.rfind("--", 0) == 0)
			{
				const auto Equal = Item.find('=');
				const auto Name = Item.substr(0, Equal);
				if (Name == "--inspect" && Task == ETask::Preview && Equal == std::string::npos)
				{
					if (!Seen.insert(Name).second)
					{
						Error = "unknown or repeated GUI task option: " + Name;
						return false;
					}
					Result.bInspect = true;
					continue;
				}
				if ((Name != "--asset" && !Seen.insert(Name).second) ||
				    (((Name != "--output" && Name != "--name" && Name != "--asset") || Task != ETask::Compile) &&
				        (Name != "--frames" || Task != ETask::Preview)))
				{
					Error = "unknown or repeated GUI task option: " + Name;
					return false;
				}
				std::string Value;
				if (Equal != std::string::npos)
				{
					Value = Item.substr(Equal + 1);
				}
				else if (I + 1 < Input.size())
				{
					Value = Input[++I];
				}
				if (Value.empty())
				{
					Error = "missing GUI task option value: " + Name;
					return false;
				}
				if (Name == "--output")
				{
					Result.Output = std::move(Value);
				}
				else if (Name == "--asset")
				{
					Result.Assets.push_back(std::move(Value));
				}
				else if (Name == "--name")
				{
					Result.Name = std::move(Value);
				}
				else
				{
					const auto Parsed = std::from_chars(Value.data(), Value.data() + Value.size(), Result.Frames);
					if (Parsed.ec != std::errc{} || Parsed.ptr != Value.data() + Value.size() || Result.Frames < 1)
					{
						Error = "--frames requires a positive int64";
						return false;
					}
				}
			}
			else if (Result.Input.empty())
			{
				Result.Input = Item;
			}
			else
			{
				Error = "unexpected GUI task argument: " + Item;
				return false;
			}
		}
		if (Result.Input.empty() || (Task == ETask::Compile && Result.Output.empty()))
		{
			Error = "GUI task requires an input and gui-compile also requires --output";
			return false;
		}
		return true;
	}

	FCompileOptions CompilerOptions(const FEngineConfig &Engine)
	{
		FCompileOptions Result;
		Result.ImportPaths = Engine.ImportPaths;
		Result.Defines = Engine.Defines;
		Result.PredefinedMacros = Engine.PredefinedMacros;
		Result.SourceOverlays = Engine.SourceOverlays;
		Result.ImplicitImportPaths = Engine.ImplicitImportPaths;
		Result.StdlibSearchPaths = Engine.StdlibSearchPaths;
		Result.bAllowCircularImports = Engine.bAllowCircularImports;
		Result.bAllowProjectWideAccess = Engine.bAllowProjectWideAccess;
		Result.AnnotationProcessing = Engine.AnnotationProcessing;
		Result.CompileProcessing = Engine.CompileProcessing;
		Result.ScriptCompileExtensions = Engine.ScriptCompileExtensions;
		if (!Result.ScriptCompileExtensions.VmBackendFactory && Result.ScriptCompileExtensions.VmBackendPath.empty())
		{
			Result.ScriptCompileExtensions.VmBackendFactory = Engine.VmBackendFactory;
			Result.ScriptCompileExtensions.VmBackendPath = Engine.VmBackendFactory ? std::string{} : Engine.VmBackendPath;
			if (!Result.ScriptCompileExtensions.VmBackendFactory && Result.ScriptCompileExtensions.VmBackendPath.empty() && !Engine.bClearVmBackend)
			{
				Result.ScriptCompileExtensions.VmBackendFactory = Engine.FallbackVmBackendFactory;
				Result.ScriptCompileExtensions.VmBackendPath = Engine.FallbackVmBackendPath;
			}
		}
		if (!Result.ScriptCompileExtensions.ExecutionControl)
		{
			Result.ScriptCompileExtensions.ExecutionControl = Engine.ExecutionControl;
		}
		Result.ModuleEnvironment = Engine.ModuleEnvironment;
		return Result;
	}

	std::string PreviewSource(const std::string &Path, const FArguments &Arguments, const std::map<std::string, std::string>& Backends)
	{
		std::string Result = "import " + GuiQuote(Path) +
		    ";void main(){VS::Gui::ApplicationOptions options=VS::Gui::ApplicationOptions();";
		for (const auto &Entry : Backends)
		{
			const auto Property = Entry.first == "platform-backend" ? "PlatformBackend"
			    : Entry.first == "graphics-backend"                 ? "GraphicsBackend"
			    : Entry.first == "image-backend"                    ? "ImageBackend"
			    : Entry.first == "font-backend"                     ? "FontBackend"
			    : Entry.first == "text-layout-backend"              ? "TextLayoutBackend"
			                                                        : "GuiBackend";
			Result += "options." + std::string(Property) + '=' + GuiQuote(Entry.second) + ';';
		}
		Result += "auto app=VS::Gui::Application(options);try{auto root=VS::Gui::LoadFactory<VS::Gui::Widget>(" +
		    GuiQuote(PathUtil::ToUtf8(PathUtil::FromUtf8(Path).filename())) + ");app.SetRoot(root.Create());";
		Result += Arguments.Frames > 0 ? "for(int64 frame=0;frame<" + std::to_string(Arguments.Frames) +
		        "i64 && app.IsOpen();frame++){app.Tick();}"
		                               : "app.Run();";
		if (Arguments.bInspect)
		{
			Result += "if(app.IsOpen()){print(app.GetContext().CaptureInspectorSnapshotJson());}";
		}
		return Result + "}finally{app.Close();}}";
	}
}
