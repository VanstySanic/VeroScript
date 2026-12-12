// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#if VS_TEST_PLATFORM
#include "VeroScriptPlatformApi.h"
#endif
#if VS_TEST_GRAPHICS
#include "VeroScriptGraphics2D.h"
#endif
#if VS_TEST_AUDIO
#include "VeroScriptAudio.h"
#endif
#if VS_TEST_SDL3
#include "VeroScriptSdl3.h"
#endif
#if VS_TEST_IMAGE
#include "VeroScriptImage.h"
#endif
#if VS_TEST_FONT
#include "VeroScriptFont.h"
#endif
#if VS_TEST_STB
#include "VeroScriptStb.h"
#endif
#if VS_TEST_FONT_BACKEND
#include "VeroScriptFontBackend.h"
#endif
#if VS_TEST_GUI || VS_TEST_RMLUI
#include "VeroScriptGuiContext.h"
#include "VeroScriptGuiMarkup.h"
#endif
#if VS_TEST_RMLUI
#include "VeroScriptRmlUi.h"
#endif
#if VS_TEST_MEDIA
#include "VeroScriptMedia.h"
#endif
#if VS_TEST_MEDIAGSTREAMER
#include "VeroScriptMediaGStreamer.h"
#endif
#if VS_TEST_CEF
#include "VeroScriptCef.h"
#endif
#if VS_TEST_WEBVIEW
#include "VeroScriptWebView.h"
#endif
#if VS_TEST_WEBVIEWBACKEND
#include "VeroScriptWebViewBackend.h"
#endif
#if VS_TEST_GUIMEDIA
#include "VeroScriptGuiMedia.h"
#endif
#if VS_TEST_GUICEF
#include "VeroScriptGuiCef.h"
#endif
#if VS_TEST_GUIWEBVIEW
#include "VeroScriptGuiWebView.h"
#endif
#include <iostream>
#include <string>

