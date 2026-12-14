// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiExtensionBridge.h"
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#define VS_GUI_EXT_EXPORT __declspec(dllexport)
#else
#define VS_GUI_EXT_EXPORT __attribute__((visibility("default")))
#endif

namespace
{
	struct FSampleExtensionInstance
	{
		VeroScript::Gui::FGuiExtensionHostBridge Host;
		std::atomic<int> CreatedWidgets{0};
		std::atomic<int> ActiveSubscriptions{0};
	};

	bool InitializeExtension(const VeroScript::Gui::FGuiExtensionHostBridge* Host, void** OutInstance,
	    std::string* OutError)
	{
		if (!Host || !Host->CreateWidget || !OutInstance)
		{
			if (OutError) *OutError = "sample.invalid_host_bridge";
			return false;
		}
		auto* Instance = new FSampleExtensionInstance{*Host};
		*OutInstance = Instance;
		return true;
	}

	void ShutdownExtension(void* RawInstance)
	{
		delete static_cast<FSampleExtensionInstance*>(RawInstance);
	}

	std::shared_ptr<VeroScript::Gui::FWidget> CreateExtensionWidget(void* RawInstance, const char* WidgetName,
	    std::string* OutError)
	{
		auto* Instance = static_cast<FSampleExtensionInstance*>(RawInstance);
		if (!Instance || !WidgetName)
		{
			if (OutError) *OutError = "sample.invalid_args";
			return nullptr;
		}
		if (std::string(WidgetName) != "SampleSurface")
		{
			if (OutError) *OutError = std::string("sample.unknown_widget: ") + WidgetName;
			return nullptr;
		}
		// Allocate widget from the host GUI instance so Identity is globally unique in the host tree.
		auto Widget = Instance->Host.CreateWidget();
		if (!Widget)
		{
			if (OutError) *OutError = "sample.widget_alloc_failed";
			return nullptr;
		}
		std::string Err;
		Widget->SetClass("vs-gui-sample-surface", true, Err);
		Widget->Set(VeroScript::Gui::EProperty::Focusable, true, Err);
		Widget->Set(VeroScript::Gui::EProperty::Text, std::string("sample-0"), Err);
		Instance->CreatedWidgets.fetch_add(1, std::memory_order_relaxed);

		// Per-widget isolated event state + automatic cleanup on unmount.
		struct FWidgetState
		{
			int EventCount = 0;
			VeroScript::Gui::FSubscription Subscription;
		};
		auto State = std::make_shared<FWidgetState>();
		std::weak_ptr<VeroScript::Gui::FWidget> WeakWidget = Widget;
		State->Subscription = Widget->Subscribe(
		    VeroScript::Platform::EEventType::KeyDown, false,
		    [State, WeakWidget](VeroScript::Gui::FEvent& Ev)
		    {
			    ++State->EventCount;
			    if (auto Live = WeakWidget.lock(); Live && !Live->IsDisposed())
			    {
				    std::string Ignored;
				    Live->Set(VeroScript::Gui::EProperty::Text,
				        "sample-" + std::to_string(State->EventCount), Ignored);
			    }
			    Ev.StopPropagation();
			    Ev.PreventDefault();
		    },
		    Err);
		Widget->SetLifecycleObserver(
		    [State](VeroScript::Gui::EWidgetLifecycle Stage, std::string&) -> bool
		    {
			    if (Stage == VeroScript::Gui::EWidgetLifecycle::Unmounted)
			    {
				    std::string Ignored;
				    State->Subscription.Disconnect(Ignored);
			    }
			    return true;
		    },
		    Err);
		return Widget;
	}
} // namespace

extern "C" VS_GUI_EXT_EXPORT bool veroscript_gui_extension_query(
    std::uint32_t HostAbiVersion, VeroScript::Gui::FGuiExtensionDescriptor* OutDescriptor)
{
	if (!OutDescriptor || HostAbiVersion != VeroScript::Gui::GuiExtensionBridgeAbiVersion)
	{
		return false;
	}
	OutDescriptor->AbiVersion = VeroScript::Gui::GuiExtensionBridgeAbiVersion;
	OutDescriptor->PackageName = "vs-gui-sample";
	OutDescriptor->PackageVersion = "0.8.1";
	OutDescriptor->Initialize = &InitializeExtension;
	OutDescriptor->Shutdown = &ShutdownExtension;
	OutDescriptor->CreateWidget = &CreateExtensionWidget;
	OutDescriptor->PointerSize = static_cast<std::uint32_t>(sizeof(void*));
	OutDescriptor->BuildAbiFingerprint = VeroScript::Gui::GetGuiExtensionAbiFingerprint();
	return true;
}
