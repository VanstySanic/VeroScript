// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiWebView.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
#define VS_GUI_WEBVIEW_EXPORT __declspec(dllexport)
#else
#define VS_GUI_WEBVIEW_EXPORT __attribute__((visibility("default")))
#endif

namespace
{
	struct FGuiWebViewExtensionInstance
	{
		VeroScript::Gui::FGuiExtensionHostBridge Host;
		std::mutex Mutex;
		std::vector<std::weak_ptr<VeroScript::Gui::WebViewExt::FWebViewWidget>> Views;
	};

	bool InitializeGuiWebViewExtension(const VeroScript::Gui::FGuiExtensionHostBridge* Host, void** OutInstance,
	                                   std::string* OutError)
	{
		if (!Host || !Host->CreateWidget || !OutInstance)
		{
			if (OutError) *OutError = "vs-gui-webview.invalid_host_bridge";
			return false;
		}
		auto* Instance = new FGuiWebViewExtensionInstance{*Host};
		*OutInstance = Instance;
		return true;
	}

	void ShutdownGuiWebViewExtension(void* RawInstance)
	{
		auto* Instance = static_cast<FGuiWebViewExtensionInstance*>(RawInstance);
		if (!Instance)
		{
			return;
		}
		std::vector<std::shared_ptr<VeroScript::Gui::WebViewExt::FWebViewWidget>> LiveViews;
		{
			std::lock_guard<std::mutex> Lock(Instance->Mutex);
			for (const auto& Weak : Instance->Views)
			{
				if (auto Live = Weak.lock())
				{
					LiveViews.push_back(std::move(Live));
				}
			}
			Instance->Views.clear();
		}
		for (auto& View : LiveViews)
		{
			View->Close();
		}
		delete Instance;
	}

	std::shared_ptr<VeroScript::Gui::FWidget> CreateGuiWebViewWidget(void* RawInstance, const char* WidgetName,
	                                                                 std::string* OutError)
	{
		auto* Instance = static_cast<FGuiWebViewExtensionInstance*>(RawInstance);
		if (!Instance || !WidgetName)
		{
			if (OutError) *OutError = "vs-gui-webview.invalid_args";
			return nullptr;
		}
		if (std::string(WidgetName) != VeroScript::Gui::WebViewExt::WidgetName)
		{
			if (OutError) *OutError = std::string("vs-gui-webview.unknown_widget: ") + WidgetName;
			return nullptr;
		}
		std::string Err;
		VeroScript::Gui::WebViewExt::FWebViewWidgetOptions Opts;
		auto View = VeroScript::Gui::WebViewExt::FWebViewWidget::Create(Instance->Host, Opts, Err);
		if (!View)
		{
			if (OutError) *OutError = Err;
			return nullptr;
		}
		auto Widget = View->GetWidget();
		{
			std::lock_guard<std::mutex> Lock(Instance->Mutex);
			Instance->Views.push_back(View);
		}
		std::string Ignored;
		Widget->SetLifecycleObserver(
			[View](VeroScript::Gui::EWidgetLifecycle Stage, std::string&) -> bool
			{
				if (Stage == VeroScript::Gui::EWidgetLifecycle::Unmounted)
				{
					View->Close();
				}
				return true;
			},
			Ignored);
		return Widget;
	}
} // namespace

extern "C" VS_GUI_WEBVIEW_EXPORT bool veroscript_gui_extension_query(
	std::uint32_t HostAbiVersion, VeroScript::Gui::FGuiExtensionDescriptor* OutDescriptor)
{
	if (!OutDescriptor || HostAbiVersion != VeroScript::Gui::GuiExtensionBridgeAbiVersion)
	{
		return false;
	}
	OutDescriptor->AbiVersion = VeroScript::Gui::GuiExtensionBridgeAbiVersion;
	OutDescriptor->PackageName = VeroScript::Gui::WebViewExt::PackageName;
	OutDescriptor->PackageVersion = VeroScript::Gui::WebViewExt::ModuleVersion;
	OutDescriptor->Initialize = &InitializeGuiWebViewExtension;
	OutDescriptor->Shutdown = &ShutdownGuiWebViewExtension;
	OutDescriptor->CreateWidget = &CreateGuiWebViewWidget;
	OutDescriptor->PointerSize = static_cast<std::uint32_t>(sizeof(void*));
	OutDescriptor->BuildAbiFingerprint = VeroScript::Gui::GetGuiExtensionAbiFingerprint();
	return true;
}