int main()
{
	std::string Error;
	#if VS_TEST_IMAGE
	VeroScript::Image::FDecodedImage Pixel{1, 1, {255, 0, 0, 255}};
	if (!VeroScript::Image::Validate(Pixel, Error))
	{
		return 10;
	}
	#endif
	#if VS_TEST_FONT
	if (VeroScript::Font::GetDefaultFontData().empty())
	{
		return 11;
	}
	#endif
	#if VS_TEST_STB
	auto Images = VeroScript::Stb::CreateImageService();
	if (!Images || std::string(Images->GetBackendId()) != "stb")
	{
		return 12;
	}
	#endif
	#if VS_TEST_FONT_BACKEND
	auto Fonts = VeroScript::FontBackend::CreateFontService();
	auto Layouts = VeroScript::FontBackend::CreateTextLayoutService();
	auto Paragraph = VeroScript::Font::FTextLayout::Create(Layouts, "installed layout", VeroScript::Font::EDirection::Auto, Error);
	auto Face = Fonts ? Fonts->Load(VeroScript::Font::GetDefaultFontData(), 0, Error) : nullptr;
	if (!Face || !Paragraph || std::string(Fonts->GetBackendId()) != "font-backend" ||
		std::string(Layouts->GetBackendId()) != "font-backend")
	{
		std::cerr << Error;
		return 13;
	}
	#endif
	#if VS_TEST_GUI || VS_TEST_RMLUI
	VeroScript::Gui::FMarkupDiagnostic Diagnostic;
	auto Markup = VeroScript::Gui::FMarkupProgram::Compile(
		{"installed.vswml", "<Widget id='root'><Widget id='child'/></Widget>"}, {}, Diagnostic);
	auto Root = Markup ? Markup->Create({}, Diagnostic) : nullptr;
	if (!Root || !VeroScript::Gui::FMarkupProgram::Find(Root, "child"))
	{
		std::cerr << Diagnostic.Format();
		return 14;
	}
	#endif
	#if VS_TEST_RMLUI
	VeroScript::RmlUi::FOptions GuiOptions;
	#if VS_TEST_FONT_BACKEND
	GuiOptions.Fonts = Fonts;
	GuiOptions.TextLayouts = Layouts;
	#endif
	auto Backend = VeroScript::RmlUi::CreateBackend(GuiOptions, Error);
	#if VS_TEST_FONT_BACKEND
	auto Context = Backend ? VeroScript::Gui::FContext::Create(std::move(Backend), {640, 480, 1}, Error) : nullptr;
	if (!Context || !Context->SetRoot(Root, Error) || !Context->Update(0, Error) || !Context->Close(Error))
	{
		std::cerr << Error;
		return 15;
	}
	#else
	if (Backend || Error.empty())
	{
		return 16;
	}
	#endif
	#endif
	#if VS_TEST_PLATFORM
	VeroScript::Platform::FWindowOptions Options;
	if (!VeroScript::Platform::ValidateWindowOptions(Options, Error))
	{
		return 1;
	}
	#endif
	#if VS_TEST_GRAPHICS
	if (!VeroScript::Graphics::ValidateColor({}, Error))
	{
		return 2;
	}
	#endif
	#if VS_TEST_AUDIO
	if (!VeroScript::Audio::ValidateStreamOptions({}, Error))
	{
		std::cerr << Error;
		return 3;
	}
	#endif
	#if VS_TEST_SDL3
	auto Platform = VeroScript::Sdl3::CreatePlatform({}, Error);
	if (!Platform)
	{
		std::cerr << Error;
		return 4;
	}
	VeroScript::Platform::FWindowOptions WindowOptions;
	WindowOptions.bVisible = false;
	auto Window = Platform->CreateWindow(WindowOptions, Error);
	if (!Window || !Window->Close(Error))
	{
		std::cerr << Error;
		return 5;
	}
	Window.reset();
	Platform.reset();
	if (!VeroScript::Sdl3::CollectRetired(Error))
	{
		return 6;
	}
	#endif
	#if VS_TEST_MEDIA
	VeroScript::Media::FSessionOptions MediaOptions;
	if (!VeroScript::Media::ValidateSessionOptions(MediaOptions, Error))
	{
		std::cerr << Error;
		return 20;
	}
	#endif
	#if VS_TEST_MEDIAGSTREAMER
	auto GstDiagnostics = VeroScript::Media::GStreamer::ProbeRuntime();
	(void)GstDiagnostics;
	#endif
	#if VS_TEST_CEF
	VeroScript::Cef::FSessionOptions CefOptions;
	if (!VeroScript::Cef::ValidateSessionOptions(CefOptions, Error))
	{
		std::cerr << Error;
		return 21;
	}
	#endif
	#if VS_TEST_WEBVIEW
	VeroScript::WebView::FBounds WebViewBounds{0, 0, 100, 100, 1.0f};
	if (!VeroScript::WebView::ValidateBounds(WebViewBounds, Error))
	{
		std::cerr << Error;
		return 22;
	}
	#endif
	#if VS_TEST_WEBVIEWBACKEND
	auto WebViewDiagnostics = VeroScript::WebView::Backend::ProbeNativeRuntime();
	(void)WebViewDiagnostics;
	#endif
	#if VS_TEST_GUIMEDIA
	auto MediaRect = VeroScript::Gui::MediaExt::FMediaPlayerWidget::ComputeVideoRect(
		{0, 0, 100, 100}, 16, 9, VeroScript::Gui::MediaExt::EAspectRatioMode::Contain);
	if (MediaRect.Width <= 0)
	{
		return 23;
	}
	#endif
	#if VS_TEST_GUICEF
	VeroScript::Gui::CefExt::FCefViewOptions GuiCefOptions;
	if (std::string(VeroScript::Gui::CefExt::PackageName) != "vs-gui-cef" || GuiCefOptions.InitialWidth <= 0)
	{
		return 24;
	}
	#endif
	#if VS_TEST_GUIWEBVIEW
	VeroScript::Gui::WebViewExt::FWebViewWidgetOptions GuiWebViewOptions;
	if (std::string(VeroScript::Gui::WebViewExt::PackageName) != "vs-gui-webview" || !GuiWebViewOptions.bVisible)
	{
		return 25;
	}
	#endif
	return 0;
}
