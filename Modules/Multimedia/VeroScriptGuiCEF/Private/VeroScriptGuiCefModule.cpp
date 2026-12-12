// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiCef.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
#define VS_GUI_CEF_EXPORT __declspec(dllexport)
#else
#define VS_GUI_CEF_EXPORT __attribute__((visibility("default")))
#endif

namespace
{
	struct FGuiCefExtensionInstance
	{
		VeroScript::Gui::FGuiExtensionHostBridge Host;
		std::mutex Mutex;
		std::vector<std::weak_ptr<VeroScript::Gui::CefExt::FCefViewWidget>> Views;
	};

	bool InitializeGuiCefExtension(const VeroScript::Gui::FGuiExtensionHostBridge* Host, void** OutInstance,
	                               std::string* OutError)
	{
		if (!Host || !Host->CreateWidget || !OutInstance)
		{
			if (OutError) *OutError = "vs-gui-cef.invalid_host_bridge";
			return false;
		}
		auto* Instance = new FGuiCefExtensionInstance{*Host};
		*OutInstance = Instance;
		return true;
	}

	void ShutdownGuiCefExtension(void* RawInstance)
	{
		auto* Instance = static_cast<FGuiCefExtensionInstance*>(RawInstance);
		if (!Instance)
		{
			return;
		}
		std::vector<std::shared_ptr<VeroScript::Gui::CefExt::FCefViewWidget>> LiveViews;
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

	std::shared_ptr<VeroScript::Gui::FWidget> CreateGuiCefWidget(void* RawInstance, const char* WidgetName,
	                                                             std::string* OutError)
	{
		auto* Instance = static_cast<FGuiCefExtensionInstance*>(RawInstance);
		if (!Instance || !WidgetName)
		{
			if (OutError) *OutError = "vs-gui-cef.invalid_args";
			return nullptr;
		}
		if (std::string(WidgetName) != VeroScript::Gui::CefExt::WidgetName)
		{
			if (OutError) *OutError = std::string("vs-gui-cef.unknown_widget: ") + WidgetName;
			return nullptr;
		}
		std::string Err;
		VeroScript::Gui::CefExt::FCefViewOptions Opts;
		auto View = VeroScript::Gui::CefExt::FCefViewWidget::Create(Instance->Host, nullptr, Opts, Err);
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

extern "C" VS_GUI_CEF_EXPORT bool veroscript_gui_extension_query(
	std::uint32_t HostAbiVersion, VeroScript::Gui::FGuiExtensionDescriptor* OutDescriptor)
{
	if (!OutDescriptor || HostAbiVersion != VeroScript::Gui::GuiExtensionBridgeAbiVersion)
	{
		return false;
	}
	OutDescriptor->AbiVersion = VeroScript::Gui::GuiExtensionBridgeAbiVersion;
	OutDescriptor->PackageName = VeroScript::Gui::CefExt::PackageName;
	OutDescriptor->PackageVersion = VeroScript::Gui::CefExt::ModuleVersion;
	OutDescriptor->Initialize = &InitializeGuiCefExtension;
	OutDescriptor->Shutdown = &ShutdownGuiCefExtension;
	OutDescriptor->CreateWidget = &CreateGuiCefWidget;
	OutDescriptor->PointerSize = static_cast<std::uint32_t>(sizeof(void*));
	OutDescriptor->BuildAbiFingerprint = VeroScript::Gui::GetGuiExtensionAbiFingerprint();
	return true;
}
