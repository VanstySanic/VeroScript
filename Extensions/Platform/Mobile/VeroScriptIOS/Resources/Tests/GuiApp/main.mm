// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#include <SDL3/SDL_main.h>

#include "VeroScriptFontBackend.h"
#include "VeroScriptGuiApplication.h"
#include "VeroScriptRmlUi.h"
#include "VeroScriptSdl3.h"
#include "VeroScriptStb.h"

#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace
{
	using namespace VeroScript;

	Gui::FApplicationFactories MakeFactories()
	{
		Gui::FApplicationFactories Factories;
		Factories.Platform = [](const std::string&, std::string& Error)
		{
			Sdl3::FPlatformOptions Options;
			return Sdl3::CreatePlatform(Options, Error);
		};
		Factories.Graphics = [](const std::string&, std::string& Error)
		{
			return Sdl3::CreateGraphics({}, Error);
		};
		Factories.Image = [](const std::string&, std::string&)
		{
			return Stb::CreateImageService();
		};
		Factories.Font = [](const std::string&, std::string&)
		{
			return FontBackend::CreateFontService();
		};
		Factories.TextLayout = [](const std::string&, std::string&)
		{
			return FontBackend::CreateTextLayoutService();
		};
		Factories.Gui = [](const std::string&, const Gui::FBackendOptions& Options, std::string& Error)
		{
			RmlUi::FOptions RmlOptions;
			RmlOptions.Device = Options.Device;
			RmlOptions.Texture = Options.Texture;
			RmlOptions.Surface = Options.Surface;
			RmlOptions.RenderOptions = Options.RenderOptions;
			RmlOptions.MaxCompositionBytes = Options.MaxCompositionBytes;
			RmlOptions.Owner = Options.Owner;
			RmlOptions.ReadResource = Options.ReadResource;
			RmlOptions.DecodeImage = Options.DecodeImage;
			RmlOptions.Images = Options.Images;
			RmlOptions.Fonts = Options.Fonts;
			RmlOptions.TextLayouts = Options.TextLayouts;
			return RmlUi::CreateBackend(RmlOptions, Error);
		};
		Factories.DefaultBackend = [](std::string_view Service) -> std::string
		{
			if (Service == "platform" || Service == "graphics")
				return "sdl3";
			if (Service == "image")
				return "stb";
			if (Service == "font" || Service == "text-layout")
				return "font-backend";
			if (Service == "gui")
				return "rmlui";
			return "auto";
		};
		return Factories;
	}

	bool RunCycle(const char* CycleName, std::vector<std::string>& Checks, std::string& Error)
	{
		Gui::FApplicationOptions Options;
		Options.Window.Title = "VeroScript iOS GUI Smoke";
		Options.Window.Width = 390;
		Options.Window.Height = 844;
		Options.Device.Driver = "opengles";
		Options.PlatformBackend = "sdl3";
		Options.GraphicsBackend = "sdl3";
		Options.GuiBackend = "rmlui";
		Options.ImageBackend = "stb";
		Options.FontBackend = "font-backend";
		Options.TextLayoutBackend = "font-backend";
		Options.bRendering = true;

		auto App = Gui::FApplication::Create(Options, MakeFactories(), Error);
		if (!App)
			return false;
		Checks.push_back(std::string(CycleName) + "-create");

		auto Root = Gui::FWidget::Create();
		if (!Root->SetId("mobile-gui-root", Error))
			return false;
		auto Child = Gui::FWidget::Create();
		if (!Child->SetId("mobile-gui-input", Error) || !Root->AddChild(Child, Error))
			return false;
		if (!App->SetRoot(Root, Error))
			return false;

		for (int Frame = 0; Frame < 3; ++Frame)
		{
			if (!App->Tick(Error))
				return false;
		}
		Checks.push_back(std::string(CycleName) + "-render");

		if (!App->Close(Error))
			return false;
		App.reset();
		if (!Gui::FApplication::CollectRetired(Error) || !RmlUi::CollectRetired(Error) || !Sdl3::CollectRetired(Error))
			return false;
		Checks.push_back(std::string(CycleName) + "-close");
		return true;
	}
} // namespace

int main(int, char**)
{
	@autoreleasepool
	{
		std::vector<std::string> Checks;
		std::string Error;
		const bool bFirst = RunCycle("initial", Checks, Error);
		const bool bSecond = bFirst && RunCycle("recreate", Checks, Error);

		std::string Json = "{\"passed\":";
		Json += (bFirst && bSecond) ? "true" : "false";
		Json += ",\"platform\":\"ios\",\"host\":\"UIKit/SDL_main\",\"checks\":[";
		for (std::size_t Index = 0; Index < Checks.size(); ++Index)
		{
			if (Index)
				Json += ",";
			Json += "\"" + Checks[Index] + "\"";
		}
		Json += "]";
		if (!Error.empty())
		{
			Json += ",\"error\":\"" + Error + "\"";
		}
		Json += "}\n";

		NSArray<NSString*>* Paths = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
		if (Paths.count > 0)
		{
			NSString* FilePath = [Paths.firstObject stringByAppendingPathComponent:@"gui-acceptance.json"];
			std::ofstream Out(FilePath.UTF8String, std::ios::binary);
			if (Out)
				Out << Json;
		}
		NSLog(@"VEROSCRIPT_GUI_RECEIPT=%s", Json.c_str());
		return (bFirst && bSecond) ? 0 : 1;
	}
}
