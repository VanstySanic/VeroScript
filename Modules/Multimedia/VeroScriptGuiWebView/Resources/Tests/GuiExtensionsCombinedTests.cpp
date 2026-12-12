// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiExtensionBridge.h"
#include "VeroScriptGuiContext.h"
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;

	void Require(bool Cond, const std::string& Msg)
	{
		if (!Cond)
		{
			throw std::runtime_error(Msg);
		}
	}

	class FCombinedBackend final : public IBackendContext
	{
	public:
		FCapabilities GetCapabilities() const noexcept override
		{
			FCapabilities Caps;
			Caps.bLayout = true;
			Caps.bRendering = false;
			Caps.bText = true;
			return Caps;
		}
		bool Synchronize(const FViewport&, const std::vector<FBackendNode>& Nodes, std::string& Error) override
		{
			Error.clear();
			Nodes_ = Nodes;
			return true;
		}
		bool Update(double, std::vector<FLayoutBox>& Layout, std::string& Error) override
		{
			Error.clear();
			Layout.clear();
			double Y = 0.0;
			for (const auto& N : Nodes_)
			{
				FLayoutBox Box;
				Box.Id = N.Id;
				if (N.Parent == 0)
				{
					Box.Border = {0, 0, 800, 600};
					Box.Content = {0, 0, 800, 600};
				}
				else
				{
					Box.Border = {0, Y, 400, 100};
					Box.Content = {0, Y, 400, 100};
					Y += 100.0;
				}
				Layout.push_back(Box);
			}
			return true;
		}
		bool Render(bool& bPresented, std::string& Error) override { Error.clear(); bPresented = true; return true; }
		bool Close(std::string& Error) override { Error.clear(); return true; }

	private:
		std::vector<FBackendNode> Nodes_;
	};
} // namespace

