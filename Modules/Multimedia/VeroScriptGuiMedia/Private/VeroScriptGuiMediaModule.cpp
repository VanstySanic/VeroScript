// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiMedia.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
#define VS_GUI_MEDIA_EXPORT __declspec(dllexport)
#else
#define VS_GUI_MEDIA_EXPORT __attribute__((visibility("default")))
#endif

namespace
{
	struct FGuiMediaExtensionInstance
	{
		VeroScript::Gui::FGuiExtensionHostBridge Host;
		std::mutex Mutex;
		std::vector<std::weak_ptr<VeroScript::Gui::MediaExt::FMediaPlayerWidget>> Players;
	};

	bool InitializeGuiMediaExtension(const VeroScript::Gui::FGuiExtensionHostBridge* Host, void** OutInstance,
	                                 std::string* OutError)
	{
		if (!Host || !Host->CreateWidget || !OutInstance)
		{
			if (OutError) *OutError = "vs-gui-media.invalid_host_bridge";
			return false;
		}
		auto* Instance = new FGuiMediaExtensionInstance{*Host};
		*OutInstance = Instance;
		return true;
	}

	void ShutdownGuiMediaExtension(void* RawInstance)
	{
		auto* Instance = static_cast<FGuiMediaExtensionInstance*>(RawInstance);
		if (!Instance)
		{
			return;
		}
		std::vector<std::shared_ptr<VeroScript::Gui::MediaExt::FMediaPlayerWidget>> LivePlayers;
		{
			std::lock_guard<std::mutex> Lock(Instance->Mutex);
			for (const auto& Weak : Instance->Players)
			{
				if (auto Live = Weak.lock())
				{
					LivePlayers.push_back(std::move(Live));
				}
			}
			Instance->Players.clear();
		}
		for (auto& Player : LivePlayers)
		{
			Player->Close();
		}
		delete Instance;
	}

	std::shared_ptr<VeroScript::Gui::FWidget> CreateGuiMediaWidget(void* RawInstance, const char* WidgetName,
	                                                               std::string* OutError)
	{
		auto* Instance = static_cast<FGuiMediaExtensionInstance*>(RawInstance);
		if (!Instance || !WidgetName)
		{
			if (OutError) *OutError = "vs-gui-media.invalid_args";
			return nullptr;
		}
		if (std::string(WidgetName) != VeroScript::Gui::MediaExt::WidgetName)
		{
			if (OutError) *OutError = std::string("vs-gui-media.unknown_widget: ") + WidgetName;
			return nullptr;
		}
		std::string Err;
		VeroScript::Gui::MediaExt::FMediaPlayerOptions Opts;
		auto Player = VeroScript::Gui::MediaExt::FMediaPlayerWidget::Create(Instance->Host, Opts, Err);
		if (!Player)
		{
			if (OutError) *OutError = Err;
			return nullptr;
		}
		auto Root = Player->GetRootWidget();
		{
			std::lock_guard<std::mutex> Lock(Instance->Mutex);
			Instance->Players.push_back(Player);
		}
		// Keep the controller alive for the lifetime of the widget and clean up on unmount.
		std::string Ignored;
		Root->SetLifecycleObserver(
			[Player](VeroScript::Gui::EWidgetLifecycle Stage, std::string&) -> bool
			{
				if (Stage == VeroScript::Gui::EWidgetLifecycle::Unmounted)
				{
					std::string UnbindErr;
					Player->UnbindDisplay(UnbindErr);
				}
				return true;
			},
			Ignored);
		return Root;
	}
} // namespace

extern "C" VS_GUI_MEDIA_EXPORT bool veroscript_gui_extension_query(
	std::uint32_t HostAbiVersion, VeroScript::Gui::FGuiExtensionDescriptor* OutDescriptor)
{
	if (!OutDescriptor || HostAbiVersion != VeroScript::Gui::GuiExtensionBridgeAbiVersion)
	{
		return false;
	}
	OutDescriptor->AbiVersion = VeroScript::Gui::GuiExtensionBridgeAbiVersion;
	OutDescriptor->PackageName = VeroScript::Gui::MediaExt::PackageName;
	OutDescriptor->PackageVersion = VeroScript::Gui::MediaExt::ModuleVersion;
	OutDescriptor->Initialize = &InitializeGuiMediaExtension;
	OutDescriptor->Shutdown = &ShutdownGuiMediaExtension;
	OutDescriptor->CreateWidget = &CreateGuiMediaWidget;
	OutDescriptor->PointerSize = static_cast<std::uint32_t>(sizeof(void*));
	OutDescriptor->BuildAbiFingerprint = VeroScript::Gui::GetGuiExtensionAbiFingerprint();
	return true;
}