int main(int Argc, char** Argv)
{
	try
	{
		if (Argc < 4)
		{
			std::cerr << "Usage: VeroScriptGuiExtensionsCombinedTests <MediaModule> <CefModule> <WebViewModule>\n";
			return 2;
		}
		const std::string MediaModPath = Argv[1];
		const std::string CefModPath = Argv[2];
		const std::string WebViewModPath = Argv[3];

		std::string Error;
		FGuiExtensionRegistry Registry;
		auto Host = CreateGuiExtensionHostBridge();

		// 1. Load all 3 dynamic extensions simultaneously via FGuiExtensionRegistry (GUI-28)
		std::string PkgMedia, PkgCef, PkgWebView;
		Require(Registry.LoadDynamicExtension(MediaModPath, Host, PkgMedia, Error) && PkgMedia == "vs-gui-media",
		        "Load vs-gui-media failed: " + Error);
		Require(Registry.LoadDynamicExtension(CefModPath, Host, PkgCef, Error) && PkgCef == "vs-gui-cef",
		        "Load vs-gui-cef failed: " + Error);
		Require(Registry.LoadDynamicExtension(WebViewModPath, Host, PkgWebView, Error) && PkgWebView == "vs-gui-webview",
		        "Load vs-gui-webview failed: " + Error);
		Require(Registry.GetLoadedPackages().size() == 3, "Expected 3 loaded GUI extensions");

		// 2. Create one widget from each extension + one base GUI widget in ONE shared widget tree!
		auto Ctx = FContext::Create(std::make_unique<FCombinedBackend>(), {800, 600, 1.0}, Error);
		auto Root = FWidget::Create();
		auto BaseWidget = FWidget::Create();
		BaseWidget->Set(EProperty::Focusable, true, Error);
		int BaseKeyCount = 0;
		auto BaseSub = BaseWidget->Subscribe(
			Platform::EEventType::KeyDown, false,
			[&](FEvent& Ev)
			{
				++BaseKeyCount;
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			Error);
		int BoundCounter = 1;
		Require(BaseWidget->Bind(
			EProperty::Text,
			[&](std::optional<FPropertyValue>& Out, std::string&) -> bool
			{
				Out = std::string("base-") + std::to_string(BoundCounter);
				return true;
			},
			Error), Error);

		std::shared_ptr<FWidget> MediaWidget, CefWidget, WebViewWidget;
		Require(Registry.CreateExtensionWidget("vs-gui-media", "MediaPlayer", MediaWidget, Error), Error);
		Require(Registry.CreateExtensionWidget("vs-gui-cef", "CefView", CefWidget, Error), Error);
		Require(Registry.CreateExtensionWidget("vs-gui-webview", "WebView", WebViewWidget, Error), Error);

		// Confirm globally unique host-allocated widget identities across base GUI + all 3 DLLs!
		const std::set<std::uint64_t> Ids{
			Root->GetIdentity(), BaseWidget->GetIdentity(),
			MediaWidget->GetIdentity(), CefWidget->GetIdentity(), WebViewWidget->GetIdentity()};
		Require(Ids.size() == 5, "Widget identities must be globally unique across host and all 3 extensions");

		Require(Root->AddChild(BaseWidget, Error) &&
		        Root->AddChild(MediaWidget, Error) &&
		        Root->AddChild(CefWidget, Error) &&
		        Root->AddChild(WebViewWidget, Error), Error);
		Require(Ctx->SetRoot(Root, Error) && Ctx->Update(0.0, Error), Error);

		// Exercise input on each widget
		Require(Ctx->SetFocus(MediaWidget, Error) && Ctx->GetFocus() == MediaWidget, "Focus MediaWidget failed");
		Require(Ctx->SetFocus(CefWidget, Error) && Ctx->GetFocus() == CefWidget, "Focus CefWidget failed");
		Require(Ctx->SetFocus(WebViewWidget, Error) && Ctx->GetFocus() == WebViewWidget, "Focus WebViewWidget failed");
		Require(Ctx->SetFocus(BaseWidget, Error) && Ctx->GetFocus() == BaseWidget, "Focus BaseWidget failed");

		auto SendKeyToBase = [&]()
		{
			Platform::FEvent KeyEv;
			KeyEv.Type = Platform::EEventType::KeyDown;
			KeyEv.WindowId = 1;
			KeyEv.Key = Platform::EKey::Space;
			bool bHandled = false;
			Require(Ctx->ProcessEvent(KeyEv, bHandled, Error) && bHandled, "BaseWidget KeyDown failed");
		};
		SendKeyToBase();
		Require(BaseKeyCount == 1, "BaseWidget input count mismatch");

		// 3. Unload extensions ONE BY ONE, verifying remaining widgets, bindings, and input stay 100% healthy!
		// Unload vs-gui-media
		Require(Root->RemoveChild(MediaWidget, Error), Error);
		MediaWidget.reset();
		Require(Ctx->Update(0.016, Error), Error);
		Require(Registry.UnloadExtension("vs-gui-media", Error) && !Registry.IsLoaded("vs-gui-media"), Error);
		Require(Registry.IsLoaded("vs-gui-cef") && Registry.IsLoaded("vs-gui-webview"), Error);
		++BoundCounter;
		Require(BaseWidget->Invalidate(Error) && Ctx->Update(0.032, Error), Error);
		FPropertyValue BaseText;
		Require(BaseWidget->Get(EProperty::Text, BaseText, Error) && std::get<std::string>(BaseText) == "base-2",
		        "Base binding broken after unloading vs-gui-media");
		SendKeyToBase();
		Require(BaseKeyCount == 2, "Base input broken after unloading vs-gui-media");

		// Unload vs-gui-cef
		Require(Root->RemoveChild(CefWidget, Error), Error);
		CefWidget.reset();
		Require(Ctx->Update(0.048, Error), Error);
		Require(Registry.UnloadExtension("vs-gui-cef", Error) && !Registry.IsLoaded("vs-gui-cef"), Error);
		Require(Registry.IsLoaded("vs-gui-webview"), Error);
		++BoundCounter;
		Require(BaseWidget->Invalidate(Error) && Ctx->Update(0.064, Error), Error);
		Require(BaseWidget->Get(EProperty::Text, BaseText, Error) && std::get<std::string>(BaseText) == "base-3",
		        "Base binding broken after unloading vs-gui-cef");
		SendKeyToBase();
		Require(BaseKeyCount == 3, "Base input broken after unloading vs-gui-cef");

		// Unload vs-gui-webview
		Require(Root->RemoveChild(WebViewWidget, Error), Error);
		WebViewWidget.reset();
		Require(Ctx->Update(0.080, Error), Error);
		Require(Registry.UnloadExtension("vs-gui-webview", Error) && !Registry.IsLoaded("vs-gui-webview"), Error);
		Require(Registry.GetLoadedPackages().empty(), "Expected 0 loaded extensions after unloading all 3");
		++BoundCounter;
		Require(BaseWidget->Invalidate(Error) && Ctx->Update(0.096, Error), Error);
		Require(BaseWidget->Get(EProperty::Text, BaseText, Error) && std::get<std::string>(BaseText) == "base-4",
		        "Base binding broken after unloading vs-gui-webview");
		SendKeyToBase();
		Require(BaseKeyCount == 4, "Base input broken after unloading vs-gui-webview");

		BaseSub.Disconnect(Error);
		Require(Ctx->Close(Error), Error);
		std::cout << "[PASS] Combined 3-extension dynamic registry (vs-gui-media + vs-gui-cef + vs-gui-webview) sequential unload & base GUI health\n";
		return 0;
	}
	catch (const std::exception& Ex)
	{
		std::cerr << "FAILED: " << Ex.what() << "\n";
		return 1;
	}
}
